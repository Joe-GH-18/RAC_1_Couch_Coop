// Pure logic of the mod: no game memory, no openrac calls, so tests/logic_test.cpp can check it
// on the host (ctest; the template's CI runs it on every push). Keep decisions and math here.
#pragma once
#include <cmath>

namespace logic {

// Overlay coordinates span 512 by 448 regardless of the window's pixel aspect.
struct Rect { float x, y, w, h; };
struct Split {
    int width, height;   // pixels per view
    Rect panels[2], divider;
};

inline Split split_layout(bool stacked, int lines, float aspect) {
    // Keep the total pixel budget constant when switching layouts. Scale both
    // axes together if an ultrawide window exceeds the SDK's overlay image limit.
    const float ratio = aspect * (stacked ? 2.0f : 0.5f);
    const float height = std::fmin(lines / (stacked ? 2.0f : 1.0f), 4096.0f / ratio);
    const int w = static_cast<int>(std::lround(height * ratio));
    const int h = static_cast<int>(std::lround(height));
    const float dx = stacked ? 0 : 256, dy = stacked ? 224 : 0;
    return {w > 0 ? w : 1, h > 0 ? h : 1,
            {{0, 0, 512 - dx, 448 - dy}, {dx, dy, 512 - dx, 448 - dy}},
            stacked ? Rect{0, 223.5f, 512, 1} : Rect{255.5f, 0, 1, 448}};
}

// How tall the split is drawn. `setting` 0 matches the game's picture (the viewport the port draws
// it into, `vw` by `vh`): each half is then exactly its size on screen and needs no smoothing,
// which saves the port building mipmaps of two new pictures every frame. A viewport that does not
// have the picture's shape (not the picture's) falls back to `fallback` lines, smoothed.
struct Lines { int lines; bool exact; };
inline Lines split_lines(int setting, int vw, int vh, float aspect, int fallback = 720) {
    if (setting > 0) return {setting, false};
    if (vw < 64 || vh < 64 || aspect <= 0) return {fallback, false};
    const float shape = static_cast<float>(vw) / static_cast<float>(vh);
    if (std::fabs(shape - aspect) > aspect * 0.03f) return {fallback, false};
    return {vh, true};
}

// The game's HUD in a half: its 640 x 480 picture at half its width on the whole window, the same in
// both layouts (a pixel of it is as wide as it is high on a 4:3 screen). In overlay units.
struct HudScale { float x, y; };
inline HudScale hud_scale(float aspect) { return {256.0f / 640, 256.0f / 512 * aspect * (448.0f / 640)}; }

// Where a column of the HUD strip goes in a half: the ammo at its left edge, the health in its
// middle, the bolts at its right edge. Side by side that is the strip as it is; a half as wide as
// the window has room between them.
constexpr float kHudLeft = 200, kHudRight = 440;   // the strip's three parts meet here
inline float hud_x(const Rect& r, float sx, float x, float part) {
    if (part < kHudLeft) return r.x + x * sx;
    if (part >= kHudRight) return r.x + r.w - (640 - x) * sx;
    return r.x + r.w / 2 + (x - 320) * sx;
}

// A box of the 2D picture (x0, y0, x1, y1) in a half, placed about its middle as on a full screen,
// but always all of it inside the half and below its first `top` units (the HUD strip): moved,
// and made smaller only if it is higher than the room there.
inline Rect fit_box(const Rect& r, const float* box, HudScale s, float top) {
    const float room = r.h - top;
    float w = (box[2] - box[0]) * s.x, h = (box[3] - box[1]) * s.y;
    const float k = std::fmin(1.0f, std::fmin(room / h, r.w / w));
    w *= k;
    h *= k;
    const float x = r.x + r.w / 2 + ((box[0] + box[2]) / 2 - 320) * s.x - w / 2;
    const float y = r.y + r.h / 2 + ((box[1] + box[3]) / 2 - 240) * s.y - h / 2;
    return {std::fmax(r.x, std::fmin(x, r.x + r.w - w)), std::fmax(r.y + top, std::fmin(y, r.y + r.h - h)), w, h};
}

// What is left of x0..x1, y0..y1 without `n` boxes (x0, y0, x1, y1 each): draw(x0, y0, x1, y1).
template <typename F>
void around_boxes(float x0, float y0, float x1, float y1, const float (*box)[4], int n, F&& draw) {
    if (x1 <= x0 || y1 <= y0) return;
    for (int i = 0; i < n; ++i) {
        const float* b = box[i];
        if (b[2] <= x0 || b[0] >= x1 || b[3] <= y0 || b[1] >= y1) continue;
        const float top = std::fmax(y0, b[1]), bottom = std::fmin(y1, b[3]);
        around_boxes(x0, y0, x1, top, box + i + 1, n - i - 1, draw);
        around_boxes(x0, bottom, x1, y1, box + i + 1, n - i - 1, draw);
        around_boxes(x0, top, std::fmax(x0, b[0]), bottom, box + i + 1, n - i - 1, draw);
        around_boxes(std::fmin(x1, b[2]), top, x1, bottom, box + i + 1, n - i - 1, draw);
        return;
    }
    draw(x0, y0, x1, y1);
}

// The game's health bank in its 2D picture (PAL, measured for each of its three sizes): four cells
// in a row; five, three over two; eight, four over four.
constexpr int kCellWidth = 40, kCellHeight = 38;
struct CellPlace { int x, y; };
inline CellPlace cell_place(int index, int capacity) {
    const int top = 17, below = 54;
    if (capacity == 5) return index < 3 ? CellPlace{260 + 40 * index, top} : CellPlace{280 + 40 * (index - 3), below};
    if (capacity == 8) return {240 + 40 * (index % 4), index < 4 ? top : below};
    return {320 - capacity * 20 + 40 * index, top};
}

// The most health the game's word for it says (4, 5 or 8), or what was seen when it says nothing.
inline int health_most(int word, int seen) { return word == 4 || word == 5 || word == 8 ? word : seen; }

// The bank shows Player 1's health. For Player 2 each cell is drawn from one of them that is as
// his: lit or spent.
struct HudCell {
    enum From { same, other, dimmed, kept };   // dimmed: no spent one to take, a lit one darkened; kept: no lit one, the mod's copy
    CellPlace to, source;
    From from;
};

inline HudCell health_cell(int index, int capacity, int hp1, int hp2) {
    const auto to = cell_place(index, capacity);
    const bool lit = index < hp2;
    if ((index < hp1) == lit) return {to, to, HudCell::same};
    if (lit) return {to, cell_place(0, capacity), hp1 > 0 ? HudCell::other : HudCell::kept};
    if (hp1 < capacity) return {to, cell_place(hp1, capacity), HudCell::other};
    return {to, to, HudCell::dimmed};
}

enum class SessionAction { none, join, leave, recall };
struct SessionInput {
    bool start_down = false;
    int select_ticks = 0, down_ticks = 0;

