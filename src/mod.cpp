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
#include <cstdio>
#include <cstring>
#include <functional>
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
    if (v == "pal") return Disc{0x0013F450u, 0x23B0u, 0x0013CA40u, 0x350u, "func_00217F68", 0x0017A780u, 0xD10u, 0x001672D8u, 0x0016CF40u};
    throw openrac::Error("this disc (" + std::string(v) + ") is not supported yet");
}

constexpr std::uint32_t kHeroPos = 0x80;
constexpr std::uint32_t kHeroMoby = 0x2080;
constexpr std::uint32_t kHeroState = 0x2084;
constexpr std::uint32_t kSelectedItem = 0x2310;  // PAL: Circle selection, including while holding the wrench
constexpr std::uint32_t kHeroHealth = 0x22A8;  // PAL: 4 -> 3 on hero_hurt(1)
constexpr std::uint32_t kPadRightStick = 0x100;   // floats rx, ry (probe: 0x13CB40)
// Pointers to the item mobys (write-set probe: those mobys change every tick with his).
constexpr std::uint32_t kHeroItemMobys[] = {0x1090, 0x1180, 0x1184, 0x1188, 0x118C};
constexpr std::uint32_t kPadPort = 0x194;
constexpr std::uint32_t kMobyPvars = 0x78;   // the class's own data (a bolt's: 0x80 bytes, its owner at +0x20)
constexpr std::uint32_t kShotPvarsScan = 0x80;
constexpr std::uint32_t kMobySize = 0x100;   // assumption, checked at join against the hero moby
// The bounding sphere MobyProc culls by (x y z r, game units: 1024 a metre), and the moby's draw
// distance in metres (the port's game/common/moby_proc.cpp).
constexpr std::uint32_t kMobySphere = 0x00, kMobyDrawDistance = 0x32;
constexpr std::uint32_t kMobyPos = 0x10;
constexpr std::uint32_t kMobyAnimSpeed = 0x58;  // PAL: speed for the world's automatic animation pass
constexpr std::uint32_t kMobyStrayWord = 0x9C;   // see update_player2
constexpr std::uint32_t kMobyChain = 0x64;   // the manipulator list (the game's update walks it)

using PadUpdateFn = void (*)(std::uint32_t);

// Globals outside the hero struct that his update writes every tick (write-set probe, Novalis, PAL):
// the renderer reads some of them for his pose. Assumption: the same addresses in every level.
struct Extra { openrac::gaddr at; std::uint32_t size; };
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
    logic::FollowCam cam;
    logic::Vec3 last_pos;
    float stick[2] = {};   // his right stick this tick, from his pad struct
    float fall_z = 0;      // his height at the last fall check (every 10 ticks)
    float fall_top = 0;    // where his current fall began
    std::uint32_t chain = 0;      // his moby's manipulator list, kept here between his updates
    std::uint32_t last_chain = 0; // debug trace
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
    int max_distance = 30;
    int rope_length = 15;              // US-22; 0 for none
    struct Rope { std::vector<int> props; std::uint32_t loads = ~0u; bool shown = false, refused = false; } rope;
    int rope_held = 0;                 // ticks the rope held Player 2 (a log now and then)
    int carry_health = 0;
    int respawn = 0;
    std::uint8_t best_health = 4;
    std::uint32_t tint = 0;
    bool recall = false;
    std::vector<float> eyes = std::vector<float>(3);
    std::uint32_t playing = 0;   // ticks in play in a row
    Player2 p2;
    std::vector<std::uint8_t> save_hero, save_pad, save_aux;   // Player 1's, during Player 2's update
    std::uint32_t tick = 0;
    openrac::gaddr save_moby = 0;
    int refs_mask = 0;
    std::uint32_t touched_ticks = 0;   // Player 1's moby, during Player 2's update
    std::uint32_t stray_writes = 0;
    int anim_trace = 0;                // debug: ticks of P1's and P2's animation to log
    std::string place;                 // debug: where Player 2 joins ("near:<class>", "below:<units>")
    logic::TurnSpring spring;          // the level's camera turn (read_spring)
    struct Widened { std::int32_t slot, oclass; float radius; std::int16_t distance; };
    std::vector<Widened> widened;      // mobys around Player 2 drawn from Player 1's camera (widen)
    int widen_level = -2;
    bool p2_shot = false;              // Player 2 spent ammo in this update
    std::vector<bool> live_before;     // the mobys alive then, by slot
    int place_slot = -1;               // debug: the moby he was put beside
    bool place_gone = false;
    bool bypass = false;               // camera_visibility_bypass asked for
    std::uint32_t bypass_loads = 0;
};

