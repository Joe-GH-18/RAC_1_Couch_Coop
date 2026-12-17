// Split Screen: a native mod for OpenRAC.
//
// Player 2 is a second hero run by the game's own code (Option A): each tick, after the game's
// hero update for Player 1, the mod swaps Player 2's copy of the hero struct and of the pad
// struct into the game's globals, has the game update the pad from controller 2, runs the hero
// update again, and swaps Player 1's back. Player 2's body is a figure (a moby that looks like the
// hero and runs no logic of its own), which the hero update drives as his moby.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <cstdio>
#include <cstring>
#include <functional>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "openrac/mod.hpp"
#include "openrac/games/rac1.hpp"
#include "logic.h"
#include "probe.h"
#include "views.h"

namespace {

// ---- Ratchet & Clank ------------------------------------------------------------
// Game addresses differ per disc: all of them here, chosen once by mod.version().
struct Rac1Disc {
    openrac::gaddr hero = 0;        // the hero struct: position +0x80, moby +0x2080, state +0x2084
    std::uint32_t hero_size = 0;    // how much of it is Player 2's own
    openrac::gaddr pad = 0;         // the pad struct of controller 1: port +0x194, held +0x1B0
    std::uint32_t pad_size = 0;
    const char* pad_update = "";    // the game's pad update, void(pad struct)
    openrac::gaddr aux = 0;         // the hero's second block in the level program (level 0's address)
    std::uint32_t aux_size = 0;
    openrac::gaddr cam_yaw = 0;     // the camera's yaw (float) the hero turns his stick by: level 1's
    openrac::gaddr view_context = 0;  // UpdateViewContext's block, level 1's (+0xA0 the near plane)
    openrac::gaddr quick_select = 0;  // the quick select's eight item ids (int32), shared by both
    openrac::gaddr ammo = 0;          // the ammo of each item (int32, by item id), shared by both
};

Rac1Disc rac1_disc(std::string_view v) {
    using Disc = Rac1Disc;
    // PAL, verified in the port: the stand-in guard saves hero +0x2084; the pad struct's held word
    // follows the pad (probe), func_00217F68 is called with it once a tick.
    // The camera's yaw: his update copies it to hero +0x180 before turning the stick into a direction
    // (func_L01_002377A8; the probe matched it to his running direction). Level 1's address: each
    // level's program has its own copy (the port's rac1 GameAddresses: camera 0x1672C0 in level 1,
    // 0x166EC0 in level 0, 0x167440 in level 2...), so it is relocated per level (relocate_level).
    // The hero struct ends at 0x1417C8 by what his update writes (write-set probe, Novalis). The
    // aux block (level-relocated; manipulator records 0xB0 apart) by the same probe: +0 .. +0xD0C.
    // The quick select and the ammo array by memory scans (2026-12-14, Novalis: the only int32 run
    // 10, 11, 15 after giving those items, and the only array with ammo[15] 100 and ammo[10] 10).
    if (v == "pal") return Disc{0x0013F450u, 0x23B0u, 0x0013CA40u, 0x350u, "func_00217F68", 0x0017A780u, 0xD10u, 0x001672D8u, 0x0016CF40u,
                                0x00141FA0u, 0x0013D530u};
    throw openrac::Error("this disc (" + std::string(v) + ") is not supported yet");
}

constexpr std::uint32_t kHeroPos = 0x80;
constexpr std::uint32_t kHeroMoby = 0x2080;
// BUG-10, the Hologuise: while disguised the hero's moby (+0x2080) is the disguise (class 634, also
// kept at +0xA8C); the disguise's end makes the moby at +0xA88 the hero's again (L01 0x231A68).
constexpr std::uint32_t kHeroOwnMoby = 0xA88;
constexpr std::uint32_t kHeroDisguise = 0xA8C;
constexpr std::int16_t kHologuiseClass = 634;
constexpr std::uint32_t kHeroForm = 0x20A4;   // US-38: 1 Clank, 2 Giant Clank, 3 the Hologuise (the port's rac1_touch)
constexpr std::uint32_t kHeroState = 0x2084;
constexpr std::int32_t kStateStill = 0, kStateWalk = 2;   // seen in tests (7 is a jump, 45 a swing)
constexpr std::int32_t kVisibomb = 13;     // the item id
constexpr std::uint32_t kItemInHand = 0x10B8;    // PAL: what he holds now, the Wrench (8) as well (the game's ammo panel reads it)
constexpr std::uint32_t kSelectedItem = 0x2310;  // PAL: Circle selection, including while holding the wrench
constexpr openrac::gaddr kHealthMost = 0x0015EEA0u;   // PAL: the most health Ratchet can have: 4, 5 or 8 (the game's health bank, level 0's 0x23A1A0, reads it)
constexpr std::uint32_t kHeroHealth = 0x22A8;  // PAL: 4 -> 3 on hero_hurt(1)
constexpr std::uint32_t kPadRightStick = 0x100;   // floats rx, ry (probe: 0x13CB40)
// The left stick as floats lx, ly, and a second copy of them (probe: both -1..1, 0 at rest).
constexpr std::uint32_t kPadLeftStick = 0x108, kPadLeftStickToo = 0x148;
// What the hero holds and wears, the words the pause menu's Weapons and Gadgets pages change (probes,
// 2026-12-14): the item asked for (+0x20B8, which the quick select sets too), the back pack asked
// for (+0x20C4: 2 Heli-Pack, 3 Thruster-Pack), which his next update takes into the pack he wears
// (+0x20E0 and +0x231C; it swaps the pack moby, +0x1180), the gadget slots beside them, and the
// selected item (+0x2310).
struct Range { std::uint32_t from, to; };
constexpr Range kGear[] = {{0x20B0, 0x20E4}, {0x2310, 0x2320}};
constexpr std::uint32_t kHeroPack = 0x231C;
constexpr std::uint32_t kHeroAskItem = 0x20B8, kHeroAskPack = 0x20C4;
// Pointers to the item mobys (write-set probe: those mobys change every tick with his), and the
// worn boots (+0x10E0, BUG-6: the ground update makes his magnet walk only while that moby is the
// worn Magneboots, class 0xAD; his equipped-items update makes it from the boots worn, +0x2314,
// when the pointer is empty. Shared, both updates moved Player 1's boots and his feet had none).
constexpr std::uint32_t kHeroItemMobys[] = {0x1090, 0x1180, 0x1184, 0x1188, 0x118C, 0x10E0};
// The magnet walk: +0x308 set on magnetic ground with the Magneboots, +0x20B3 the gravity mode (0 the
// world's down, 1 the ground's normal, 2 another vector): rac1.player.resolve_gravity_mode.
constexpr std::uint32_t kHeroMagnet = 0x308, kHeroGravity = 0x20B3;
constexpr std::int16_t kThrusterFlame = 167;   // the Thruster-Pack's flames, made with the pack
constexpr int kMobySlots = 1024;
constexpr std::uint32_t kPadPort = 0x194;
constexpr std::uint32_t kHeroPoseNodes = 0xD00;   // two arm-pose manipulators and an extra one (PAL hand source)
constexpr openrac::gaddr kGameMemory = 0x2000000u;   // the PS2's 32 MiB: no game address at or past it
constexpr std::uint32_t kMobyPvars = 0x78;   // the class's own data (a bolt's: 0x80 bytes, its owner at +0x20)
constexpr std::uint32_t kShotPvarsScan = 0x80;
constexpr std::uint32_t kMobySize = 0x100;   // assumption, checked at join against the hero moby
// The bounding sphere MobyProc culls by (x y z r, game units: 1024 a metre), and the moby's draw
// distance in metres (the port's game/common/moby_proc.cpp).
constexpr std::uint32_t kMobySphere = 0x00, kMobyDrawDistance = 0x32;
constexpr std::uint32_t kMobyPos = 0x10;
constexpr std::uint32_t kMobyState = 0x20;     // its state byte
constexpr int kTrespasserPad = 615;           // the Trespasser's lock pad (tresspasser_pad_update)
constexpr std::int32_t kStatePuzzle = 0x72;   // the hero at a Trespasser pad's puzzle
// BUG-22: the air under water. The game's air meter is its HUD channel 4, which the hero's update
// queues while he swims without the O2 Mask (try_transition_hero_water_state) with the address of
// the hero block's air: what it shows is the air in the hero block when the HUD reads it, after
// the heroes' updates, Player 1's. Out of the water (not drowning) the hero's update puts his air
// back to full each tick, so the field means nothing then.
constexpr std::uint32_t kHeroControlMode = 0x208C, kHeroAir = 0x22A0;
constexpr std::int32_t kModeSwim = 0x11, kStateDrown = 0x6A, kStateDrown2 = 0x76;
constexpr openrac::gaddr kHaveO2Mask = 0x0013D5CEu;   // item_available[6]
// The game fills its whole 2D picture (draw.c's underwater_screen_tint) while its camera's flag is
// on (gCamera.underwater, which draw.c reads as use_alt_fog).
constexpr std::uint32_t kCameraUnderwater = 0x394;   // in gCamera (kCamRegions[0])
constexpr int kBoltCrank = 280;               // BUG-18: the bolt crank (bolt_crank_update, Novalis L01 0x2E1FE0)
constexpr float kCrankReach = 1.75f;          // how near (across) the crank grabs the hero
constexpr std::uint32_t kMobyAnimSpeed = 0x58;  // PAL: speed for the world's automatic animation pass
constexpr std::uint32_t kMobyChain = 0x64;
constexpr std::int16_t kRatchetClass = 0;   // the hero moby's class as Ratchet (Clank's is 87, Orxon)   // the manipulator list (the game's update walks it)

using PadUpdateFn = void (*)(std::uint32_t);

// Globals outside the hero struct that his update writes every tick (write-set probe, Novalis, PAL):
// the renderer reads some of them for his pose. Assumption: the same addresses in every level.
struct Extra { openrac::gaddr at; std::uint32_t size; };

// US-39: the camera's memory each player has his own copy of: what the game's camera update writes
// (debug_camset, Novalis, PAL), level 0's addresses (relocated per level). docs/game/camera.md of
// the rac1 decomp names them.
constexpr Extra kCamRegions[] = {
    {0x00166D80u, 0x3A0u},    // gCamera: the eye (+0x140), its rows (+0x350), the current camera, follow, blend
    {0x00167250u, 0x1E00u},   // the 48 camera slots
    {0x00169050u, 0xA0u},     // the backup camera
    {0x00169210u, 0x780u},    // the cameras' state buffers: current, previous, backup
    {0x00161E5Cu, 0x50u},     // the follow camera's held-turn counters, the first-person camera's gains
};
// The level's camera table (gCameraDefsLvl: a pointer to rows of 0x20, and their count). A first-person
// camera's (id 4) row points at its info, whose +0x20..+0x27 count the ticks the hero has asked for
// it (camera_transition_update): each player's count is his own, or the other's camera update
// starts it again each tick and L1 gives first person only while both hold it.
constexpr openrac::gaddr kCameraDefs = 0x0015F050u, kCameraDefCount = 0x0015F054u;
constexpr std::uint32_t kCameraDefSize = 0x20, kCameraDefId = 0x0C, kCameraDefInfo = 0x1C, kFirstPerson = 4;
constexpr std::uint32_t kInfoCount = 0x20, kInfoCountSize = 8;
constexpr std::uint32_t kCamEye = 0x140, kCamYaw = 0x158, kCamCurrent = 0x180, kCamRows = 0x350;
constexpr std::uint32_t kHeroCameraMode = 0x2284;   // the camera the hero asks for (rule 7: 4 first person)
constexpr std::uint32_t kCameraId = 0x86;          // a camera slot's id (0 the follow camera, 4 first person)
constexpr openrac::gaddr kFadeLvl = 0x0015F4FCu;   // gFade: the camera update takes its fade rate off it each tick
constexpr std::uint32_t kMobyCollStamp = 0x9C;     // a moby's u16 the camera's collision tests write
constexpr std::uint32_t kCameraData = 0x70, kCameraLock = 0x1B8;   // BUG-5: a camera's state, the follow camera's locks
constexpr Extra kExtra[] = {
    {0x0015F520u, 0x10u}, {0x00174340u, 0x80u}, {0x00184720u, 0x40u}, {0x00197580u, 0x80u},
};
std::vector<Extra> g_extras(std::begin(kExtra), std::end(kExtra));   // + debug_swap's, for experiments

struct Player2 {
    bool active = false;
    int figure = -1;
    std::uint32_t loads = 0;
    openrac::gaddr table = 0;
    int target_slot = -1, target_class = -1;
    bool lent_ground = false;            // BUG-7: his ground moby lent to the hero for target_slot's update
    std::uint32_t p1_ground = 0;         // Player 1's, put back after it
    std::uint32_t p1_ground_air = 0;     // +0x30C and +0x30E
    bool lent_hero = false;              // BUG-7: his whole hero lent for the update of the moby he stands on
    int use_slot = -1;                   // BUG-13, BUG-18: the Trespasser pad or bolt crank he is using
    int invulnerable = 0;
    float animation_speed = 1.0f;
    bool targeted = false;
    openrac::gaddr moby = 0;
    std::vector<std::uint8_t> hero;   // Player 2's hero struct between ticks
    std::vector<std::uint8_t> pad;    // Player 2's pad struct between ticks
    openrac::gaddr aux = 0;           // the aux block in this level
    std::vector<std::uint8_t> aux_data;
    std::vector<openrac::gaddr> moby_refs;   // globals outside the swapped blocks that hold the hero moby
    std::vector<std::vector<std::uint8_t>> extra;   // Player 2's copy of each of kExtra
    std::uint32_t ticks = 0;
    logic::FollowCam cam;              // the mod's own copy of the follow camera (kPerfMadeCam), and his yaw
    logic::Vec3 last_pos;
    float join_span = 0;               // BUG-15: how far from Player 1 his join put him
    // US-39: his camera is the game's own, run for him on his copy of the camera's memory.
    std::vector<openrac::gaddr> cam_at;              // kCamRegions in this level load
    std::vector<std::vector<std::uint8_t>> cam_mem;  // his copy of each
    bool cam_reset = false;            // put it behind him at his next camera update (init_camera_system)
    bool has_view = false;             // his camera has made a view
    logic::Vec3 view_eye;              // its eye and axes after his last camera update
    logic::Basis view_b;
    int cam_id = -1;                   // the camera it uses (0 the follow camera, 4 first person)
    float stick[2] = {};   // his right stick this tick, from his pad struct
    float fall_z = 0;      // his height at the last fall check (every 10 ticks)
    float fall_top = 0;    // where his current fall began
    std::uint32_t chain = 0;      // his moby's manipulator list, kept here between his updates
    std::uint32_t last_chain = 0; // debug trace
    bool hidden = false;          // hidden for a scene (US-7)
    int item_slots[std::size(kHeroItemMobys)] = {-1, -1, -1, -1, -1, -1};   // the mobys he holds (his_items)
    int item_in = -1;             // the slot whose update runs with his state swapped in now
    int pick_bolts = 0, pick_ammo[64] = {};   // tests: the counts before a pickup's stand-in update
    struct Shot { int slot, oclass; };
    std::vector<Shot> shots;      // his shots whose updates read the hero (kHisShotClasses), alive
};

struct Ctx {
    Rac1Disc disc;
    PadUpdateFn pad_update = nullptr;
    bool autojoin = false;
    bool demo = false;
    bool updating_p2 = false;
    bool ring = false;
    bool free_ammo = false;
    bool rejoin = false;
    int stage = 0;
    logic::SessionInput input;
    bool start = false, select = false, down = false;
    int max_distance = 50;
    int rope_length = 35;              // US-22; 0 for none
    struct Rope { std::vector<int> props; std::uint32_t loads = ~0u; bool shown = false, refused = false; } rope;
    int rope_held = 0;                 // ticks the rope pulled (a log now and then)
    int rope_stiffness = 1;            // US-26: 0 soft, 1 medium, 2 stiff
    float rope_last = -1;              // the distance between them last tick, -1 none
    logic::Vec3 p1_moby_to;            // where the rope moved Player 1 this tick
    bool p1_moby_move = false;
    int carry_health = 0;
    bool zoom_logged = false;   // BUG-8: the game's field of view not its own, logged
    int debug_p1_state = 0, debug_p1_state_at = 0;   // tests: BUG-9, Player 1 into a state from his update
    int debug_p1_health = 0, debug_p2_health = 0, debug_p1_item = 0, debug_p2_kill = 0;           // tests: Player 1's health at 200 ticks of play (an upgrade)
    // US-30: his weapon and back pack from when he left, asked for again when he joins (0: none).
    std::int32_t carry_item = 0, carry_pack = 0;
    int respawn = 0;
    std::uint8_t best_health = 4;
    std::uint32_t tint = 0;
    bool recall = false;
    std::vector<float> eyes = std::vector<float>(3);
    std::uint32_t playing = 0;   // ticks in play in a row
    Player2 p2;
    std::vector<std::uint8_t> save_hero, save_pad, save_aux;   // Player 1's, during Player 2's update
    std::uint32_t pose_nodes[3] = {};   // Player 2's arm-pose manipulators while he is away
    std::uint32_t pose_loads = 0xFFFFFFFFu;   // the level load they belong to
    std::uint32_t tick = 0;
    openrac::gaddr save_moby = 0;
    int refs_mask = 0;
    std::uint64_t stray_mask = 0;      // words of Player 1's moby Player 2's update wrote (a log each)
    int anim_trace = 0;                // debug: ticks of P1's and P2's animation to log
    std::string place;                 // debug: where Player 2 joins ("near:<class>", "below:<units>")
    logic::TurnSpring spring;          // the level's camera turn (read_spring)
    struct Widened { std::int32_t slot, oclass; float radius; std::int16_t distance; };
    std::vector<Widened> widened;      // mobys around Player 2 drawn from Player 1's camera (widen)
    int widen_level = -2;
    int shot_window = 0;               // Player 2's updates left in which his shot may still appear
    bool snapped = false;              // live_before holds the mobys alive before this update of his
    std::vector<bool> live_before;     // the mobys alive then, by slot
    int place_slot = -1;               // debug: the moby he was put beside
    bool place_gone = false;
    bool bypass = false;               // camera_visibility_bypass asked for
    bool waiting = false;              // Player 2 waits while Player 1 is in another form
    bool said_visibomb = false;
    std::uint32_t selector = 0;        // the quick select's selector this level (Hud_QuickSelect_Init)
    bool p2_triangle = false;          // controller 2 holds Triangle
    bool ring_p2 = false;              // the game's quick select is Player 2's now (US-27/32)
    int ring_tail = 0;                 // ticks it has been his
    // BUG-4: when controller 2's Triangle last went into controller 1's report, and when controller
    // 1's own Triangle was last held.
    std::uint32_t tri_given = 0, tri_p1 = 0;
    // US-36: when controller 2's Triangle last went down, when Player 2 was last near a thing he
    // can use with it, and the slot whose update runs with his Triangle (-1 none) and what it hid.
    std::uint32_t p2_tri_down = 0, p2_near_use = 0;
    openrac::gaddr use_ask = 0;   // the vendor Player 2 asked to use (US-36), opened the next frame
    int p2_vendor = 0;   // 1: the vendor's menu he opened is coming, 2: it is open (both controllers steer it)
    int p2_vendor_wait = 0;
    bool p2_vendor_armed = false;   // his Triangle let go since he opened it (it is the menu's Exit)
    int magnet_probe = 0;   // tests (debug_magnet)
    int debug_unlock = 0;   // tests: a planet unlocked at the start of play
    int debug_travel_to = 0, debug_travel_at = 0;   // tests: the ship's flight (debug_travel)
    // BUG-5: the follow camera's data, the level load it is of, and where the mod set its lock.
    std::uint32_t camera_data = 0, latch_locked = 0;
    std::uint32_t camera_loads = ~0u;
    // BUG-3: the HUD slot Player 2's ammo panel is drawn in (-1 none), what it held before, the
    // level load its offset was set for, and the last panel of Player 1's seen (its template).
    int panel_slot = -1;
    std::int32_t panel_handle = -1, panel_item = 0, panel_said = 0;   // BUG-12: his panel's handle and the item it was made for
    std::uint32_t panel_loads = ~0u, panel_offset_loads = ~0u;
    // US-34: ticks until each player is back (0 while he is up), and the revive mode asked of the
    // port for Player 1 (0 none yet, OPENRAC_REVIVE_HOLD or _LET_GO) and the level load it was for.
    int fallen[2] = {};
    // BUG-20: ticks the mod's notice (play_notice) stays: the port shows one until the mod clears
    // it (debug/picture.cpp, no time of its own). -1 until what it tells of ends, 0 none.
    int notice_ticks = 0;
    bool down_said = false;   // BUG-24: the line at the split's bottom says a player is down
    std::uint32_t p1_revive = 0, p1_revive_loads = ~0u;
    bool p1_refill = false;
    // US-34: Player 1's fall (the height of the last check and where it began), and whether he is
    // out of play by a fall out of the world (held beside Player 2, hidden) rather than dead.
    float p1_fall_z = 0, p1_fall_top = 0;
    bool p1_fell = false;
    int p1_slot = -1;
    bool in_wheel_draw = false;        // in the game's Hud_QuickSelect_Draw
    std::uint32_t wheel_named = 0;     // the last tick it wrote an item's name itself
    // US-27, the pause menu for Player 2: his Start presses Start on controller 1's report, and
    // while that menu is open controller 2's report stands in for controller 1's.
    int menu_ask = 0;                  // ticks of Start still to press on controller 1's report
    int menu_wait = 0;                 // ticks since, waiting for the menu
    bool p2_menu = false;              // the open pause menu is Player 2's
    bool p2_start_was = false;
    int phase = 0;                     // the play phase last tick
    std::uint8_t p2_report[32] = {};   // controller 2's last report, before the mod held anything back
    int p2_report_size = 0;
    std::vector<std::uint8_t> menu_keep;   // Player 1's gear words while Player 2's are in the menu
    std::uint32_t bypass_loads = 0;
};

Ctx g;

float rd(const openrac::Mod& mod, openrac::gaddr a) { return mod.memory().read<float>(a); }

std::string vec(const float* v) {
    char b[64];
    std::snprintf(b, sizeof b, "%.2f,%.2f,%.2f", v[0], v[1], v[2]);
    return b;
}

void unlend(openrac::Mod& mod);   // BUG-7: Player 1's hero back after a lend to a moby's update
bool copy_camera(openrac::Mod& mod);   // US-39: his camera's memory
void first_person(openrac::Mod& mod);
bool cameras_at_update();
bool game_camera();
logic::CamPose p2_pose(float handed);

void leave(openrac::Mod& mod, const char* why) {
    unlend(mod);
    if (!g.p2.active) return;
    if (g.p2.hero.size() >= kHeroPack + 4) {
        std::memcpy(&g.carry_item, g.p2.hero.data() + kSelectedItem, 4);
        std::memcpy(&g.carry_pack, g.p2.hero.data() + kHeroPack, 4);
    }
    g.rope_last = -1;
    // His arm-pose manipulators come from a small pool of the level's that only his own update
    // gives back: kept for his return in this level, or the pool runs out after a few (a crash).
    if (g.p2.hero.size() >= kHeroPoseNodes + 12 && g.p2.loads == mod.play_status().loads) {
        std::memcpy(g.pose_nodes, g.p2.hero.data() + kHeroPoseNodes, sizeof g.pose_nodes);
        g.pose_loads = g.p2.loads;
    }
    // Hero_Update spawns separate attachments. Never follow pointers across a
    // level rebuild, or delete an object still referenced by P1.
    if (g.p2.loads == mod.play_status().loads && g.stage != 5) {
        const auto mem = mod.memory();
        for (auto off : kHeroItemMobys) {
            openrac::gaddr item{};
            std::memcpy(&item, g.p2.hero.data() + off, sizeof item);
            if (!item || item == g.p2.moby || item == mem.read<openrac::gaddr>(g.disc.hero + kHeroMoby)) continue;
            bool shared = false;
            for (auto other : kHeroItemMobys)
                shared |= item == mem.read<openrac::gaddr>(g.disc.hero + other);
            if (shared) continue;
            const int slot = mod.moby_slot_of(item);
            if (slot >= 0 && !mod.moby_kill(slot)) mod.warn("could not remove P2 attachment");
        }
    }
    if (g.p2.loads == mod.play_status().loads && g.p2.hero.size() >= kHeroDisguise + 4) {   // BUG-10: his Hologuise's disguise
        openrac::gaddr disguise{};
        std::memcpy(&disguise, g.p2.hero.data() + kHeroDisguise, sizeof disguise);
        const auto mem = mod.memory();
        if (disguise && disguise != mem.read<openrac::gaddr>(g.disc.hero + kHeroDisguise) &&
            disguise != mem.read<openrac::gaddr>(g.disc.hero + kHeroMoby)) {
            const int slot = mod.moby_slot_of(disguise);
            if (slot >= 0 && mod.moby_kill(slot)) mod.info("player 2's disguise removed");
        }
    }
    mod.play_eyes({});
    views::reset_frames();
    if (g.p2.loads == mod.play_status().loads && g.p2.figure >= 0) mod.figure_remove(g.p2.figure);
    g.p2 = Player2{};
    g.shot_window = 0;
    g.snapped = false;
    mod.info(std::string("player 2 left: ") + why);
}

// Tests only (debug_p2_place): put Player 2 beside the nearest live moby of a class, facing it
// (`face`, the camera's yaw), or far below Player 1 so that he falls out of the world.
bool place_by(openrac::Mod& mod, const std::string& spec, float pos[3], float& face) {
    if (spec.rfind("below:", 0) == 0) {
        pos[2] -= std::stof(spec.substr(6));
        mod.info("debug place: P2 below P1 at " + vec(pos));
        return false;
    }
    if (spec.rfind("at:", 0) == 0) {   // "at:x,y,z[,yaw]": a spot of the level, in its units
        float yaw = face;
        if (std::sscanf(spec.c_str() + 3, "%f,%f,%f,%f", &pos[0], &pos[1], &pos[2], &yaw) < 3) return false;
        face = yaw;
        mod.info("debug place: at " + vec(pos));
        return true;
    }
    if (spec.rfind("ahead:", 0) == 0) {   // in the open in front of Player 1's camera, facing on
        openrac_camera cam{};
        cam.size = sizeof cam;
        if (!mod.camera_view(cam)) return false;
        const float d = std::stof(spec.substr(6));
        const float len = std::sqrt(cam.forward[0] * cam.forward[0] + cam.forward[1] * cam.forward[1]);
        if (len < 0.01f) return false;
        const float fx = cam.forward[0] / len, fy = cam.forward[1] / len;
        float to[3] = {pos[0] + fx * d, pos[1] + fy * d, pos[2] + 2.0f};
        const float down[3] = {to[0], to[1], to[2] - 30.0f};
        openrac_line_hit hit{};
        if (mod.collision_line(to, down, hit, OPENRAC_LINE_LEVEL) && hit.hit) to[2] = hit.point[2] + 0.2f;
        std::memcpy(pos, to, sizeof to);
        face = std::atan2(fy, fx);
        mod.info("debug place: P2 " + std::to_string(d) + " ahead of P1 at " + vec(pos));
        return true;
    }
    if (spec.rfind("near:", 0) != 0) return false;
    const int cls = std::stoi(spec.substr(5));
    const auto colon = spec.find(':', 5);   // "near:<class>:<metres>[:<drop>]", 1.6 by default
    const float away = colon == std::string::npos ? 1.6f : std::stof(spec.substr(colon + 1));
    // How far below it the ground may be (a swing target hangs high): 1 m by default.
    const auto colon2 = colon == std::string::npos ? std::string::npos : spec.find(':', colon + 1);
    const float drop = colon2 == std::string::npos ? 1.0f : std::stof(spec.substr(colon2 + 1));
    // How high above it he is put, near:<class>:<metres>:<drop>:<lift> (on top of a platform): 0.5 by default.
    const auto colon3 = colon2 == std::string::npos ? std::string::npos : spec.find(':', colon2 + 1);
    const float lift = colon3 == std::string::npos ? 0.5f : std::stof(spec.substr(colon3 + 1));
    std::vector<const openrac_moby*> found;
    const auto mobys = mod.moby_list();
    auto from_p1 = [&](const openrac_moby* m) {
        const float dx = m->position[0] - pos[0], dy = m->position[1] - pos[1], dz = m->position[2] - pos[2];
        return dx * dx + dy * dy + dz * dz;
    };
    for (const auto& m : mobys)
        if (m.oclass == cls && !(m.flags & OPENRAC_MOBY_DEAD) && m.state < 0x80) found.push_back(&m);
    std::sort(found.begin(), found.end(), [&](auto a, auto b) { return from_p1(a) < from_p1(b); });
    if (found.empty()) { mod.warn("debug place: no live moby of class " + std::to_string(cls)); return false; }
    auto clear = [&](const float* a, const float* b) {
        openrac_line_hit hit{};
        return !(mod.collision_line(a, b, hit, OPENRAC_LINE_LEVEL) && hit.hit);
    };
    // Beside it, towards Player 1; farther out (tests of aim), the nearest one with open ground at its
    // height, a clear line to it and room behind for his camera.
    const openrac_moby* best = nullptr;
    float ux = 1, uy = 0, best_d = 0;
    for (const auto* m : found) {
        const float tx = pos[0] - m->position[0], ty = pos[1] - m->position[1];
        const float len = std::sqrt(tx * tx + ty * ty);
        const float base = len > 0.01f ? std::atan2(ty, tx) : 0.0f;
        for (int k = 0; k < (away > 2.0f ? 8 : 1) && !best; ++k) {
            const float a = base + k * 0.785398f;
            const float dx = std::cos(a), dy = std::sin(a);
            float spot[3] = {m->position[0] + dx * away, m->position[1] + dy * away, m->position[2] + lift};
            if (away > 2.0f) {
                const float from[3] = {spot[0], spot[1], m->position[2] + 3.0f}, to[3] = {spot[0], spot[1], m->position[2] - drop - 2.0f};
                openrac_line_hit hit{};
                if (!(mod.collision_line(from, to, hit, OPENRAC_LINE_LEVEL) && hit.hit)) continue;
                if (hit.point[2] < m->position[2] - drop || hit.point[2] > m->position[2] + 1.5f) continue;
                spot[2] = hit.point[2] + 0.2f;
                const float eye[3] = {spot[0], spot[1], spot[2] + 1.0f};
                const float aim[3] = {m->position[0], m->position[1], m->position[2] + 0.7f};
                const float cam[3] = {spot[0] + dx * 4.0f, spot[1] + dy * 4.0f, spot[2] + 2.5f};
                if (!clear(eye, aim) || !clear(eye, cam)) continue;
            }
            best = m;
            best_d = from_p1(m);
            ux = dx;
            uy = dy;
            std::memcpy(pos, spot, sizeof spot);
        }
        if (best) break;
    }
    if (!best) { mod.warn("debug place: no open spot by a class " + std::to_string(cls)); return false; }
    face = std::atan2(-uy, -ux);
    g.place_slot = best->slot;
    g.place_gone = false;
    mod.info("debug place: P2 beside class " + std::to_string(cls) + " slot " + std::to_string(best->slot) +
             " at " + vec(best->position) + ", P2 at " + vec(pos) + ", " + std::to_string(std::sqrt(best_d)) + " from P1");
    return true;
}

bool place_player2(openrac::Mod& mod, float pos[3], float& face) {
    static bool done = false;   // the first join only: recalls and respawns behave as in play
    if (done || g.place.empty()) return false;
    done = true;
    const float p1[3] = {pos[0], pos[1], pos[2]};
    const bool placed = place_by(mod, g.place, pos, face);
    // Tests: Player 1 put somewhere too (a control for what Player 2 does there).
    const auto p1_spec = mod.setting<std::string>("debug_p1_place");
    float spot[3] = {p1[0], p1[1], p1[2]}, yaw = 0;
    if (p1_spec.rfind("below:", 0) == 0) {   // tests: Player 1 dropped under the level (US-34's instant death)
        spot[2] -= std::stof(p1_spec.substr(6));
        mod.info("debug place: P1 dropped to " + vec(spot) + (mod.hero_place(spot, yaw) ? "" : " (refused)"));
    } else if (!p1_spec.empty() && place_by(mod, p1_spec, spot, yaw)) {
        mod.info("debug place: P1 moved to " + vec(spot) + (mod.hero_place(spot, yaw) ? "" : " (refused)"));
    }
    return placed;
}

// Tests only: what became of the moby Player 2 was put beside.
void watch_placed(openrac::Mod& mod) {
    if (g.place_slot < 0 || g.place_gone || g.tick % 30) return;
    for (const auto& m : mod.moby_list())
        if (m.slot == g.place_slot) {
            if (!(m.flags & OPENRAC_MOBY_DEAD) && m.state < 0x80) {
                char b[160];
                std::uint32_t g2 = 0;
                if (g.p2.active) std::memcpy(&g2, g.p2.hero.data() + 0x2FC, sizeof g2);
                const auto here = g.p2.table + static_cast<std::uint32_t>(m.slot) * kMobySize;
                const auto g1 = mod.memory().read<std::uint32_t>(g.disc.hero + 0x2FC);
                std::snprintf(b, sizeof b, "debug target: slot %d class %d state 0x%x flags 0x%x z %.2f, on it: P1 %d P2 %d (P1's ground %u, +0x30C %u)",
                              m.slot, m.oclass, m.state, m.flags, m.position[2], g1 == here, g2 == here, g1,
                              mod.memory().read<std::uint16_t>(g.disc.hero + 0x30C));
                mod.info(b);
                return;
            }
            break;
        }
    g.place_gone = true;
    mod.info("debug target: slot " + std::to_string(g.place_slot) + " destroyed");
}

// Player 2 joins beside Player 1: a copy of his hero struct and pad struct, a figure as his moby.
// Player 1 stands or walks on the level's ground (not in a jump, a swing, a grind or a fall).
bool p1_on_ground(openrac::Mod& mod) {
    const auto state = mod.memory().read<std::int32_t>(g.disc.hero + kHeroState);
    if (state != kStateStill && state != kStateWalk) return false;
    float at[3];
    std::memcpy(at, mod.memory().pointer(g.disc.hero + kHeroPos), sizeof at);
    const float from[3] = {at[0], at[1], at[2] + 0.5f}, to[3] = {at[0], at[1], at[2] - 0.6f};
    openrac_line_hit hit{};
    return mod.collision_line(from, to, hit, OPENRAC_LINE_LEVEL) && hit.hit;
}

// BUG-20: the mod's line at the top of the picture, for `ticks` ticks of play (-1: until
// notice_clear). The port keeps a mod's notice until the mod clears it.
void notice(openrac::Mod& mod, const char* text, int ticks) {
    g.notice_ticks = ticks;
    mod.play_notice(text);
    if (!g.place.empty()) mod.info(std::string("notice: ") + text);
}

void notice_clear(openrac::Mod& mod) {
    if (!g.notice_ticks) return;
    g.notice_ticks = 0;
    mod.play_notice("");
    if (!g.place.empty()) mod.info("notice cleared");
}

// BUG-24: a player down, while the screen is split: said at its bottom as a join is. The port's notice
// is a card over the top's middle, so over both players' HUD, for all five seconds.
void down_notice(openrac::Mod& mod, const char* text, int ticks) {
    if (!views::s.want || !views::s.usable) return notice(mod, text, ticks);
    views::announce(text, ticks);
    g.down_said = true;
    if (!g.place.empty()) mod.info(std::string("notice: ") + text);
}

void notice_tick(openrac::Mod& mod) {
    if (g.notice_ticks > 0 && --g.notice_ticks == 0) {
        g.notice_ticks = 1;
        notice_clear(mod);
    }
}

// `down` (BUG-17): he comes in beside Player 1 out of health, to wait there for his countdown.
void join(openrac::Mod& mod, bool down = false) {
    const auto mem = mod.memory();
    const auto st = mod.play_status();
    // He starts as a copy of Player 1's hero, so not of one mid-air: a copy taken in a Swingshot
    // jump crashed the game in his first update. He joins as soon as Player 1 lands.
    if (!p1_on_ground(mod)) {
        if (!g.rejoin) mod.info("join: player 1 is off the ground; player 2 joins when he lands");
        g.rejoin = true;
        return;
    }
    const int fig = mod.figure_create();
    if (fig < 0) { mod.warn("join: no figure"); return; }
    const int fslot = mod.figure_slot(fig);
    const int hslot = mod.figure_slot(-1);
    const openrac::gaddr hmoby = mem.read<std::uint32_t>(g.disc.hero + kHeroMoby);
    const openrac::gaddr table = hmoby - static_cast<std::uint32_t>(hslot) * kMobySize;
    const openrac::gaddr fmoby = table + static_cast<std::uint32_t>(fslot) * kMobySize;
    if (!hmoby || hslot < 0 || fslot < 0 || hslot == fslot ||
        mod.moby_slot_of(hmoby) != hslot || mod.moby_slot_of(fmoby) != fslot) {
        mod.figure_remove(fig);
        mod.warn("join: hero or figure unavailable");
        return;
    }
    openrac_moby_pool pool{};
    pool.size = sizeof pool;
    const bool has_pool = mod.moby_pool_status(pool);
    mod.info("join: hero moby " + std::to_string(hmoby) + " slot " + std::to_string(hslot) + " class " +
             std::to_string(mem.read<std::int16_t>(hmoby + 0xA6)) + " (figure's " + std::to_string(mem.read<std::int16_t>(fmoby + 0xA6)) + "), figure " +
             std::to_string(fig) + " slot " + std::to_string(fslot) + " moby " + std::to_string(fmoby) +
             (has_pool ? ", moby pool " + std::to_string(pool.live) + " live " + std::to_string(pool.free) + " free of " +
                         std::to_string(pool.capacity) : std::string()));

    Player2& p = g.p2;
    p = Player2{};
    p.active = true;
    p.figure = fig;
    p.loads = st.loads;
    p.table = table;
    p.moby = fmoby;
    if (g.tint && !mod.moby_material(fmoby, OPENRAC_MOBY_MATERIAL_PAINT_AT(1), g.tint))
        mod.warn("could not apply P2 colour");
    p.hero.resize(g.disc.hero_size);
    p.pad.resize(g.disc.pad_size);
    std::memcpy(p.hero.data(), mem.pointer(g.disc.hero), p.hero.size());
    p.aux = mod.relocate_level(0, g.disc.aux);
    if (!p.aux) {
        mod.figure_remove(fig);
        p = Player2{};
        mod.warn("join: missing level hero data");
        return;
    }
    p.aux_data.resize(g.disc.aux_size);
    std::memcpy(p.aux_data.data(), mem.pointer(p.aux), p.aux_data.size());
    mod.info("join: aux block at " + std::to_string(p.aux));
    if (g.stage != 4)
        for (const Extra& e : g_extras) {
            p.extra.emplace_back(e.size);
            std::memcpy(p.extra.back().data(), mem.pointer(e.at), e.size);
        }
    // Only the optional diagnostic redirects global references. Its mask
    // addresses eight entries, so stop scanning once they have been found.
    if (g.refs_mask) {
        for (openrac::gaddr a = 0x100000u; a < 0x200000u && p.moby_refs.size() < 8; a += 4) {
            const bool in_hero = a >= g.disc.hero && a < g.disc.hero + g.disc.hero_size;
            const bool in_aux = a >= p.aux && a < p.aux + g.disc.aux_size;
            if (!in_hero && !in_aux && mem.read<std::uint32_t>(a) == hmoby) p.moby_refs.push_back(a);
        }
    }
    std::memcpy(p.pad.data(), mem.pointer(g.disc.pad), p.pad.size());
    std::memcpy(p.hero.data() + kHeroMoby, &fmoby, 4);
    std::memcpy(p.hero.data() + kHeroOwnMoby, &fmoby, 4);   // BUG-10: not Player 1's, which the Hologuise's end would make his
    std::memset(p.hero.data() + kHeroDisguise, 0, 4);
    // The mobys he holds and wears (Clank on his back, the wrench, the weapon) are Player 1's: no
    // pointers to them in Player 2's copy, so his own update makes his own.
    if (g.stage != 5)
        for (auto off : kHeroItemMobys) std::memset(p.hero.data() + off, 0, sizeof(openrac::gaddr));
    // Nor Player 1's arm-pose manipulators (the Swingshot's raised arm), made from a pool outside
    // the blocks swapped: shared, his update would blend Player 1's and, after a leave and a
    // return, crash the game. His own update makes his own when he needs them.
    std::memset(p.hero.data() + kHeroPoseNodes, 0, 12);
    if (g.pose_loads == st.loads) std::memcpy(p.hero.data() + kHeroPoseNodes, g.pose_nodes, sizeof g.pose_nodes);
    std::memset(g.pose_nodes, 0, sizeof g.pose_nodes);
    std::uint32_t port = 1;
    std::memcpy(p.pad.data() + kPadPort, &port, 4);
    // Try the ground behind P1 along the camera axis. Stay at P1 if blocked or over a ledge.
    float pos[3];
    std::memcpy(pos, p.hero.data() + kHeroPos, sizeof pos);
    openrac_camera cam{};
    cam.size = sizeof cam;
    if (!mod.camera_view(cam)) cam.size = 0;
    if (cam.size) {
        const float fx = cam.forward[0], fy = cam.forward[1];
        const float len = std::sqrt(fx * fx + fy * fy);
        if (len > 0.01f) {
            const float from[] = {pos[0], pos[1], pos[2] + 0.8f};
            for (float distance : {1.5f, 1.0f}) {
                const float to[] = {pos[0] + (0.95f * fy - distance * fx) / len, pos[1] - (0.95f * fx + distance * fy) / len, from[2]};
                const float down[] = {to[0], to[1], pos[2] - 1.0f};
                openrac_line_hit hit{};
                if (!mod.collision_line(from, to, hit, OPENRAC_LINE_LEVEL) || hit.hit) continue;
                if (!mod.collision_line(to, down, hit, OPENRAC_LINE_LEVEL) || !hit.hit || hit.normal[2] < 0.6f) continue;
                std::memcpy(pos, hit.point, sizeof pos);
                break;
            }
        }
    }
    float face = 0;
    const bool placed = place_player2(mod, pos, face);
    std::memcpy(p.hero.data() + kHeroPos, pos, sizeof pos);
    // His camera starts as Player 1's: the same direction, distance and tilt.
    p.cam = logic::FollowCam{};
    p.last_pos = {pos[0], pos[1], pos[2]};
    p.fall_z = p.fall_top = pos[2];
    {
        const logic::Vec3 p1{rd(mod, g.disc.hero + kHeroPos), rd(mod, g.disc.hero + kHeroPos + 4),
                             rd(mod, g.disc.hero + kHeroPos + 8)};
        const auto d = p.last_pos - p1;
        p.join_span = std::sqrt(logic::dot(d, d));
    }
    if (cam.size) {
        const logic::Vec3 fwd{cam.forward[0], cam.forward[1], cam.forward[2]};
        const logic::Vec3 feet{rd(mod, g.disc.hero + kHeroPos), rd(mod, g.disc.hero + kHeroPos + 4),
                               rd(mod, g.disc.hero + kHeroPos + 8)};
        const logic::Vec3 eye{cam.eye[0], cam.eye[1], cam.eye[2]};
        p.cam.yaw = std::atan2(fwd.y, fwd.x);
        p.cam.pitch = -std::asin(std::fmax(-1.0f, std::fmin(1.0f, fwd.z)));
        p.cam.base_pitch = std::fmax(logic::kPitchMin, std::fmin(logic::kPitchMax, p.cam.pitch));
        p.cam.turn = p.cam.turn_speed = 0;
        p.cam.has_focus = false;
        const logic::Vec3 d = logic::cam_target(p.cam, feet) - eye;
        p.cam.wanted = p.cam.distance = std::fmin(10.0f, std::fmax(3.0f, std::sqrt(logic::dot(d, d))));
        if (placed) {   // looking at what he was put beside, and facing it (his yaw and its copies)
            p.cam.yaw = face;
            for (std::uint32_t off : {0x98u, 0x688u}) std::memcpy(p.hero.data() + off, &face, sizeof face);
            for (std::uint32_t off = 0x2128; off <= 0x21A4; off += 4) std::memcpy(p.hero.data() + off, &face, sizeof face);
        }
        char b[200];
        std::snprintf(b, sizeof b, "join: camera yaw %.3f (game's 0x%x: %.3f) pitch %.3f distance %.2f handed %.0f",
                      p.cam.yaw, mod.relocate_level(1, g.disc.cam_yaw), rd(mod, mod.relocate_level(1, g.disc.cam_yaw)), p.cam.pitch, p.cam.distance,
                      logic::handedness(fwd, {cam.left[0], cam.left[1], cam.left[2]}, {cam.up[0], cam.up[1], cam.up[2]}));
        mod.info(b);
    }
    // The hero's manipulator records (hero +0xD30, 0x40 bytes each) are linked into his moby's list
    // at +0x64 through their +0x08. Player 2's copy of the records describes Player 1's chain, so
    // the figure's head starts as Player 1's; from then on each player's records and head are his.
    const std::uint32_t fhead = mem.read<std::uint32_t>(fmoby + kMobyChain);
    const std::uint32_t hhead = mem.read<std::uint32_t>(hmoby + kMobyChain);
    mod.info("join: chain heads hero " + std::to_string(hhead) + " figure " + std::to_string(fhead));
    mem.write<std::uint32_t>(fmoby + kMobyChain, hhead);
    // The figure's moby where Player 2 is, so his first update starts there.
    std::memcpy(mem.pointer(fmoby + kMobyPos), pos, sizeof pos);
    // US-30: he asks for the weapon and pack he had, as his wheel and his pause menu do (his next
    // update switches to them); the copy of Player 1's hero holds Player 1's until then.
    std::int32_t p1_item, p1_pack;
    std::memcpy(&p1_item, p.hero.data() + kSelectedItem, 4);
    std::memcpy(&p1_pack, p.hero.data() + kHeroPack, 4);
    if (g.carry_item > 0 && g.carry_item != p1_item) std::memcpy(p.hero.data() + kHeroAskItem, &g.carry_item, 4);
    if (g.carry_pack > 0 && g.carry_pack != p1_pack) std::memcpy(p.hero.data() + kHeroAskPack, &g.carry_pack, 4);
    if (g.carry_item > 0 || g.carry_pack > 0)
        mod.info("join: player 2 asks for his item " + std::to_string(g.carry_item) + " and pack " + std::to_string(g.carry_pack) +
                 " (player 1's: " + std::to_string(p1_item) + ", " + std::to_string(p1_pack) + ")");
    if (down) {   // BUG-17: no word of a join; his countdown starts on the next tick
        p.hero[kHeroHealth] = 0;
        g.carry_health = 0;
    } else if (!g.place.empty() && g.debug_p2_health) {   // tests: he joins hurt
        p.hero[kHeroHealth] = static_cast<std::uint8_t>(g.debug_p2_health);
        g.carry_health = 0;
    } else if (g.carry_health) {
        p.hero[kHeroHealth] = static_cast<std::uint8_t>(g.carry_health);
        g.carry_health = 0;
        g.down_said = false;
        views::announce("Player 2 caught up");
    } else {
        p.hero[kHeroHealth] = g.best_health;
        g.down_said = false;
        views::announce("Player 2 joined");
    }
    if (!down) notice_clear(mod);   // BUG-20: "Player 2 left", "is down" or "waits" no longer true
    if (!copy_camera(mod)) mod.warn("join: the camera's memory is not where it was measured: player 2 keeps the mod's camera");
    mod.info("player 2 joined at " + vec(pos) + " health " + std::to_string(p.hero[kHeroHealth]));
}

// Both halves are drawn from the one set of mobys the game drew this tick, culled from Player 1's
// camera (MobyProc: in front of its near plane, within each moby's draw distance along its view,
// inside its sides). So what is around Player 2 but behind Player 1's camera, or far down its view,
// was missing from his half, Player 2 included. After the level's tick, and only until the picture
// is taken, each moby within its draw distance of Player 2's eye gets a sphere that holds Player 1's
// camera and a draw distance that reaches it: MobyProc then keeps it, and his half shows it. The
// game's logic never sees the change (unwiden puts it back before the next tick).
void widen(openrac::Mod& mod) {
    if (!g.p2.active || !views::s.want || !g.p2.table || !(g.p2.cam.has_focus || (game_camera() && g.p2.has_view))) return;
    openrac_camera cam{};
    cam.size = sizeof cam;
    if (!mod.camera_view(cam)) return;
    auto mem = mod.memory();
    // The global cap on draw distances (MobyProc's, 0x10 past the moby table's end pointer).
    const auto cap = mem.read<std::int32_t>(mod.relocate_level(1, 0x00160060u) + 0x10);
    const int level = mod.memory().read<std::int32_t>(0x0015EE84u);
    if (level != g.widen_level) {
        g.widen_level = level;
        mod.info("draw distance cap " + std::to_string(cap) + " in level " + std::to_string(level));
    }
    if (cap <= 0 || cap > 30000) return;
    const logic::Vec3 eye1{cam.eye[0], cam.eye[1], cam.eye[2]};
    const logic::Vec3 eye2 = p2_pose(1.0f).eye;
    for (const auto& m : mod.moby_list()) {
        if (m.slot < 0 || m.slot >= 4096) continue;
        const openrac::gaddr at = g.p2.table + static_cast<std::uint32_t>(m.slot) * kMobySize;
        if (at + kMobySize > kGameMemory) continue;
        float sphere[4];
        std::memcpy(sphere, mem.pointer(at + kMobySphere), sizeof sphere);
        const auto distance = mem.read<std::int16_t>(at + kMobyDrawDistance);
        if (distance <= 0 || !std::isfinite(sphere[3]) || sphere[3] < 0) continue;   // never drawn
        const logic::Vec3 c{sphere[0] / 1024.0f, sphere[1] / 1024.0f, sphere[2] / 1024.0f};
        const float reach = static_cast<float>(std::min<std::int32_t>(distance, cap)) + sphere[3] / 1024.0f;
        const logic::Vec3 to2 = c - eye2;
        if (logic::dot(to2, to2) > reach * reach) continue;   // out of Player 2's reach too
        const logic::Vec3 to1 = c - eye1;
        const float from1 = std::sqrt(logic::dot(to1, to1));
        const float radius = (from1 + 1.0f) * 1024.0f;
        const auto needs = static_cast<std::int32_t>(std::ceil(from1)) + 1;
        const auto wider = static_cast<std::int16_t>(std::min<std::int32_t>(std::max<std::int32_t>(distance, needs), std::min(cap, 32767)));
        if (radius <= sphere[3] && wider == distance) continue;
        g.widened.push_back({m.slot, m.oclass, sphere[3], distance});
        if (radius > sphere[3]) mem.write<float>(at + kMobySphere + 12, radius);
        mem.write<std::int16_t>(at + kMobyDrawDistance, wider);
    }
}

// Puts back what widen changed, once the picture is taken.
void unwiden(openrac::Mod& mod) {
    if (g.widened.empty()) return;
    auto mem = mod.memory();
    for (const auto& w : g.widened) {
        const openrac::gaddr at = g.p2.table + static_cast<std::uint32_t>(w.slot) * kMobySize;
        if (mem.read<std::int16_t>(at + 0xA6) != w.oclass) continue;   // another moby in the slot now
        mem.write<float>(at + kMobySphere + 12, w.radius);
        mem.write<std::int16_t>(at + kMobyDrawDistance, w.distance);
    }
    g.widened.clear();
}

// The rope (US-22, springy since US-26): how it pulls (Ratchet runs about 0.1 m a tick: at medium
// stiffness the pull matches that 2.5 m past the length), how it looks, and from how far before its
// length it shows.
constexpr float kRopeDamping = 0.25f;   // of the speed they move apart at
constexpr float kRopeMost = 0.3f;       // metres a tick, both ends together
constexpr int kRopeSegments = 16;
constexpr float kRopeThickness = 0.06f;
constexpr float kRopeShowBefore = 4.0f;
constexpr float kRopeWaist = 0.9f;   // tied this high above the feet

// US-37: Max distance 0 is Off: no limit, and no rope (its length counts only under a limit).
bool rope_on() { return g.rope_length > 0 && g.max_distance > 0 && g.rope_length < g.max_distance; }

// After Player 2's update, with his state in the game's hero struct and Player 1's kept in save_hero:
// past its length (across the ground) the rope pulls them together like a spring (US-26), each by half of its pull, so
// it holds Player 2 back and slows Player 1. Where a wall stands between one of them and where it
// would move him, it pulls nobody: it stretches on, and snaps at Max distance.
void rope_hold(openrac::Mod& mod, std::uint8_t* hero, const Player2& p) {
    if (!rope_on() || !p.ticks) {
        g.rope_last = -1;
        return;
    }
    // BUG-6: in a magnet walk (gravity along the ground's normal) "across the ground" is no longer
    // the world's plane: the rope lets him be (Max distance still holds).
    if (hero[kHeroGravity] || g.save_hero[kHeroGravity]) {
        g.rope_last = -1;
        return;
    }
    logic::Vec3 first, second;
    std::memcpy(&first, g.save_hero.data() + kHeroPos, sizeof first);
    std::memcpy(&second, hero + kHeroPos, sizeof second);
    const auto pull = logic::rope_spring(first, second, g.rope_last, static_cast<float>(g.rope_length),
                                         logic::rope_stiffness(g.rope_stiffness), kRopeDamping, kRopeMost);
    g.rope_last = logic::flat_distance(first, second);
    if (!(pull.total > 0)) return;
    const float half = pull.total / 2;
    const logic::Vec3 to2 = second + pull.dir * half, to1 = first - pull.dir * half;
    auto clear = [&mod](logic::Vec3 from, logic::Vec3 to) {
        const float a[] = {from.x, from.y, from.z + kRopeWaist}, b[] = {to.x, to.y, to.z + kRopeWaist};
        openrac_line_hit hit{};
        return !(mod.collision_line(a, b, hit, OPENRAC_LINE_LEVEL) && hit.hit);
    };
    if (!clear(second, to2) || !clear(first, to1)) return;
    std::memcpy(hero + kHeroPos, &to2, sizeof to2);
    std::memcpy(mod.memory().pointer(p.moby + kMobyPos), &to2, sizeof to2);
    std::memcpy(g.save_hero.data() + kHeroPos, &to1, sizeof to1);
    g.p1_moby_to = to1;   // his moby after the guard of Player 1's moby (end of update_player2)
    g.p1_moby_move = true;
    if (g.rope_held++ % 300 == 0) {
        char line[120];
        std::snprintf(line, sizeof line, "the rope pulls them together: %.2f m past its length, %.3f m this tick (%d ticks so far)",
                      pull.stretch, pull.total, g.rope_held);
        mod.info(line);
    }
}

// The rope, drawn each tick between their waists while they are far enough apart: hanging while
// slack, straight and from blue to red as it stretches towards Max distance.
void rope_draw(openrac::Mod& mod) {
    auto& r = g.rope;
    const auto st = mod.play_status();
    if (st.loads != r.loads) {   // a new level took the props with it
        r.loads = st.loads;
        r.props.clear();
        r.shown = false;
    }
    auto hide = [&] {
        if (!r.shown) return;
        for (int id : r.props) mod.prop_hide(id, true);
        r.shown = false;
    };
    if (!rope_on() || !g.p2.active || !views::s.want || !mod.has_props()) return hide();
    logic::Vec3 a, b;
    std::memcpy(&a, mod.memory().pointer(g.disc.hero + kHeroPos), sizeof a);
    std::memcpy(&b, g.p2.hero.data() + kHeroPos, sizeof b);
    a.z += kRopeWaist;
    b.z += kRopeWaist;
    const logic::Vec3 d = b - a;
    const float span = std::sqrt(logic::dot(d, d));
    const float length = static_cast<float>(g.rope_length);
    const float fade = std::fmin(1.0f, std::fmax(0.0f, (span - (length - kRopeShowBefore)) / 2.0f));
    if (fade <= 0.0f || !std::isfinite(span)) return hide();
    if (r.props.empty() && !r.refused) {
        for (int i = 0; i < kRopeSegments; ++i) {
            const int id = mod.prop_create("assets/rope.glb");
            if (id < 0) {
                mod.info("rope: no room for its props (" + std::to_string(i) + " made); drawn without it");
                for (int made : r.props) mod.prop_remove(made);
                r.props.clear();
                r.refused = true;
                return;
            }
            r.props.push_back(id);
        }
    }
    if (r.props.empty()) return;
    const float stretch = std::fmin(1.0f, std::fmax(0.0f, (span - length) / std::fmax(1.0f, g.max_distance - length)));
    if (!g.place.empty() && g.tick % 30 == 0) {   // tests: how far apart they are
        char line[160];
        std::snprintf(line, sizeof line, "rope: %.2f m between them (length %d) P1 %.1f,%.1f,%.1f P2 %.1f,%.1f,%.1f", span, g.rope_length,
                      a.x, a.y, a.z, b.x, b.y, b.z);
        mod.info(line);
    }
    const float sag = logic::rope_sag(span, length);
    // Slack: Player 2's blue; taut, it warms to orange and red before it snaps.
    const float tint[4] = {(0.25f + 0.75f * stretch) * fade, (0.85f - 0.55f * stretch) * fade, (1.0f - 0.85f * stretch) * fade, fade};
    bool ok = true;
    for (int i = 0; i < kRopeSegments; ++i) {
        const logic::Vec3 p = logic::rope_point(a, b, sag, static_cast<float>(i) / kRopeSegments);
        const logic::Vec3 q = logic::rope_point(a, b, sag, static_cast<float>(i + 1) / kRopeSegments);
        const logic::Vec3 z = q - p;
        const float len = std::sqrt(logic::dot(z, z));
        if (len < 1e-4f) continue;
        const logic::Vec3 zn = z * (1.0f / len);
        const logic::Vec3 side = std::fabs(zn.z) < 0.9f ? logic::Vec3{0, 0, 1} : logic::Vec3{1, 0, 0};
        const logic::Vec3 x = logic::normalized(logic::cross(side, zn));
        const logic::Vec3 y = logic::cross(zn, x);
        const float t = kRopeThickness, l = len * 1.02f;   // a little over, so no gaps at the joints
        const float m[16] = {x.x * t, x.y * t, x.z * t, 0, y.x * t, y.y * t, y.z * t, 0,
                             zn.x * l, zn.y * l, zn.z * l, 0, p.x, p.y, p.z, 1};
        ok = mod.prop_pose(r.props[static_cast<std::size_t>(i)], m, tint, OPENRAC_PROP_ADD) && ok;
        if (!r.shown) mod.prop_hide(r.props[static_cast<std::size_t>(i)], false);
    }
    r.shown = true;
    if (!ok) {   // gone with a level the status had not told of yet: made again next tick
        r.props.clear();
        r.shown = false;
    }
}

// The follow camera's turn speed and spring, as the level's program holds them (the port's
// rac1/host/camera_latch.c: level 0's D_L00_0015F044, D_L00_00161D7C, D_L00_00161D80, PAL).
// Values that can't be a spring keep the last good ones.
void read_spring(openrac::Mod& mod) {
    auto mem = mod.memory();
    logic::TurnSpring s;
    s.speed = mem.read<float>(mod.relocate_level(0, 0x0015F044u));
    s.stiffness = mem.read<float>(mod.relocate_level(0, 0x00161D7Cu));
    s.damping = mem.read<float>(mod.relocate_level(0, 0x00161D80u));
    const bool ok = std::isfinite(s.speed) && std::isfinite(s.stiffness) && std::isfinite(s.damping) && s.speed > 0.001f &&
                    s.speed < 0.5f && s.stiffness > 0.0f && s.stiffness <= 1.0f && s.damping >= 0.0f && s.damping <= 1.0f;
    static bool said = false;
    if (!said || !ok) {
        char b[160];
        std::snprintf(b, sizeof b, "camera turn: speed %.4f stiffness %.4f damping %.4f%s", s.speed, s.stiffness, s.damping,
                      ok ? "" : " (not a spring: kept the last)");
        if (!said) mod.info(b);
        said = true;
    }
    if (ok) g.spring = s;
}

// Player 2's camera, once a tick after his update: his right stick turns it, his running swings
// it, and the level's walls pull it in (level_line, a few halvings).
void step_camera(openrac::Mod& mod) {
    Player2& p = g.p2;
    float pos[3];
    std::memcpy(pos, p.hero.data() + kHeroPos, sizeof pos);
    const logic::Vec3 feet{pos[0], pos[1], pos[2]};
    // His own body, which the camera's lines go through: his figure, or while he wears the
    // Hologuise its disguise, his hero's moby then (BUG-10; it would pull the camera inside it).
    int own_slot = mod.figure_slot(p.figure);
    {
        openrac::gaddr body{};
        std::memcpy(&body, p.hero.data() + kHeroMoby, sizeof body);
        if (body && body != p.moby) {
            const int s = mod.moby_slot_of(body);
            if (s >= 0) own_slot = s;
        }
    }
    logic::CamInput in;
    in.stick_x = p.stick[0];
    in.stick_y = -p.stick[1];   // the pad struct's y grows downwards
    in.moved = feet - p.last_pos;
    read_spring(mod);
    in.spring = g.spring;
    if (logic::dot(in.moved, in.moved) > 4.0f) in.moved = {};   // a respawn or a teleport, not running
    p.last_pos = feet;
    logic::cam_step(p.cam, in);
    {   // On the ground: something within a few centimetres under his feet (the jump's top is not).
        const float a[] = {feet.x, feet.y, feet.z + 0.3f}, b[] = {feet.x, feet.y, feet.z - 0.15f};
        openrac_line_hit hit{};
        const bool standing = mod.collision_line(a, b, hit, OPENRAC_LINE_LEVEL | OPENRAC_LINE_MOBYS, own_slot) && hit.hit;
        logic::cam_follow(p.cam, feet, standing);
    }
    const logic::Vec3 target = logic::cam_target(p.cam, p.cam.focus);
    auto clear = [&](float d, float turn = 0.0f) {
        auto test = p.cam;
        test.yaw += turn;
        const logic::Vec3 e = logic::cam_eye(test, p.cam.focus, d + 0.4f);   // a margin off the wall
        // Check a corridor around the sightline. A single centre ray can
        // clear the ground while the lower half of the view is inside it.
        const float dx = -std::sin(test.yaw) * 0.32f, dy = std::cos(test.yaw) * 0.32f;
        for (int side : {0, 1, -1}) {
            const float a[] = {target.x, target.y, target.z - (side ? 0.55f : 0.0f)};
            const float b[] = {e.x + dx * side, e.y + dy * side, e.z - (side ? 0.35f : 0.0f)};
            openrac_line_hit hit{};
            if (mod.collision_line(a, b, hit, OPENRAC_LINE_LEVEL | OPENRAC_LINE_MOBYS, own_slot)
                && hit.hit && hit.moby != mod.figure_slot(-1)) return false;
        }
        return true;
    };
    // A wall close behind P2 can fill the panel with his backpack. Turn
    // towards the first clear side, yielding immediately to the right stick.
    if (std::fabs(in.stick_x) > logic::kDeadZone || clear(2.4f)) {
        p.cam.escape_turn = 0;
    } else if (p.cam.distance < 1.8f || p.cam.escape_turn) {
        if (!p.cam.escape_turn) {
            for (float angle : {0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f}) {
                if (clear(2.4f, angle)) { p.cam.escape_turn = 1; break; }
                if (clear(2.4f, -angle)) { p.cam.escape_turn = -1; break; }
            }
        }
        p.cam.yaw = logic::wrap(p.cam.yaw + p.cam.escape_turn * 0.05f);
    }
    if (!clear(p.cam.distance)) {
        float lo = 0.5f, hi = p.cam.distance;
        for (int i = 0; i < 5; ++i) {
            const float mid = (lo + hi) / 2;
            (clear(mid) ? lo : hi) = mid;
        }
        p.cam.distance = lo;
    }
}

// US-39: Player 2's camera is the game's own. The camera's memory (kCamRegions) is kept twice: the
// game holds Player 1's, the mod Player 2's copy; swap_camera exchanges them (call it twice).
bool game_camera() { return !g.p2.cam_at.empty() && !(views::s.perf & views::kPerfMadeCam); }

void swap_camera(openrac::Mod& mod) {
    Player2& p = g.p2;
    const auto mem = mod.memory();
    for (std::size_t i = 0; i < p.cam_at.size(); ++i) {
        auto* m = static_cast<std::uint8_t*>(mem.pointer(p.cam_at[i]));
        std::swap_ranges(m, m + p.cam_mem[i].size(), p.cam_mem[i].begin());
    }
}

// His copy of the camera's memory, made from what the game holds now (at his join).
bool copy_camera(openrac::Mod& mod) {
    Player2& p = g.p2;
    p.cam_at.clear();
    p.cam_mem.clear();
    for (const Extra& r : kCamRegions) {
        const openrac::gaddr at = mod.relocate_level(0, r.at);
        if (!at || at + r.size > kGameMemory) {
            p.cam_at.clear();
            p.cam_mem.clear();
            return false;
        }
        p.cam_at.push_back(at);
        const auto* m = static_cast<const std::uint8_t*>(mod.memory().pointer(at));
        p.cam_mem.emplace_back(m, m + r.size);
    }
    const auto mem = mod.memory();
    const openrac::gaddr defs = mem.read<std::uint32_t>(mod.relocate_level(0, kCameraDefs));
    const int count = mem.read<std::int32_t>(mod.relocate_level(0, kCameraDefCount));
    if (defs >= 0x100000u && count > 0 && count < 256 && defs + static_cast<std::uint32_t>(count) * kCameraDefSize <= kGameMemory)
        for (int i = 0; i < count; ++i) {
            const openrac::gaddr row = defs + static_cast<std::uint32_t>(i) * kCameraDefSize;
            const openrac::gaddr info = mem.read<std::uint32_t>(row + kCameraDefInfo);
            if (mem.read<std::uint16_t>(row + kCameraDefId) != kFirstPerson || info < 0x100000u || info + 0x40 > kGameMemory) continue;
            p.cam_at.push_back(info + kInfoCount);
            const auto* m = static_cast<const std::uint8_t*>(mem.pointer(info + kInfoCount));
            p.cam_mem.emplace_back(m, m + kInfoCountSize);
        }
    // BUG-5's hold on Player 1's turn between ticks is not his.
    if (g.latch_locked)
        for (std::size_t i = 0; i < p.cam_at.size(); ++i) {
            const openrac::gaddr lock = g.latch_locked + kCameraLock;
            if (lock >= p.cam_at[i] && lock + 4 <= p.cam_at[i] + p.cam_mem[i].size())
                p.cam_mem[i][lock - p.cam_at[i]] &= static_cast<std::uint8_t>(~1u);
        }
    p.cam_reset = true;
    return true;
}

// Player 2's state in the game's place for `run`, as his hero update has it: his hero struct, aux
// block, pad struct and the extra globals; Player 1's back after it. What `run` changes is his.
template <class Run>
void in_player2_state(openrac::Mod& mod, Run run) {
    Player2& p = g.p2;
    const auto mem = mod.memory();
    auto* hero = static_cast<std::uint8_t*>(mem.pointer(g.disc.hero));
    auto* pad = static_cast<std::uint8_t*>(mem.pointer(g.disc.pad));
    auto* aux = static_cast<std::uint8_t*>(mem.pointer(p.aux));
    auto exchange = [&] {
        std::swap_ranges(hero, hero + p.hero.size(), p.hero.begin());
        std::swap_ranges(pad, pad + p.pad.size(), p.pad.begin());
        std::swap_ranges(aux, aux + p.aux_data.size(), p.aux_data.begin());
        for (std::size_t i = 0; i < p.extra.size() && i < g_extras.size(); ++i) {
            auto* m = static_cast<std::uint8_t*>(mem.pointer(g_extras[i].at));
            std::swap_ranges(m, m + p.extra[i].size(), p.extra[i].begin());
        }
    };
    exchange();
    run();
    exchange();
}

// The eye and axes in a camera block (gCamera: the eye at +0x140, rows forward, left, up at +0x350),
// as the game's tick left them: what the port draws the tick with.
logic::CamPose block_pose(openrac::Mod& mod, openrac::gaddr block) {
    const auto mem = mod.memory();
    float e[3], r[9];
    std::memcpy(e, mem.pointer(block + kCamEye), sizeof e);
    for (int i = 0; i < 3; ++i) std::memcpy(r + 3 * i, mem.pointer(block + kCamRows + 16u * static_cast<std::uint32_t>(i)), 3 * sizeof(float));
    return {{e[0], e[1], e[2]}, {{r[0], r[1], r[2]}, {-r[3], -r[4], -r[5]}, {r[6], r[7], r[8]}}};
}

// BUG-5: both players' cameras taken as the level's update leaves them (after Player 2's camera
// update): the tick the port draws next, as it draws it. Before, they came from camera_view after
// the tick, one built a tick before: Player 1's turn in a tick turned Player 2's half.
bool cameras_at_update() { return game_camera() && !(views::s.perf & views::kPerfNoAlphaFit); }

void tick_cameras_now(openrac::Mod& mod) {
    if (!views::s.want || !cameras_at_update() || mod.play_status().phase != OPENRAC_PLAY_PLAYING) return;
    const auto p1 = block_pose(mod, g.p2.cam_at[0]);
    views::tick_cameras(p1, p2_pose(logic::handedness(p1.b.forward, p1.b.right * -1.0f, p1.b.up)));
}

// The view matrices in the camera block (+0x40 to +0x140: four 4x4, the renderer's, built when the
// game draws, not in the camera update) hold the camera's turn times the projection, no eye: each
// block's first three rows are the rows' transpose times a fixed part (columns are the axes,
// scaled). Player 2's copy would keep the ones of his join, and what reads them in his update (the
// Tesla Claw's aim) would look Player 1's old way. So the fixed part is taken from Player 1's at
// the start of each tick (his rows then are the ones they were built from) and Player 2's are
// made from it with his rows after his camera update.
// BUG-14: the block's first matrix (+0x00: the camera's turn alone, columns -left, -up, forward)
// is built the same way and read by the Blaster's first-person aim (blaster_update, player_camera
// +0x00): it is the first of the five.
constexpr std::uint32_t kCamMatrices = 0x00, kCamMatrixCount = 5;
struct Projection { bool ok = false; float part[kCamMatrixCount][3][4] = {}, last[kCamMatrixCount][4] = {}; } g_projection;

void read_rows(const openrac::Memory& mem, openrac::gaddr block, float r[3][3]) {
    for (std::uint32_t j = 0; j < 3; ++j)
        for (std::uint32_t i = 0; i < 3; ++i) r[j][i] = mem.read<float>(block + kCamRows + 16 * j + 4 * i);
}

void take_projection(openrac::Mod& mod) {
    g_projection.ok = false;
    if (!g.p2.active || !game_camera() || mod.play_status().phase != OPENRAC_PLAY_PLAYING) return;
    const auto mem = mod.memory();
    const openrac::gaddr block = g.p2.cam_at[0];
    float r[3][3];
    read_rows(mem, block, r);
    for (std::uint32_t k = 0; k < kCamMatrixCount; ++k) {
        const openrac::gaddr m = block + kCamMatrices + 64 * k;
        for (std::uint32_t c = 0; c < 4; ++c) {
            for (std::uint32_t j = 0; j < 3; ++j) {
                float sum = 0;
                for (std::uint32_t i = 0; i < 3; ++i) sum += r[j][i] * mem.read<float>(m + 16 * i + 4 * c);
                g_projection.part[k][j][c] = sum;
            }
            g_projection.last[k][c] = mem.read<float>(m + 48 + 4 * c);
        }
    }
    g_projection.ok = std::isfinite(g_projection.part[0][0][0] + g_projection.part[3][2][3]);
}

// Player 2's matrices, into the block now in place (his, inside p2_camera).
void put_projection(openrac::Mod& mod, openrac::gaddr block) {
    if (!g_projection.ok) return;
    auto mem = mod.memory();
    float r[3][3];
    read_rows(mem, block, r);
    for (std::uint32_t k = 0; k < kCamMatrixCount; ++k) {
        const openrac::gaddr m = block + kCamMatrices + 64 * k;
        for (std::uint32_t c = 0; c < 4; ++c) {
            for (std::uint32_t i = 0; i < 3; ++i) {
                float sum = 0;
                for (std::uint32_t j = 0; j < 3; ++j) sum += r[j][i] * g_projection.part[k][j][c];
                mem.write<float>(m + 16 * i + 4 * c, sum);
            }
            mem.write<float>(m + 48 + 4 * c, g_projection.last[k][c]);
        }
    }
}

// After the level's tick: the game's camera update again, for Player 2, on his hero, pad and camera.
// What it would change of the world's is put back: the fade it takes its rate off, and the stamp
// its collision tests leave in the mobys.
void p2_camera(openrac::Mod& mod) {
    Player2& p = g.p2;
    if (!p.active || !game_camera() || !p.ticks || !p.hero[kHeroHealth] || g.stage == 1) return;
    const auto st = mod.play_status();
    if (st.phase != OPENRAC_PLAY_PLAYING || st.loads != p.loads) return;
    static const auto update = mod.function<void (*)()>("func_L00_001ED428");   // Camera_UpdateFrame
    static const auto reset = mod.function<void (*)()>("func_L00_001ED600");    // init_camera_system
    if (!update || !reset) {
        static bool said = false;
        if (!said) mod.warn("the game's camera update is not in this build: player 2 keeps the mod's camera");
        said = true;
        p.cam_at.clear();
        return;
    }
    auto mem = mod.memory();
    const openrac::gaddr fade = mod.relocate_level(0, kFadeLvl);
    const float fade_was = fade ? mem.read<float>(fade) : 0.0f;
    static std::vector<std::pair<openrac::gaddr, std::uint16_t>> stamps;
    stamps.clear();
    for (const auto& m : mod.moby_list())
        if (m.slot >= 0 && m.slot < kMobySlots) {
            const openrac::gaddr at = p.table + static_cast<std::uint32_t>(m.slot) * kMobySize + kMobyCollStamp;
            stamps.emplace_back(at, mem.read<std::uint16_t>(at));
        }
    in_player2_state(mod, [&] {
        swap_camera(mod);
        if (p.cam_reset) {
            reset();
            p.cam_reset = false;
        }
        update();
        const openrac::gaddr block = p.cam_at[0];
        put_projection(mod, block);
        const auto pose = block_pose(mod, block);
        p.view_eye = pose.eye;
        p.view_b = pose.b;
        p.has_view = std::isfinite(pose.eye.x + pose.eye.y + pose.eye.z + pose.b.forward.x + pose.b.right.y + pose.b.up.z);
        p.cam.yaw = mem.read<float>(block + kCamYaw);
        const auto current = mem.read<std::uint32_t>(block + kCamCurrent);
        const int id = current >= 0x100000u && current < kGameMemory ? mem.read<std::int16_t>(current + kCameraId) : -1;
        if (id != p.cam_id) {
            if (!g.place.empty() || p.cam_id >= 0) mod.info("player 2's camera is the game's camera " + std::to_string(id) + " now");
            p.cam_id = id;
        }
        swap_camera(mod);
    });
    if (fade) mem.write<float>(fade, fade_was);
    for (const auto& [at, v] : stamps) mem.write<std::uint16_t>(at, v);
}

// BUG-11: who looks in first person (the game's camera 4), for his half's reticle.
void first_person(openrac::Mod& mod) {
    const Player2& p = g.p2;
    bool fp[2] = {};
    if (p.active && game_camera() && mod.play_status().phase == OPENRAC_PLAY_PLAYING) {
        const auto mem = mod.memory();
        const auto cur = mem.read<std::uint32_t>(p.cam_at[0] + kCamCurrent);
        fp[0] = cur >= 0x100000u && cur < kGameMemory && mem.read<std::int16_t>(cur + kCameraId) == static_cast<std::int16_t>(kFirstPerson);
        fp[1] = p.cam_id == static_cast<int>(kFirstPerson);
    }
    static int shown = -1;
    if (!g.place.empty() && (views::s.reticle_red > 20) != shown) {   // tests: when the game's reticle shows
        shown = views::s.reticle_red > 20;
        const auto mem = mod.memory();
        std::int32_t mode2 = 0;
        if (p.hero.size() >= kHeroCameraMode + 4) std::memcpy(&mode2, p.hero.data() + kHeroCameraMode, 4);
        mod.info("reticle " + std::string(shown ? "shows" : "gone") + " at tick " + std::to_string(g.tick) + ": first person P1 " +
                 std::to_string(fp[0]) + " P2 " + std::to_string(fp[1]) + ", camera mode P1 " +
                 std::to_string(mem.read<std::int32_t>(g.disc.hero + kHeroCameraMode)) + " P2 " + std::to_string(mode2));
    }
    // BUG-13: who is in the Trespasser's puzzle (the hero's state 0x72 while a pad has him).
    bool puzzle[2] = {};
    if (p.active && mod.play_status().phase == OPENRAC_PLAY_PLAYING) {
        puzzle[0] = mod.memory().read<std::int32_t>(g.disc.hero + kHeroState) == kStatePuzzle;
        std::int32_t st2 = 0;
        if (p.hero.size() >= kHeroState + 4) std::memcpy(&st2, p.hero.data() + kHeroState, 4);
        puzzle[1] = p.use_slot >= 0 && st2 == kStatePuzzle;
    }
    for (int i = 0; i < 2; ++i) {
        if (puzzle[i]) views::s.puzzle[i] = 6;
        else if (views::s.puzzle[i] > 0) --views::s.puzzle[i];
    }
    // BUG-22: whose air the game's meter shows (air_meter), and so in whose half it goes; kept a
    // while after, as the meter goes out.
    int swims = -1;
    if (p.active && mod.play_status().phase == OPENRAC_PLAY_PLAYING) {
        const auto mem = mod.memory();
        auto in_water = [](std::int32_t mode, std::int32_t state) {
            return mode == kModeSwim || state == kStateDrown || state == kStateDrown2;
        };
        std::int32_t mode2 = 0, st2 = 0;
        if (p.hero.size() >= kHeroAir + 4) {
            std::memcpy(&mode2, p.hero.data() + kHeroControlMode, 4);
            std::memcpy(&st2, p.hero.data() + kHeroState, 4);
        }
        if (in_water(mem.read<std::int32_t>(g.disc.hero + kHeroControlMode), mem.read<std::int32_t>(g.disc.hero + kHeroState)))
            swims = 0;
        else if (p.hero[kHeroHealth] && in_water(mode2, st2))
            swims = 1;
    }
    {   // BUG-22: the game's underwater fill, for the parts of the 2D picture cut out of the whole window
        const auto mem = mod.memory();
        views::s.under_water[0] = !p.cam_at.empty() && mem.read<std::int32_t>(p.cam_at[0] + kCameraUnderwater) != 0;
        std::int32_t wet = 0;   // and Player 2's own
        if (game_camera() && !p.cam_mem.empty() && p.cam_mem[0].size() >= kCameraUnderwater + 4) std::memcpy(&wet, p.cam_mem[0].data() + kCameraUnderwater, 4);
        if (!g.place.empty() && (wet != 0) != views::s.under_water[1]) mod.info(std::string("player 2's camera is ") + (wet ? "under" : "out of the") + " water");
        views::s.under_water[1] = wet != 0;
    }
    if (!g.place.empty()) {   // tests (BUG-24): a message goes in both halves
        static int said = 0;
        if (views::s.found.messages != said) mod.info("messages across the picture: " + std::to_string(views::s.found.messages));
        said = views::s.found.messages;
    }
    const int air_was = views::s.air;
    if (swims >= 0) {
        views::s.air = swims;
        views::s.air_ticks = 180;
    } else if (views::s.air_ticks > 0 && --views::s.air_ticks == 0) {
        views::s.air = -1;
    }
    if (!g.place.empty() && views::s.air != air_was) {   // tests
        std::int32_t air2 = 0;
        if (p.hero.size() >= kHeroAir + 4) std::memcpy(&air2, p.hero.data() + kHeroAir, 4);
        mod.info(views::s.air < 0 ? std::string("air meter: where the game puts it")
                                  : "air meter: in player " + std::to_string(views::s.air + 1) + "'s half (air P1 " +
                                        std::to_string(mod.memory().read<std::int32_t>(g.disc.hero + kHeroAir)) + " P2 " + std::to_string(air2) + ")");
    }
    if (!g.place.empty() && views::s.air == 1 && g.tick % 120 == 0) {   // tests: what the meter shows, his
        std::int32_t air2 = 0;
        std::memcpy(&air2, p.hero.data() + kHeroAir, 4);
        mod.info("air meter shows " + std::to_string(mod.memory().read<std::int32_t>(g.disc.hero + kHeroAir)) + ", player 2's air " + std::to_string(air2));
    }
    static bool was[2] = {};
    for (int i = 0; i < 2; ++i) {
        if (fp[i] != was[i] && !g.place.empty())
            mod.info(std::string("player ") + (i ? "2" : "1") + (fp[i] ? " looks in first person" : " looks from behind again") + " at tick " + std::to_string(g.tick));
        was[i] = fp[i];
        // and a little after: the game's reticle goes with the 2D picture shown, a frame late
        if (fp[i]) views::s.first_person[i] = 6;
        else if (views::s.first_person[i] > 0) --views::s.first_person[i];
    }
}

// Player 2's eye and axes for his half: his camera's, the game's (US-39), or the mod's own.
logic::CamPose p2_pose(float handed) {
    const Player2& p = g.p2;
    if (game_camera() && p.has_view) return {p.view_eye, p.view_b};
    float pos[3];
    std::memcpy(pos, p.hero.data() + kHeroPos, sizeof pos);
    return {logic::cam_eye(p.cam, p.cam.has_focus ? p.cam.focus : logic::Vec3{pos[0], pos[1], pos[2]}, p.cam.distance),
            logic::cam_basis(p.cam, handed)};
}

// Player 2's tick: the game's pad update for controller 2 and its hero update, on his state.
// Tests: a new Blaster bolt's heading against the way to the moby the test placed a player by.
void report_bolt(openrac::Mod& mod, const char* who, const openrac_moby& m) {
    if (g.place.empty() || m.oclass != 305) return;
    auto mem = mod.memory();
    const openrac::gaddr record = g.p2.table + static_cast<std::uint32_t>(m.slot) * kMobySize;
    if (record + kMobySize > kGameMemory || mod.moby_slot_of(record) != m.slot) return;
    const auto pvars = mem.read<std::uint32_t>(record + kMobyPvars);
    if (pvars < 0x100000u || pvars + 0x20 > kGameMemory) return;
    // BUG-14: in first person the bolt flies along the shooter's camera (blaster_update).
    if (game_camera() && !g.p2.cam_at.empty()) {
        const bool p2 = who[1] == '2';
        const logic::Vec3 f = p2 ? g.p2.view_b.forward : block_pose(mod, g.p2.cam_at[0]).b.forward;
        const float heading = mem.read<float>(pvars + 0x18), yaw = std::atan2(f.y, f.x);
        const float off = std::abs(std::remainder(heading - yaw, 6.2831853f));
        const auto p1f = block_pose(mod, g.p2.cam_at[0]).b.forward;   // P1's, in place outside P2's update
        char b[240];
        std::snprintf(b, sizeof b, "%s bolt: heading %.2f pitch %.2f, %s camera yaw %.2f pitch %.2f, off by %.2f (P1's camera yaw %.2f)", who, heading,
                      mem.read<float>(pvars + 0x1C), who, yaw, std::atan2(f.z, std::sqrt(f.x * f.x + f.y * f.y)), off, std::atan2(p1f.y, p1f.x));
        mod.info(b);
    }
    if (g.place_slot < 0) return;
    for (const auto& t : mod.moby_list()) {
        if (t.slot != g.place_slot) continue;
        const float dx = t.position[0] - m.position[0], dy = t.position[1] - m.position[1], dz = t.position[2] - m.position[2];
        char b[220];
        std::snprintf(b, sizeof b, "%s bolt: heading %.2f, target at yaw %.2f pitch %.2f, %.1f away", who, mem.read<float>(pvars + 0x18),
                      std::atan2(dy, dx), std::atan2(dz, std::sqrt(dx * dx + dy * dy)), std::sqrt(dx * dx + dy * dy + dz * dz));
        mod.info(b);
    }
}

// What Player 2's shot made, owned by Player 1's moby. A shot remembers who fired it (the Blaster's
// bolt at pvars +0x20, the Bomb Glove's bomb the gun in the hand at pvars +0x50, which is hero
// +0x1090); one fired by another moby than the hero or his gun is no player's, and hits nothing but
// him: the bolt stopped at a crate and broke nothing. The mobys his updates make from the update in
// which he spends ammo on, for a while, are his shot (the Blaster's bolt comes after the ammo is
// taken, the Bomb Glove's bomb before it, some leave his hand ticks later). In them, every word of
// their pvars that is his moby becomes Player 1's moby, and every word that is one of the mobys he
// holds becomes Player 1's in the same place. Called with his state still in the game's hero struct.
constexpr int kShotWindow = 45;
// Shots whose own update reads the hero (the Bomb Glove's bomb, 121, the Mine Glove's mine, 74, in his
// hand check his throw): run with his state swapped in. With the same weapon in Player 1's hand they
// had worked by chance (BUG-1).
bool his_shot_class(int oclass) { return oclass == 121 || oclass == 74 || oclass == 203; }   // + the Decoy Glove's decoy

void snap_live(openrac::Mod& mod) {
    g.live_before.assign(1024, false);
    for (const auto& m : mod.moby_list())
        if (m.slot >= 0 && m.slot < 1024) g.live_before[m.slot] = true;
    g.snapped = true;
}

void own_shot(openrac::Mod& mod) {
    g.snapped = false;
    auto mem = mod.memory();
    struct Swap { std::uint32_t his, p1s; };
    std::vector<Swap> swaps = {{g.p2.moby, g.save_moby}};
    // BUG-1: the same kind of item in Player 1's hand (both hold the Mine Glove) takes his place;
    // another kind (P1 holds the Blaster) does not: his mines, owned by a Blaster, hit nothing. Then
    // Player 1's moby owns the shot, which counts as a player's too.
    auto kind = [&](std::uint32_t moby) {
        return moby >= 0x100000u && moby + kMobySize <= kGameMemory ? mem.read<std::int16_t>(moby + 0xA6) : -1;
    };
    for (auto off : kHeroItemMobys) {
        const auto his = mem.read<std::uint32_t>(g.disc.hero + off);
        std::uint32_t p1s;
        std::memcpy(&p1s, g.save_hero.data() + off, sizeof p1s);
        if (!his || his == p1s || his == g.p2.moby) continue;
        swaps.push_back({his, p1s && kind(his) == kind(p1s) ? p1s : g.save_moby});
    }
    int changed = 0;
    for (const auto& m : mod.moby_list()) {
        if (m.slot < 0 || m.slot >= 1024 || g.live_before[m.slot]) continue;
        // Its record, where the moby table says it is (a slot past the table's end is not one).
        const openrac::gaddr record = g.p2.table + static_cast<std::uint32_t>(m.slot) * kMobySize;
        if (record + kMobySize > kGameMemory || mod.moby_slot_of(record) != m.slot) continue;
        report_bolt(mod, "P2", m);
        if (!g.place.empty())   // tests: what his updates made
            mod.info("P2 made class " + std::to_string(m.oclass) + " in slot " + std::to_string(m.slot));
        const auto pvars = mem.read<std::uint32_t>(record + kMobyPvars);
        if (pvars < 0x100000u || pvars + kShotPvarsScan > kGameMemory) continue;   // the scan stays in game memory
        if (his_shot_class(m.oclass)) {
            g.p2.shots.push_back({m.slot, m.oclass});
        }
        for (std::uint32_t off = 0; off < kShotPvarsScan; off += 4) {
            const auto w = mem.read<std::uint32_t>(pvars + off);
            for (const Swap& sw : swaps)
                if (w == sw.his) {
                    mem.write<std::uint32_t>(pvars + off, sw.p1s);
                    ++changed;
                    break;
                }
        }
    }
    static int logged = 0;
    if (changed && logged < 3) {
        ++logged;
        mod.info("P2's shot: " + std::to_string(changed) + " owner reference(s) moved to Player 1's");
    }
}

// US-11, his head-look between his updates. His manipulator records (the head-look and other joint
// overrides) live in the hero struct (0x40 bytes each) and the aux block (0xB0 apart), which hold
// Player 1's records once his are swapped out: drawn through them, his head took Player 1's look.
// So after each of his updates his chain is copied, as it stands, into game memory of the mod's own
// (guest_text blocks, which last for the whole run) and his moby draws from the copy; his next
// update gets his real chain back. Links (+0x08) and any other word naming a record of the chain
// are moved to the copies. Novalis: a chain of 12 records, 4 in the aux block and 8 in the hero's.
struct Shadow {
    std::vector<openrac::gaddr> blocks;   // 16-aligned, kShadowBlock bytes each
    bool refused = false;
    int logged = 0;
};
Shadow g_shadow;
constexpr std::uint32_t kShadowBlock = 0x3C0;   // what fits in one guest_text string, aligned
constexpr int kShadowRecords = 32;

std::uint32_t shadow_chain(openrac::Mod& mod, std::uint32_t head) {
    if (!head || g_shadow.refused) return 0;
    auto& sh = g_shadow;
    if (sh.blocks.empty()) {
        for (int i = 0; i < 10; ++i) {
            std::string fill(kShadowBlock + 15, static_cast<char>('a' + i));   // unique, so not shared
            const openrac::gaddr at = mod.guest_text(fill.c_str());
            if (!at) break;
            sh.blocks.push_back((at + 15) & ~15u);
        }
        if (sh.blocks.size() < 2) {
            sh.refused = true;
            mod.info("head-look: no game memory for Player 2's copy; drawn without it");
            return 0;
        }
    }
    auto mem = mod.memory();
    const Player2& p = g.p2;
    struct Rec { std::uint32_t from, size, to; };
    std::vector<Rec> recs;
    std::size_t block = 0;
    std::uint32_t used = 0;
    for (std::uint32_t r = head; r && recs.size() < kShadowRecords; r = mem.read<std::uint32_t>(r + 8)) {
        std::uint32_t size = 0;
        if (r >= g.disc.hero && r + 0x40 <= g.disc.hero + g.disc.hero_size) size = 0x40;
        else if (r >= p.aux && r + 0xB0 <= p.aux + g.disc.aux_size) size = 0xB0;
        if (!size) {   // a record somewhere else: leave him as before (unlinked)
            if (sh.logged++ < 3) mod.info("head-look: record " + std::to_string(r) + " outside the swapped blocks; not copied");
            return 0;
        }
        for (const Rec& seen : recs)
            if (seen.from == r) return 0;   // a loop
        if (used + size > kShadowBlock) {
            if (++block >= sh.blocks.size()) return 0;
            used = 0;
        }
        recs.push_back({r, size, sh.blocks[block] + used});
        used += size;
    }
    if (recs.size() >= kShadowRecords) {   // longer than any seen: leave him unlinked
        if (sh.logged++ < 3) mod.info("head-look: Player 2's chain is too long to copy");
        return 0;
    }
    for (const Rec& rec : recs) {
        std::memcpy(mem.pointer(rec.to), mem.pointer(rec.from), rec.size);
        for (std::uint32_t o = 0; o < rec.size; o += 4) {
            const std::uint32_t w = mem.read<std::uint32_t>(rec.to + o);
            for (const Rec& other : recs)
                if (w == other.from) mem.write<std::uint32_t>(rec.to + o, other.to);
        }
    }
    if (!recs.empty() && sh.logged < 1) {
        ++sh.logged;
        mod.info("head-look: Player 2's chain of " + std::to_string(recs.size()) + " records copied for drawing");
    }
    return recs.empty() ? 0 : recs.front().to;
}

void his_items(openrac::Mod& mod);

// BUG-22: while Player 2 swims and Player 1 does not, the meter his update queued shows his air:
// Player 1's air field, full and unused out of the water, holds Player 2's from after the heroes'
// updates (the HUD reads it after them) until Player 1's next update, which gets his own back
// first (air_restore). While both swim it is Player 1's, as the game has one meter.
struct AirLent {
    bool on = false;
    std::int32_t p1 = 0;   // Player 1's own
} g_air;
void air_restore(openrac::Mod& mod) {
    if (!g_air.on) return;
    g_air.on = false;
    if (g.disc.hero) mod.memory().write<std::int32_t>(g.disc.hero + kHeroAir, g_air.p1);
}
void air_meter(openrac::Mod& mod) {
    const Player2& p = g.p2;
    if (!p.active || !p.hero[kHeroHealth] || p.hero.size() < kHeroAir + 4) return;
    const auto mem = mod.memory();
    if (mem.read<std::uint8_t>(kHaveO2Mask)) return;   // no meter: the mask's air never runs out
    std::int32_t mode2, st2, air2;
    std::memcpy(&mode2, p.hero.data() + kHeroControlMode, 4);
    std::memcpy(&st2, p.hero.data() + kHeroState, 4);
    std::memcpy(&air2, p.hero.data() + kHeroAir, 4);
    if (mode2 != kModeSwim && st2 != kStateDrown && st2 != kStateDrown2) return;
    const auto st1 = mem.read<std::int32_t>(g.disc.hero + kHeroState);
    if (mem.read<std::int32_t>(g.disc.hero + kHeroControlMode) == kModeSwim || st1 == kStateDrown || st1 == kStateDrown2) return;
    g_air.p1 = mem.read<std::int32_t>(g.disc.hero + kHeroAir);
    g_air.on = true;
    mem.write<std::int32_t>(g.disc.hero + kHeroAir, air2);
}

void update_player2(openrac::Mod& mod, const std::function<void()>& original) {
    const auto mem = mod.memory();
    Player2& p = g.p2;
    unlend(mod);   // BUG-7: never with Player 2's hero lent to a moby
    std::uint8_t* hero = static_cast<std::uint8_t*>(mem.pointer(g.disc.hero));
    std::uint8_t* pad = static_cast<std::uint8_t*>(mem.pointer(g.disc.pad));

    if (g.stage && p.ticks < 12) {
        const std::uint32_t fhead = mem.read<std::uint32_t>(p.moby + kMobyChain);
        const std::uint32_t hhead = mem.read<std::uint32_t>(mem.read<std::uint32_t>(g.disc.hero + kHeroMoby) + kMobyChain);
        char b[200];
        std::snprintf(b, sizeof b, "p2 tick %u: figure head %08x flag %02x | p1 head %08x flag %02x | mem[8] %08x",
                      p.ticks, fhead, p.hero[0xD31], hhead, mem.read<std::uint8_t>(g.disc.hero + 0xD31),
                      mem.read<std::uint32_t>(8));
        mod.info(b);
    }
    std::memcpy(g.save_pad.data(), pad, g.save_pad.size());
    std::memcpy(g.save_hero.data(), hero, g.save_hero.size());
    g.save_moby = mem.read<std::uint32_t>(g.disc.hero + kHeroMoby);
    std::uint8_t* aux = static_cast<std::uint8_t*>(mem.pointer(p.aux));
    std::memcpy(g.save_aux.data(), aux, g.save_aux.size());

    std::memcpy(pad, p.pad.data(), p.pad.size());
    g.pad_update(g.disc.pad);
    std::memcpy(p.stick, pad + kPadRightStick, sizeof p.stick);
    // US-27: while his weapon wheel is open the left stick picks a slot, it doesn't walk him (the
    // game holds Player 1 still the same way). The wheel gets it back after his update.
    float wheel_stick[4];
    const bool wheel_open = g.ring_p2 || g.p2_triangle;
    if (wheel_open) {
        std::memcpy(wheel_stick, pad + kPadLeftStick, 8);
        std::memcpy(wheel_stick + 2, pad + kPadLeftStickToo, 8);
        std::memset(pad + kPadLeftStick, 0, 8);
        std::memset(pad + kPadLeftStickToo, 0, 8);
    }
    const openrac::gaddr cam_yaw = mod.relocate_level(1, g.disc.cam_yaw);
    const float save_yaw = mem.read<float>(cam_yaw);
    const bool his_camera = game_camera();   // US-39: his update reads his camera (where he walks, where he aims)
    if (his_camera) swap_camera(mod);
    else mem.write<float>(cam_yaw, p.cam.yaw);

    // US-27: his selection is his own (it starts as Player 1's at the join).
    std::memcpy(hero, p.hero.data(), p.hero.size());
    std::memcpy(aux, p.aux_data.data(), p.aux_data.size());
    static std::vector<std::uint8_t> save_extra;
    {
        std::size_t total = 0;
        for (const Extra& e : g_extras) total += e.size;
        save_extra.resize(total);
    }
    {
        std::size_t off = 0;
        for (std::size_t i = 0; i < p.extra.size(); ++i) {
            std::memcpy(save_extra.data() + off, mem.pointer(g_extras[i].at), g_extras[i].size);
            std::memcpy(mem.pointer(g_extras[i].at), p.extra[i].data(), g_extras[i].size);
            off += g_extras[i].size;
        }
    }
    for (std::size_t i = 0; i < p.moby_refs.size(); ++i)
        if ((g.refs_mask >> i & 1) && mem.read<std::uint32_t>(p.moby_refs[i]) == g.save_moby)
            mem.write<std::uint32_t>(p.moby_refs[i], p.moby);
    std::uint8_t p1m[kMobySize];
    std::memcpy(p1m, mem.pointer(g.save_moby), kMobySize);

    // Hero_Update advances the animation itself. The world's figure pass
    // would advance it again, skipping frame events such as the Circle action.
    if (p.ticks) mem.write<float>(p.moby + kMobyAnimSpeed, p.animation_speed);
    const bool unlink = !(views::s.perf & views::kPerfKeepLinked);
    if (p.ticks && unlink) mem.write<std::uint32_t>(p.moby + kMobyChain, p.chain);
    const int hp_before = p.hero[kHeroHealth];
    snap_live(mod);   // a weapon may make its shot before it takes the ammo (the Bomb Glove)
    // BUG-2: an update of his that changes his pack (the one asked for is not the one worn, or his
    // first after joining) makes the Thruster-Pack's flames: they are his (his_items).
    std::vector<bool> made_before;
    if (p.ticks < 2 || mem.read<std::int32_t>(g.disc.hero + kHeroAskPack) != mem.read<std::int32_t>(g.disc.hero + kHeroPack)) {
        made_before.assign(kMobySlots, false);
        for (const auto& m : mod.moby_list())
            if (m.slot >= 0 && m.slot < kMobySlots) made_before[static_cast<std::size_t>(m.slot)] = true;
    }
    if (mem.read<std::uint32_t>(g.disc.hero + kHeroOwnMoby) != p.moby) mem.write<std::uint32_t>(g.disc.hero + kHeroOwnMoby, p.moby);   // BUG-10
    g.updating_p2 = true;
    original();
    g.updating_p2 = false;
    if (mem.read<std::uint32_t>(g.disc.hero + kHeroMoby) == g.save_moby) {   // BUG-10: never Player 1's moby as his
        mem.write<std::uint32_t>(g.disc.hero + kHeroMoby, p.moby);
        mod.warn("player 2's update made player 1's moby his: given back his own");
    }
    if (!made_before.empty())
        for (const auto& m : mod.moby_list())
            if (m.oclass == kThrusterFlame && m.slot >= 0 && m.slot < kMobySlots && !made_before[static_cast<std::size_t>(m.slot)]) {
                p.shots.push_back({m.slot, m.oclass});
                static bool said = false;
                if (!said) mod.info("player 2's Thruster-Pack flame (slot " + std::to_string(m.slot) + ") updates with his state");
                said = true;
            }

    if (!g.place.empty()) {   // tests: the Hologuise's moby swap (hero +0x2080, +0xA84..+0xA8C, phase +0x20A4)
        static std::uint32_t last[5] = {};
        const std::uint32_t now[5] = {mem.read<std::uint32_t>(g.disc.hero + kHeroMoby), mem.read<std::uint32_t>(g.disc.hero + 0xA84),
                                      mem.read<std::uint32_t>(g.disc.hero + 0xA88), mem.read<std::uint32_t>(g.disc.hero + 0xA8C),
                                      mem.read<std::uint8_t>(g.disc.hero + 0x20A4)};
        if (std::memcmp(now, last, sizeof now)) {
            std::memcpy(last, now, sizeof now);
            char b[200];
            std::snprintf(b, sizeof b, "P2 holo: hero moby %u (class %d; figure %u, P1's %u) +0xA84 %u +0xA88 %u +0xA8C %u phase %u tick %u",
                          now[0], now[0] ? mem.read<std::int16_t>(now[0] + 0xA6) : -1, p.moby, g.save_moby, now[1], now[2], now[3], now[4], g.tick);
            mod.info(b);
        }
    }
    if (g.shot_window > 0) {
        if (g.snapped) own_shot(mod);
        --g.shot_window;
    }
    rope_hold(mod, hero, p);
    if (hero[kHeroHealth] != hp_before)
        mod.info("P2 hurt in his own update: health " + std::to_string(hp_before) + " -> " +
                 std::to_string(hero[kHeroHealth]) + " (state " + std::to_string(*reinterpret_cast<std::int32_t*>(hero + kHeroState)) + ")");
    p.animation_speed = mem.read<float>(p.moby + kMobyAnimSpeed);
    mem.write<float>(p.moby + kMobyAnimSpeed, 0.0f);
    if (g.anim_trace) {
        const std::uint32_t c2 = mem.read<std::uint32_t>(p.moby + kMobyChain);
        if (c2 != p.last_chain) {
            char b[200];
            std::snprintf(b, sizeof b, "chain tick %u: P2 head %08x -> %08x (next %08x), P1 head %08x (next %08x); hero %08x..%08x aux %08x..%08x",
                          g.tick, p.last_chain, c2, c2 ? mem.read<std::uint32_t>(c2 + 8) : 0,
                          mem.read<std::uint32_t>(g.save_moby + kMobyChain),
                          mem.read<std::uint32_t>(g.save_moby + kMobyChain) ? mem.read<std::uint32_t>(mem.read<std::uint32_t>(g.save_moby + kMobyChain) + 8) : 0,
                          g.disc.hero, g.disc.hero + g.disc.hero_size, p.aux, p.aux + g.disc.aux_size);
            mod.info(b);
            p.last_chain = c2;
        }
    }
    // His manipulators (the head-look and other joint overrides) are records in the hero struct and
    // the aux block, which hold Player 1's again once his are swapped out. Drawn through that list,
    // his head took Player 1's look and snapped whenever his update relinked it (every few seconds
    // while idle). Between his updates his body is drawn through a copy of his (shadow_chain); his
    // update gets the real ones back.
    if (unlink) {
        p.chain = mem.read<std::uint32_t>(p.moby + kMobyChain);
        const bool copy = !(views::s.perf & views::kPerfNoShadow);
        mem.write<std::uint32_t>(p.moby + kMobyChain, copy ? shadow_chain(mod, p.chain) : 0);
    }

    // Player 2's update now and then writes into Player 1's moby rather than his own: a counter at
    // +0x9C (Novalis, about one tick in 30) and a byte at +0xA4 counting up from 0xFF (Eudora,
    // Pokitaru, Gemlik, Oltanis, Kalebo), by paths not known. Whatever his update changed there goes
    // to his moby, and Player 1's is put back as it was.
    std::uint8_t* now1 = static_cast<std::uint8_t*>(mem.pointer(g.save_moby));
    std::uint8_t* his = static_cast<std::uint8_t*>(mem.pointer(p.moby));
    for (std::uint32_t o = 0; o < kMobySize; o += 4) {
        if (!std::memcmp(now1 + o, p1m + o, 4)) continue;
        std::memcpy(his + o, now1 + o, 4);
        std::memcpy(now1 + o, p1m + o, 4);
        if (!(g.stray_mask >> (o / 4) & 1)) {
            g.stray_mask |= std::uint64_t{1} << (o / 4);
            char b[96];
            std::snprintf(b, sizeof b, "P2's update wrote P1's moby +0x%X: moved to his (first time)", o);
            mod.info(b);
        }
    }

    for (openrac::gaddr a : p.moby_refs)
        if (mem.read<std::uint32_t>(a) == p.moby) mem.write<std::uint32_t>(a, g.save_moby);
    if (his_camera) swap_camera(mod);
    else mem.write<float>(cam_yaw, save_yaw);

    {
        std::size_t off = 0;
        for (std::size_t i = 0; i < p.extra.size(); ++i) {
            std::memcpy(p.extra[i].data(), mem.pointer(g_extras[i].at), g_extras[i].size);
            std::memcpy(mem.pointer(g_extras[i].at), save_extra.data() + off, g_extras[i].size);
            off += g_extras[i].size;
        }
    }
    std::memcpy(p.aux_data.data(), aux, p.aux_data.size());
    std::memcpy(aux, g.save_aux.data(), g.save_aux.size());
    std::memcpy(p.hero.data(), hero, p.hero.size());
    std::memcpy(p.pad.data(), pad, p.pad.size());
    if (wheel_open) {
        std::memcpy(p.pad.data() + kPadLeftStick, wheel_stick, 8);
        std::memcpy(p.pad.data() + kPadLeftStickToo, wheel_stick + 2, 8);
    }
    std::memcpy(hero, g.save_hero.data(), g.save_hero.size());
    std::memcpy(pad, g.save_pad.data(), g.save_pad.size());
    if (p.invulnerable) --p.invulnerable;
    ++p.ticks;
    if (g.p1_moby_move && g.save_moby)
        std::memcpy(mem.pointer(g.save_moby + kMobyPos), &g.p1_moby_to, sizeof g.p1_moby_to);
    g.p1_moby_move = false;
    if (!game_camera()) {
        step_camera(mod);
    } else {   // US-39: his camera is the game's, after the level's tick (p2_camera); where he is, for the rest
        float pos[3];
        std::memcpy(pos, p.hero.data() + kHeroPos, sizeof pos);
        p.last_pos = {pos[0], pos[1], pos[2]};
    }
    his_items(mod);
}

// Mobys of Player 2's whose own updates read the game's hero, which is Player 1 when they run: his
// Bomb Glove's bomb, while in his hand, checks the hero's throw and went away at once while Player 1
// held something else, so his throw made a new one every tick and none flew. Their updates run with
// his hero struct and aux block swapped in, as his hero update does. The mobys he holds (hero
// +0x1090, +0x1180..) are listed too, in case a level updates them on their own; in Novalis the hero
// update moves them, so the gate never sees them.
void his_items(openrac::Mod& mod) {
    Player2& p = g.p2;
    const auto mem = mod.memory();
    p.shots.erase(std::remove_if(p.shots.begin(), p.shots.end(), [&](const Player2::Shot& shot) {
        const openrac::gaddr at = p.table + static_cast<std::uint32_t>(shot.slot) * kMobySize;
        return mod.moby_slot_of(at) != shot.slot || mem.read<std::int16_t>(at + 0xA6) != shot.oclass;   // gone or another moby
    }), p.shots.end());
    if (!g.place.empty()) {   // tests: his flames stay (BUG-2)
        static long was = -1;
        const long flames = std::count_if(p.shots.begin(), p.shots.end(), [](const Player2::Shot& sh) { return sh.oclass == kThrusterFlame; });
        if (flames != was && (flames || was > 0))
            mod.info("player 2's Thruster-Pack flames alive: " + std::to_string(flames) + " tick " + std::to_string(g.tick));
        was = flames;
    }
    for (std::size_t i = 0; i < std::size(kHeroItemMobys); ++i) {
        std::uint32_t his, p1s;
        std::memcpy(&his, p.hero.data() + kHeroItemMobys[i], sizeof his);
        p1s = mem.read<std::uint32_t>(g.disc.hero + kHeroItemMobys[i]);
        p.item_slots[i] = his && his != p1s && his != p.moby ? mod.moby_slot_of(his) : -1;
    }
}

// Around the update of such a moby: true when `slot` is one (and his state was swapped in or out).
bool item_update(openrac::Mod& mod, int slot, int phase) {
    Player2& p = g.p2;
    if (views::s.perf & views::kPerfNoItemSwap) return false;
    bool his = false;
    for (int s : p.item_slots) his |= s == slot;
    for (const auto& shot : p.shots) his |= shot.slot == slot;
    if (!his) return false;
    const auto mem = mod.memory();
    auto* hero = static_cast<std::uint8_t*>(mem.pointer(g.disc.hero));
    auto* aux = static_cast<std::uint8_t*>(mem.pointer(p.aux));
    // BUG-13: and his pad: the Trespasser in his hand takes its use from the pad's held word
    // (trespasser_update: pad_held & the item's button), which was Player 1's.
    auto* pad = static_cast<std::uint8_t*>(mem.pointer(g.disc.pad));
    static std::vector<std::uint8_t> keep_hero, keep_aux, keep_pad;
    if (phase != OPENRAC_MOBY_AFTER) {
        if (p.item_in >= 0 || mod.play_status().loads != p.loads) return true;
        keep_hero.assign(hero, hero + g.disc.hero_size);
        keep_aux.assign(aux, aux + g.disc.aux_size);
        keep_pad.assign(pad, pad + g.disc.pad_size);
        std::memcpy(hero, p.hero.data(), p.hero.size());
        std::memcpy(aux, p.aux_data.data(), p.aux_data.size());
        std::memcpy(pad, p.pad.data(), p.pad.size());
        p.item_in = slot;
        static bool said = false;
        if (!said) mod.info("a moby of player 2's (slot " + std::to_string(slot) + ") updates with his state");
        said = true;
        return true;
    }
    if (p.item_in != slot) return true;
    std::memcpy(p.hero.data(), hero, p.hero.size());
    std::memcpy(p.aux_data.data(), aux, p.aux_data.size());
    std::memcpy(p.pad.data(), pad, p.pad.size());
    std::memcpy(hero, keep_hero.data(), keep_hero.size());
    std::memcpy(aux, keep_aux.data(), keep_aux.size());
    std::memcpy(pad, keep_pad.data(), keep_pad.size());
    p.item_in = -1;
    return true;
}

// The SDK calls this around each world object's update. It restores P1 after
// a stand-in update. Only transfer the effect on P2's health back to his copy.
// The pad struct's button words (BUG-4, below).
constexpr std::uint32_t kPadButtons = 0x1A0, kPadButtonsEnd = 0x1D0, kPadTaps = 0x200, kPadTapsEnd = 0x250;
constexpr std::uint32_t kPadTriangle = 0x10;
constexpr std::uint32_t kPadReleased = 8;   // in each group of 4 words: held, pressed, released, held on

// US-36: things the game uses with Triangle (the Gadgetron vendor). Near one, Player 2's Triangle is
// for it (not his weapon wheel): the vendor's update, gated here, finds him near and the press new;
// the next frame opens its purchase menu through the game's own entry (rac1.vendor.open_menu, every
// mod's chain), as Player 1's Triangle there does. (Controller 1's Triangle put in the pad struct
// for the vendor's update with Player 2 standing in only paused the game: its menu never ran.)
constexpr std::int16_t kUseClasses[] = {11};   // the vendor
constexpr float kUseRange = 6.0f;              // metres from the thing

bool use_update(openrac::Mod& mod, int slot, int phase) {
    Player2& p = g.p2;
    if (phase == OPENRAC_MOBY_AFTER || !p.hero[kHeroHealth] || g.phase != OPENRAC_PLAY_PLAYING) return false;
    const auto mem = mod.memory();
    const openrac::gaddr at = p.table + static_cast<std::uint32_t>(slot) * kMobySize;
    if (mod.moby_slot_of(at) != slot) return false;
    const std::int16_t id = mem.read<std::int16_t>(at + 0xA6);
    if (std::find(std::begin(kUseClasses), std::end(kUseClasses), id) == std::end(kUseClasses)) return false;
    const auto where = mem.read<logic::Vec3>(at + kMobyPos);
    const logic::Vec3 d = where - p.last_pos;
    if (logic::dot(d, d) > kUseRange * kUseRange) return false;
    g.p2_near_use = g.tick;
    if (!g.p2_tri_down || g.tick - g.p2_tri_down > 1 || g.use_ask) return false;
    g.p2_tri_down = 0;   // once a press
    g.use_ask = at;
    mod.info("player 2 uses class " + std::to_string(id) + " (slot " + std::to_string(slot) + ") with Triangle");
    return false;
}

// The next frame: the vendor's menu, as the game opens it.
void use_open(openrac::Mod& mod) {
    if (!g.use_ask) return;
    const openrac::gaddr vendor = g.use_ask;
    g.use_ask = 0;
    if (g.phase != OPENRAC_PLAY_PLAYING || !g.p2.active) return;
    if (const auto open = mod.hook_entry<openrac::rac1::Vendor_OpenMenu>()) {
        (void)vendor;
        g.p2_vendor = 1;   // before: the menu's list is built inside
        g.p2_vendor_wait = 0;
        g.p2_vendor_armed = false;
        open(0);   // the remote vendor's way in (with the vendor's moby, its menu stayed half built: the
                   // vendor's own update readies it for a hero standing there)
        mod.info("player 2 opened the vendor's menu");
    } else {
        mod.warn("player 2's vendor: the port has no rac1.vendor.open_menu");
    }
}

constexpr float kWorldReach = 40.0f;
constexpr std::uint32_t kHeroGround = 0x2FC;      // the moby he stands on (rac1/host/hero_place.c HERO_GROUND_MOBY)
constexpr std::uint32_t kHeroGroundAir = 0x30C;   // two words a lift or switch wants 0 (classes 685 +0x30C, 1416 and 557 +0x30E)

// BUG-7/13: Player 2's state in the game's place for the update of the moby he stands on, and
// Player 1's back after it: his hero, pad and aux block, and his camera when he has the game's.
// Exchanged, so what the update does to them stays his (the Trespasser's pad puts him in its state
// 0x72, turns him to it, moves the camera to the puzzle and reads his pad for the rings).
void lend_exchange(openrac::Mod& mod) {
    auto& p = g.p2;
    const auto mem = mod.memory();
    auto* hero = static_cast<std::uint8_t*>(mem.pointer(g.disc.hero));
    auto* pad = static_cast<std::uint8_t*>(mem.pointer(g.disc.pad));
    auto* aux = static_cast<std::uint8_t*>(mem.pointer(p.aux));
    std::swap_ranges(hero, hero + p.hero.size(), p.hero.begin());
    std::swap_ranges(pad, pad + p.pad.size(), p.pad.begin());
    std::swap_ranges(aux, aux + p.aux_data.size(), p.aux_data.begin());
    if (game_camera()) swap_camera(mod);
}

// BUG-7: Player 1's hero back after a lend (the moby's update, or the next thing that needs him).
void unlend(openrac::Mod& mod) {
    auto& p = g.p2;
    const auto mem = mod.memory();
    if (p.lent_hero) {
        p.lent_hero = false;
        lend_exchange(mod);
    }
    if (p.lent_ground) {
        p.lent_ground = false;
        mem.write<std::uint32_t>(g.disc.hero + kHeroGround, p.p1_ground);
        mem.write<std::uint32_t>(g.disc.hero + kHeroGroundAir, p.p1_ground_air);
    }
}

// The Metal Detector's buried bolts (class 605, buried_bolts_update): each tick each pile measures
// the hero's held detector (its tip, else the hero) to itself and keeps the nearest pile and its
// distance in the hero's block (+0x2040, +0x2044), which the held detector digs from; the hero's
// own update starts each tick's search again. The game runs it for Player 1; after that it runs
// once more with Player 2's hero block in place, so his detector finds the piles near him. Not on
// a pile's first tick (its state 0 counts the level's piles in a shared counter that any later
// update clears), and never with a stand-in (it would write Player 2's pile into Player 1's block).
constexpr int kBuriedBolts = 605, kMetalDetector = 27;
constexpr std::uint32_t kMobyUpdate = 0x74, kMobyClass = 0xA6;
constexpr std::uint32_t kHeroDetectorTarget = 0x2040;
bool buried_update(openrac::Mod& mod, int slot, int phase) {
    auto& p = g.p2;
    const auto mem = mod.memory();
    const auto at = p.table + static_cast<std::uint32_t>(slot) * kMobySize;
    if (at + kMobySize > kGameMemory || mem.read<std::int16_t>(at + kMobyClass) != kBuriedBolts) return false;
    static int first_slot = -1;
    const auto state = mem.read<std::uint8_t>(at + kMobyState);
    if (phase == OPENRAC_MOBY_BEFORE) {
        first_slot = state == 0 ? slot : -1;
        return true;
    }
    if (first_slot == slot || state >= 0x80 || mod.play_status().loads != p.loads) return true;
    using Update = void (*)(std::uint32_t);
    const auto update = mod.function_at<Update>(mem.read<std::uint32_t>(at + kMobyUpdate));
    if (!update) return true;
    unlend(mod);
    auto* hero = static_cast<std::uint8_t*>(mem.pointer(g.disc.hero));
    std::swap_ranges(hero, hero + p.hero.size(), p.hero.begin());
    update(at);
    std::swap_ranges(hero, hero + p.hero.size(), p.hero.begin());
    if (!g.place.empty()) {   // tests: the pile his detector would dig
        std::uint32_t target;
        float d;
        std::int32_t held;
        std::memcpy(&target, p.hero.data() + kHeroDetectorTarget, 4);
        std::memcpy(&d, p.hero.data() + kHeroDetectorTarget + 4, 4);
        std::memcpy(&held, p.hero.data() + kSelectedItem, 4);
        static std::uint32_t said = 0;
        if (held == kMetalDetector && target == at && d < 1.0f && said != at) {
            said = at;
            mod.info("player 2's Metal Detector is over buried bolts (slot " + std::to_string(slot) + ")");
        }
    }
    return true;
}

// Rilgar's sea: a water-plane marker (class 982, hero_clip_volume_outputs_update) looks at the
// hero each tick, and while he is in the sea's volume it holds his dive lock (+0x1DE: no diving
// there) and gives the sea's height for him. It looks only at Player 1: its update runs once more
// with Player 2's hero block in place, so his dive is held the same; what it gives the level (in
// the volume, the bobbing height the sharkigator reads) stays Player 1's.
constexpr int kSeaMarker = 982;
constexpr int kRilgar = 5;
constexpr openrac::gaddr kSeaOutputsL05 = 0x0016139Cu;   // hero_inside_clip_volume, hero_clip_volume_bounds
constexpr std::uint32_t kSeaOutputsSize = 0x14;
bool marker_update(openrac::Mod& mod, int slot, int phase) {
    auto& p = g.p2;
    const auto mem = mod.memory();
    const auto at = p.table + static_cast<std::uint32_t>(slot) * kMobySize;
    if (at + kMobySize > kGameMemory || mem.read<std::int16_t>(at + kMobyClass) != kSeaMarker) return false;
    if (phase == OPENRAC_MOBY_BEFORE) return true;
    const auto st = mod.play_status();
    if (st.level != kRilgar || mem.read<std::uint8_t>(at + kMobyState) != 1 || st.loads != p.loads) return true;
    const openrac::gaddr out = mod.relocate_level(kRilgar, kSeaOutputsL05);
    using Update = void (*)(std::uint32_t);
    const auto update = mod.function_at<Update>(mem.read<std::uint32_t>(at + kMobyUpdate));
    if (!update || !out || out + kSeaOutputsSize > kGameMemory) return true;
    unlend(mod);
    std::uint8_t keep[kSeaOutputsSize];
    std::memcpy(keep, mem.pointer(out), kSeaOutputsSize);
    auto* hero = static_cast<std::uint8_t*>(mem.pointer(g.disc.hero));
    std::swap_ranges(hero, hero + p.hero.size(), p.hero.begin());
    update(at);
    std::swap_ranges(hero, hero + p.hero.size(), p.hero.begin());
    const bool in_sea = mem.read<std::int32_t>(out) != 0;
    std::memcpy(mem.pointer(out), keep, kSeaOutputsSize);
    if (!g.place.empty()) {   // tests: as he goes in and out of the sea's volume
        static bool was = false;
        if (in_sea != was) mod.info(std::string("player 2 is ") + (in_sea ? "in" : "out of") + " Rilgar's sea (no diving there)");
        was = in_sea;
    }
    return true;
}

int world_update(void* context, int slot, int phase) {
    auto& p = g.p2;
    auto& mod = *static_cast<openrac::Mod*>(context);
    if (phase == OPENRAC_MOBY_BEFORE && (p.lent_hero || p.lent_ground)) unlend(mod);   // BUG-7: an after that never came
    if (!p.active || slot < 0) return 0;
    if (item_update(mod, slot, phase)) return 0;
    if (use_update(mod, slot, phase)) return 0;
    if (buried_update(mod, slot, phase)) return 0;
    if (marker_update(mod, slot, phase)) return 0;
    if (!g.place.empty() && slot == g.place_slot && g.tick % 30 == 0 && mod.setting<bool>("debug_lift")) {   // tests: BUG-7's lift
        const auto mm = mod.memory();
        const auto at = p.table + static_cast<std::uint32_t>(slot) * kMobySize;
        const auto hm = mm.read<std::uint32_t>(g.disc.hero + 0x2080);
        const float dot = mm.read<float>(at + 0xE0) * mm.read<float>(hm + 0xE0) + mm.read<float>(at + 0xE4) * mm.read<float>(hm + 0xE4) +
                          mm.read<float>(at + 0xE8) * mm.read<float>(hm + 0xE8);
        const float dx = mm.read<float>(g.disc.hero + kHeroPos) - mm.read<float>(at + 0x10);
        const float dy = mm.read<float>(g.disc.hero + kHeroPos + 4) - mm.read<float>(at + 0x14);
        const auto pv = mm.read<std::uint32_t>(at + 0x78);
        char b[320];
        std::snprintf(b, sizeof b, "lift %s: lift +0xE0 %.2f %.2f %.2f hero moby %.2f %.2f %.2f; state %u ground %d +0x30C %u up-dot %.2f xy %.2f dir %.1f volumes %d %d %d",
                      phase == OPENRAC_MOBY_AFTER ? "after" : "before", mm.read<float>(at + 0xE0), mm.read<float>(at + 0xE4), mm.read<float>(at + 0xE8),
                      mm.read<float>(hm + 0xE0), mm.read<float>(hm + 0xE4), mm.read<float>(hm + 0xE8), mm.read<std::uint8_t>(at + 0x20),
                      mm.read<std::uint32_t>(g.disc.hero + 0x2FC) == at, mm.read<std::uint16_t>(g.disc.hero + 0x30C), dot,
                      std::sqrt(dx * dx + dy * dy), pv ? mm.read<float>(pv + 0xAC) : 0.0f,
                      pv ? mm.read<std::int32_t>(pv + 0x118) : 0, pv ? mm.read<std::int32_t>(pv + 0x11C) : 0, pv ? mm.read<std::int32_t>(pv + 0x120) : 0);
        if (mm.read<std::int16_t>(at + 0xA6) != 685) {   // any other lift: where it is, and both heroes
            std::uint32_t p2_ground;
            std::memcpy(&p2_ground, p.hero.data() + kHeroGround, 4);
            std::snprintf(b, sizeof b, "lift %s: class %d state %u at %.2f,%.2f,%.2f; P1 on it %d P2 on it %d P2 at %.2f,%.2f,%.2f",
                          phase == OPENRAC_MOBY_AFTER ? "after" : "before", mm.read<std::int16_t>(at + 0xA6), mm.read<std::uint8_t>(at + 0x20),
                          mm.read<float>(at + 0x10), mm.read<float>(at + 0x14), mm.read<float>(at + 0x18),
                          mm.read<std::uint32_t>(g.disc.hero + kHeroGround) == at, p2_ground == at,
                          p.last_pos.x, p.last_pos.y, p.last_pos.z);
        }
        mod.info(b);
        static bool said_volumes = false;
        if (!said_volumes && pv && mm.read<std::int16_t>(at + 0xA6) == 685) {
            said_volumes = true;
            const auto table = mm.read<std::uint32_t>(mod.relocate(0x160134u));   // the level's cuboids, 0x80 bytes each
            for (const int off : {0x118, 0x11C, 0x120}) {
                const int c = mm.read<std::int32_t>(pv + static_cast<std::uint32_t>(off));
                if (c < 0) continue;
                const auto at2 = table + static_cast<std::uint32_t>(c) * 0x80u + 0x30u;
                std::snprintf(b, sizeof b, "lift volume +0x%X: cuboid %d at %.2f,%.2f,%.2f", off, c, mm.read<float>(at2), mm.read<float>(at2 + 4),
                              mm.read<float>(at2 + 8));
                mod.info(b);
            }
            for (const int off : {0xA0, 0xB8}) {   // its two paths: count, then (x, y, z, t) from +0x10
                const auto path = mm.read<std::uint32_t>(0x1B0F30u + 4u * mm.read<std::uint32_t>(pv + static_cast<std::uint32_t>(off)));
                const int n = mm.read<std::int32_t>(path);
                std::string s = "lift path +0x" + std::to_string(off) + " (" + std::to_string(n) + "):";
                for (int i = 0; i < n && i < 24; ++i) {
                    const auto q = path + 0x10u + 16u * static_cast<std::uint32_t>(i);
                    std::snprintf(b, sizeof b, " %.1f,%.1f,%.1f@%.2f", mm.read<float>(q), mm.read<float>(q + 4), mm.read<float>(q + 8), mm.read<float>(q + 12));
                    s += b;
                }
                mod.info(s);
            }
            std::snprintf(b, sizeof b, "lift rows: %.2f %.2f %.2f | %.2f %.2f %.2f | %.2f %.2f %.2f; rot %.2f %.2f %.2f",
                          mm.read<float>(at + 0xC0), mm.read<float>(at + 0xC4), mm.read<float>(at + 0xC8), mm.read<float>(at + 0xD0),
                          mm.read<float>(at + 0xD4), mm.read<float>(at + 0xD8), mm.read<float>(at + 0xE0), mm.read<float>(at + 0xE4),
                          mm.read<float>(at + 0xE8), mm.read<float>(at + 0x40), mm.read<float>(at + 0x44), mm.read<float>(at + 0x48));
            mod.info(b);
        }
    }
    if (!views::s.want || (views::s.perf & views::kPerfNoStandIn)) return 0;
    if (phase == OPENRAC_MOBY_AFTER) {
        if (p.target_slot != slot) return 0;
        p.target_slot = -1;
        openrac_stand_in result{};
        const bool read = mod.hero_stand_in_read(result);
        // BUG-13: a Trespasser pad whose puzzle he started (its state 2, then 3 as the gate opens)
        // stays his until it is at rest again: in the puzzle he stands on no moby. BUG-18: so does
        // a bolt crank he turns (its state 3; its update lets go of a hero not in the crank state).
        if (p.lent_hero && (p.target_class == kTrespasserPad || p.target_class == kBoltCrank)) {
            const auto state = mod.memory().read<std::uint8_t>(p.table + static_cast<std::uint32_t>(slot) * kMobySize + kMobyState);
            const bool pad = p.target_class == kTrespasserPad;
            const bool busy = pad ? state == 2 || state == 3 : state == 3;
            if (busy != (p.use_slot == slot) && !g.place.empty())
                mod.info(std::string(pad ? "player 2's Trespasser puzzle " : "player 2's bolt crank ") + (busy ? "starts" : "ends") +
                         " (slot " + std::to_string(slot) + " state " + std::to_string(state) + ")");
            if (busy && pad && p.use_slot != slot && !g.place.empty()) {   // tests: the lock's rings and markers (pvars +0x20 on)
                const auto mm = mod.memory();
                const auto pv = mm.read<std::uint32_t>(p.table + static_cast<std::uint32_t>(slot) * kMobySize + kMobyPvars);
                if (pv >= 0x100000u && pv + 0xE0 <= kGameMemory) {
                    std::string line = "player 2's lock:";
                    for (int r = 0; r < 4; ++r) {
                        line += r ? " |" : "";
                        for (int k = 0; k < 12; ++k) line += " " + std::to_string(mm.read<std::int32_t>(pv + 0x20 + 0x30 * static_cast<std::uint32_t>(r) + 4 * static_cast<std::uint32_t>(k)));
                    }
                    mod.info(line);
                }
            }
            p.use_slot = busy ? slot : -1;
            if (!pad && !g.place.empty()) {   // tests: how far it is turned (pvars +0x00, 0 to 1)
                const auto mm = mod.memory();
                const auto pv = mm.read<std::uint32_t>(p.table + static_cast<std::uint32_t>(slot) * kMobySize + kMobyPvars);
                static int was = -1;
                const int now = pv >= 0x100000u && pv + 4 <= kGameMemory ? static_cast<int>(mm.read<float>(pv) * 10.0f) : -1;
                if (busy && now != was) mod.info("player 2's bolt crank turned " + std::to_string(now * 10) + "%");
                was = now;
            }
            if (pad && busy && !g.place.empty()) {   // tests: the rings he turns (pvars +0x14..+0x1C, +0xE0)
                const auto mm = mod.memory();
                const auto pv = mm.read<std::uint32_t>(p.table + static_cast<std::uint32_t>(slot) * kMobySize + kMobyPvars);
                static std::string was;
                if (pv >= 0x100000u && pv + 0xE4 <= kGameMemory) {
                    const std::string now = "player 2's puzzle rings " + std::to_string(mm.read<std::int32_t>(pv + 0x14)) + " " +
                                            std::to_string(mm.read<std::int32_t>(pv + 0x18)) + " " + std::to_string(mm.read<std::int32_t>(pv + 0x1C)) +
                                            ", turning ring " + std::to_string(mm.read<std::int32_t>(pv + 0xE0));
                    if (now != was) mod.info(now);
                    was = now;
                }
            }
        }
        unlend(mod);   // BUG-7: Player 1's hero, or his ground moby, back
        if (!read) return 0;
        auto& hp = p.hero[kHeroHealth];
        if (p.target_class == logic::kNanotech) {
            if (result.health > hp) {
                hp = static_cast<std::uint8_t>(std::min(result.health, static_cast<int>(g.best_health)));
                mod.info("P2 healed to " + std::to_string(hp));
            }
            return 0;
        }
        if (logic::shared_bolt(p.target_class) || logic::ammo_pickup(p.target_class) || p.target_class == logic::kGoldBolt) {
            // What it changed: the bolts, an item's ammo (a log in tests, the first few times).
            if (!g.place.empty()) {
                const int bolts = mod.bolts();
                std::string what;
                if (bolts != p.pick_bolts) what += " bolts " + std::to_string(p.pick_bolts) + " -> " + std::to_string(bolts);
                for (int i = 0; i < 64; ++i) {
                    const auto a = mod.memory().read<std::int32_t>(g.disc.ammo + 4 * static_cast<std::uint32_t>(i));
                    if (a != p.pick_ammo[i]) what += " item " + std::to_string(i) + " ammo " + std::to_string(p.pick_ammo[i]) + " -> " + std::to_string(a);
                }
                static int said = 0;
                if (!what.empty() && (said++ < 12 || p.target_class == logic::kGoldBolt))
                    mod.info("P2 picked up class " + std::to_string(p.target_class) + ":" + what);
            }
            return 0;
        }
        if (result.flags & OPENRAC_STAND_IN_KILLED) {
            mod.info("P2 killed by class " + std::to_string(p.target_class) + " (stand-in health " +
                     std::to_string(result.health) + ", his " + std::to_string(hp) + ")");
            hp = 0;
        }
        else if (result.health < hp && !p.invulnerable) {
            --hp;
            p.invulnerable = 60;
            mod.info("P2 hit by enemy, health " + std::to_string(hp));
        }
        return 0;
    }
    if (!p.hero[kHeroHealth]) return 0;
    const auto mem = mod.memory();
    const auto addr = p.table + static_cast<std::uint32_t>(slot) * kMobySize;
    // Confirm the slot still belongs to the same level before reading it.
    if (mod.moby_slot_of(addr) != slot) return 0;
    const int id = mem.read<std::int16_t>(addr + 0xA6);  // PAL Moby.oclass
    const bool enemy = logic::targets_players(id);
    // BUG-7: the rest of the world near him (doors, buttons, lifts, collapsing floors, triggers)
    // looks only at the hero, Player 1: nearer Player 2, within kWorldReach of him, it sees him.
    const bool pickup = logic::pickup_for_second(id, p.hero[kHeroHealth], g.best_health);
    std::uint32_t p2_ground;
    std::memcpy(&p2_ground, p.hero.data() + kHeroGround, sizeof p2_ground);
    // A lift Player 1 rides and Player 2 doesn't is Player 1's, however near Player 2 stands.
    const bool p1_rides = mem.read<std::uint32_t>(g.disc.hero + kHeroGround) == addr && p2_ground != addr;
    const bool world = !enemy && !pickup && !logic::first_only(id) && addr != p.moby && !p1_rides &&
                       logic::dot(mem.read<logic::Vec3>(addr + kMobyPos) - p.last_pos,
                                  mem.read<logic::Vec3>(addr + kMobyPos) - p.last_pos) <= kWorldReach * kWorldReach;
    if (!enemy && !pickup && !world) return 0;
    const auto status = mod.play_status();
    if (status.phase != OPENRAC_PLAY_PLAYING || status.loads != p.loads) return 0;
    const auto a = mem.read<logic::Vec3>(g.disc.hero + kHeroPos);
    const auto b = p.last_pos;
    const auto position = mem.read<logic::Vec3>(addr + kMobyPos);
    if (!logic::nearer_second(position, a, b)) return 0;
    // The game's nanotech orb can remain at the figure's feet indefinitely
    // when P1 is full. Consume it once on contact, only if deletion succeeds.
    if (id == logic::kNanotech && logic::dot(position - b, position - b) <= 1.0f && mod.moby_kill(slot)) {
        ++p.hero[kHeroHealth];
        mod.info("P2 healed to " + std::to_string(p.hero[kHeroHealth]));
        return 1;
    }
    // BUG-13: the Trespasser's pad he stands on, or whose puzzle he is in, gets his whole state
    // without the port's stand-in: under one the port leaves out the camera script the pad starts
    // (camera_script.c: a stand-in's script is only noted), and it moves his camera here. BUG-18:
    // so does a bolt crank within its reach (it reads the hero's place, his held Wrench and Square
    // on the one controller, and puts the hero in the crank state with a camera script).
    if (world && (id == kTrespasserPad || id == kBoltCrank) && !(views::s.perf & views::kPerfNoHeroLend)) {
        std::uint32_t ground;
        std::memcpy(&ground, p.hero.data() + kHeroGround, sizeof ground);
        logic::Vec3 his;
        std::memcpy(&his, p.hero.data() + kHeroPos, sizeof his);
        const float dx = position.x - his.x, dy = position.y - his.y;
        const bool reach = id == kTrespasserPad ? ground == addr : dx * dx + dy * dy < kCrankReach * kCrankReach;
        if (reach || p.use_slot == slot) {
            unlend(mod);
            lend_exchange(mod);
            mem.write<std::uint32_t>(g.disc.hero + kHeroMoby, p.moby);
            p.lent_hero = true;
            p.target_slot = slot;
            p.target_class = id;
            if (!g.place.empty()) {
                static int said = -1;
                if (said != slot) mod.info((id == kTrespasserPad ? "P2 stands on class " : "P2 at class ") + std::to_string(id) + " slot " + std::to_string(slot) + " (his whole state, no stand-in)");
                said = slot;
            }
            return 0;
        }
    }
    openrac_stand_in as{};
    std::memcpy(as.position, p.hero.data() + kHeroPos, sizeof as.position);
    std::memcpy(&as.state, p.hero.data() + kHeroState, sizeof as.state);
    as.health = p.hero[kHeroHealth];
    if (mod.hero_stand_in_as(as, p.figure)) {
        p.target_slot = slot;
        p.target_class = id;
        if (!g.place.empty()) {   // tests: what his pickups change
            p.pick_bolts = mod.bolts();
            for (int i = 0; i < 64; ++i) p.pick_ammo[i] = mem.read<std::int32_t>(g.disc.ammo + 4 * static_cast<std::uint32_t>(i));
        }
        if (enemy && !p.targeted) {
            p.targeted = true;
            mod.info("P2 targeted by class " + std::to_string(id));
        }
        if (world) {
            // BUG-7: a lift or a platform moves for the hero standing on it: his ground moby (+0x2FC)
            // is it and +0x30C is 0 (Oltanis's elevator, class 685). For this update they are
            // Player 2's, from his own update; Player 1's go back after it.
            // The moby he stands on (a lift, a shuttle, a switch) reads more of the hero (+0x30E,
            // +0x964, his mode +0x208C, his up): for its update the whole hero is Player 2's.
            const auto mem2 = mod.memory();
            unlend(mod);   // the last one's after never came: Player 1's back first
            std::uint32_t ground;
            std::memcpy(&ground, p.hero.data() + kHeroGround, sizeof ground);
            if ((ground == addr || p.use_slot == slot) && !(views::s.perf & views::kPerfNoHeroLend)) {
                lend_exchange(mod);
                mem2.write<std::uint32_t>(g.disc.hero + kHeroMoby, p.moby);
                p.lent_hero = true;
            } else {
                p.p1_ground = mem2.read<std::uint32_t>(g.disc.hero + kHeroGround);
                p.p1_ground_air = mem2.read<std::uint32_t>(g.disc.hero + kHeroGroundAir);
                std::uint32_t air;
                std::memcpy(&air, p.hero.data() + kHeroGroundAir, sizeof air);
                mem2.write<std::uint32_t>(g.disc.hero + kHeroGround, ground);
                mem2.write<std::uint32_t>(g.disc.hero + kHeroGroundAir, air);
                p.lent_ground = true;
            }
            if (!g.place.empty() && ground == addr) {
                static int said_ground = -1;
                if (said_ground != slot) mod.info("P2 stands on class " + std::to_string(id) + " slot " + std::to_string(slot));
                said_ground = slot;
            }
        }
        if (world && !g.place.empty() && g.place_slot == slot) {   // tests: the thing he was put beside sees him
            static int said_slot = -1;
            if (said_slot != slot) mod.info("P2 stands in for the hero at class " + std::to_string(id) + " slot " + std::to_string(slot));
            said_slot = slot;
        }
    }
    return 0;
}

// The development demo: controller 2 walks in a square, jumps and swings the wrench.
void demo_pad(std::uint8_t* r, int size) {
    if (size < 6) return;
    if (g.p2.ticks < 100) return;   // stands still at first
    const std::uint32_t t = g.tick % 360;
    std::uint16_t held = 0;   // a set bit is a held button here; the report has it clear
    std::uint8_t lx = 128, ly = 128;
    if (t < 60) ly = 0;                         // forward
    else if (t < 120) lx = 255;                 // right
    else if (t < 180) ly = 255;                 // back
    else if (t < 240) lx = 0;                   // left
    if (t >= 250 && t < 262) held |= 1u << 14;  // Cross: jump
    if (t >= 300 && t < 308) held |= 1u << 15;  // Square: wrench
    const std::uint16_t word = static_cast<std::uint16_t>(~held);
    r[0] = static_cast<std::uint8_t>(word & 0xFF);
    r[1] = static_cast<std::uint8_t>(word >> 8);
    r[4] = lx;
    r[5] = ly;
    if (size >= 4 && t >= 320 && t < 350) r[2] = 255;   // right stick right: turns his camera
}

// US-27/32, Player 2's weapon wheel, the game's own. The game opens, runs (Hud_QuickSelect_Update)
// and draws (Hud_QuickSelect_Draw) its quick select while controller 1's report holds Triangle, and
// lets it fade out after (the selector's +0x70 counts down to 0, then the highlighted item is taken).
// While controller 2 holds Triangle and controller 1 does not, the mod adds Triangle to controller
// 1's report (on_pad) and the wheel is his until it has faded out: its update runs with his hero,
// pad struct and aux swapped in (his stick picks, the pick goes into his selection, hero +0x2310)
// and its draw with his hero (his item's name). The overlay shows it in his half (views::shared_2d).
constexpr std::uint32_t kSelectorOpen = 0x70;
constexpr std::uint32_t kSelectorSlot = 0x74;   // the highlighted slot, -1 none (probe)
// BUG-5: the port's late camera latch (responsive controls) turns the picture's camera, in the
// frames between ticks, by controller 1's right stick as it is just before each frame, ahead of the
// game's tick. Player 2's view is placed relative to that camera (openrac_view), so it turned with
// Player 1's stick. The latch turns nothing while the follow camera's lock flag (its data, the
// camera moby's +0x70, +0x1B8 bit 0: a camera volume's lock) is set (the port's
// rac1/host/camera_latch.c), so while the split is on the mod sets it after each tick, where only
// the frames read it, and clears it before the next tick's game code: the game's own turn is as
// it was, the picture shows it at the tick as without the option.

void unlock_latch(openrac::Mod& mod) {
    if (!g.latch_locked) return;
    const auto mem = mod.memory();
    if (mod.play_status().loads == g.camera_loads)
        mem.write<std::uint32_t>(g.latch_locked + kCameraLock, mem.read<std::uint32_t>(g.latch_locked + kCameraLock) & ~1u);
    g.latch_locked = 0;
}

void lock_latch(openrac::Mod& mod) {
    if (g.latch_locked || !g.camera_data || !g.p2.active || !views::s.want) return;
    const auto st = mod.play_status();
    if (st.loads != g.camera_loads || st.phase != OPENRAC_PLAY_PLAYING) return;
    const auto mem = mod.memory();
    const std::uint32_t flags = mem.read<std::uint32_t>(g.camera_data + kCameraLock);
    if (flags & 1) return;   // a camera volume's lock: the game's own
    mem.write<std::uint32_t>(g.camera_data + kCameraLock, flags | 1);
    g.latch_locked = g.camera_data;
    static bool said = false;
    if (!said) mod.info("split screen: the picture's camera turns at the ticks (the port's camera latch is held)");
    said = true;
}

// BUG-4: controller 2's Triangle, given to controller 1's report to open the game's wheel for him,
// reaches controller 1's pad struct too, and Player 1's hero update reads its taps there: a double
// tap of Player 2's switched Player 1's weapon to the last one too. For Player 1's update, the
// pad struct's Triangle bit (0x10) is taken out of its held / pressed / released words (+0x1A0 to
// +0x1CC) and its tap records (+0x200 to +0x24C, the first tap +0x214, the second +0x23C, kept 30
// ticks: probe 2026-12-14), while that Triangle was controller 2's and not controller 1's own.
constexpr std::uint32_t kTriangleMemory = 45;   // ticks: longer than the tap records last

struct HideTriangle {
    std::uint8_t* pad = nullptr;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> kept;
    explicit HideTriangle(openrac::Mod& mod) {
        if (!g.p2.active || !g.tri_given || g.tick - g.tri_given > kTriangleMemory ||
            (g.tri_p1 && g.tick - g.tri_p1 <= kTriangleMemory))
            return;
        pad = static_cast<std::uint8_t*>(mod.memory().pointer(g.disc.pad));
        auto hide = [&](std::uint32_t from, std::uint32_t to, bool small_only) {
            for (std::uint32_t o = from; o < to && o + 4 <= g.disc.pad_size; o += 4) {
                std::uint32_t v;
                std::memcpy(&v, pad + o, 4);
                if (!(v & kPadTriangle) || (small_only && v > 0xFFFF)) continue;   // not a button mask
                kept.push_back({o, v});
                v &= ~kPadTriangle;
                std::memcpy(pad + o, &v, 4);
            }
        };
        for (std::uint32_t group = kPadButtons; group < kPadButtonsEnd; group += 0x10)
            hide(group + kPadReleased, group + kPadReleased + 4, false);   // the held words open the wheel: kept
        hide(kPadTaps, kPadTapsEnd, true);
    }
    ~HideTriangle() {
        for (const auto& [o, v] : kept) std::memcpy(pad + o, &v, 4);
    }
};

// BUG-3: Player 2's own ammo panel. The game's HUD is 13 element slots of 0x90 bytes (PAL
// 0x199C60, the port's rac1/host/hud.c), drawn each frame by their callback (+0x18); the weapon's
// ammo panel (draw_weapon_ammo_hud_panel, level 0's 0x23B140) holds its icon (+0x00, 0xEA60 + the
// item id), its most ammo (+0x08), a pointer to its ammo (+0x0C, the ammo table's word), the same
// three again at +0x20 (seen alike), its width (+0x58: 32 + 14 a digit of the most), its queue
// handle (+0x64) and the ammo it shows (+0x74, +0x78); an empty slot's icon is 0xFFFF (probe,
// 2026-12-14). Player 1's panel is copied each tick into a free slot with Player 2's weapon in
// it, under a handle of the mod's that the port moves down (rac1_ammo_panel_offset: the panel
// draws at a fixed y) into the 2D picture's bottom left, which the overlay shows in his half's
// HUD strip in place of Player 1's panel (views::hud) and leaves out of the shared 2D.
constexpr openrac::gaddr kAmmoMax = 0x001C47BEu;   // int16, every 0x18 by item id (Novalis's address, level 1's program; seen in game)
constexpr openrac::gaddr kHudSlots = 0x00199C60u, kPanelDraw = 0x0023B140u;   // the panel's draw: level 0's program
constexpr int kHudSlotCount = 13;
constexpr std::uint32_t kHudSlotSize = 0x90, kPanelIcon = 0x00;
constexpr std::uint32_t kIconBase = 0xEA60u, kEmptyIcon = 0xFFFFu;
constexpr std::int32_t kP2PanelDown = 315;   // HUD units: 360 rows of the 2D picture's 480 (measured)

// BUG-12: the panel is the game's own, made by the game's call for Player 1's
// (update_weapon_hud_state: queue_animation_update(0x10 | slot, 60000 + item, its init, update and
// draw, the item's ammo word, its most)) in a slot of its own, so it needs nothing of Player 1's
// (before, a copy of his panel: none while he held the Wrench). The game's update opens it, keeps
// its count and fades it as it does his; set_animation_parameter(handle, 0) closes it.
using QueueHud = std::int32_t (*)(std::int32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t);
using SetHudParam = void (*)(std::int32_t, std::int32_t);
constexpr openrac::gaddr kPanelInit = 0x0023B0F8u, kPanelUpdate = 0x0023D750u;   // level 0's program
constexpr std::uint32_t kSlotX = 0x50, kSlotY = 0x54, kSlotFlags = 0x60;
constexpr std::int32_t kPanelX = 0x14, kPanelY = 0x0F, kPanelAnchor = 5;
constexpr std::uint32_t kAmmoMaxAt = 0x0E, kUsesAmmoAt = 0x08;   // in an item's row of the table kAmmoMax is in
constexpr int kPanelCloses = 60;   // ticks a panel is still in the picture after it was told to close

void panel_free(openrac::Mod& mod) {
    if (g.panel_slot < 0) return;
    if (mod.play_status().loads == g.panel_loads) {   // the game's remove_hud_item
        static const auto queue = mod.function<QueueHud>("func_001FFB38");
        if (queue) queue(g.panel_slot, 0xFFFF, 0, 0, 0, 0, 0);
    }
    if (g.panel_offset_loads == mod.play_status().loads && g.panel_handle >= 0)
        mod.rac1_ammo_panel_offset(g.panel_handle, 0, 0);   // as the SDK asks
    g.panel_offset_loads = ~0u;
    g.panel_handle = -1;
    g.panel_item = g.panel_said = 0;
    g.panel_slot = -1;
    views::s.p2_panel = false;
    views::s.panel_ticks = 0;
}

void p2_panel(openrac::Mod& mod) {
    const auto st = mod.play_status();
    if (!g.p2.active || !views::s.want || st.phase != OPENRAC_PLAY_PLAYING || st.loads != g.p2.loads) return panel_free(mod);
    if (g.panel_slot >= 0 && st.loads != g.panel_loads) { g.panel_slot = -1; g.panel_handle = -1; g.panel_item = 0; }
    static const auto queue = mod.function<QueueHud>("func_001FFB38");          // queue_animation_update
    static const auto close = mod.function<SetHudParam>("func_001FFDA0");       // set_animation_parameter
    if (!queue || !close) return;
    const auto mem = mod.memory();
    const openrac::gaddr slots = mod.relocate(kHudSlots);
    auto slot_at = [&](int i) { return slots + static_cast<std::uint32_t>(i) * kHudSlotSize; };
    // BUG-24: the game's own rule for Player 1's panel (update_weapon_hud_state, level 0's 0x23B750):
    // what is in his hands now, if the item table says it takes ammo, while he is himself (not in a
    // disguise). Not his selected weapon: with the Wrench out the game shows none.
    std::int32_t item;
    std::memcpy(&item, g.p2.hero.data() + kItemInHand, sizeof item);
    const openrac::gaddr most_at = mod.relocate_level(1, kAmmoMax);
    const openrac::gaddr row = most_at + 0x18 * static_cast<std::uint32_t>(item);
    const bool known = item > 0 && item < 64 && most_at;
    const int most = known ? mem.read<std::int16_t>(row) : 0;
    const bool shows = known && mem.read<std::int16_t>(row - kAmmoMaxAt + kUsesAmmoAt) != 0 && !g.p2.hero[kHeroForm];
    views::s.p2_panel = true;   // the game draws it, whether it is open now or not
    if (views::s.panel_ticks > 0) --views::s.panel_ticks;
    if (!shows) {   // his panel closes as the game closes Player 1's
        if (g.panel_slot >= 0 && g.panel_item != 0) {
            close(g.panel_handle, 0);
            g.panel_item = g.panel_said = 0;
            views::s.panel_ticks = kPanelCloses;
            if (!g.place.empty()) mod.info("player 2's ammo panel closes: he holds item " + std::to_string(item));
        }
        return;
    }
    // A slot closed for a while may have gone to another of the game's elements: then another one.
    // (A slot's +0x20 is the element it was asked for: 0xFFFF empty, 60000 + an item a panel.)
    if (g.panel_slot >= 0 && g.panel_item == 0) {
        const auto was = mem.read<std::uint32_t>(slot_at(g.panel_slot) + 0x20);
        if (was != kEmptyIcon && (was < kIconBase || was >= kIconBase + 64)) { g.panel_slot = -1; g.panel_handle = -1; }
    }
    if (g.panel_slot < 0) {
        for (int i = kHudSlotCount - 2; i > 0 && g.panel_slot < 0; --i)   // the last slot is the game's own (seen in use)
            if (mem.read<std::uint32_t>(slot_at(i) + kPanelIcon) == kEmptyIcon) g.panel_slot = i;
        if (g.panel_slot < 0) { views::s.p2_panel = false; return; }
        g.panel_loads = st.loads;
        mod.info("player 2's ammo panel in HUD slot " + std::to_string(g.panel_slot));
    }
    const std::int32_t handle = queue(0x10 | g.panel_slot, static_cast<std::int32_t>(kIconBase) + item,
                                      static_cast<std::int32_t>(mod.relocate_level(0, kPanelInit)),
                                      static_cast<std::int32_t>(mod.relocate_level(0, kPanelUpdate)),
                                      static_cast<std::int32_t>(mod.relocate_level(0, kPanelDraw)),
                                      static_cast<std::int32_t>(g.disc.ammo + 4 * static_cast<std::uint32_t>(item)), most);
    g.panel_item = item;
    // The game places each slot by its number (load_animation_definition): his where Player 1's is,
    // slot 0's place (x, y and anchor flags; seen 2026-12-15), which the port then moves down.
    for (auto [at, v] : {std::pair{kSlotX, kPanelX}, std::pair{kSlotY, kPanelY}, std::pair{kSlotFlags, kPanelAnchor}})
        mem.write<std::int32_t>(slot_at(g.panel_slot) + at, v);
    if (handle != g.panel_handle || g.panel_offset_loads != st.loads) {
        if (g.panel_handle >= 0 && g.panel_handle != handle && g.panel_offset_loads == st.loads) mod.rac1_ammo_panel_offset(g.panel_handle, 0, 0);
        const int r = mod.rac1_ammo_panel_offset(handle, 0, kP2PanelDown);
        if (r != OPENRAC_HOOK_OK) mod.info("player 2's ammo panel: the port refused its offset (" + std::to_string(r) + ")");
        g.panel_handle = handle;
        g.panel_offset_loads = st.loads;
    }
    views::s.panel_ticks = kPanelCloses;
    // Tests: once it is open (its count +0x70 up), what it shows (+0x74) of what (+0x08).
    const std::uint8_t open = mem.read<std::uint8_t>(slot_at(g.panel_slot) + 0x70);
    const std::int32_t said = item * 64 + mod.memory().read<std::int32_t>(g.disc.hero + kSelectedItem);
    if (open && said != g.panel_said) {
        g.panel_said = said;
        mod.info("player 2's ammo panel shows item " + std::to_string(item) + ": " +
                 std::to_string(mem.read<std::int32_t>(slot_at(g.panel_slot) + 0x74)) + " of " +
                 std::to_string(mem.read<std::int32_t>(slot_at(g.panel_slot) + 0x08)) + ", P1 holds item " +
                 std::to_string(mod.memory().read<std::int32_t>(g.disc.hero + kSelectedItem)));
    }
}

// US-34: a fallen player comes back beside the other after five seconds. While Player 2 is up,
// Player 1's death is held (hero_revive's OPENRAC_REVIVE_HOLD: he stays down where he fell, no
// checkpoint, no level made again); while Player 2 is away or down it is the game's own. Player
// 2 at no health is out of his update, hidden, and not a stand-in (stand_in skips him), then
// joins beside Player 1 again. Both down at once: the game's death (OPENRAC_REVIVE_RESPAWN).
constexpr int kDownTicks = 300;
constexpr int kNoticeTicks = 180;   // BUG-20: a notice of a moment (Player 2 left), 3 seconds
// BUG-8, PAL: each level's view context (UpdateViewContext's block; the port's game_state.cpp
// kRac1PalLevels), +0xB4 the vertical tangent the port draws the game's view with.
constexpr std::uint32_t kViewContext[19] = {0x16CB40, 0x16CF40, 0x16D0C0, 0x16CBC0, 0x16CC40, 0x16CF40, 0x16D2C0,
    0x16CB40, 0x16D2C0, 0x16CC40, 0x16CF40, 0x16D4C0, 0x16CF40, 0x16CDC0, 0x16D240, 0x16D0C0, 0x16CEC0, 0x16D3C0, 0x16D4C0};
constexpr std::uint32_t kViewTanVertical = 0xB4;
constexpr std::int32_t kStateDying = 0x3D;   // a death on his feet, the one the port's hold keeps

void p1_revive_mode(openrac::Mod& mod) {
    const auto st = mod.play_status();
    const bool p2_up = g.p2.active && g.p2.hero[kHeroHealth] && st.phase == OPENRAC_PLAY_PLAYING;
    const std::uint32_t want = p2_up || g.fallen[0] ? OPENRAC_REVIVE_HOLD : OPENRAC_REVIVE_LET_GO;
    if (want == g.p1_revive && st.loads == g.p1_revive_loads) return;
    if (!mod.hero_revive(nullptr, want)) return;
    if (!g.place.empty() || want != g.p1_revive)
        mod.info(want == OPENRAC_REVIVE_HOLD ? "player 1's death is held while player 2 is up" : "player 1's death is the game's own");
    g.p1_revive = want;
    g.p1_revive_loads = st.loads;
}

// The place beside Player 2 Player 1 goes to (his last place, looking the way his camera does).
void place_beside_p2(openrac::Mod& mod) {
    const float at[3] = {g.p2.last_pos.x, g.p2.last_pos.y, g.p2.last_pos.z};
    mod.hero_place(at, g.p2.cam.yaw, OPENRAC_PLACE_BESIDE | OPENRAC_PLACE_GROUND | OPENRAC_PLACE_INVULNERABLE);
}

// US-34: Player 1 falling with no level below him for 15 units (a pit, the sky's edge), as Player
// 2's fall check: out of play while Player 2 is up, before the game's own fall death.
// Tests only (debug_magnet, BUG-6): 1 scans the level's ground around Player 1 once for its
// surface types; every 30 ticks it logs both heroes' magnet flag (+0x308) and gravity mode.
// BUG-6 (the ground update, e.g. Novalis's 0x22D340): on surface 2 (magnetic) it sets +0x12E7, and
// +0x308 only while +0x20A4 is 0 and the moby at +0x10E0 is the worn Magneboots (class 0xAD).
constexpr std::uint32_t kHeroWornBoots = 0x2314;   // the boots item worn (28 Magneboots), which makes the moby
constexpr std::uint32_t kHeroBoots = 0x10E0, kHeroOnMagnetic = 0x12E7, kHeroMagnetLock = 0x20A4;
constexpr std::int16_t kWornMagneboots = 0xAD;
void magnet_probe(openrac::Mod& mod) {
    const auto mem = mod.memory();
    if (g.magnet_probe >= 3 && g.phase == OPENRAC_PLAY_PLAYING) {   // 3, 4: wear the Magneboots (as when found)
        mem.write<std::int32_t>(g.disc.hero + kHeroWornBoots, 28);
        mod.info("magnet probe: player 1 wears the Magneboots");
        g.magnet_probe -= 2;
    }
    if (g.magnet_probe == 1 && g.phase == OPENRAC_PLAY_PLAYING && g.p2.active && g.p2.ticks > 30) {
        g.magnet_probe = 2;
        const auto at = mem.read<logic::Vec3>(g.disc.hero + kHeroPos);
        std::map<int, std::pair<int, std::string>> kinds;
        for (int i = -120; i <= 120; ++i)
            for (int j = -120; j <= 120; ++j) {
                const float from[3] = {at.x + i * 3.0f, at.y + j * 3.0f, at.z + 60.0f};
                const float to[3] = {from[0], from[1], at.z - 80.0f};
                openrac_line_hit hit{};
                hit.size = sizeof hit;
                if (!mod.collision_line(from, to, hit, OPENRAC_LINE_LEVEL) || !hit.hit) continue;
                auto& k = kinds[hit.surface & 0x1F];
                if (k.first++ < 4) {
                    char b[120];
                    std::snprintf(b, sizeof b, " (%.1f %.1f %.1f n %.2f %.2f %.2f)", hit.point[0], hit.point[1], hit.point[2],
                                  hit.normal[0], hit.normal[1], hit.normal[2]);
                    k.second += b;
                }
            }
        for (const auto& [kind, k] : kinds)
            mod.info("magnet probe: surface " + std::to_string(kind) + " x" + std::to_string(k.first) + k.second);
        // Tests (BUG-17): the nearest spots with no level for 150 units below them (a pit, the
        // world's edge), to walk or jump into.
        std::vector<std::pair<float, logic::Vec3>> voids;
        for (int i = -60; i <= 60; ++i)
            for (int j = -60; j <= 60; ++j) {
                const float from[3] = {at.x + i * 2.0f, at.y + j * 2.0f, at.z + 2.0f};
                const float to[3] = {from[0], from[1], at.z - 150.0f};
                openrac_line_hit hit{};
                hit.size = sizeof hit;
                if (mod.collision_line(from, to, hit, OPENRAC_LINE_LEVEL) && !hit.hit)
                    voids.push_back({static_cast<float>(i * i + j * j), {from[0], from[1], at.z}});
            }
        std::sort(voids.begin(), voids.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        for (std::size_t i = 0; i < voids.size() && i < 4; ++i)
            mod.info("magnet probe: no level below " + vec(&voids[i].second.x) + ", " + std::to_string(std::sqrt(voids[i].first) * 2.0f) + " from player 1");
    }
    if (g.tick % 15) return;
    const auto p1_at = mem.read<logic::Vec3>(g.disc.hero + kHeroPos);
    std::string line = "magnet probe tick " + std::to_string(g.tick) + ": P1 magnet " +
        std::to_string(mem.read<std::uint8_t>(g.disc.hero + kHeroMagnet)) + " gravity " +
        std::to_string(mem.read<std::uint8_t>(g.disc.hero + kHeroGravity)) + " state " +
        std::to_string(mem.read<std::int32_t>(g.disc.hero + kHeroState)) + " at " + vec(&p1_at.x);
    auto boots = [&](const std::uint8_t* hero) {
        std::uint32_t m;
        std::memcpy(&m, hero + kHeroBoots, 4);
        return " boots " + std::to_string(m) + " class " + std::to_string(m ? mem.read<std::int16_t>(m + 0xA6) : -1) +
               " on magnetic " + std::to_string(hero[kHeroOnMagnetic]) + " lock " + std::to_string(hero[kHeroMagnetLock]);
    };
    line += boots(static_cast<const std::uint8_t*>(mem.pointer(g.disc.hero)));
    if (g.p2.active)
        line += boots(g.p2.hero.data()) + "; P2 magnet " + std::to_string(g.p2.hero[kHeroMagnet]) + " gravity " + std::to_string(g.p2.hero[kHeroGravity]) +
                " state " + std::to_string(*reinterpret_cast<const std::int32_t*>(g.p2.hero.data() + kHeroState)) + " at " + vec(&g.p2.last_pos.x);
    mod.info(line);
}

// US-34: Player 1 out of play beside Player 2 for 5 seconds, hidden, his controller and the hits
// on him held back, before the game's own death of the kind that remakes the level.
void p1_out(openrac::Mod& mod, const char* why) {
    g.fallen[0] = kDownTicks;
    g.p1_fell = true;
    place_beside_p2(mod);   // out of the pit or the water now; hidden until he is back
    g.p1_slot = mod.moby_slot_of(mod.memory().read<std::uint32_t>(g.disc.hero + kHeroMoby));
    const bool hidden = g.p1_slot >= 0 && mod.moby_hide(g.p1_slot, true);
    mod.info(std::string("player 1 ") + why + ": back beside player 2 in 5 seconds" + (hidden ? "" : " (not hidden)"));
    down_notice(mod, "Player 1 is down", kDownTicks);
}

void p1_fall_check(openrac::Mod& mod, int p1_health) {
    if (g.tick % 10 || p1_health <= 0) return;
    float at[3];
    std::memcpy(at, mod.memory().pointer(g.disc.hero + kHeroPos), sizeof at);
    const auto mem = mod.memory();
    if (g.p1_fall_z - at[2] <= 1.0f || mem.read<std::uint8_t>(g.disc.hero + kHeroGravity) ||
        mem.read<std::uint8_t>(g.disc.hero + kHeroMagnet)) {   // BUG-6: not a fall in a magnet walk
        g.p1_fall_top = g.p1_fall_z = at[2];
        return;
    }
    g.p1_fall_z = at[2];
    if (g.fallen[0] || !g.p2.active || !g.p2.hero[kHeroHealth] || g.p1_fall_top - at[2] <= logic::kFallDrop) return;
    const float from[] = {at[0], at[1], at[2] + 0.5f}, to[] = {at[0], at[1], at[2] - 150.0f};
    openrac_line_hit hit{};
    if (!mod.collision_line(from, to, hit, OPENRAC_LINE_LEVEL) || !logic::fell_out(g.p1_fall_top, at[2], hit.hit != 0)) return;
    p1_out(mod, "fell out of the world");
}

void down_and_back(openrac::Mod& mod, int p1_health) {
    p1_fall_check(mod, p1_health);
    if (g.p1_fell && g.fallen[0] && (!g.p2.active || !g.p2.hero[kHeroHealth])) {   // Player 2 down too, or gone
        if (g.p1_slot >= 0) mod.moby_hide(g.p1_slot, false);
        g.p1_fell = false;
        g.fallen[0] = 0;
        mod.hero_revive(nullptr, OPENRAC_REVIVE_RESPAWN);
        mod.info("both players are down: back to the checkpoint");
    } else if (g.p1_fell && g.fallen[0] && --g.fallen[0] == 0) {
        const bool shown = g.p1_slot >= 0 && mod.moby_hide(g.p1_slot, false);
        if (!shown) mod.info("player 1 could not be shown again (slot " + std::to_string(g.p1_slot) + ")");
        g.p1_fell = false;
        place_beside_p2(mod);
        mod.memory().write<std::uint8_t>(g.disc.hero + kHeroHealth, static_cast<std::uint8_t>(g.best_health));
        mod.info("player 1 back beside player 2, health " + std::to_string(g.best_health));
    }
    // Player 1.
    if (!g.fallen[0] && !g.p1_fell && p1_health == 0 && g.p1_revive == OPENRAC_REVIVE_HOLD && g.p2.active && g.p2.hero[kHeroHealth]) {
        g.fallen[0] = kDownTicks;
        mod.info("player 1 is down: back beside player 2 in 5 seconds");
        down_notice(mod, "Player 1 is down", kDownTicks);
    } else if (g.fallen[0] && !g.p1_fell) {
        if (!g.p2.active || !g.p2.hero[kHeroHealth]) {   // both down (or Player 2 gone): the game's death
            g.fallen[0] = 0;
            mod.hero_revive(nullptr, OPENRAC_REVIVE_RESPAWN);
            mod.info("both players are down: back to the checkpoint");
        } else if (--g.fallen[0] == 0) {
            float at[3];
            std::memcpy(at, g.p2.hero.data() + kHeroPos, sizeof at);
            const bool ok = mod.hero_revive(&at, 0);
            g.p1_refill = ok;
            mod.info(std::string("player 1 back beside player 2") + (ok ? "" : " (the port refused: at his checkpoint)"));
            if (!ok) mod.hero_revive(nullptr, OPENRAC_REVIVE_RESPAWN);
        }
    }
    if (g.p1_refill && p1_health > 0) {   // back on his feet: his health full again, beside Player 2, not on him
        mod.memory().write<std::uint8_t>(g.disc.hero + kHeroHealth, static_cast<std::uint8_t>(g.best_health));
        place_beside_p2(mod);
        g.p1_refill = false;
        mod.info("player 1's health back to " + std::to_string(g.best_health));
    }
    // Player 2.
    if (g.p2.active && !g.p2.hero[kHeroHealth]) {
        if (!g.fallen[1]) {
            g.fallen[1] = kDownTicks;
            mod.info("player 2 is down: back beside player 1 in 5 seconds");
            down_notice(mod, "Player 2 is down", kDownTicks);
            if (g.fallen[0]) {   // Player 1 already down: the game's death for both
                g.fallen[0] = g.fallen[1] = 0;
                mod.hero_revive(nullptr, OPENRAC_REVIVE_RESPAWN);
                mod.info("both players are down: back to the checkpoint");
            }
        } else if (--g.fallen[1] == 0) {
            g.carry_health = g.best_health;
            leave(mod, "back beside player 1");
            join(mod);
            g.rejoin = !g.p2.active;
        }
    } else if (!g.p2.active) {
        g.fallen[1] = 0;
    }
    if (!g.place.empty() && g.fallen[1] && g.fallen[1] % 60 == 0 && g.p2.active) {   // tests (BUG-17): his half's eye while he waits
        const auto p1z = mod.memory().read<float>(g.disc.hero + kHeroPos + 8);
        char b[160];
        std::snprintf(b, sizeof b, "player 2 down: his camera %.1f above player 1's feet", p2_pose(1.0f).eye.z - p1z);
        mod.info(b);
    }
    views::s.down[0] = (g.fallen[0] + 59) / 60;
    views::s.down[1] = (g.fallen[1] + 59) / 60;
}

void wheel_owner(openrac::Mod& mod) {   // each tick: when his wheel stops being his
    if (views::s.wheel.game > 0) --views::s.wheel.game;
    if (!g.ring_p2) return;
    const bool open = g.selector && mod.memory().read<std::uint8_t>(g.selector + kSelectorOpen);
    if (!g.p2.active || g.p2.loads != mod.play_status().loads || g.phase != OPENRAC_PLAY_PLAYING ||
        (!g.p2_triangle && !open) || g.ring_tail++ > 120)
        g.ring_p2 = false;
}

// The game's call of the quick select with Player 2's state in place of Player 1's: his hero, his
// pad struct (read as controller 1's), his aux block when `whole`.
template <typename F>
void as_player2(openrac::Mod& mod, bool whole, F&& call) {
    const auto mem = mod.memory();
    Player2& p = g.p2;
    auto* hero = static_cast<std::uint8_t*>(mem.pointer(g.disc.hero));
    auto* pad = static_cast<std::uint8_t*>(mem.pointer(g.disc.pad));
    auto* aux = static_cast<std::uint8_t*>(mem.pointer(p.aux));
    std::memcpy(g.save_hero.data(), hero, g.save_hero.size());
    std::memcpy(hero, p.hero.data(), p.hero.size());
    if (whole) {
        std::memcpy(g.save_pad.data(), pad, g.save_pad.size());
        std::memcpy(g.save_aux.data(), aux, g.save_aux.size());
        std::memcpy(pad, p.pad.data(), p.pad.size());
        std::memcpy(aux, p.aux_data.data(), p.aux_data.size());
        const std::uint32_t port0 = 0;
        std::memcpy(pad + kPadPort, &port0, sizeof port0);   // as the game's own call sees controller 1's
    }
    call();
    if (whole) {
        std::memcpy(p.hero.data(), hero, p.hero.size());
        std::memcpy(p.aux_data.data(), aux, p.aux_data.size());
        std::memcpy(pad, g.save_pad.data(), g.save_pad.size());
        std::memcpy(aux, g.save_aux.data(), g.save_aux.size());
    }
    std::memcpy(hero, g.save_hero.data(), g.save_hero.size());
}

// US-32/33: the wheel's middle, the highlighted item's name and its ammo. The game writes it only on
// a full screen; with the split on, the mod writes the same in the game's font at the same place,
// so it travels with the wheel into its player's half.
void wheel_text(openrac::Mod& mod) {
    const auto& w = views::s.wheel;
    std::vector<openrac_hud_text> lines;
    if (w.game > 0 && views::s.want && g.selector && g.tick - g.wheel_named > 2) {
        const auto mem = mod.memory();
        std::int32_t item = 0;
        const std::int32_t slot = mem.read<std::int32_t>(g.selector + kSelectorSlot);
        if (slot >= 0 && slot < 8) item = mem.read<std::int32_t>(g.disc.quick_select + 4 * static_cast<std::uint32_t>(slot));
        if (item <= 0) {   // nothing highlighted: what he holds
            if (w.panel == 1) std::memcpy(&item, g.p2.hero.data() + kSelectedItem, sizeof item);
            else item = mem.read<std::int32_t>(g.disc.hero + kSelectedItem);
        }
        auto line = [&](const std::string& text, float y, std::uint8_t r, std::uint8_t gr, std::uint8_t b) {
            openrac_hud_text t{};
            std::snprintf(t.text, sizeof t.text, "%s", text.c_str());
            t.x = views::kWheelText[0];
            t.y = y;
            t.scale = views::kWheelText[3];
            t.rgba[0] = r; t.rgba[1] = gr; t.rgba[2] = b; t.rgba[3] = 255;
            lines.push_back(t);
        };
        if (item > 0 && item < 64 && *logic::item_name(item)) {
            line(logic::item_name(item), views::kWheelText[1], 175, 165, 255);
            if (logic::has_ammo(item)) {
                const openrac::gaddr most = mod.relocate_level(1, kAmmoMax);
                const int have = mem.read<std::int32_t>(g.disc.ammo + 4 * static_cast<std::uint32_t>(item));
                const int top = most ? mem.read<std::int16_t>(most + 0x18 * static_cast<std::uint32_t>(item)) : 0;
                line(top > 0 ? std::to_string(have) + "/" + std::to_string(top) : std::to_string(have), views::kWheelText[2], 100, 255, 90);
            }
        }
    }
    static std::string shown;
    std::string now;
    for (const auto& l : lines) now += std::string(l.text) + "\n";
    if (now == shown) return;
    shown = now;
    mod.hud_text_set(lines);
}

// What the overlay draws for Player 2's weapon (views::wheel): his wheel while it runs, and his
// item and its ammo while he holds another than Player 1 (the game's ammo panel shows Player 1's).
void wheel_view(openrac::Mod& mod) {
    auto& w = views::s.wheel;
    const auto mem = mod.memory();
    w.show = g.ring_p2 && g.p2.active;
    for (int i = 0; i < 8; ++i) w.items[i] = w.show ? mem.read<std::int32_t>(g.disc.quick_select + 4 * i) : 0;
    w.selected = 0;
    if (!g.p2.active) return;
    std::int32_t mine;
    std::memcpy(&mine, g.p2.hero.data() + kSelectedItem, sizeof mine);
    if (mine == mem.read<std::int32_t>(g.disc.hero + kSelectedItem) || mine <= 0 || mine > 63) return;
    w.selected = mine;
    w.ammo = logic::has_ammo(mine) ? mem.read<std::int32_t>(g.disc.ammo + 4 * mine) : -1;
}

// The game normally reads only port 0. Poll port 1 through its pad routine (on_pad sees controller
// 2's report), restoring P1's pad before any gameplay code runs.
void poll_pad2(openrac::Mod& mod) {
    auto* pad = static_cast<std::uint8_t*>(mod.memory().pointer(g.disc.pad));
    std::memcpy(g.save_pad.data(), pad, g.save_pad.size());
    const std::uint32_t port = 1;
    std::memcpy(pad + kPadPort, &port, sizeof port);
    g.pad_update(g.disc.pad);
    std::memcpy(pad, g.save_pad.data(), g.save_pad.size());
}

// US-27: Player 2's pause menu. It is the game's own, opened with Start on controller 1's report and
// steered by controller 2. For as long as it is open his gear words (kGear) stand in Player 1's
// hero struct, so the Weapons and Gadgets pages show and change his; as it closes they go back to
// his copy and Player 1's return. (The world is still while the menu is open.)
void gear_swap(openrac::Mod& mod, bool open) {
    auto* hero = static_cast<std::uint8_t*>(mod.memory().pointer(g.disc.hero));
    std::uint8_t* his = g.p2.hero.data();
    if (open) g.menu_keep.clear();
    std::size_t at = 0;
    for (const Range& r : kGear) {
        const std::size_t n = r.to - r.from;
        if (open) {
            g.menu_keep.insert(g.menu_keep.end(), hero + r.from, hero + r.to);
            std::memcpy(hero + r.from, his + r.from, n);
        } else if (g.menu_keep.size() >= at + n) {
            if (g.p2.active) std::memcpy(his + r.from, hero + r.from, n);
            std::memcpy(hero + r.from, g.menu_keep.data() + at, n);
        }
        at += n;
    }
}

void menu_for_p2(openrac::Mod& mod, int phase) {
    if (g.menu_ask > 0 || g.menu_wait > 0) {
        if (phase == OPENRAC_PLAY_MENU) {
            g.menu_ask = g.menu_wait = 0;
            g.p2_menu = true;
            gear_swap(mod, true);
            mod.info("pause menu opened by player 2");
        } else if (++g.menu_wait > 30) {
            g.menu_ask = g.menu_wait = 0;
            mod.info("player 2's Start: the pause menu didn't open");
        }
    }
    if (g.p2_menu && phase == OPENRAC_PLAY_MENU) poll_pad2(mod);   // his steering, for the next tick
    if (g.p2_vendor) {   // US-36: the vendor's menu he opened: controller 2 steers it as well
        if (phase == OPENRAC_PLAY_MENU) {
            if (g.p2_vendor == 1) {
                mod.info("the vendor's menu is open: both controllers steer it");
                // His gear stands in the hero struct while it is open, as for his pause menu (US-27):
                // what he buys goes in his hands, as the game puts it in the buyer's, not Player 1's.
                if (!g.p2_menu) gear_swap(mod, true);
            }
            g.p2_vendor = 2;
            poll_pad2(mod);
        } else if (g.p2_vendor == 2 || ++g.p2_vendor_wait > 30) {
            if (g.p2_vendor == 2 && !g.p2_menu) {
                gear_swap(mod, false);
                if (!g.place.empty()) {   // tests
                    std::int32_t ask;
                    std::memcpy(&ask, g.p2.hero.data() + kHeroAskItem, 4);
                    mod.info("player 2's vendor menu closed: he asks for item " + std::to_string(ask) + ", player 1 holds item " +
                             std::to_string(mod.memory().read<std::int32_t>(g.disc.hero + kSelectedItem)));
                }
            }
            g.p2_vendor = 0;
        }
    }
    if (g.p2_menu && phase != OPENRAC_PLAY_MENU) {
        g.p2_menu = false;
        gear_swap(mod, false);
        std::int32_t pack, item;
        std::memcpy(&pack, g.p2.hero.data() + 0x20C4, 4);   // asked for: his next update puts it on
        std::memcpy(&item, g.p2.hero.data() + kSelectedItem, 4);
        mod.info("player 2's pause menu closed: his item " + std::to_string(item) + ", pack " + std::to_string(pack));
    }
}

// The class of Player 1's hero moby (-1 for none).
int hero_class(const openrac::Mod& mod) {
    const auto mem = mod.memory();
    const auto moby = mem.read<std::uint32_t>(g.disc.hero + kHeroMoby);
    return moby ? mem.read<std::int16_t>(moby + 0xA6) : -1;
}

void frame(openrac::Mod& mod) {
    unlend(mod);   // BUG-7: a tick never ends with Player 2's hero lent
    probe::frame(mod);
    unwiden(mod);
    ++g.tick;
    views::s.tick = g.tick;
    const auto st = mod.play_status();
    menu_for_p2(mod, st.phase);
    g.phase = st.phase;
    if (g.p2.active && st.loads != g.p2.loads) {
        if (g.p2.hero[kHeroHealth]) g.carry_health = g.p2.hero[kHeroHealth];   // US-30
        leave(mod, "the level was made again");
        g.rejoin = true;
        g.playing = 0;
    }
    if (st.phase == OPENRAC_PLAY_FRONT_END) {
        if (g.p2.active) leave(mod, "returned to title");
        g.best_health = 4;
        g.rejoin = g.recall = g.waiting = false;
        g.respawn = g.carry_health = 0;
        g.carry_item = g.carry_pack = 0;
        g.fallen[0] = g.fallen[1] = 0;
        g.p1_refill = g.p1_fell = false;
    }
    // Scenes (cutscenes, the ship's flights) are Player 1's: Player 2's body stays out of them.
    const bool hide = g.p2.active && st.loads == g.p2.loads && (st.phase == OPENRAC_PLAY_SCENE || g.fallen[1] > 0);   // US-34: down
    if (hide != g.p2.hidden && g.p2.active && st.loads == g.p2.loads) {
        mod.moby_hide(mod.figure_slot(g.p2.figure), hide);
        g.p2.hidden = hide;
        mod.info(hide ? (g.fallen[1] ? "player 2 hidden while down" : "player 2 hidden for a scene") : "player 2 shown again");
    }
    if (st.phase != OPENRAC_PLAY_PLAYING) {
        if (views::s.want) {
            mod.play_eyes({});
            views::reset_frames();
        }
        g.playing = 0;
        g.input.select_ticks = g.input.down_ticks = 0;
        g.start = g.select = g.down = views::s.want = false;
        return;
    }
    ++g.playing;
    if (views::s.message_ticks) --views::s.message_ticks;
    // BUG-24: "is down" goes when nobody is any more (back early, the checkpoint, a new level).
    if (views::s.message_ticks && g.down_said && !g.fallen[0] && !g.fallen[1]) views::s.message_ticks = 0;
    if (!views::s.message_ticks) g.down_said = false;
    const auto health = mod.memory().read<std::uint8_t>(g.disc.hero + kHeroHealth);
    // The most he can have: the game's own word (BUG-24), or the most seen where it says nothing.
    const int most = logic::health_most(mod.memory().read<std::int32_t>(kHealthMost), std::max<int>(g.best_health, health <= 8 ? health : 0));
    if (most < g.best_health) g.best_health = static_cast<std::uint8_t>(most);   // another save
    if (most > g.best_health) {
        // A nanotech upgrade (bought at the vendor, it fills Player 1 to the new maximum): Player 2
        // gets the same, at once (US-29). The game refills him at each level's start, so a save
        // loaded with upgrades shows its maximum from the start too.
        if (g.p2.active && g.p2.hero[kHeroHealth]) {
            const int was = g.p2.hero[kHeroHealth];
            g.p2.hero[kHeroHealth] = static_cast<std::uint8_t>(logic::health_upgraded(was, g.best_health, most));
            mod.info("player 2's health raised from " + std::to_string(was) + " to " + std::to_string(g.p2.hero[kHeroHealth]) +
                     " (the maximum is " + std::to_string(most) + " now)");
        }
        g.best_health = static_cast<std::uint8_t>(most);
    }
    use_open(mod);
    // Tests: the ship's flight (rac1.ship.travel_to) once Player 2 has played some ticks, "LEVEL:TICKS"
    // (the driver's call of it found no free void(i32) pass-through after rac1.vendor.build_item_list).
    if (g.debug_travel_to > 0 && g.phase == OPENRAC_PLAY_PLAYING && g.p2.active && !g.p2_menu &&
        g.p2.ticks >= static_cast<std::uint32_t>(g.debug_travel_at)) {
        const int to = g.debug_travel_to;
        g.debug_travel_to = 0;
        if (const auto travel = mod.hook_entry<openrac::rac1::Ship_TravelTo>()) travel(to);
        mod.info("debug: the ship flies to level " + std::to_string(to));
    }
    if (g.debug_unlock && g.phase == OPENRAC_PLAY_PLAYING) {   // tests: a planet to fly to (US-36's ship)
        if (const auto unlock = mod.hook_entry<openrac::rac1::Planet_Unlock>()) unlock(g.debug_unlock);
        mod.info("debug: planet " + std::to_string(g.debug_unlock) + " unlocked");
        g.debug_unlock = 0;
    }
    if (g.magnet_probe) magnet_probe(mod);
    if (!g.place.empty() && g.p2.active && g.tick % 10 == 0) {   // tests: both cameras (BUG-5)
        const auto mem = mod.memory();
        char b[260];
        const auto cur = g.p2.cam_at.empty() ? 0u : mem.read<std::uint32_t>(g.p2.cam_at[0] + kCamCurrent);
        std::int32_t mode2 = 0;
        std::memcpy(&mode2, g.p2.hero.data() + kHeroCameraMode, 4);
        std::snprintf(b, sizeof b, "cameras tick %u: P1 yaw %.3f P2 yaw %.3f P2 rstick %.2f,%.2f P1 pad rstick %.2f | camera mode P1 %d P2 %d, "
                      "P1's camera %d P2's %d, P2's eye %.2f from him, P1's %.2f, reticle %d", g.tick,
                      mem.read<float>(mod.relocate_level(1, g.disc.cam_yaw)), g.p2.cam.yaw, g.p2.stick[0], g.p2.stick[1],
                      mem.read<float>(g.disc.pad + kPadRightStick), mem.read<std::int32_t>(g.disc.hero + kHeroCameraMode), mode2,
                      cur >= 0x100000u && cur < kGameMemory ? mem.read<std::int16_t>(cur + kCameraId) : -1, g.p2.cam_id, [&] {
                          float at[3];
                          std::memcpy(at, g.p2.hero.data() + kHeroPos, sizeof at);
                          const logic::Vec3 d = g.p2.view_eye - logic::Vec3{at[0], at[1], at[2]};
                          return std::sqrt(logic::dot(d, d));
                      }(), [&] {
                          openrac_camera c{};
                          c.size = sizeof c;
                          if (!mod.camera_view(c)) return -1.0f;
                          const logic::Vec3 d = logic::Vec3{c.eye[0], c.eye[1], c.eye[2]} -
                                                logic::Vec3{mem.read<float>(g.disc.hero + kHeroPos), mem.read<float>(g.disc.hero + kHeroPos + 4),
                                                            mem.read<float>(g.disc.hero + kHeroPos + 8)};
                          return std::sqrt(logic::dot(d, d));
                      }(), views::s.reticle_red);
        mod.info(b);
    }
    if (!g.place.empty() && g.p2.active && g.playing == 300 && mod.setting<int>("debug_p2_pack")) {   // tests: BUG-2
        const std::int32_t v = mod.setting<int>("debug_p2_pack");
        std::memcpy(g.p2.hero.data() + kHeroAskPack, &v, 4);
        mod.info("debug: player 2 asks for pack " + std::to_string(v));
    }
    if (g.playing > 0 && g.playing % 30 == 0 && g.p2.table && mod.setting<int>("debug_watch")) {   // tests: one class's mobys, every 30 ticks
        const int want = mod.setting<int>("debug_watch");
        if (g.p2.active && game_camera()) {   // tests: each camera's eye from its hero's head
            const auto mm = mod.memory();
            const auto p1 = block_pose(mod, g.p2.cam_at[0]);
            const auto h1 = mm.read<logic::Vec3>(g.disc.hero + kHeroPos);
            logic::Vec3 h2;
            std::memcpy(&h2, g.p2.hero.data() + kHeroPos, sizeof h2);
            const auto d1 = p1.eye - h1, d2 = g.p2.view_eye - h2;
            char b[160];
            std::snprintf(b, sizeof b, "cameras from their heroes: P1 %.2f P2 %.2f", std::sqrt(logic::dot(d1, d1)), std::sqrt(logic::dot(d2, d2)));
            mod.info(b);
        }
        const auto mm = mod.memory();
        std::string line = "watch " + std::to_string(want) + ":";
        for (const auto& mb : mod.moby_list()) {
            if (mb.oclass != want) continue;
            const auto at = g.p2.table + static_cast<std::uint32_t>(mb.slot) * kMobySize;
            if (want == 685 && g.playing == 300 && mod.setting<int>("debug_lift_flip")) {   // tests (BUG-7): Oltanis's elevator upright
                const float x = mod.setting<int>("debug_lift_flip") == 1 ? 0.0f : 3.14159265f;
                mm.write<float>(at + 0x40, x);
                mm.write<float>(mm.read<std::uint32_t>(at + 0x78) + 0xD0, x);
                mod.info("debug: lift turned to x " + std::to_string(x));
            }
            char b[160];
            std::snprintf(b, sizeof b, " [slot %d state %u at %.2f,%.2f,%.2f rot %.2f,%.2f,%.2f]", mb.slot, mm.read<std::uint8_t>(at + 0x20),
                          mm.read<float>(at + 0x10), mm.read<float>(at + 0x14), mm.read<float>(at + 0x18), mm.read<float>(at + 0x40),
                          mm.read<float>(at + 0x44), mm.read<float>(at + 0x48));
            line += b;
        }
        auto ground = [&](std::uint32_t gm, std::uint16_t a, std::uint16_t b2) {
            char b[96];
            std::snprintf(b, sizeof b, " ground %d +0x30C %u +0x30E %u", gm ? mm.read<std::int16_t>(gm + 0xA6) : -1, a, b2);
            return std::string(b);
        };
        line += " P1 " + vec(static_cast<const float*>(mm.pointer(g.disc.hero + kHeroPos))) +
                ground(mm.read<std::uint32_t>(g.disc.hero + 0x2FC), mm.read<std::uint16_t>(g.disc.hero + 0x30C), mm.read<std::uint16_t>(g.disc.hero + 0x30E));
        if (g.p2.active) {
            std::uint32_t gm;
            std::uint16_t a, b2;
            std::memcpy(&gm, g.p2.hero.data() + 0x2FC, 4);
            std::memcpy(&a, g.p2.hero.data() + 0x30C, 2);
            std::memcpy(&b2, g.p2.hero.data() + 0x30E, 2);
            line += " P2 " + vec(&g.p2.last_pos.x) + ground(gm, a, b2);
        }
        mod.info(line);
    }
    if (g.playing == 150) {   // tests: where a level's classes are ("debug_find": "a,b,...")
        const std::string want = mod.setting<std::string>("debug_find");
        if (!want.empty()) {
            std::map<int, std::pair<int, std::string>> found;
            for (std::size_t at = 0; at < want.size();) {
                found[std::atoi(want.c_str() + at)] = {0, ""};
                const auto comma = want.find(',', at);
                at = comma == std::string::npos ? want.size() : comma + 1;
            }
            for (const auto& mb : mod.moby_list()) {
                const auto f = found.find(mb.oclass);
                if (f == found.end()) continue;
                if (f->second.first++ < 6) f->second.second += (f->second.second.empty() ? "" : "|") + vec(mb.position) + " rot " + std::to_string(mb.rotation[2]).substr(0, 5);
            }
            std::string line = "find in level " + std::to_string(st.level) + " (hero class " + std::to_string(hero_class(mod)) + "):";
            for (const auto& [c, n] : found)
                if (n.first) line += " " + std::to_string(c) + "x" + std::to_string(n.first) + "@" + n.second;
            mod.info(line);
        }
    }
    {   // tests: Player 1 put into each of the level's trigger boxes in turn ("debug_box_sweep": the first
        // box), 30 ticks each, until his state or form changes from walking about (a section's start)
        static int box = -1, form0 = -1;
        const int first = mod.setting<int>("debug_box_sweep");
        const auto mm = mod.memory();
        if (first > 0 && g.playing == 200) { box = first - 1; form0 = mm.read<std::uint8_t>(g.disc.hero + 0x20A4); }
        if (box >= 0 && g.playing > 200) {
            const int state = mm.read<std::int32_t>(g.disc.hero + kHeroState);
            const int form = mm.read<std::uint8_t>(g.disc.hero + 0x20A4);
            const bool section = state == 50 || (state >= 107 && state <= 111) || state == 62 || form != form0 || hero_class(mod) != kRatchetClass;
            if (section) {
                mod.info("box sweep: in box " + std::to_string(box) + " state " + std::to_string(state) + " form " + std::to_string(form) +
                         " class " + std::to_string(hero_class(mod)) + " at " + vec(static_cast<const float*>(mm.pointer(g.disc.hero + kHeroPos))));
                box = -1;
            } else if (g.playing % 30 == 0) {
                const auto table = mm.read<std::uint32_t>(mod.relocate(0x160134u));
                for (++box; box < 400; ++box) {
                    const auto c = table + static_cast<std::uint32_t>(box) * 0x80u + 0x30u;
                    float at[3] = {mm.read<float>(c), mm.read<float>(c + 4), mm.read<float>(c + 8)};
                    if (std::fabs(at[0]) + std::fabs(at[1]) < 1.0f || std::fabs(at[0]) > 3000 || std::fabs(at[1]) > 3000 || std::fabs(at[2]) > 3000) continue;
                    if (!(at[0] == at[0])) continue;
                    mod.info("box sweep: box " + std::to_string(box) + " at " + vec(at) + (mod.hero_place(at, 0.0f) ? "" : " (refused)"));
                    break;
                }
                if (box >= 400) { mod.info("box sweep: done, nothing"); box = -1; }
            }
        }
    }
    if (g.playing == 160) {   // tests: mobys whose data names one of the level's trigger boxes ("debug_volume": an offset)
        const int off = mod.setting<int>("debug_volume");
        if (off > 0) {
            const auto mm = mod.memory();
            const auto table = mm.read<std::uint32_t>(mod.relocate(0x160134u));   // the level's cuboids, 0x80 bytes each
            std::map<int, int> seen;
            const auto hmoby = mm.read<std::uint32_t>(g.disc.hero + kHeroMoby);
            const int hslot = hmoby ? mod.moby_slot_of(hmoby) : -1;
            const openrac::gaddr mobys = hslot >= 0 ? hmoby - static_cast<std::uint32_t>(hslot) * kMobySize : 0u;
            for (const auto& mb : mod.moby_list()) {
                if (mb.slot < 0) continue;
                const auto at = mobys ? mobys + static_cast<std::uint32_t>(mb.slot) * kMobySize : 0u;
                if (!at || !table) continue;
                const auto pv = mm.read<std::uint32_t>(at + 0x78);
                if (pv < 0x100000u || pv >= kGameMemory - 0x400u) continue;
                const int c = mm.read<std::int32_t>(pv + static_cast<std::uint32_t>(off));
                if (c < 0 || c > 2000 || ++seen[mb.oclass] > 2) continue;
                const auto ctr = table + static_cast<std::uint32_t>(c) * 0x80u + 0x30u;
                char b[200];
                std::snprintf(b, sizeof b, "volume probe: class %d slot %d at %s: +0x%X = %d, box at %.2f,%.2f,%.2f", mb.oclass, mb.slot,
                              vec(mb.position).c_str(), off, c, mm.read<float>(ctr), mm.read<float>(ctr + 4), mm.read<float>(ctr + 8));
                mod.info(b);
            }
        }
    }
    if (!g.place.empty() && g.p2.active && g.playing == 300 && mod.setting<int>("debug_p2_item")) {   // tests: as his wheel does
        const std::int32_t v = mod.setting<int>("debug_p2_item");
        std::memcpy(g.p2.hero.data() + kHeroAskItem, &v, 4);
        mod.info("debug: player 2 asks for item " + std::to_string(v));
    }
    if (!g.place.empty() && g.debug_p1_item && g.playing == 260) {   // tests: Player 1 switches, as his wheel does
        mod.memory().write<std::int32_t>(g.disc.hero + kHeroAskItem, g.debug_p1_item);
        mod.info("debug: player 1 asks for item " + std::to_string(g.debug_p1_item));
    }
    if (!g.place.empty() && g.p2.active && g.debug_p2_kill && g.playing == static_cast<std::uint32_t>(g.debug_p2_kill)) {   // tests: US-34
        g.p2.hero[kHeroHealth] = 0;
        mod.info("debug: player 2's health set to 0");
    }
    if (!g.place.empty() && g.debug_p1_health && g.playing == 200) {   // tests: an upgrade, as the vendor's
        mod.memory().write<std::uint8_t>(g.disc.hero + kHeroHealth, static_cast<std::uint8_t>(g.debug_p1_health));
        if (g.debug_p1_health >= 4) mod.memory().write<std::int32_t>(kHealthMost, g.debug_p1_health);
        mod.info("debug: player 1's health set to " + std::to_string(g.debug_p1_health));
    }
    notice_tick(mod);              // BUG-20
    p1_revive_mode(mod);           // US-34
    down_and_back(mod, health);
    if (!g.p2.active) poll_pad2(mod);
    // Out of scope (US-38): Clank's own sections (Orxon starts with one), Giant Clank, the ship's
    // flying sections and turrets, the hoverboard. Player 2 waits there (full screen) and comes back
    // with his health when Ratchet is back on foot.
    const int form = hero_class(mod);
    // BUG-10: Player 1 in the Hologuise's disguise is still Ratchet: Player 2 stays (he joins once
    // Player 1 is out of it, as his copy would start disguised).
    const auto hmem = mod.memory();
    const bool disguised = form == kHologuiseClass &&
        hmem.read<std::uint32_t>(g.disc.hero + kHeroDisguise) == hmem.read<std::uint32_t>(g.disc.hero + kHeroMoby);
    const auto where = logic::section(form, hmem.read<std::uint8_t>(g.disc.hero + kHeroForm),
                                      hmem.read<std::int32_t>(g.disc.hero + kHeroState), disguised);
    const bool form_ok = form == kRatchetClass && where == logic::Section::foot;
    const std::string why = std::string("player 1 is ") + logic::section_name(where) + " (hero class " + std::to_string(form) + ")";
    if (g.p2.active && where != logic::Section::foot && st.loads == g.p2.loads) {
        g.carry_health = g.p2.hero[kHeroHealth];
        leave(mod, (why + ": player 2 waits").c_str());
        g.waiting = g.rejoin = true;
        notice(mod, "Player 2 waits for Ratchet", -1);
    }
    const auto action = g.input.step(g.p2.active || g.respawn > 0, g.start, g.select, g.down);
    g.start = g.select = g.down = false;
    if (action == logic::SessionAction::join && !form_ok && !g.p2.active) {
        g.waiting = g.rejoin = true;
        mod.info("player 2 waits: " + why);
        notice(mod, "Player 2 joins when Ratchet is back", -1);
    }
    if (action == logic::SessionAction::leave) {
        g.autojoin = g.rejoin = g.recall = false;
        g.respawn = g.carry_health = 0;
        leave(mod, "Select held");
        notice(mod, "Player 2 left", kNoticeTicks);
    } else if (!g.p2.active && !g.respawn && health && form_ok &&
               (action == logic::SessionAction::join || ((g.autojoin || g.rejoin) && g.playing > 120))) {
        join(mod);
        if (g.p2.active) g.rejoin = g.waiting = false;
    }
    if (g.p2.active) {
        views::bind_gl(mod);
        // The game drops a moby's material when it leaves play (the pause menu does): paint him
        // again as play resumes, and now and then in case anything else clears it.
        if (g.tint && (g.playing == 1 || g.p2.ticks % 120 == 0))
            mod.moby_material(g.p2.moby, OPENRAC_MOBY_MATERIAL_PAINT_AT(1), g.tint);
        if (action == logic::SessionAction::recall) g.recall = true;
        // Falling with no level below him for 150 units: he left the world (a pit, the sky's edge).
        // The game does not end his fall by itself, so bring him back now, at a price.
        bool fell = false;
        if (g.p2.ticks >= 30 && g.p2.ticks % 10 == 0) {
            const logic::Vec3 at = g.p2.last_pos;
            if (g.p2.hero[kHeroGravity] || g.p2.hero[kHeroMagnet]) {   // BUG-6: a magnet walk, on a wall or upside down
                g.p2.fall_top = at.z;
            } else if (g.p2.fall_z - at.z > 1.0f) {
                if (g.p2.fall_top - at.z > logic::kFallDrop) {
                    const float from[] = {at.x, at.y, at.z + 0.5f}, to[] = {at.x, at.y, at.z - 150.0f};
                    openrac_line_hit hit{};
                    fell = mod.collision_line(from, to, hit, OPENRAC_LINE_LEVEL) &&
                           logic::fell_out(g.p2.fall_top, at.z, hit.hit != 0);
                }
            } else {
                g.p2.fall_top = at.z;
            }
            g.p2.fall_z = at.z;
        }
        if (fell) {
            const int hp = logic::health_after_fall(g.p2.hero[kHeroHealth]);
            if (hp == 0) {
                // BUG-17: out of health, he waits his countdown beside Player 1 (hidden), as Player 1
                // does beside him (p1_out): his camera would otherwise follow him on down under the
                // level. A fresh copy there, as for a fall he lives through, with his camera Player 1's.
                mod.info("player 2 fell out of the world on his last health point");
                leave(mod, "fell out of the world on his last health point");
                join(mod, true);
                g.rejoin = !g.p2.active;
            } else {
                g.carry_health = hp;
                leave(mod, "fell out of the world");
                join(mod);
                g.rejoin = !g.p2.active;
            }
        }
        openrac_pose p1{};
        if (!fell && g.p2.active && mod.hero_pose(p1) && p1.health > 0 && g.p2.hero[kHeroHealth] > 0) {
            const logic::Vec3 feet{p1.position[0], p1.position[1], p1.position[2]};
            // The distance recall waits for his first second, so a join that cannot get him close
            // enough never turns into a leave and a join every tick (that crashes the game in ~50).
            // Not while Player 1 is in the air (a jump, a fall into a pit: US-34) or out of play.
            if (g.recall || (g.p2.ticks >= 60 && g.max_distance > 0 && !g.fallen[0] && p1_on_ground(mod) &&
                             logic::beyond_tether(feet, g.p2.last_pos,
                                                  logic::tether_limit(static_cast<float>(g.max_distance), g.p2.join_span)))) {
                // A fresh hero copy clears momentum and old platform references.
                g.carry_health = g.p2.hero[kHeroHealth];
                leave(mod, g.recall ? "manual recall" : "distance limit");
                g.recall = false;
                join(mod);
                g.rejoin = !g.p2.active;
            }
        }
    }
    wheel_owner(mod);
    lock_latch(mod);   // BUG-5: after the tick, for the frames until the next
    p2_panel(mod);     // BUG-3
    wheel_text(mod);
    wheel_view(mod);
    if (views::s.want && g.ring) views::reset_frames();
    views::s.want = g.p2.active && !g.ring;
    g.ring = false;
    rope_draw(mod);
    // The level's baked visibility is for the game's camera alone: off while the screen is split,
    // or Player 2's half misses what Player 1 cannot see (a reload clears the request).
    const bool bypass = views::s.want && !(views::s.perf & views::kPerfNoBypass);
    if (bypass != g.bypass || st.loads != g.bypass_loads) {
        if (mod.camera_visibility_bypass(bypass)) {
            g.bypass = bypass;
            g.bypass_loads = st.loads;
        }
    }
    if (views::s.want) {
        std::memcpy(g.eyes.data(), g.p2.hero.data() + kHeroPos, 3 * sizeof(float));
        mod.play_eyes(g.eyes);
        views::s.health[0] = mod.memory().read<std::uint8_t>(g.disc.hero + kHeroHealth);
        views::s.health[1] = g.p2.hero[kHeroHealth];
        views::s.capacity = g.best_health;
        const int lv = mod.play_status().level;   // BUG-8
        views::s.game_tan = lv >= 0 && lv < 19 ? mod.memory().read<float>(kViewContext[lv] + kViewTanVertical) : 0.0f;
        if (logic::zoomed(views::s.game_tan) != g.zoom_logged) {
            g.zoom_logged = !g.zoom_logged;
            mod.info(g.zoom_logged ? "the game's field of view is " + std::to_string(views::s.game_tan / logic::kGameTanVertical) +
                                         " of its own: player 2's half keeps its own"
                                   : std::string("the game's field of view is its own again"));
        }
        if (!g.place.empty() && g.p2.ticks == 60)   // tests: what the game's tangent reads
            mod.info("the game's vertical tangent " + std::to_string(views::s.game_tan));
        // BUG-5: with the game's camera for Player 2, both cameras are taken at the end of the
        // level's update (tick_cameras_now), the tick the port draws next; here, after each tick
        // and before the next update, they are a tick behind it.
        openrac_camera cam{};
        cam.size = sizeof cam;
        if (cameras_at_update()) {
        } else if (mod.camera_view(cam)) {
            const logic::Vec3 fwd{cam.forward[0], cam.forward[1], cam.forward[2]};
            const logic::Vec3 left{cam.left[0], cam.left[1], cam.left[2]};
            const logic::Vec3 up{cam.up[0], cam.up[1], cam.up[2]};
            const float handed = logic::handedness(fwd, left, up);
            const logic::Basis b1{fwd, left * -1.0f, up};
            views::tick_cameras({{cam.eye[0], cam.eye[1], cam.eye[2]}, b1}, p2_pose(handed));
        }
    }
    const std::uint32_t trace_from = g.place.empty() ? 200u : 0u;
    if (g.anim_trace && g.p2.active && g.p2.ticks >= trace_from && g.p2.ticks < trace_from + g.anim_trace) {
        // Both hero structs, each tick: tick, P1's (as the game holds it), P2's copy.
        static FILE* heroes = nullptr;
        if (!heroes) heroes = std::fopen((mod.data_dir() + "/heroes.bin").c_str(), "wb");
        if (heroes) {
            std::fwrite(&g.tick, 4, 1, heroes);
            std::fwrite(mod.memory().pointer(g.disc.hero), 1, g.disc.hero_size, heroes);
            std::fwrite(g.p2.hero.data(), 1, g.disc.hero_size, heroes);
            if (g.p2.ticks + 1 == trace_from + g.anim_trace) { std::fclose(heroes); heroes = nullptr; }
        }
        const int s1 = mod.figure_slot(-1), s2 = mod.figure_slot(g.p2.figure);
        std::string line = "anim " + std::to_string(g.p2.ticks);
        for (const auto& m : mod.moby_list()) {
            if (m.slot != s1 && m.slot != s2) continue;
            char b[160];
            std::snprintf(b, sizeof b, " | %s seq %u key %u->%u t %.3f v %.3f pos %.3f,%.3f,%.3f rz %.4f fl %x st %d",
                          m.slot == s1 ? "P1" : "P2", m.seq, m.frame, m.next_frame, m.anim_time, m.anim_speed,
                          m.position[0], m.position[1], m.position[2], m.rotation[2], m.flags,
                          m.slot == s1 ? mod.memory().read<std::int32_t>(g.disc.hero + kHeroState)
                                       : *reinterpret_cast<const std::int32_t*>(g.p2.hero.data() + kHeroState));
            line += b;
        }
        mod.info(line);
    }
    if (g.p2.active) watch_placed(mod);
    if (g.p2.active && !g.place.empty()) {   // tests: Player 2's move state and where he is, as it changes
        std::int32_t state;
        std::memcpy(&state, g.p2.hero.data() + kHeroState, 4);
        static std::int32_t was = -1;
        if (state != was)
            mod.info("P2 state " + std::to_string(state) + " at " + vec(&g.p2.last_pos.x) + " tick " +
                     std::to_string(g.tick));
        was = state;
        // US-40: Player 1's too, so a test can have both do the same and compare
        const auto p1 = mod.memory().read<std::int32_t>(g.disc.hero + kHeroState);
        static std::int32_t was1 = -1;
        if (p1 != was1) mod.info("P1 state " + std::to_string(p1) + " tick " + std::to_string(g.tick));
        was1 = p1;
    }
    if (g.p2.active && !g.place.empty()) {   // tests: both selections, as they change
        std::int32_t mine, pack;
        std::memcpy(&mine, g.p2.hero.data() + kSelectedItem, sizeof mine);
        std::memcpy(&pack, g.p2.hero.data() + kHeroPack, sizeof pack);
        const std::int32_t his = mod.memory().read<std::int32_t>(g.disc.hero + kSelectedItem);
        const std::int32_t his_pack = mod.memory().read<std::int32_t>(g.disc.hero + kHeroPack);
        static std::int32_t was[4] = {-1, -1, -1, -1};
        if (his != was[0] || mine != was[1] || his_pack != was[2] || pack != was[3])
            mod.info("selected: P1 " + std::to_string(his) + " P2 " + std::to_string(mine) + ", packs: P1 " + std::to_string(his_pack) +
                     " P2 " + std::to_string(pack));
        was[0] = his; was[1] = mine; was[2] = his_pack; was[3] = pack;
    }
    if (g.p2.active && g.stage == 2) mod.moby_hide(mod.figure_slot(g.p2.figure), true);   // debug: P2 hidden
    if (g.p2.active && g.stage == 3) mod.moby_hide(mod.figure_slot(-1), true);            // debug: P1 hidden
    if ((g.stage || g.demo || g.autojoin) && g.p2.active && g.p2.ticks % 60 == 1) {
        const auto mem = mod.memory();
        float p1[3], p2[3], m2[3];
        std::memcpy(p1, mem.pointer(g.disc.hero + kHeroPos), sizeof p1);
        std::memcpy(p2, g.p2.hero.data() + kHeroPos, sizeof p2);
        std::memcpy(m2, mem.pointer(g.p2.moby + kMobyPos), sizeof m2);
        std::int32_t s1 = mem.read<std::int32_t>(g.disc.hero + kHeroState), s2;
        std::memcpy(&s2, g.p2.hero.data() + kHeroState, 4);
        mod.info("tick " + std::to_string(g.p2.ticks) + " P1 " + vec(p1) + " state " + std::to_string(s1) +
                 " | P2 " + vec(p2) + " state " + std::to_string(s2) + " moby " + vec(m2) +
                 " | cam yaw " + std::to_string(g.p2.cam.yaw) + " pitch " + std::to_string(g.p2.cam.pitch) +
                 " dist " + std::to_string(g.p2.cam.distance) + " rstick " + std::to_string(g.p2.stick[0]) + "," + std::to_string(g.p2.stick[1]));
    }
}

openrac::Mod* g_mod = nullptr;

// US-21: the player's settings in the pause menu too (Options, Split Screen), taking effect at
// once and kept in the launcher's list (set_setting), and the launcher's changes while the game
// runs taken in (on_settings).
namespace options {

const std::vector<int> kRopes = {0, 10, 15, 20, 25, 30, 35, 40, 50, 60, 75, 100};
const std::vector<int> kMaxes = {0, 20, 30, 40, 50, 60, 75, 100};   // 0: Off (US-37)
const char* const kColourKeys[] = {"blue", "green", "rose", "original"};
const char* const kColourNames[] = {"Blue", "Green", "Rose", "Original"};
enum Item { kLayout, kColour, kAmmo, kRope, kStiffness, kMax, kRecall };

openrac::UiPage page;
std::string colour = "blue";

std::uint32_t tint_of(const std::string& c) {
    if (c == "blue") return 0x54BCFF;
    if (c == "green") return 0x6FFF88;
    if (c == "rose") return 0xFF76B0;
    return 0;
}

// BUG-16: the page's steps with the launcher's value among them (it takes every metre from 0 to
// 100), so the page shows the value in use rather than the nearest step (a 5 m rope read Off, a
// 9 m limit 20 m). `shown_*` are the lists the page shows now, for its changes.
std::vector<int> shown_ropes = kRopes, shown_maxes = kMaxes;

std::vector<int> with_value(const std::vector<int>& steps, int v) {
    std::vector<int> out = steps;
    if (std::find(out.begin(), out.end(), v) == out.end()) {
        out.push_back(v);
        std::sort(out.begin(), out.end());
    }
    return out;
}

std::uint32_t index_of(const std::vector<int>& values, int v) {
    return static_cast<std::uint32_t>(std::find(values.begin(), values.end(), v) - values.begin());
}

const char* const kStiffnessKeys[] = {"soft", "medium", "stiff"};
int stiffness_of(const std::string& v) { return v == "soft" ? 0 : v == "stiff" ? 2 : 1; }

std::vector<std::string> metres(const std::vector<int>& values) {
    std::vector<std::string> out;
    for (int v : values) out.push_back(v ? std::to_string(v) + " m" : "Off");
    return out;
}

void show() {
    std::uint32_t c = 3;
    for (std::uint32_t i = 0; i < 4; ++i)
        if (colour == kColourKeys[i]) c = i;
    shown_ropes = with_value(kRopes, g.rope_length);
    shown_maxes = with_value(kMaxes, g.max_distance);
    openrac::UiContent content;
    content.title = "Split Screen";
    content.items = {
        openrac::UiItem::choice_of("Layout", {"Side by side", "Top / bottom"}, views::s.stacked ? 1 : 0),
        openrac::UiItem::choice_of("Player 2 colour", {kColourNames, kColourNames + 4}, c),
        openrac::UiItem::choice_of("Player 2 ammo", {"Shared", "Free"}, g.free_ammo ? 1 : 0),
        openrac::UiItem::choice_of("Rope length", metres(shown_ropes), index_of(shown_ropes, g.rope_length)),
        openrac::UiItem::choice_of("Rope stiffness", {"Soft", "Medium", "Stiff"}, static_cast<std::uint32_t>(g.rope_stiffness)),
        openrac::UiItem::choice_of("Max distance", metres(shown_maxes), index_of(shown_maxes, g.max_distance)),
        openrac::UiItem::button("Bring Player 2 back", g.p2.active),
    };
    page.set(content);
    if (g_mod)
        g_mod->info("pause menu page: rope " + metres({g.rope_length})[0] + ", max distance " + metres({g.max_distance})[0]);
}

void set_colour(openrac::Mod& mod, const std::string& c) {
    colour = c;
    g.tint = tint_of(c);
    if (!g.p2.active || !g.p2.moby) return;
    if (g.tint) mod.moby_material(g.p2.moby, OPENRAC_MOBY_MATERIAL_PAINT_AT(1), g.tint);
    else mod.moby_material(g.p2.moby, OPENRAC_MOBY_MATERIAL_NONE);
}

void set_layout(bool stacked) {
    if (views::s.stacked == stacked) return;
    views::s.stacked = stacked;
    views::reset_frames();
}

// The settings as the launcher holds them now.
void read(openrac::Mod& mod) {
    set_layout(mod.setting<std::string>("layout") == "top_bottom");
    set_colour(mod, mod.setting<std::string>("p2_colour"));
    g.free_ammo = mod.setting<std::string>("p2_ammo") == "free";
    g.max_distance = mod.setting<int>("max_distance");
    g.rope_length = mod.setting<int>("rope_length");
    g.rope_stiffness = stiffness_of(mod.setting<std::string>("rope_stiffness"));
}

void event(openrac::Mod& mod, const openrac::UiPage&, const openrac::UiEvent& e) {
    if (e.is(OPENRAC_UI_SHOW)) return show();
    if (e.is(OPENRAC_UI_CHOOSE) && e.item() == kRecall) {
        g.recall = true;   // the next tick of play brings him back
        mod.info("pause menu: player 2 called back");
        return;
    }
    if (!e.is(OPENRAC_UI_CHANGE)) return;
    const auto v = static_cast<std::size_t>(std::max(0, e.value()));
    bool kept = true;
    switch (e.item()) {
    case kLayout:
        set_layout(v == 1);
        kept = mod.set_setting("layout", std::string(v == 1 ? "top_bottom" : "side_by_side"));
        break;
    case kColour:
        set_colour(mod, kColourKeys[std::min<std::size_t>(v, 3)]);
        kept = mod.set_setting("p2_colour", colour);
        break;
    case kAmmo:
        g.free_ammo = v == 1;
        kept = mod.set_setting("p2_ammo", std::string(v == 1 ? "free" : "shared"));
        break;
    case kRope:
        g.rope_length = shown_ropes[std::min(v, shown_ropes.size() - 1)];
        kept = mod.set_setting("rope_length", g.rope_length);
        break;
    case kStiffness:
        g.rope_stiffness = static_cast<int>(std::min<std::size_t>(v, 2));
        kept = mod.set_setting("rope_stiffness", std::string(kStiffnessKeys[g.rope_stiffness]));
        break;
    case kMax:
        g.max_distance = shown_maxes[std::min(v, shown_maxes.size() - 1)];
        kept = mod.set_setting("max_distance", g.max_distance);
        break;
    default:
        return;
    }
    mod.info("pause menu: item " + std::to_string(e.item()) + " set to choice " + std::to_string(v) +
             (e.item() == kRope ? " (rope " + std::to_string(g.rope_length) + " m)" : "") +
             (e.item() == kMax ? " (max distance " + std::to_string(g.max_distance) + " m)" : "") +
             (kept ? "" : " (this run only: the launcher's list was not changed)"));
}

void start(openrac::Mod& mod) {
    colour = mod.setting<std::string>("p2_colour");
    if (mod.has_settings_set()) mod.on_settings([&mod] { read(mod); });
    if (!mod.has_ui() || !mod.has_pause_items()) {
        mod.info("pause menu: this port has no mod pages; the settings are in the launcher only");
        return;
    }
    page = mod.ui_page([&mod](const openrac::UiPage& pg, const openrac::UiEvent& e) { event(mod, pg, e); });
    mod.ui_pause_item("Split Screen", page);
}

}  // namespace options

void load_rac1(openrac::Mod& mod) {
    g_mod = &mod;
    if (!mod.setting<bool>("split")) return;
    g.disc = rac1_disc(mod.version());
    g.pad_update = mod.required_function<PadUpdateFn>(g.disc.pad_update);
    g.save_hero.resize(g.disc.hero_size);
    g.save_pad.resize(g.disc.pad_size);
    g.save_aux.resize(g.disc.aux_size);
    g.autojoin = mod.setting<bool>("debug_autojoin");
    g.tint = options::tint_of(mod.setting<std::string>("p2_colour"));
    mod.hook<openrac::rac1::Hud_QuickSelect_Update>([&mod](auto original, std::uint32_t selector) {
        g.selector = selector;
        if (!g.ring_p2 || g.updating_p2 || !g.p2.active) return original(selector);
        as_player2(mod, true, [&] { original(selector); });
        static bool said = false;
        if (!said) mod.info("the weapon wheel runs for player 2");
        said = true;
        const std::int32_t slot = mod.memory().read<std::int32_t>(selector + kSelectorSlot);
        if (!g.place.empty() && slot != views::s.wheel.slot && slot >= 0)
            mod.info("player 2's wheel: slot " + std::to_string(slot));
        views::s.wheel.slot = slot;
    });
    mod.hook<openrac::rac1::Hero_TakeDamage>([](auto original, std::int32_t amount) {
        if (g.p1_fell && !g.updating_p2 && !g.p2.lent_hero) return;   // US-34: out of play, not hit (a lend's hero is P2's)
        original(amount);
    });
    // BUG-9: the deaths the port's hold leaves to the game remake the level from its checkpoint: the
    // death descent (0x7C: Orxon's pits and sludge) and sinking (0x7F). Player 1's while Player 2
    // is up becomes a death on his feet (0x3D, his health 0), which the hold keeps down and the
    // mod brings back beside Player 2 (US-34). A fatal fall stays US-34's pit check's. Player 2's
    // own (his update) already ends at his health 0, his own down and back.
    mod.hook<openrac::rac1::Hero_EnterMoveState>([&mod](auto original, std::int32_t state, std::int32_t force) -> std::int32_t {
        if (g.updating_p2 || g.p2.lent_hero || !logic::remakes_level(state) || g.phase != OPENRAC_PLAY_PLAYING || !g.p2.active ||
            !g.p2.hero[kHeroHealth] || g.p1_revive != OPENRAC_REVIVE_HOLD)
            return original(state, force);
        if (g.p1_fell) return 0;   // out of play beside Player 2 already
        mod.memory().write<std::uint8_t>(g.disc.hero + kHeroHealth, 0);
        const auto r = original(kStateDying, force ? force : 1);
        mod.info("player 1's death in state 0x" + logic::hex(state) + " held as one on his feet (" + std::to_string(r) + ")");
        return r;
    });
    mod.hook<openrac::rac1::FollowCamera_ApplyOverrides>([&mod](auto original, std::uint32_t camera) {
        unlock_latch(mod);   // BUG-5: the tick's own camera turns as ever
        const auto data = mod.memory().read<std::uint32_t>(camera + kCameraData);
        g.camera_data = data >= 0x100000u && data + kCameraLock + 4 <= kGameMemory ? data : 0;
        g.camera_loads = mod.play_status().loads;
        original(camera);
    });
    mod.hook<openrac::rac1::Hud_QuickSelect_Draw>([&mod](auto original, std::uint32_t panel) -> std::int32_t {
        if (!g.p2.active || !g.selector || !mod.memory().read<std::uint8_t>(g.selector + kSelectorOpen)) return original(panel);
        // US-32/33: the wheel shows in its player's half; the split stays.
        if (!g.place.empty() && views::s.wheel.game <= 0)   // tests: as it opens
            mod.info(std::string("the weapon wheel shows in player ") + (g.ring_p2 ? "2" : "1") + "'s half");
        views::s.wheel.game = 3;   // and a little after: the 2D picture shown is a frame late
        views::s.wheel.panel = g.ring_p2 ? 1 : 0;
        std::int32_t r = 0;
        g.in_wheel_draw = true;
        if (!g.ring_p2) r = original(panel);
        else as_player2(mod, false, [&] { r = original(panel); });
        g.in_wheel_draw = false;
        return r;
    });
    // The wheel writes its middle (the item's name) only now and then with the split on; the mod
    // writes it when the game does not (wheel_text).
    mod.hook<openrac::rac1::msg_string>([](auto original, std::int32_t id) -> std::int32_t {
        if (g.in_wheel_draw) g.wheel_named = g.tick;
        return original(id);
    });
    g.free_ammo = mod.setting<std::string>("p2_ammo") == "free";
    mod.hook<openrac::rac1::Weapon_TakeAmmo>([](auto original, std::int32_t item, std::int32_t amount) -> std::int32_t {
        if (!g.place.empty() && amount > 0)
            g_mod->info("take_ammo item " + std::to_string(item) + " amount " + std::to_string(amount) + (g.updating_p2 ? " (P2)" : " (P1)") + " tick " + std::to_string(g.tick));
        if (g.updating_p2 && amount > 0) {
            // A shot of Player 2's: the mobys this and his next updates make are his.
            g.shot_window = kShotWindow;
            if (g.free_ammo) return 1;
        }
        return original(item, amount);
    });
    g.max_distance = mod.setting<int>("max_distance");
    g.rope_length = mod.setting<int>("rope_length");
    g.rope_stiffness = options::stiffness_of(mod.setting<std::string>("rope_stiffness"));
    g.demo = mod.setting<bool>("debug_p2_demo");
    g.stage = mod.setting<int>("debug_stage");
    g.refs_mask = mod.setting<int>("debug_refs");
    g.anim_trace = mod.setting<int>("debug_anim");
    g.place = mod.setting<std::string>("debug_p2_place");
    g.debug_p1_health = mod.setting<int>("debug_p1_health");
    views::s.own_fov = mod.setting<bool>("debug_own_fov");
    {
        const auto st = mod.setting<std::string>("debug_p1_state");   // "STATE:TICKS"
        const auto colon = st.find(':');
        if (colon != std::string::npos) {
            g.debug_p1_state = std::stoi(st.substr(0, colon), nullptr, 0);
            g.debug_p1_state_at = std::stoi(st.substr(colon + 1));
        }
    }
    g.debug_p2_kill = mod.setting<int>("debug_p2_kill");
    g.debug_p1_item = mod.setting<int>("debug_p1_item");
    g.debug_p2_health = mod.setting<int>("debug_p2_health");
    // Experiments: more ranges to swap, "addr:size,addr:size" (this level's addresses).
    for (std::string list = mod.setting<std::string>("debug_swap"); !list.empty();) {
        const auto comma = list.find(',');
        const std::string item = list.substr(0, comma);
        list = comma == std::string::npos ? "" : list.substr(comma + 1);
        const auto colon = item.find(':');
        if (colon == std::string::npos) continue;
        const auto at = static_cast<openrac::gaddr>(std::stoul(item.substr(0, colon), nullptr, 0));
        const auto size = static_cast<std::uint32_t>(std::stoul(item.substr(colon + 1), nullptr, 0));
        if (size && size <= 0x1000) {
            g_extras.push_back({at, size});
            mod.info("debug_swap: also swapping " + item);
        }
    }

    if (mod.setting<bool>("debug_probe")) probe::start();
    g.magnet_probe = mod.setting<int>("debug_magnet");
    g.debug_unlock = mod.setting<int>("debug_unlock");
    if (const auto t = mod.setting<std::string>("debug_travel"); !t.empty())
        std::sscanf(t.c_str(), "%d:%d", &g.debug_travel_to, &g.debug_travel_at);

    writeset::w.on = mod.setting<bool>("debug_writeset");
    // US-36: the menu Player 2 opened at a vendor is the remote vendor's way in, whose list leaves out
    // what is for sale: at the vendor itself, his list is the vendor's own, as for Player 1.
    mod.hook<openrac::rac1::Vendor_BuildItemList>([&mod](auto original, std::int32_t skip_unflagged) {
        if (g.p2_vendor && skip_unflagged) {
            static bool said = false;
            if (!said) mod.info("player 2's vendor menu lists what is for sale");
            said = true;
            skip_unflagged = 0;
        }
        original(skip_unflagged);
    });
    mod.hook<openrac::rac1::Hero_Update>([&mod](auto original) {
        unlend(mod);   // BUG-7: Player 1's own hero, never Player 2's lent one
        air_restore(mod);   // BUG-22: and his own air
        const bool ws = writeset::w.on && mod.play_status().phase == OPENRAC_PLAY_PLAYING;
        if (ws && writeset::w.updates == 0 && writeset::w.before.empty())
            mod.info("writeset: hero aux block 0x17A780 (level 0) is " +
                     std::to_string(mod.relocate_level(0, 0x17A780u)) + " in this level");
        if (ws) writeset::begin(mod);
        std::vector<bool> before;
        if (!g.place.empty() && g.p2.active) {   // tests: P1's new bolts
            before.assign(1024, false);
            for (const auto& m : mod.moby_list())
                if (m.slot >= 0 && m.slot < 1024) before[m.slot] = true;
        }
            {
                HideTriangle hidden(mod);   // BUG-4
                original();
            }
        if (!g.place.empty() && g.debug_p1_state && g.playing == g.debug_p1_state_at && g.p2.active) {   // tests: BUG-9
            mod.info("debug: player 1 into state 0x" + logic::hex(g.debug_p1_state));
            mod.hook_entry<openrac::rac1::Hero_EnterMoveState>()(g.debug_p1_state, 2);
        }
        if (!before.empty())
            for (const auto& m : mod.moby_list())
                if (m.slot >= 0 && m.slot < 1024 && !before[m.slot]) {
                    report_bolt(mod, "P1", m);
                    mod.info("P1 made class " + std::to_string(m.oclass) + " in slot " + std::to_string(m.slot) + " tick " + std::to_string(g.tick));
                }
        if (ws) writeset::end(mod);
        if (!g.p2.active || !g.p2.hero[kHeroHealth]) return;
        const auto status = mod.play_status();
        if (status.phase != OPENRAC_PLAY_PLAYING || status.loads != g.p2.loads) return;
        if (g.stage == 1) return;   // debug: the figure only, no update of his
        update_player2(mod, [&] { original(); });
        air_meter(mod);
    });
    mod.on_pad([](int port, std::uint8_t* report, int size) {
        probe::pad(port, report, size);
        if (port == 0 && g.p1_fell && size >= 6) {   // US-34: out of play, his controller does nothing
            report[0] = report[1] = 0xFF;
            report[2] = report[3] = report[4] = report[5] = 0x80;
            for (int i = 6; i < size && i < 18; ++i) report[i] = 0;
        }
        if (port == 0) {
            // US-32: controller 2's Triangle opens the game's own wheel, for him (wheel_owner).
            const bool p1_triangle = !(report[1] & 0x10);
            if (p1_triangle) {
                g.tri_p1 = g.tick;
                g.ring_p2 = false;   // controller 1 takes it
            } else if (g.p2_triangle && g.p2.active && g.phase == OPENRAC_PLAY_PLAYING && !g.p2_menu && !g.menu_ask &&
                       g.tick - g.p2_near_use > 2) {   // US-36: near a vendor his Triangle is for it
                if (!g.ring_p2) g.ring_tail = 0;
                g.ring_p2 = true;
                g.tri_given = g.tick;
                report[1] &= static_cast<std::uint8_t>(~0x10);
            }
            if (g.menu_ask > 0) {   // Player 2 opens the pause menu
                report[0] &= static_cast<std::uint8_t>(~OPENRAC_PAD_START);
                --g.menu_ask;
            } else if (g.p2_menu && g.p2_report_size) {
                std::memcpy(report, g.p2_report, static_cast<std::size_t>(std::min(size, g.p2_report_size)));
            } else if (g.p2_vendor == 2 && g.p2_report_size >= 6 && size >= 6 &&
                       (g.p2_vendor_armed || (g.p2_vendor_armed = (g.p2_report[1] & 0x10) != 0))) {   // US-36: both steer the vendor
                report[0] &= g.p2_report[0];   // a clear bit is held: either's press counts
                report[1] &= g.p2_report[1];
                for (int i = 2; i < 6; ++i)    // the stick further from rest
                    if (std::abs(g.p2_report[i] - 128) > std::abs(report[i] - 128)) report[i] = g.p2_report[i];
            }
            return;
        }
        if (port != 1 || size < 2) return;
        if (g.demo) demo_pad(report, size);
        g.p2_report_size = std::min<int>(size, sizeof g.p2_report);
        std::memcpy(g.p2_report, report, static_cast<std::size_t>(g.p2_report_size));
        const bool start_now = !(report[0] & OPENRAC_PAD_START);
        if (start_now && !g.p2_start_was && g.p2.active && !g.p2_menu && g.phase == OPENRAC_PLAY_PLAYING && !g.menu_ask)
            g.menu_ask = 3;
        g.p2_start_was = start_now;
        g.start |= !(report[0] & OPENRAC_PAD_START);
        g.select |= !(report[0] & OPENRAC_PAD_SELECT);
        // BUG-13: in the Trespasser's puzzle Down picks the next ring: the game's, not the recall's.
        const bool in_puzzle = g.p2.active && g.p2.use_slot >= 0;
        if (!in_puzzle) g.down |= !(report[0] & OPENRAC_PAD_DOWN);
        const bool tri_now = !(report[1] & 0x10);
        if (tri_now && !g.p2_triangle) g.p2_tri_down = g.tick;
        g.p2_triangle = tri_now;
        report[0] |= OPENRAC_PAD_START | OPENRAC_PAD_SELECT | (in_puzzle ? 0 : OPENRAC_PAD_DOWN);
        // The Visibomb flies its missile from the game's one camera: fired by Player 2 it took
        // Player 1's half. With it selected, his Circle is held back (the button word's bit 13).
        std::int32_t his_item = 0;
        if (g.p2.active) std::memcpy(&his_item, g.p2.hero.data() + kSelectedItem, sizeof his_item);
        if (his_item == kVisibomb) {
            if (!(report[1] & 0x20) && !g.said_visibomb) {
                g_mod->info("player 2 can't fire the Visibomb (it takes the game's camera)");
                g.said_visibomb = true;
            }
            report[1] |= 0x20;
        }
    });
    if (mod.api().on_moby_update(mod.handle(), &world_update, &mod) != OPENRAC_HOOK_OK)
        mod.warn("Enemy targeting unavailable, another mod may own moby updates");
    if (!g.place.empty())   // tests: every hit the game posts
        mod.on_moby_hit([](void* user, const openrac_hit* h) -> int {
            auto& mod = *static_cast<openrac::Mod*>(user);
            char b[200];
            std::snprintf(b, sizeof b, "hit: victim %d attacker %d mask 0x%x damage %.1f at %.2f,%.2f,%.2f%s", h->victim, h->attacker,
                          h->mask, h->damage, h->position[0], h->position[1], h->position[2],
                          g.updating_p2 ? " (in P2's update)" : "");
            mod.info(b);
            return 0;
        }, &mod);
    views::start(mod, mod.setting<int>("split_lines"));
    camset::on = mod.setting<bool>("debug_camset");
    mod.hook<openrac::rac1::Level_UpdatePlay>([&mod](auto original) {
        unlock_latch(mod);
        take_projection(mod);
        original();
        p2_camera(mod);
        tick_cameras_now(mod);
        first_person(mod);
        widen(mod);
        if (camset::on && mod.play_status().phase == OPENRAC_PLAY_PLAYING) {   // tests: what the camera writes
            static auto camera_update = mod.function<void (*)()>("func_L00_001ED428");
            if (camera_update) camset::run(mod, [] { camera_update(); });
        }
    });
    options::start(mod);
    mod.on_frame([&mod] { frame(mod); });
    mod.info("loaded");
}

void load(openrac::Mod& mod) {
    if (mod.game() == "rac1") return load_rac1(mod);
    throw openrac::Error("this mod is not for " + std::string(mod.game()));
}

}  // namespace

OPENRAC_MOD_CPP("rac1-splitscreen", "0.1.0", load)