    SessionAction step(bool active, bool start, bool select, bool down = false) {
        const bool pressed = start && !start_down;
        start_down = start;
        select_ticks = active && select ? select_ticks + 1 : 0;
        down_ticks = active && down && !select ? down_ticks + 1 : 0;
        if (!active && pressed) return SessionAction::join;
        if (select_ticks == 120) return SessionAction::leave;
        if (down_ticks == 60) return SessionAction::recall;
        return SessionAction::none;
    }
};

constexpr float kPi = 3.14159265358979f;

struct Vec3 { float x = 0, y = 0, z = 0; };
inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
// PAL SDK catalogue/rac1/classes.json. Keep story actors, vendors, bosses
// and mission triggers on P1. Only opt in ordinary combatants.
inline bool targets_players(int id) {
    switch (id) {
    case 28: case 35: case 36: case 44: case 123: case 133: case 211:
    case 217: case 252: case 253: case 294: case 333: case 340: case 427:
    case 459: case 563: case 572: case 573: case 577: case 580: case 612:
    case 623: case 625: case 638: case 827: case 865: case 866: case 1023:
    case 1048: case 1059: case 1068: case 1130: case 1202: case 1208:
    case 1262: case 1382: case 1440: case 1445: case 1454:
        return true;
    default:
        return false;
    }
}

// What Player 2 picks up when he is nearer it than Player 1 (US-16, US-29): bolts, ammo, nanotech
// (while he is hurt) and gold bolts. Their effect is the players' shared counts (the bolts, each
// weapon's ammo, the gold bolts of the save), or his health. Story items, infobots and the like
// stay Player 1's: they start scenes.
inline bool shared_bolt(int id) { return id >= 13 && id <= 16; }
constexpr int kNanotech = 806;
constexpr int kGoldBolt = 1134;
inline bool ammo_pickup(int id) {
    switch (id) {   // rac1.moby.ammo_pickup.update's classes
    case 204: case 213: case 214: case 222: case 223: case 225: case 226: case 1006: case 1438:
    case 1447: case 1449:
        return true;
    default:
        return false;
    }
}
inline bool pickup_for_second(int id, int health, int maximum) {
    return shared_bolt(id) || ammo_pickup(id) || id == kGoldBolt || (id == kNanotech && health < maximum);
}

// BUG-8: the game's own field of view: a horizontal tangent of 0.63 (docs/engine/systems/
// CAMERA_FOG.md) and a vertical one of 0.48825, 0.775 of it, as the view context reads on PAL too
// (measured on Novalis). A zoom or a scene's camera changes the game's tangent.
constexpr float kGameTan = 0.63f, kGameTanVertical = 0.48825f;
// `game_tan`: the game's vertical tangent now; 0 unknown.
inline bool zoomed(float game_tan) { return game_tan > 0.05f && game_tan < 10.0f && std::fabs(game_tan - kGameTanVertical) > 0.003f; }
struct Fov { float side, up; };   // half-angles in radians
// The game's own vertical field of view at a picture of `aspect` (width to height), as the port
// opens it to a view's shape.
inline Fov base_fov(float aspect) {
    return {std::atan(kGameTanVertical * aspect), std::atan(kGameTanVertical)};
}

// BUG-9: the hero's dying states the port's hold (OPENRAC_REVIVE_HOLD) leaves to the game, which
// remakes the level: the death descent and sinking (rac1/host/hero_place.c's list). The fatal fall
// (0x77) is US-34's pit check's.
inline bool remakes_level(int state) { return state == 0x7C || state == 0x7F; }

// US-38: the parts of the game Player 2 sits out, told apart as the port's touch controls do
// (rac1_touch): the hero's form (+0x20A4: 1 Clank, 2 Giant Clank, 3 the Hologuise's disguise), his
// moby's class (Ratchet 0, Clank 87) and his state (+0x2084: 50 the ship's flying sections on
// Pokitaru, Gemlik Base and Drek's Fleet and the turrets elsewhere; 62 and 107-111 the hoverboard).
enum class Section { foot, clank, giant_clank, other_hero, ship, hoverboard };
inline Section section(int hero_class, int form, int state, bool disguised) {
    if (form == 1) return Section::clank;
    if (form == 2) return Section::giant_clank;
    if (hero_class != 0 && !disguised) return hero_class == 87 ? Section::clank : Section::other_hero;
    if (state == 50) return Section::ship;
    if (state == 62 || (state >= 107 && state <= 111)) return Section::hoverboard;
    return Section::foot;
}
inline const char* section_name(Section s) {
    switch (s) {
    case Section::foot: return "on foot";
    case Section::clank: return "Clank";
    case Section::giant_clank: return "Giant Clank";
    case Section::other_hero: return "not Ratchet";
    case Section::ship: return "in the ship or a turret";
    case Section::hoverboard: return "on the hoverboard";
    }
    return "";
}

inline std::string hex(int v) {
    char b[16];
    std::snprintf(b, sizeof b, "%X", static_cast<unsigned>(v));
    return b;
}

// BUG-7: the world near Player 2 sees him (doors, buttons, lifts, traps), but not what starts a
// scene or gives a story item, nor a checkpoint, a vendor or nanotech he does not need: those stay
// Player 1's (the catalogue's pickup, item offer, collectible, cutscene and checkpoint trigger,
// infobot, skill point, gold bolt and vendor updates).
inline bool first_only(int id) {
    static constexpr int ids[] = {11, 18, 23, 224, 228, 298, 304, 353, 404, 405, 644, 737, 750, 805, 806, 997,
                                  998, 1038, 1100, 1101, 1102, 1134, 1190, 1274, 1326, 1354, 1410, 1432, 1440,
                                  1456, 1457, 1458, 1459, 1460, 1461, 1462, 1463, 1464, 1465, 1531, 1532, 1559};
    for (int v : ids)
        if (v == id) return true;
    return false;
}

// Player 2's health when the maximum rises from `old_max` to `new_max` (a nanotech upgrade): he
// gains what it added, as Player 1 does, and never more than the new maximum.
inline int health_upgraded(int health, int old_max, int new_max) {
    const int gain = new_max > old_max ? new_max - old_max : 0;
    return health + gain < new_max ? health + gain : new_max;
}

inline bool nearer_second(Vec3 enemy, Vec3 first, Vec3 second) {
    const auto a = first - enemy, b = second - enemy;
    return dot(b, b) < dot(a, a);
}

// Player 2 fell out of the world: back beside Player 1 one health point lower; 0 on his last one
// (then he respawns as after any death).
inline int health_after_fall(int health) { return health > 1 ? health - 1 : 0; }
// Out of the world: no level within reach below him, and dropped further than any jump's arc since
// he started falling (so a jump over a bottomless gap never counts).
constexpr float kFallDrop = 15.0f;
inline bool fell_out(float fall_top, float z, bool ground_below) { return !ground_below && fall_top - z > kFallDrop; }

inline bool beyond_tether(Vec3 a, Vec3 b, float limit) {
    const auto delta = a - b;
    return !(dot(delta, delta) <= limit * limit);  // recover invalid coordinates as well
}
// BUG-15: the distance recall's limit. A join puts Player 2 up to ~1.8 m from Player 1, so a Max
// distance shorter than that (the launcher takes 1 m) recalled him every second while both stood
// still. The limit is at least where he was put plus a metre of walking.
constexpr float kJoinRoom = 1.0f;
inline float tether_limit(float max_distance, float join_span) { return std::fmax(max_distance, join_span + kJoinRoom); }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline Vec3 normalized(Vec3 a) {
    const float l = std::sqrt(dot(a, a));
    return l > 1e-6f ? a * (1.0f / l) : Vec3{};
}

// An angle brought into -pi..pi.
inline float wrap(float a) {
    while (a > kPi) a -= 2 * kPi;
    while (a < -kPi) a += 2 * kPi;
    return a;
}

// Player 2's follow camera: it looks at a point above him from `distance` away, turned `yaw`
// (the game's convention: the direction it looks, atan2 of its forward's y and x) and tilted
// down `pitch`. The right stick turns it; while he runs it swings slowly behind his running
// direction, unless he runs towards it.
struct FollowCam {
    float yaw = 0;
    float pitch = 0.25f;
    float base_pitch = 0.25f;   // where the pitch rests with the stick let go (P1's at the join)
    float turn = 0, turn_speed = 0;   // the game's spring on the stick's turn (factor, its speed)
    float distance = 6.0f;      // what the walls leave of it (wanted below)
    float wanted = 6.0f;
    int escape_turn = 0;      // stay on one side while rounding an obstruction
    float look_height = 1.2f;   // above his feet
    // Where it follows (cam_follow): his feet, trailing as the game's camera trails Ratchet.
    Vec3 focus{};
    bool has_focus = false;
    float ground = 0;               // the height he last stood at
};

// The follow camera's turn as the game makes it (FollowCamera_ReadStickInput, the port's
// rac1/host/camera_latch.c): the stick's x is the target of a damped spring, a tick at a time, and
// the camera turns by the spring's factor times the level's turn speed. Its constants are the
// level's; these stand in when they can't be read.
struct TurnSpring { float speed = 0.05f, stiffness = 0.2f, damping = 0.55f; };

struct CamInput {
    float stick_x = 0, stick_y = 0;   // his right stick, -1..1 (x right, y up)
    Vec3 moved;                       // how far he went this tick
    float dt = 1.0f / 60.0f;
    TurnSpring spring;
};

constexpr float kTurnRate = 2.6f;     // radians a second, stick fully over
constexpr float kPitchRate = 1.2f;
constexpr float kPitchMin = -0.15f, kPitchMax = 0.9f;
constexpr float kFollowRate = 1.4f;   // radians a second at full running speed
constexpr float kRunSpeed = 0.15f;    // units a tick that count as full speed
constexpr float kDeadZone = 0.2f;

// One tick of the game's spring towards `target` (-1..1): returns the factor to turn by.
inline float spring_step(FollowCam& c, float target, const TurnSpring& s) {
    const float diff = target - c.turn;
    c.turn_speed += s.stiffness * diff - s.damping * c.turn_speed;
    // The step never passes the target, either way.
    if (std::fabs(diff) < c.turn_speed) c.turn_speed = std::fabs(diff);
    else if (c.turn_speed < -std::fabs(diff)) c.turn_speed = -std::fabs(diff);
    c.turn += c.turn_speed;
    return c.turn;
}

constexpr float kPitchReach = 0.45f;   // how far the stick held up or down tilts the view
constexpr float kPitchEase = 0.12f;    // of the way to the held tilt, a tick

inline void cam_step(FollowCam& c, const CamInput& in) {
    const float sx = std::fabs(in.stick_x) > kDeadZone ? in.stick_x : 0.0f;
    const float sy = std::fabs(in.stick_y) > kDeadZone ? in.stick_y : 0.0f;
    // Stick right turns the view right (clockwise from above): it speeds up and eases out as the
    // game's own camera does. The game's ticks are what its constants are for.
    const float ticks = in.dt * 60.0f;
    c.yaw = wrap(c.yaw + spring_step(c, -sx, in.spring) * in.spring.speed * ticks);
    // The game eases the pitch towards the tilt the stick holds; let go, it settles back.
    float want = c.base_pitch + sy * kPitchReach;
    want = want < kPitchMin ? kPitchMin : (want > kPitchMax ? kPitchMax : want);
    c.pitch += (want - c.pitch) * kPitchEase * ticks;
    const float speed = std::sqrt(in.moved.x * in.moved.x + in.moved.y * in.moved.y);
    if (sx == 0.0f && speed > 0.01f) {
        const float run = std::atan2(in.moved.y, in.moved.x);
        const float diff = wrap(run - c.yaw);
        if (std::fabs(diff) < 1.9f) {   // not running at the camera
            const float k = (speed < kRunSpeed ? speed / kRunSpeed : 1.0f) * kFollowRate * in.dt;
            c.yaw = wrap(c.yaw + (std::fabs(diff) < k ? diff : (diff > 0 ? k : -k)));
        }
    }
    // The walls pull it in at once (cam_place); it eases back out.
    c.distance += (c.wanted - c.distance) * 0.08f;
}

inline Vec3 cam_forward(const FollowCam& c) {
    const float cp = std::cos(c.pitch);
    return {std::cos(c.yaw) * cp, std::sin(c.yaw) * cp, -std::sin(c.pitch)};
}
inline Vec3 cam_target(const FollowCam& c, Vec3 feet) { return feet + Vec3{0, 0, c.look_height}; }

// The game's follow camera, measured on Novalis: running, its eye trails Ratchet by up to about a
// metre and catches up some 20 ticks after he stops; jumping, it keeps its height. Here the point
// it follows does the same: it eases towards his feet, and up or down only to the height he stands
// at, unless he falls or rises far from it.
constexpr float kFollowFlat = 0.085f;   // of the way to his feet, a tick
constexpr float kFollowHeight = 0.1f;   // of the way to the height he stands at, a tick
constexpr float kLeaveHeight = 2.5f;    // further below or above than this, it follows at once

inline void cam_follow(FollowCam& c, Vec3 feet, bool standing) {
    const Vec3 d = feet - c.focus;
    if (!c.has_focus || dot(d, d) > 36.0f) {   // the first tick, a respawn or a teleport
        c.focus = feet;
        c.ground = feet.z;
        c.has_focus = true;
        return;
    }
    if (standing || std::fabs(feet.z - c.ground) > kLeaveHeight) c.ground = feet.z;
    c.focus.x += d.x * kFollowFlat;
    c.focus.y += d.y * kFollowFlat;
    c.focus.z += (c.ground - c.focus.z) * kFollowHeight;
}
inline Vec3 cam_eye(const FollowCam& c, Vec3 feet, float distance) {
    return cam_target(c, feet) - cam_forward(c) * distance;
}

// A camera's axes: where it looks, its right and its up, in the level.
struct Basis { Vec3 forward, right, up; };

// Player 2's axes; `handed` is +1 in a right-handed level (right = forward x up), -1 otherwise.
inline Basis cam_basis(const FollowCam& c, float handed) {
    Basis b;
    b.forward = cam_forward(c);
    b.right = normalized(cross(b.forward, Vec3{0, 0, 1})) * handed;
    b.up = normalized(cross(b.right, b.forward)) * handed;
    return b;
}

// How a level is handed, from a camera's forward, left and up.
inline float handedness(Vec3 forward, Vec3 left, Vec3 up) {
    return dot(left * -1.0f, cross(forward, up)) >= 0 ? 1.0f : -1.0f;
}

// Player 2's eye relative to the game's camera, as openrac_view wants it: the position in the
// game camera's view space (x right, y up, looking down -z) and the orientation as a quaternion
// (x, y, z, w) turning that view space into his.
struct RelView { float position[3]; float orientation[4]; };

inline RelView relative_view(Vec3 eye1, const Basis& b1, Vec3 eye2, const Basis& b2) {
    RelView r{};
    const Vec3 d = eye2 - eye1;
    r.position[0] = dot(d, b1.right);
    r.position[1] = dot(d, b1.up);
    r.position[2] = -dot(d, b1.forward);
    // His axes (right, up, back) in the game camera's view space: the columns of the rotation.
    auto in1 = [&](Vec3 v) { return Vec3{dot(v, b1.right), dot(v, b1.up), -dot(v, b1.forward)}; };
    const Vec3 X = in1(b2.right), Y = in1(b2.up), Z = in1(b2.forward * -1.0f);
    const float m00 = X.x, m01 = Y.x, m02 = Z.x;
    const float m10 = X.y, m11 = Y.y, m12 = Z.y;
    const float m20 = X.z, m21 = Y.z, m22 = Z.z;
    const float tr = m00 + m11 + m22;
    float qx, qy, qz, qw;
    if (tr > 0) {
        const float s = std::sqrt(tr + 1.0f) * 2;
        qw = 0.25f * s; qx = (m21 - m12) / s; qy = (m02 - m20) / s; qz = (m10 - m01) / s;
    } else if (m00 > m11 && m00 > m22) {
        const float s = std::sqrt(1.0f + m00 - m11 - m22) * 2;
        qw = (m21 - m12) / s; qx = 0.25f * s; qy = (m01 + m10) / s; qz = (m02 + m20) / s;
    } else if (m11 > m22) {
        const float s = std::sqrt(1.0f + m11 - m00 - m22) * 2;
        qw = (m02 - m20) / s; qx = (m01 + m10) / s; qy = 0.25f * s; qz = (m12 + m21) / s;
    } else {
        const float s = std::sqrt(1.0f + m22 - m00 - m11) * 2;
        qw = (m10 - m01) / s; qx = (m02 + m20) / s; qy = (m12 + m21) / s; qz = 0.25f * s;
    }
    r.orientation[0] = qx; r.orientation[1] = qy; r.orientation[2] = qz; r.orientation[3] = qw;
    return r;
}

// A camera between two ticks. The port draws the frames between the game's ticks with the camera
// part way from the last tick's to the newest, so Player 2's view, which it places relative to
// that camera, has to be worked out for the same moment from both players' cameras at both ticks.
struct CamPose { Vec3 eye; Basis b; };

inline Vec3 lerp(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }

inline Basis blend_basis(const Basis& a, const Basis& b, float t) {
    Basis r;
    r.forward = normalized(lerp(a.forward, b.forward, t));
    Vec3 up = lerp(a.up, b.up, t);
    up = normalized(up - r.forward * dot(up, r.forward));
    Vec3 right = lerp(a.right, b.right, t);
    right = right - r.forward * dot(right, r.forward) - up * dot(right, up);
    r.right = normalized(right);
    r.up = up;
    return r;
}

inline CamPose blend_pose(const CamPose& a, const CamPose& b, float t) {
    return {lerp(a.eye, b.eye, t), blend_basis(a.b, b.b, t)};
}

// A cut, not a move: the camera jumped (a respawn, a teleport, a scene) and isn't blended. The
// port's own test (frontend/geometry.cpp camera_cut, kept_pace), so that the mod blends exactly
// the frames the port blends: a move over 8 units off `pace` (the eye's move the tick before,
// when known), or a turn with the forward axes' cosine under 0.7.
inline bool camera_cut(const CamPose& a, const CamPose& b, const Vec3* pace = nullptr) {
    const Vec3 d = b.eye - a.eye;
    bool kept = dot(d, d) <= 64.0f;
    if (!kept && pace) {
        const Vec3 e = d - *pace;
        kept = dot(e, e) <= 64.0f;
    }
    return !kept || dot(a.b.forward, b.b.forward) < 0.7f;
}

// RAC1's item ids (the game's own numbering: Item_Give's id, hero +0x2310, the quick select's
// slots, the ammo array). Ids 2, 3, 8, 10, 11, 13-21, 23-25 checked in game; the rest by the
// game's order.
inline const char* item_name(int id) {
    static const char* const names[] = {
        "", "", "Heli-Pack", "Thruster-Pack", "Hydro-Pack", "Sonic Summoner", "O2 Mask",
        "Pilot's Helmet", "Wrench", "Suck Cannon", "Bomb Glove", "Devastator", "Swingshot",
        "Visibomb", "Taunter", "Blaster", "Pyrocitor", "Mine Glove", "Walloper", "Tesla Claw",
        "Glove of Doom", "Morph-o-Ray", "Hydrodisplacer", "R.Y.N.O.", "Drone Device", "Decoy Glove",
        "Trespasser", "Metal Detector", "Magneboots", "Grindboots", "Hoverboard", "Hologuise", "PDA",
        "Map-o-Matic", "Bolt Grabber", "Persuader"};
    return id >= 0 && id < static_cast<int>(sizeof names / sizeof names[0]) ? names[id] : "";
}

// Whether the item is a weapon that counts ammo (the HUD's ammo panel shows a number for it).
inline bool has_ammo(int id) {
    switch (id) {
    case 9: case 10: case 11: case 13: case 15: case 16: case 17: case 19: case 20: case 23:
    case 24: case 25:
        return true;
    default:
        return false;
    }
}

// Where slot `i` (0..7) of the weapon wheel sits around its centre, as a unit offset with y down:
// slot 0 at the top, then clockwise (the game's own order: the stick up picks slot 0, right slot 2).
inline void wheel_slot(int i, float& x, float& y) {
    const float a = static_cast<float>(i) * 3.14159265358979f / 4.0f;
    x = std::sin(a);
    y = -std::cos(a);
}

// The springy rope (US-26), measured across the ground (flat_distance): running apart stretches it,
// a jump or a fall does not, so one falling off a ledge doesn't drag the other after him. Past
// `length` it pulls the two ends together by `total` this tick, along `dir` (from the second end
// towards the first): stiffness × stretch, plus damping × how fast they moved apart since last
// tick (last_distance, < 0 for none), at most `most` and never more than the stretch. The caller
// shares it between them.
inline float flat_distance(Vec3 a, Vec3 b) { return std::sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y)); }