Ctx g;

float rd(const openrac::Mod& mod, openrac::gaddr a) { return mod.memory().read<float>(a); }

std::string vec(const float* v) {
    char b[64];
    std::snprintf(b, sizeof b, "%.2f,%.2f,%.2f", v[0], v[1], v[2]);
    return b;
}

void leave(openrac::Mod& mod, const char* why) {
    if (!g.p2.active) return;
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
    mod.play_eyes({});
    views::reset_frames();
    if (g.p2.loads == mod.play_status().loads && g.p2.figure >= 0) mod.figure_remove(g.p2.figure);
    g.p2 = Player2{};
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
    const auto colon = spec.find(':', 5);   // "near:<class>:<metres>", 1.6 by default
    const float away = colon == std::string::npos ? 1.6f : std::stof(spec.substr(colon + 1));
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
            float spot[3] = {m->position[0] + dx * away, m->position[1] + dy * away, m->position[2] + 0.5f};
            if (away > 2.0f) {
                const float from[3] = {spot[0], spot[1], m->position[2] + 3.0f}, to[3] = {spot[0], spot[1], m->position[2] - 3.0f};
                openrac_line_hit hit{};
                if (!(mod.collision_line(from, to, hit, OPENRAC_LINE_LEVEL) && hit.hit)) continue;
                if (hit.point[2] < m->position[2] - 1.0f || hit.point[2] > m->position[2] + 1.5f) continue;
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
    if (!p1_spec.empty() && place_by(mod, p1_spec, spot, yaw)) {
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
                std::snprintf(b, sizeof b, "debug target: slot %d class %d state 0x%x flags 0x%x", m.slot, m.oclass, m.state, m.flags);
                mod.info(b);
                return;
            }
            break;
        }
    g.place_gone = true;
    mod.info("debug target: slot " + std::to_string(g.place_slot) + " destroyed");
}