struct RopePull { float total = 0; Vec3 dir; float stretch = 0; };
inline RopePull rope_spring(Vec3 first, Vec3 second, float last_distance, float length, float stiffness,
                            float damping, float most) {
    const float d = flat_distance(first, second);
    const float stretch = d - length;
    if (!(stretch > 0) || d < 1e-4f) return {};
    const float away = last_distance >= 0 ? std::fmax(0.0f, d - last_distance) : 0.0f;
    const float total = std::fmin(std::fmin(stiffness * stretch + damping * away, most), stretch);
    return {total, {(first.x - second.x) / d, (first.y - second.y) / d, 0}, stretch};
}

// The rope's stiffness setting: the share of the stretch it takes back each tick.
inline float rope_stiffness(int choice) { return choice <= 0 ? 0.02f : choice == 1 ? 0.04f : 0.10f; }

// How far a rope of `length` hangs down in the middle between two points `span` apart: a parabola
// as long as the rope, never more than `most`.
inline float rope_sag(float span, float length, float most = 2.5f) {
    if (!(span < length) || span <= 0) return 0;
    return std::fmin(most, std::sqrt(3.0f * span * (length - span) / 8.0f));
}

// The point `t` (0..1) of the way along the hanging rope from `a` to `b`.
inline Vec3 rope_point(Vec3 a, Vec3 b, float sag, float t) {
    return lerp(a, b, t) - Vec3{0, 0, 4.0f * sag * t * (1.0f - t)};
}

// Rotates `v` by the quaternion `q` (x, y, z, w).
inline Vec3 rotate(const float q[4], Vec3 v) {
    const Vec3 u{q[0], q[1], q[2]};
    const Vec3 t = cross(u, v) * 2.0f;
    return v + t * q[3] + cross(u, t);
}

}  // namespace logic