// Player 2 joins beside Player 1: a copy of his hero struct and pad struct, a figure as his moby.
void join(openrac::Mod& mod) {
    const auto mem = mod.memory();
    const auto st = mod.play_status();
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
    mod.info("join: hero moby " + std::to_string(hmoby) + " slot " + std::to_string(hslot) + ", figure " +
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
    // The mobys he holds and wears (Clank on his back, the wrench, the weapon) are Player 1's: no
    // pointers to them in Player 2's copy, so his own update makes his own.
    if (g.stage != 5)
        for (auto off : kHeroItemMobys) std::memset(p.hero.data() + off, 0, sizeof(openrac::gaddr));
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
    if (g.carry_health) {
        p.hero[kHeroHealth] = static_cast<std::uint8_t>(g.carry_health);
        g.carry_health = 0;
        views::announce("Player 2 caught up");
    } else {
        p.hero[kHeroHealth] = g.best_health;
        views::announce("Player 2 joined");
    }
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
    if (!g.p2.active || !views::s.want || !g.p2.cam.has_focus || !g.p2.table) return;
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
    const logic::Vec3 eye2 = logic::cam_eye(g.p2.cam, g.p2.cam.focus, g.p2.cam.distance);
    for (const auto& m : mod.moby_list()) {
        if (m.slot < 0 || m.slot >= 4096) continue;
        const openrac::gaddr at = g.p2.table + static_cast<std::uint32_t>(m.slot) * kMobySize;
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

// The rope (US-22): how fast it pulls Player 2 after Player 1 (Ratchet runs about 0.1 a tick), how
// it looks, and from how far before its length it shows.
constexpr float kRopePull = 0.2f;
constexpr int kRopeSegments = 16;
constexpr float kRopeThickness = 0.06f;
constexpr float kRopeShowBefore = 4.0f;
constexpr float kRopeWaist = 0.9f;   // tied this high above the feet

bool rope_on() { return g.rope_length > 0 && g.rope_length < g.max_distance; }

// After Player 2's update, with his state in the game's hero struct: the rope holds him.
void rope_hold(openrac::Mod& mod, std::uint8_t* hero, const Player2& p) {
    if (!rope_on() || !p.ticks) return;
    logic::Vec3 anchor, before, now;
    std::memcpy(&anchor, g.save_hero.data() + kHeroPos, sizeof anchor);
    std::memcpy(&before, p.hero.data() + kHeroPos, sizeof before);
    std::memcpy(&now, hero + kHeroPos, sizeof now);
    const float length = static_cast<float>(g.rope_length);
    auto held = logic::rope_hold(anchor, before, now, length, kRopePull);
    if (!held.moved) return;
    // Pulled through a wall he is not: there the rope only holds him, and stretches as Player 1
    // goes on, until it snaps at Max distance.
    const float a[] = {now.x, now.y, now.z + kRopeWaist}, b[] = {held.pos.x, held.pos.y, held.pos.z + kRopeWaist};
    openrac_line_hit hit{};
    if (mod.collision_line(a, b, hit, OPENRAC_LINE_LEVEL) && hit.hit) {
        held = logic::rope_hold(anchor, before, now, length, 0.0f);
        if (!held.moved) return;
    }
    std::memcpy(hero + kHeroPos, &held.pos, sizeof held.pos);
    std::memcpy(mod.memory().pointer(p.moby + kMobyPos), &held.pos, sizeof held.pos);
    if (g.rope_held++ % 600 == 0) mod.info("the rope holds player 2 (" + std::to_string(g.rope_held) + " ticks so far)");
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
        char line[96];
        std::snprintf(line, sizeof line, "rope: %.2f m between them (length %d)", span, g.rope_length);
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
        const bool standing = mod.collision_line(a, b, hit, OPENRAC_LINE_LEVEL | OPENRAC_LINE_MOBYS, mod.figure_slot(p.figure)) && hit.hit;
        logic::cam_follow(p.cam, feet, standing);
    }
    const logic::Vec3 target = logic::cam_target(p.cam, p.cam.focus);
    const int own_slot = mod.figure_slot(p.figure);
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

// Player 2's tick: the game's pad update for controller 2 and its hero update, on his state.
// Tests: a new Blaster bolt's heading against the way to the moby the test placed a player by.
void report_bolt(openrac::Mod& mod, const char* who, const openrac_moby& m) {
    if (g.place.empty() || m.oclass != 305 || g.place_slot < 0) return;
    auto mem = mod.memory();
    const auto pvars = mem.read<std::uint32_t>(g.p2.table + static_cast<std::uint32_t>(m.slot) * kMobySize + kMobyPvars);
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
// bolt at pvars +0x20); one owned by another moby than the hero's is no player's, and hits nothing
// but him: the bolt stopped at a crate and broke nothing. The mobys new since he spent the ammo are
// his shot; every word of their pvars that is his moby becomes Player 1's.
void own_shot(openrac::Mod& mod) {
    g.p2_shot = false;
    auto mem = mod.memory();
    int changed = 0;
    for (const auto& m : mod.moby_list()) {
        if (m.slot < 0 || m.slot >= 1024 || g.live_before[m.slot]) continue;
        report_bolt(mod, "P2", m);
        const auto pvars = mem.read<std::uint32_t>(g.p2.table + static_cast<std::uint32_t>(m.slot) * kMobySize + kMobyPvars);
        if (pvars < 0x100000u || pvars >= 0x2000000u) continue;
        for (std::uint32_t off = 0; off < kShotPvarsScan; off += 4)
            if (mem.read<std::uint32_t>(pvars + off) == g.p2.moby) {
                mem.write<std::uint32_t>(pvars + off, g.save_moby);
                ++changed;
            }
    }
    static int logged = 0;
    if (changed && logged < 3) {
        ++logged;
        mod.info("P2's shot: " + std::to_string(changed) + " owner reference(s) moved to Player 1's moby");
    }
}

void update_player2(openrac::Mod& mod, const std::function<void()>& original) {
    const auto mem = mod.memory();
    Player2& p = g.p2;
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
    const openrac::gaddr cam_yaw = mod.relocate_level(1, g.disc.cam_yaw);
    const float save_yaw = mem.read<float>(cam_yaw);
    mem.write<float>(cam_yaw, p.cam.yaw);

    // Share only the selection. The game switches P2’s held object on Circle.
    std::memcpy(p.hero.data() + kSelectedItem, hero + kSelectedItem, sizeof(std::int32_t));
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
    g.updating_p2 = true;
    original();
    g.updating_p2 = false;

    if (g.p2_shot) own_shot(mod);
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
    // while idle). Between his updates his body is drawn without them; his update gets them back.
    if (unlink) {
        p.chain = mem.read<std::uint32_t>(p.moby + kMobyChain);
        mem.write<std::uint32_t>(p.moby + kMobyChain, 0);
    }

    // Player 2's update now and then writes a counter (moby +0x9C) into Player 1's moby rather than
    // his own (seen in Novalis about one tick in 30; by which path is not known): it goes to his.
    std::uint8_t* now1 = static_cast<std::uint8_t*>(mem.pointer(g.save_moby));
    if (std::memcmp(now1 + kMobyStrayWord, p1m + kMobyStrayWord, 4)) {
        std::memcpy(mem.pointer(p.moby + kMobyStrayWord), now1 + kMobyStrayWord, 4);
        std::memcpy(now1 + kMobyStrayWord, p1m + kMobyStrayWord, 4);
        if (++g.stray_writes == 1) mod.info("P2's update wrote P1's moby +0x9C: moved to his (first time)");
    }
    // Diagnostic: what else Player 2's update did to Player 1's moby (it should do nothing).
    std::string touched;
    for (std::uint32_t o = 0; (g.stage || writeset::w.on) && o < kMobySize; o += 4)
        if (std::memcmp(now1 + o, p1m + o, 4)) {
            std::uint32_t was, is;
            std::memcpy(&was, p1m + o, 4);
            std::memcpy(&is, now1 + o, 4);
            char b[64];
            std::snprintf(b, sizeof b, " +0x%X %08x->%08x", o, was, is);
            touched += b;
        }
    if (!touched.empty()) {
        ++g.touched_ticks;
        if (g.touched_ticks <= 3 || g.touched_ticks % 120 == 0)
            mod.warn("P2's update changed P1's moby at" + touched + " (" + std::to_string(g.touched_ticks) + " ticks)");
    }

    for (openrac::gaddr a : p.moby_refs)
        if (mem.read<std::uint32_t>(a) == p.moby) mem.write<std::uint32_t>(a, g.save_moby);
    mem.write<float>(cam_yaw, save_yaw);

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
    std::memcpy(hero, g.save_hero.data(), g.save_hero.size());
    std::memcpy(pad, g.save_pad.data(), g.save_pad.size());
    if (p.invulnerable) --p.invulnerable;
    ++p.ticks;
    step_camera(mod);
}

// The SDK calls this around each world object's update. It restores P1 after
// a stand-in update. Only transfer the effect on P2's health back to his copy.
int world_update(void* context, int slot, int phase) {
    auto& p = g.p2;
    if (!p.active || !views::s.want || slot < 0 || (views::s.perf & views::kPerfNoStandIn)) return 0;
    auto& mod = *static_cast<openrac::Mod*>(context);
    if (phase == OPENRAC_MOBY_AFTER) {
        if (p.target_slot != slot) return 0;
        p.target_slot = -1;
        openrac_stand_in result{};
        if (!mod.hero_stand_in_read(result)) return 0;
        auto& hp = p.hero[kHeroHealth];
        if (p.target_class == logic::kNanotech) {
            if (result.health > hp) {
                hp = static_cast<std::uint8_t>(std::min(result.health, static_cast<int>(g.best_health)));
                mod.info("P2 healed to " + std::to_string(hp));
            }
            return 0;
        }
        if (logic::shared_bolt(p.target_class)) return 0;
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
    if (!enemy && !logic::pickup_for_second(id, p.hero[kHeroHealth], g.best_health)) return 0;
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
    openrac_stand_in as{};
    std::memcpy(as.position, p.hero.data() + kHeroPos, sizeof as.position);
    std::memcpy(&as.state, p.hero.data() + kHeroState, sizeof as.state);
    as.health = p.hero[kHeroHealth];
    if (mod.hero_stand_in_as(as, p.figure)) {
        p.target_slot = slot;
        p.target_class = id;
        if (enemy && !p.targeted) {
            p.targeted = true;
            mod.info("P2 targeted by class " + std::to_string(id));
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

void frame(openrac::Mod& mod) {
    probe::frame(mod);
    unwiden(mod);
    ++g.tick;
    views::s.tick = g.tick;
    const auto st = mod.play_status();
    if (g.p2.active && st.loads != g.p2.loads) {
        leave(mod, "the level was made again");
        g.rejoin = true;
        g.playing = 0;
    }
    if (st.phase == OPENRAC_PLAY_FRONT_END) {
        if (g.p2.active) leave(mod, "returned to title");
        g.best_health = 4;
        g.rejoin = g.recall = false;
        g.respawn = g.carry_health = 0;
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
    const auto health = mod.memory().read<std::uint8_t>(g.disc.hero + kHeroHealth);
    // The port reports current HP only. Track upgrades observed during play.
    if (health > g.best_health && health <= 8) g.best_health = health;
    if (g.p2.active && !g.p2.hero[kHeroHealth]) {
        leave(mod, "out of health");
        g.respawn = 180;
        g.recall = false;
        mod.play_notice("Player 2 returns in 3 seconds");
    } else if (g.respawn && health) {
        if (--g.respawn == 0) g.rejoin = true;
    }
    if (!g.p2.active) {
        // The game normally reads only port 0. Poll port 1 through its pad routine,
        // restoring P1's pad before any gameplay code runs.
        auto* pad = static_cast<std::uint8_t*>(mod.memory().pointer(g.disc.pad));
        std::memcpy(g.save_pad.data(), pad, g.save_pad.size());
        const std::uint32_t port = 1;
        std::memcpy(pad + kPadPort, &port, sizeof port);
        g.pad_update(g.disc.pad);
        std::memcpy(pad, g.save_pad.data(), g.save_pad.size());
    }
    const auto action = g.input.step(g.p2.active || g.respawn > 0, g.start, g.select, g.down);
    g.start = g.select = g.down = false;
    if (action == logic::SessionAction::leave) {
        g.autojoin = g.rejoin = g.recall = false;
        g.respawn = g.carry_health = 0;
        leave(mod, "Select held");
        mod.play_notice("Player 2 left");
    } else if (!g.p2.active && !g.respawn && health && (action == logic::SessionAction::join || ((g.autojoin || g.rejoin) && g.playing > 120))) {
        join(mod);
        if (g.p2.active) g.rejoin = false;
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
            if (g.p2.fall_z - at.z > 1.0f) {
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
                g.p2.hero[kHeroHealth] = 0;   // the out-of-health path respawns him in 3 seconds
                mod.info("player 2 fell out of the world on his last health point");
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
            if (g.recall || (g.p2.ticks >= 60 && logic::beyond_tether(feet, g.p2.last_pos, static_cast<float>(g.max_distance)))) {
                // A fresh hero copy clears momentum and old platform references.
                g.carry_health = g.p2.hero[kHeroHealth];
                leave(mod, g.recall ? "manual recall" : "distance limit");
                g.recall = false;
                join(mod);
                g.rejoin = !g.p2.active;
            }
        }
    }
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
        openrac_camera cam{};
        cam.size = sizeof cam;
        if (mod.camera_view(cam)) {
            const logic::Vec3 fwd{cam.forward[0], cam.forward[1], cam.forward[2]};
            const logic::Vec3 left{cam.left[0], cam.left[1], cam.left[2]};
            const logic::Vec3 up{cam.up[0], cam.up[1], cam.up[2]};
            const float handed = logic::handedness(fwd, left, up);
            const logic::Basis b1{fwd, left * -1.0f, up};
            float pos[3];
            std::memcpy(pos, g.p2.hero.data() + kHeroPos, sizeof pos);
            const logic::Vec3 eye2 = logic::cam_eye(g.p2.cam, g.p2.cam.has_focus ? g.p2.cam.focus : logic::Vec3{pos[0], pos[1], pos[2]},
                                                    g.p2.cam.distance);
            views::tick_cameras({{cam.eye[0], cam.eye[1], cam.eye[2]}, b1}, {eye2, logic::cam_basis(g.p2.cam, handed)});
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

void load_rac1(openrac::Mod& mod) {
    g_mod = &mod;
    if (!mod.setting<bool>("split")) return;
    g.disc = rac1_disc(mod.version());
    g.pad_update = mod.required_function<PadUpdateFn>(g.disc.pad_update);
    g.save_hero.resize(g.disc.hero_size);
    g.save_pad.resize(g.disc.pad_size);
    g.save_aux.resize(g.disc.aux_size);
    g.autojoin = mod.setting<bool>("debug_autojoin");
    const auto colour = mod.setting<std::string>("p2_colour");
    if (colour == "blue") g.tint = 0x54BCFF;
    if (colour == "green") g.tint = 0x6FFF88;
    if (colour == "rose") g.tint = 0xFF76B0;
    mod.hook<openrac::rac1::Hud_QuickSelect_Draw>([](auto original, std::uint32_t panel) {
        g.ring = true;
        return original(panel);
    });
    g.free_ammo = mod.setting<std::string>("p2_ammo") == "free";
    mod.hook<openrac::rac1::Weapon_TakeAmmo>([](auto original, std::int32_t item, std::int32_t amount) -> std::int32_t {
        if (g.updating_p2 && amount > 0) {
            // A shot of Player 2's: note the mobys alive now, his update makes the shot after this.
            if (!g.p2_shot) {
                g.p2_shot = true;
                g.live_before.assign(1024, false);
                for (const auto& m : g_mod->moby_list())
                    if (m.slot >= 0 && m.slot < 1024) g.live_before[m.slot] = true;
            }
            if (g.free_ammo) return 1;
        }
        return original(item, amount);
    });
    g.max_distance = mod.setting<int>("max_distance");
    g.rope_length = mod.setting<int>("rope_length");
    g.demo = mod.setting<bool>("debug_p2_demo");
    g.stage = mod.setting<int>("debug_stage");
    g.refs_mask = mod.setting<int>("debug_refs");
    g.anim_trace = mod.setting<int>("debug_anim");
    g.place = mod.setting<std::string>("debug_p2_place");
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

    writeset::w.on = mod.setting<bool>("debug_writeset");
    mod.hook<openrac::rac1::Hero_Update>([&mod](auto original) {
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
        original();
        if (!before.empty())
            for (const auto& m : mod.moby_list())
                if (m.slot >= 0 && m.slot < 1024 && !before[m.slot]) report_bolt(mod, "P1", m);
        if (ws) writeset::end(mod);
        if (!g.p2.active || !g.p2.hero[kHeroHealth]) return;
        const auto status = mod.play_status();
        if (status.phase != OPENRAC_PLAY_PLAYING || status.loads != g.p2.loads) return;
        if (g.stage == 1) return;   // debug: the figure only, no update of his
        update_player2(mod, [&] { original(); });
    });
    mod.on_pad([](int port, std::uint8_t* report, int size) {
        probe::pad(port, report, size);
        if (port != 1 || size < 2) return;
        if (g.demo) demo_pad(report, size);
        g.start |= !(report[0] & OPENRAC_PAD_START);
        g.select |= !(report[0] & OPENRAC_PAD_SELECT);
        g.down |= !(report[0] & OPENRAC_PAD_DOWN);
        report[0] |= OPENRAC_PAD_START | OPENRAC_PAD_SELECT | OPENRAC_PAD_DOWN;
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
    mod.hook<openrac::rac1::Level_UpdatePlay>([&mod](auto original) {
        original();
        widen(mod);
    });
    mod.on_frame([&mod] { frame(mod); });
    mod.info("loaded");
}

void load(openrac::Mod& mod) {
    if (mod.game() == "rac1") return load_rac1(mod);
    throw openrac::Error("this mod is not for " + std::string(mod.game()));
}

}  // namespace

OPENRAC_MOD_CPP("rac1-splitscreen", "0.1.0", load)
