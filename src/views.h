// The two halves of the screen: the port draws two more views of the scene at half size, Player
// 1's from the game's camera and Player 2's from his own (logic::FollowCam); the mod reads their
// pictures back and draws them over their respective halves, with the game's 2D layer.
//
// The interface shows a mod's pictures only from memory (overlay_image_create), so each half goes
// GPU -> memory -> GPU. The read-back is asynchronous: each frame the GPU copies the new pictures
// into one pair of pixel buffers while the mod reads last frame's pair, so the game never waits on
// the GPU, at the price of one frame's delay. OpenGL only: on Vulkan the port gives no GL picture.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

#include "hud_picture.h"
#include "logic.h"
#include "port_pacing.h"
#include "openrac/mod.hpp"

namespace views {

// OpenGL, fetched from the port's context (no GL headers needed).
struct Gl {
    void (*GetTexImage)(std::uint32_t, int, std::uint32_t, std::uint32_t, void*) = nullptr;
    void (*BindTexture)(std::uint32_t, std::uint32_t) = nullptr;
    void (*GetIntegerv)(std::uint32_t, int*) = nullptr;
    void (*GenBuffers)(int, std::uint32_t*) = nullptr;
    void (*DeleteBuffers)(int, const std::uint32_t*) = nullptr;
    void (*BindBuffer)(std::uint32_t, std::uint32_t) = nullptr;
    void (*BufferData)(std::uint32_t, std::ptrdiff_t, const void*, std::uint32_t) = nullptr;
    void* (*MapBufferRange)(std::uint32_t, std::ptrdiff_t, std::ptrdiff_t, std::uint32_t) = nullptr;
    unsigned char (*UnmapBuffer)(std::uint32_t) = nullptr;
};
constexpr std::uint32_t kTexture2D = 0x0DE1, kRgba = 0x1908, kUnsignedByte = 0x1401, kBinding2D = 0x8069;
constexpr std::uint32_t kPackBuffer = 0x88EB, kPackBinding = 0x88ED, kStreamRead = 0x88E1, kMapRead = 0x0001;

struct Half {
    float position[3] = {};               // the eye relative to the game's camera, in its view space
    float orientation[4] = {0, 0, 0, 1};
    int image = 0;                        // the overlay picture of this view
    std::uint32_t pbo[2] = {};            // pixel buffers, written in turn
    bool filled[2] = {};                  // holds a picture of the size below
    int w[2] = {}, h[2] = {};
};

// Development timing ("debug_perf" bits); 0 in a player's game.
enum Perf : int {
    kPerfLog = 1,          // log frame timings every 600 frames, split or not
    kPerfNoBypass = 2,     // leave the level's visibility culling on (mod.cpp)
    kPerfNoReadback = 4,   // draw the views but never read them back (black halves)
    kPerfNo2D = 8,         // no separate 2D view
    kPerfSharp = 16,       // overlay pictures without OPENRAC_OVERLAY_IMAGE_SMOOTH (no mipmaps)
    kPerfNoViews = 32,     // ask for no views at all (P2 still plays)
    kPerfNoStrips = 128,   // the 2D picture as one quad, no per-panel HUD strips
    kPerfDump = 256,       // write 1500 consecutive frames of P2's middle (PPM) to the data folder
    kPerfNoStandIn = 512,  // no enemy or pickup runs with Player 2 standing in (mod.cpp)
    kPerfKeepLinked = 1024,  // the old way: Player 2's manipulator list stays linked between updates
    kPerfSmoothLog = 2048,   // log the blend of the first frames between ticks
    kPerfNoSmooth = 4096,    // the old way: Player 2's view placed once a tick (P1's camera moves it)
    kPerfNoShadow = 8192,    // the old way: Player 2 drawn without his head-look between his updates
    kPerfNoItemSwap = 16384, // the old way: the mobys Player 2 holds update on Player 1's state
    kPerfNoHeroLend = 32768, // the old way: the moby Player 2 stands on sees only his ground moby, not his whole hero
    kPerfMadeCam = 65536,    // the old way: Player 2's camera is the mod's own copy of the follow camera, not the game's
    kPerfNoAlphaFit = 131072, // the old way: the frame's place between ticks guessed from the mod's clock alone (BUG-5)
};

// Both players' cameras at the last two ticks, for the frames between them (place_player2).
struct Ticks {
    using clock = std::chrono::steady_clock;
    struct One { clock::time_point t; logic::CamPose p1, p2; };
    One prev, cur;
    int have = 0;               // ticks kept since the last reset (2 or more: both are good)
    bool cut1 = false, cut2 = false;
    double period = 0.02;       // seconds between ticks, measured (50 a second on PAL)
    double lead = 0.004;        // seconds from begin to the frame's showing (end), measured
    clock::time_point began;
    clock::time_point last_now; // when the last tick's cameras came (period's measure)
    double late = 0;            // BUG-8: how far the newest tick's cameras came after its due time (s)
    // BUG-5: the port's own place between ticks, measured on the frame it drew (measure_alpha).
    float used = -1;            // the mod's for this frame (unclamped), -1 before begin placed it
    std::uint64_t tick_no = 0;  // ticks taken (tick_cameras)
    float port = -1;            // the port's, measured on the last frame it could be (not at the clamp)
    clock::time_point port_t;   // that frame's begin
    std::uint64_t port_tick = 0;
    int n_logged = 0;
    // The port blends a frame only when the tick before its tick was kept too (frame.cpp
    // keep_tick's `adjacent`); a frame after a tick it left out shows the newest tick as it is.
    std::uint64_t begun_tick = 0;   // the tick of the last frame begun
    bool blends = false;            // this tick's frames blend from the last tick
    // The eyes' moves the tick before (the port's camera_pace), for the cut test.
    logic::Vec3 pace1{}, pace2{};
    bool has_pace = false;
    // The port's own alpha for the frame (port_pacing.h): where it is, and what it said at the last
    // begin.
    const float* port_alpha = nullptr;
    float read = -1;
    clock::time_point used_t;   // the begin and tick of the frame `used` is for
    std::uint64_t used_tick = 0;
    bool fitted = false;        // a measure came: `lead` follows it, not the end callback
    int n = 0;                  // measures since the last log
    double sum = 0, sum_abs = 0, worst = 0;
};

struct Timing {
    using clock = std::chrono::steady_clock;
    clock::time_point last_begin, began, window;
    long long frames = 0, split = 0;
    double gap = 0, gap_max = 0, port = 0, mine = 0, overlay = 0;
};

struct State {
    openrac::Mod* mod = nullptr;
    int perf = 0;
    Timing t;
    std::uint32_t tick = 0;       // the game's tick (mod.cpp), for the dump
    std::string dump_dir;
    int dumped = 0;
    bool want = false;          // Player 2 is in play: split the screen
    bool usable = false;        // OpenGL with what the read-back needs
    bool stacked = false;
    int lines = 0;              // the setting: full output height, 0 to match the window
    bool exact = false;         // the halves are their size on screen: no smoothing
    float aspect = 4.0f / 3;    // the window's width to height (the overlay says)
    logic::Split layout{};
    int health[2] = {}, capacity = 4;
    const char* message = nullptr;
    int message_ticks = 0;
    // US-27: Player 2's weapon wheel and his weapon's ammo, drawn over his half.
    struct Wheel {
        bool show = false;
        int slot = -1;           // the highlighted slot, -1 none
        int items[8] = {};
        int selected = 0;        // his item, for the box over his ammo panel (0: none)
        int ammo = -1;           // its ammo, -1 for an item without
        int game = 0;            // US-32/33: ticks left to show the game's own wheel in a half
        int panel = 1;           // whose half: 0 Player 1's (US-33), 1 Player 2's
    } wheel;
    bool p2_panel = false;      // BUG-3: the game draws Player 2's ammo panel at kP2PanelRow (or will: he holds nothing with ammo)
    int panel_ticks = 0;        // ticks it is still in the picture: open, or closing
    int puzzle[2] = {};         // BUG-13: ticks each player's half still shows the Trespasser's puzzle (the picture's middle)
    int first_person[2] = {};   // BUG-11: ticks each player's half still shows the game's first-person reticle (in its middle)
    int air = -1;               // BUG-22: whose half the game's air meter goes in (-1: where the game puts it)
    int air_ticks = 0;          // ticks it stays there after the last swim
    bool under_water[2] = {};   // BUG-22, BUG-24: whose camera is under water (the game tints its whole picture for Player 1's)
    hud_picture::Found found;   // BUG-24: what the last 2D picture held: the game's tint, its messages
    hud_picture::Fill water{true, 38, 142, 142, 127};   // the tint it last had under water, for Player 2's half (until seen: Pokitaru's)
    float bank = 0;             // how far the health bank is faded in (0 to 1)
    int lit_cell = 0;           // an overlay picture of a lit health cell, for when Player 1 has none
    long long lit_cover = 0;    // how much that one covers: the fullest seen (the bank fades in)
    int reticle_red = 0;        // tests: red pixels in the 2D picture's middle when it last changed
    int down[2] = {};           // US-35: seconds until each player is back, 0 while he is up
    Half half[3];               // P1 world, P2 world, native 2D layer
    bool own_fov = false;       // tests: Player 2's half always given the game's own field of view
    float game_tan = 0;         // BUG-8: the game's vertical tangent now (0.63 x 0.756 its own; a zoom, a scene's camera change it)
    Ticks ticks;
    int smooth_logged = 0;
    std::uint32_t frame = 0;    // which pixel buffer the GPU writes this frame
    std::vector<std::uint8_t> pixels;
    std::vector<std::uint8_t> last_2d;   // the 2D view's raw picture last uploaded
    std::uint32_t uploads_2d = 0, skipped_2d = 0;
    Gl gl;
    std::uint32_t frames = 0;
    long long spent_us = 0;     // in end, since the last report
    std::chrono::steady_clock::time_point since;
};
inline State s;

// BUG-13: one of the players is in the Trespasser's puzzle: it is all the 2D picture holds (the game
// hides its HUD meanwhile).
inline bool in_puzzle() { return s.puzzle[0] > 0 || s.puzzle[1] > 0; }

inline void forget_ticks() { s.ticks.have = 0; }

// Never present a frame from before a pause, level load or controller change.
inline void reset_frames() {
    for (auto& h : s.half) {
        if (h.image) s.mod->overlay_image_destroy(h.image);
        h.image = 0;
        h.filled[0] = h.filled[1] = false;
    }
    s.last_2d.clear();
    forget_ticks();
    s.frames = 0;
    s.spent_us = 0;
}

inline void announce(const char* message, int ticks = 105) {
    s.message = message;
    s.message_ticks = ticks;
}

// Player 2's eye relative to the game's camera (logic::relative_view). Player 1's is the game's.
inline void set(const logic::RelView& r) {
    std::memcpy(s.half[1].position, r.position, sizeof r.position);
    std::memcpy(s.half[1].orientation, r.orientation, sizeof r.orientation);
}

// A tick's cameras: Player 1's, the game's own, and Player 2's (the mod's FollowCam).
inline void tick_cameras(const logic::CamPose& p1, const logic::CamPose& p2) {
    auto& k = s.ticks;
    const auto now = Ticks::clock::now();
    // BUG-8: the port blends from the tick's due time (program/vsync.cpp set_tick_timing: the time
    // the last tick set, a period on), not from when its work ended and these cameras came. The
    // due times are a grid a period apart: the earliest the cameras have come on it, creeping
    // later by a little a tick in case the grid moved; a tick a period late starts it again.
    auto due = now;
    if (k.have) {
        const double dt = std::chrono::duration<double>(now - k.last_now).count();
        if (dt > 0.008 && dt < 0.06) k.period += (dt - k.period) * 0.05;
        const auto step = std::chrono::duration_cast<Ticks::clock::duration>(std::chrono::duration<double>(k.period + 0.0002));
        const auto predicted = k.cur.t + step;
        if (now >= predicted && now - predicted < step) due = predicted;
        k.pace1 = k.cur.p1.eye - k.prev.p1.eye;
        k.pace2 = k.cur.p2.eye - k.prev.p2.eye;
        k.has_pace = k.have >= 2;
        k.prev = k.cur;
    }
    k.last_now = now;
    ++k.tick_no;
    k.late = std::chrono::duration<double>(now - due).count();
    k.cur = {due, p1, p2};
    k.cut1 = !k.have || logic::camera_cut(k.prev.p1, p1, k.has_pace ? &k.pace1 : nullptr);
    k.cut2 = !k.have || logic::camera_cut(k.prev.p2, p2, k.has_pace ? &k.pace2 : nullptr);
    if (k.have < 2) ++k.have;
    if (k.have < 2) k.prev = k.cur;
}

// Player 2's eye for the frame drawn now: the port shows the camera part way from the last tick's
// to the newest, by how far the time has come towards the next tick; his view is placed for the
// same moment, so that Player 1's camera moving between ticks doesn't move it.
inline void place_player2() {
    auto& k = s.ticks;
    if (!k.have) return;
    float a = 1.0f;
    if (!(s.perf & kPerfNoSmooth)) {
        // The port's own blend (frontend/pacing.h, tick_alpha): how far the frame's showing is
        // past the newest tick, in ticks.
        k.began = Ticks::clock::now();
        a = static_cast<float>((std::chrono::duration<double>(k.began - k.cur.t).count() + k.lead) / k.period);
        // BUG-5: better, the port's own of a frame just measured, moved on by the time since (and
        // a tick back for each tick since): what's left is the change in its guess of the frame's cost.
        const double since = std::chrono::duration<double>(k.began - k.port_t).count();
        const auto ticks = k.tick_no - k.port_tick;
        if (k.port >= 0 && since >= 0 && since < 0.06 && ticks <= 2 && !(s.perf & kPerfNoAlphaFit))
            a = static_cast<float>(k.port + since / k.period - static_cast<double>(ticks));
        // Best: the port's own for this very frame (port_pacing.h): it sets it just before the
        // views begin (interpolation.cpp begin_frame, then begin_views).
        k.read = k.port_alpha ? *k.port_alpha : -1.0f;
        if (k.read >= 0 && k.read <= 1.5f && !(s.perf & kPerfNoAlphaFit)) a = k.read;
        // A frame whose tick came after one the port drew no frame for shows that tick unblended.
        if (k.tick_no != k.begun_tick) {
            k.blends = k.begun_tick + 1 == k.tick_no;
            k.begun_tick = k.tick_no;
        }
        if (!k.blends && !(s.perf & kPerfNoAlphaFit)) a = 1;
        k.used = a;
        k.used_t = k.began;
        k.used_tick = k.tick_no;
        a = a < 0 ? 0 : (a > 1 ? 1 : a);
    }
    const logic::CamPose p1 = k.cut1 ? k.cur.p1 : logic::blend_pose(k.prev.p1, k.cur.p1, a);
    const logic::CamPose p2 = k.cut2 ? k.cur.p2 : logic::blend_pose(k.prev.p2, k.cur.p2, a);
    set(logic::relative_view(p1.eye, p1.b, p2.eye, p2.b));
    if ((s.perf & kPerfSmoothLog) && s.smooth_logged < 120) {
        char b[200];
        std::snprintf(b, sizeof b, "smooth: frame at %.2f of the tick (period %.1f ms, shown %.1f ms after begin, tick due %.1f ms before its cameras)", a,
                      k.period * 1000, k.lead * 1000, k.late * 1000);
        s.mod->info(b);
        ++s.smooth_logged;
    }
}

inline void time_begin() {
    auto& t = s.t;
    const auto now = Timing::clock::now();
    if (t.frames == 0) t.window = now;
    else {
        const double gap = std::chrono::duration<double, std::milli>(now - t.last_begin).count();
        t.gap += gap;
        t.gap_max = std::max(t.gap_max, gap);
    }
    t.last_begin = t.began = now;
    if (++t.frames < 601) return;
    const double wall = std::chrono::duration<double>(now - t.window).count();
    char b[240];
    std::snprintf(b, sizeof b, "perf: %.1f fps, frame %.2f ms (worst %.1f), port draw+present %.2f ms, "
                  "mod end %.2f ms, overlay %.3f ms, split %lld/600, 2D uploads %u (%u skipped)",
                  600 / wall, t.gap / 600, t.gap_max, t.port / 600, t.mine / 600, t.overlay / 600, t.split,
                  s.uploads_2d, s.skipped_2d);
    s.uploads_2d = s.skipped_2d = 0;
    s.mod->info(b);
    t = Timing{};
    t.last_begin = t.began = t.window = now;
    t.frames = 1;
}

inline int begin(void*, openrac_view* v, int max) {
    if (s.perf & kPerfLog) time_begin();
    if (s.perf & kPerfNoViews) return 0;
    if (!s.want || !s.usable || max < 2) return 0;
    if (s.perf & kPerfLog) ++s.t.split;
    place_player2();
    int vp[4] = {};
    if (s.lines <= 0) s.gl.GetIntegerv(0x0BA2, vp);   // GL_VIEWPORT: here, the game's picture
    const auto fit = logic::split_lines(s.lines, vp[2], vp[3], s.aspect);
    s.exact = fit.exact;
    s.layout = logic::split_layout(s.stacked, fit.lines, s.aspect);
    for (int i = 0; i < 2; ++i) {
        v[i].kind = OPENRAC_VIEW_WORLD;
        v[i].width = s.layout.width;
        v[i].height = s.layout.height;
        std::memcpy(v[i].position, s.half[i].position, sizeof v[i].position);
        std::memcpy(v[i].orientation, s.half[i].orientation, sizeof v[i].orientation);
        v[i].texture = 0;   // the port's own texture (picture)
    }
    // BUG-8: all-zero angles are the game's field of view now, Player 1's camera's zooms with it.
    // While it is not the game's own, Player 2's half keeps the game's own.
    if (logic::zoomed(s.game_tan) || s.own_fov) {
        const auto f = logic::base_fov(static_cast<float>(s.layout.width) / s.layout.height);
        v[1].angle_left = -f.side;
        v[1].angle_right = f.side;
        v[1].angle_up = f.up;
        v[1].angle_down = -f.up;
    }
    if (max < 3 || (s.perf & kPerfNo2D)) return 2;
    v[2].kind = OPENRAC_VIEW_2D;
    v[2].width = 640;
    v[2].height = 480;
    return 3;
}

// BUG-24: the game's 2D picture with its own opacities (hud_picture.h), into s.pixels, and what it holds.
inline void recover_2d(const std::uint8_t* src) {
    hud_picture::Hints hints;
    hints.wheel = s.wheel.game > 0;
    hints.puzzle = in_puzzle();
    for (int i = s.health[0]; i < s.capacity && hints.spent < 8; ++i) {
        const auto c = logic::cell_place(i, s.capacity);
        hints.spent_cells[hints.spent++] = {c.x, c.y, c.x + logic::kCellWidth, c.y + logic::kCellHeight};
    }
    s.found = hud_picture::recover(src, s.pixels.data(), hints);
    if (s.found.fill.on && s.under_water[0]) s.water = s.found.fill;
    // How far the bank is faded in, from its first cell; and that cell kept while it is lit, for
    // Player 2's cells while Player 1 is down and has none.
    const auto c = logic::cell_place(0, s.capacity);
    auto pixel = [&](int x, int y) { return s.pixels.data() + (static_cast<std::size_t>(hud_picture::kHeight - 1 - y) * hud_picture::kWidth + x) * 4; };
    int most = 0;
    long long cover = 0;
    for (int y = c.y; y < c.y + logic::kCellHeight; ++y)
        for (int x = c.x; x < c.x + logic::kCellWidth; ++x) {
            most = std::max<int>(most, pixel(x, y)[3]);
            cover += pixel(x, y)[3];
        }
    s.bank = hints.puzzle ? 0 : std::min(1.0f, most / (s.health[0] > 0 ? 255.0f : 139.0f));
    if (s.health[0] > 0 && !hints.puzzle && most == 255 && cover > s.lit_cover + s.lit_cover / 50) {
        s.lit_cover = cover;
        std::vector<std::uint8_t> cell;
        for (int y = c.y + logic::kCellHeight - 1; y >= c.y; --y) cell.insert(cell.end(), pixel(c.x, y), pixel(c.x, y) + logic::kCellWidth * 4);
        if (s.lit_cell) s.mod->overlay_image_destroy(s.lit_cell);
        s.lit_cell = s.mod->overlay_image_create(logic::kCellWidth, logic::kCellHeight, cell.data(), true);
    }
}

// Last frame's picture of a half, from its pixel buffer, into an overlay picture.
inline void show(Half& h, int k) {
    if (!h.filled[k]) return;
    const std::size_t n = static_cast<std::size_t>(h.w[k]) * h.h[k] * 4;
    s.gl.BindBuffer(kPackBuffer, h.pbo[k]);
    const auto* src = static_cast<const std::uint8_t*>(s.gl.MapBufferRange(kPackBuffer, 0, static_cast<std::ptrdiff_t>(n), kMapRead));
    if (src && &h == &s.half[2] && h.image && s.last_2d.size() == n && !std::memcmp(src, s.last_2d.data(), n)) {
        // The HUD is still (most frames: the game hides it when nothing changes). Uploading the
        // same picture again only costs the port a new texture and its mipmaps.
        s.gl.UnmapBuffer(kPackBuffer);
        ++s.skipped_2d;
        h.filled[k] = false;
        return;
    }
    if (src) {
        s.pixels.resize(n);
        if (&h == &s.half[2]) {
            s.last_2d.assign(src, src + n);
            ++s.uploads_2d;
            {   // tests (BUG-11): the reticle's red in the middle of the picture
                int red = 0;
                for (int y = h.h[k] * 210 / 480; y < h.h[k] * 270 / 480; ++y)
                    for (int x = h.w[k] * 290 / 640; x < h.w[k] * 350 / 640; ++x) {
                        const auto* px = src + (static_cast<std::size_t>(y) * h.w[k] + x) * 4;
                        red += px[0] > 120 && px[1] < 60 && px[2] < 60;
                    }
                s.reticle_red = red;
            }
            recover_2d(src);
        } else {
            // Opaque: alpha to 255, one 32-bit OR a pixel (RGBA bytes: alpha is the top byte on a
            // little-endian host, which every platform the port runs on is).
            const std::size_t count = n / 4;
            std::uint32_t* out = reinterpret_cast<std::uint32_t*>(s.pixels.data());
            std::memcpy(out, src, n);
            for (std::size_t i = 0; i < count; ++i) out[i] |= 0xFF000000u;
        }
        if ((s.perf & kPerfDump) && &h == &s.half[1] && s.frames > 600 && s.dumped < 1500 && !s.dump_dir.empty()) {
            // Player 2's middle (where he stands in his own half): x 37-67 %, y 45-81 % from the top.
            const int x0 = h.w[k] * 37 / 100, x1 = h.w[k] * 67 / 100, y0 = h.h[k] * 45 / 100, y1 = h.h[k] * 81 / 100;
            char name[64];
            std::snprintf(name, sizeof name, "/f%04d_t%u.ppm", s.dumped, s.tick);
            if (FILE* f = std::fopen((s.dump_dir + name).c_str(), "wb")) {
                std::fprintf(f, "P6\n%d %d\n255\n", x1 - x0, y1 - y0);
                for (int y = y0; y < y1; ++y) {
                    const int row = h.h[k] - 1 - y;   // GL rows start at the bottom
                    for (int x = x0; x < x1; ++x) std::fwrite(s.pixels.data() + (static_cast<std::size_t>(row) * h.w[k] + x) * 4, 1, 3, f);
                }
                std::fclose(f);
            }
            ++s.dumped;
        }
        const int next = s.mod->overlay_image_create(h.w[k], h.h[k], s.pixels.data(), &h == &s.half[2] || (!s.exact && !(s.perf & kPerfSharp)));
        s.gl.UnmapBuffer(kPackBuffer);
        if (next) {
            if (h.image) s.mod->overlay_image_destroy(h.image);
            h.image = next;
        }
    }
    h.filled[k] = false;
}

inline void end(void*, const openrac_view* v, int count) {
    const auto t0 = std::chrono::steady_clock::now();
    if (count > 0 && s.ticks.began.time_since_epoch().count()) {
        const double lead = std::chrono::duration<double>(t0 - s.ticks.began).count();
        if (lead >= 0 && lead < 0.05 && !s.ticks.fitted) s.ticks.lead += (lead - s.ticks.lead) * 0.1;
    }
    if (s.perf & kPerfLog) s.t.port += std::chrono::duration<double, std::milli>(t0 - s.t.began).count();
    if (!s.usable || count < 1 || (s.perf & kPerfNoReadback)) return;
    int was_tex = 0, was_buf = 0;
    s.gl.GetIntegerv(kBinding2D, &was_tex);
    s.gl.GetIntegerv(kPackBinding, &was_buf);
    const int now = static_cast<int>(s.frame & 1), last = now ^ 1;
    for (int i = 0; i < count && i < 3; ++i) {
        Half& h = s.half[i];
        if (!h.pbo[0]) s.gl.GenBuffers(2, h.pbo);
        show(h, last);
        if (!v[i].drawn || !v[i].picture) continue;
        // This frame's picture into the other buffer; the GPU fills it while the game runs on.
        s.gl.BindBuffer(kPackBuffer, h.pbo[now]);
        if (h.w[now] != v[i].width || h.h[now] != v[i].height) {
            s.gl.BufferData(kPackBuffer, static_cast<std::ptrdiff_t>(v[i].width) * v[i].height * 4, nullptr, kStreamRead);
            h.w[now] = v[i].width;
            h.h[now] = v[i].height;
        }
        s.gl.BindTexture(kTexture2D, v[i].picture);
        s.gl.GetTexImage(kTexture2D, 0, kRgba, kUnsignedByte, nullptr);   // into the buffer, at 0
        h.filled[now] = true;
    }
    s.gl.BindBuffer(kPackBuffer, static_cast<std::uint32_t>(was_buf));
    s.gl.BindTexture(kTexture2D, static_cast<std::uint32_t>(was_tex));
    ++s.frame;

    const auto t1 = std::chrono::steady_clock::now();
    if (++s.frames == 1) {
        s.since = t1;
        s.mod->info("views: split screen on, each half " + std::to_string(s.layout.width) + "x" + std::to_string(s.layout.height) +
                    (s.exact ? ", the window's own pixels" : ", scaled"));
    }
    s.spent_us += std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
    if (s.perf & kPerfLog) s.t.mine += std::chrono::duration<double, std::milli>(t1 - t0).count();
    if (s.frames % 600 == 0) {
        const double wall = std::chrono::duration<double>(t1 - s.since).count();
        char b[200];
        std::snprintf(b, sizeof b, "views: %dx%d halves, read-back %.2f ms a frame, %.1f frames a second",
                      s.layout.width, s.layout.height, s.spent_us / 600.0 / 1000.0, 600.0 / wall);
        s.mod->info(b);
        s.spent_us = 0;
        s.since = t1;
    }
}

inline void picture_2d(const openrac_overlay* o, float x0, float y0, float x1, float y1, const float to[4], std::uint32_t colour = 0xFFFFFFFFu);

// BUG-3: the game's ammo panel in its 2D picture (x0, y0, x1, y1 of 640x480), and where it draws
// Player 2's (the same box moved down by the mod's offset, 364 of 448 HUD units).
constexpr float kPanelBox[4] = {0, 0, 200, 60};
constexpr float kP2PanelRow = 360;   // measured: the offset of 315 moves the panel 360 rows down
constexpr float kStrip = hud_picture::kStripRows;   // the strip's rows of the picture

inline float strip_height() { return kStrip * logic::hud_scale(s.aspect).y; }

// A player's HUD strip in his half, from the game's own picture: the ammo of what he holds, his
// health, the bolts both share. Player 2's ammo panel is his own (BUG-3); his health is drawn from
// the cells of Player 1's bank, lit or spent as his are (logic::health_cell).
inline void hud(const openrac_overlay* o, int i) {
    if (in_puzzle()) return;   // the puzzle's top is in these rows (shared_2d draws it)
    const auto& r = s.layout.panels[i];
    const auto k = logic::hud_scale(s.aspect);
    // The picture's x0..x1 from row y0 to y1, at column `x` and row `y` of the strip.
    auto piece = [&](float x0, float y0, float x1, float y1, float x, float y, std::uint32_t colour = 0xFFFFFFFFu) {
        const float to[4] = {logic::hud_x(r, k.x, x, x), r.y + y * k.y, (x1 - x0) * k.x, (y1 - y0) * k.y};
        picture_2d(o, x0, y0, x1, y1, to, colour);
    };
    // A message that starts in the strip's last rows is drawn whole by shared_2d: the strip ends above it.
    float rows = kStrip;
    for (int m = 0; m < s.found.messages; ++m) rows = std::min(rows, static_cast<float>(s.found.message[m].y0));
    if (!i) piece(0, 0, logic::kHudLeft, rows, 0, 0);
    else if (s.panel_ticks > 0) piece(kPanelBox[0], kP2PanelRow + kPanelBox[1], kPanelBox[2], kP2PanelRow + kPanelBox[3], kPanelBox[0], kPanelBox[1]);
    piece(logic::kHudRight, 0, 640, rows, logic::kHudRight, 0);
    if (!i || s.health[0] == s.health[1]) return piece(logic::kHudLeft, 0, logic::kHudRight, rows, logic::kHudLeft, 0);
    for (int j = 0; j < s.capacity; ++j) {
        const auto cell = logic::health_cell(j, s.capacity, s.health[0], s.health[1]);
        const float x = static_cast<float>(cell.to.x), y = static_cast<float>(cell.to.y);
        const float fx = static_cast<float>(cell.source.x), fy = static_cast<float>(cell.source.y);
        constexpr float w = logic::kCellWidth, h = logic::kCellHeight;
        if (cell.from == logic::HudCell::kept) {
            if (!s.lit_cell) continue;
            const float l = logic::hud_x(r, k.x, x, x), t = r.y + y * k.y;
            const float xy[] = {l, t, l + w * k.x, t, l, t + h * k.y, l + w * k.x, t + h * k.y};
            const float uv[] = {0, 1, 1, 1, 0, 0, 1, 0};
            openrac::overlay_image_quad(o, s.lit_cell, xy, uv, 0xFFFFFF00u | static_cast<std::uint32_t>(s.bank * 255));
        } else {
            piece(fx, fy, fx + w, fy + h, x, y, cell.from == logic::HudCell::dimmed ? 0x535A848Cu : 0xFFFFFFFFu);
        }
    }
}

// Player 2's own weapon over his half (US-27): only while the game draws no panel of his (BUG-3): his item's name and ammo over the ammo panel the
// game draws for Player 1's. (His weapon wheel is the game's own: shared_2d.)
inline void wheel(const openrac_overlay* o, const logic::Rect& r) {
    const auto& w = s.wheel;
    if (s.p2_panel) return;
    const float scale = std::min(r.w / 512.0f * s.aspect * (448.0f / 640), r.h / 448.0f) * 1.6f;
    const float size = std::max(8.0f, 11.0f * scale);
    if (w.selected > 0) {
        char line[48];
        if (w.ammo >= 0) std::snprintf(line, sizeof line, "%s  %d", logic::item_name(w.selected), w.ammo);
        else std::snprintf(line, sizeof line, "%s", logic::item_name(w.selected));
        const float h = 70 * logic::hud_scale(s.aspect).y;   // the panel's rows of the HUD strip
        const float width = o->text_width(o->context, size, line);
        const float right = r.x + r.w - r.w * 12 / 640;
        o->rect(o->context, right - width - 8, r.y + h * 0.12f, width + 12, size + 8, 0x0A1424E6u);
        o->text(o->context, right - width - 2, r.y + h * 0.12f + 4, size, 0xFFFFFFFFu, line);
    }
}

// Where the game draws its quick select (the weapon wheel) in its 640x480 2D picture: the eight
// slots, the item's name and its ammo (measured from the game's own, PAL).
constexpr float kWheelBox[4] = {24, 132, 292, 360};
// BUG-11: the first-person reticle the game draws in the middle of its 2D picture (measured, PAL).
constexpr float kReticleBox[4] = {290, 210, 350, 270};
// BUG-13: the Trespasser's puzzle (draw_tresspasser_puzzle: its rings round the picture's middle,
// measured 2026-12-17: x 84 to 558, rows 18 to 460).
constexpr float kPuzzleBox[4] = {60, 14, 580, 466};
// BUG-22: the game's air meter at the right of its 2D picture (measured, PAL, 2026-12-15).
constexpr float kAirBox[4] = {552, 118, 628, 366};
// Its middle's two lines, as the game writes them: x, the name's y and the ammo's on the 4:3
// screen (0 to 1), and their size.
constexpr float kWheelText[4] = {157.0f / 640, 220.0f / 480, 260.0f / 480, 0.85f};

// Part of the 2D picture (x0, y0 to x1, y1 in its 640x480) at `to` (x, y, width, height).
inline void picture_2d(const openrac_overlay* o, float x0, float y0, float x1, float y1, const float to[4], std::uint32_t colour) {
    if (x1 <= x0 || y1 <= y0) return;
    const float xy[] = {to[0], to[1], to[0] + to[2], to[1], to[0], to[1] + to[3], to[0] + to[2], to[1] + to[3]};
    const float tex[] = {x0 / 640, 1 - y0 / 480, x1 / 640, 1 - y0 / 480, x0 / 640, 1 - y1 / 480, x1 / 640, 1 - y1 / 480};
    openrac::overlay_image_quad(o, s.half[2].image, xy, tex, colour);
}

// The 2D picture below the HUD strips stays in the whole window, but for what is a player's own:
// that is cut out of it and drawn in his half, at his HUD's scale, where the game puts it on a full
// screen: the game's wheel, Player 1's (US-33) or drawn for Player 2 (US-32), the Trespasser's
// puzzle (BUG-13), the first-person reticle (BUG-11), the air meter (BUG-22). A message across the
// picture's middle (what was picked up: both share it) goes in both halves, or the divider would
// cut it in two (BUG-24).
inline void shared_2d(const openrac_overlay* o) {
    const auto k = logic::hud_scale(s.aspect);
    const float strip = in_puzzle() ? 0 : strip_height();
    float cut[2 + hud_picture::kMessages][4];
    int cuts = 0;
    auto own = [&](const float* box, bool first, bool second) {
        std::memcpy(cut[cuts++], box, sizeof cut[0]);
        for (int i = 0; i < 2; ++i) {
            if (!(i ? second : first)) continue;
            const auto at = logic::fit_box(s.layout.panels[i], box, k, strip);
            const float to[4] = {at.x, at.y, at.w, at.h};
            picture_2d(o, box[0], box[1], box[2], box[3], to);
        }
    };
    if (s.panel_ticks > 0) {   // Player 2's ammo panel (BUG-3) is in his strip (hud)
        const float box[4] = {kPanelBox[0], kP2PanelRow + kPanelBox[1], kPanelBox[2], kP2PanelRow + kPanelBox[3]};
        std::memcpy(cut[cuts++], box, sizeof box);
    }
    if (s.wheel.game > 0) own(kWheelBox, !s.wheel.panel, s.wheel.panel);
    else if (in_puzzle()) own(kPuzzleBox, s.puzzle[1] <= 0, s.puzzle[1] > 0);
    else if (s.first_person[0] > 0 || s.first_person[1] > 0) own(kReticleBox, s.first_person[0] > 0, s.first_person[1] > 0);
    else if (s.air >= 0) own(kAirBox, s.air == 0, s.air == 1);
    for (int i = 0; i < s.found.messages; ++i) {
        const auto& m = s.found.message[i];
        const float box[4] = {static_cast<float>(m.x0), static_cast<float>(m.y0), static_cast<float>(m.x1), static_cast<float>(m.y1)};
        own(box, true, true);
    }
    logic::around_boxes(0, kStrip, 640, 480, cut, cuts, [&](float x0, float y0, float x1, float y1) {
        const float to[4] = {512 * x0 / 640, 448 * y0 / 480, 512 * (x1 - x0) / 640, 448 * (y1 - y0) / 480};
        picture_2d(o, x0, y0, x1, y1, to);
    });
    // The game's fill over its whole picture, the last it draws. Under water it is the tint of
    // Player 1's camera: his half's alone (BUG-24), and Player 2's for his own camera. Any other is both's.
    for (int i = 0; i < 2; ++i) {
        const bool water = s.under_water[0] || s.under_water[1];
        const auto& f = water ? (i ? s.water : s.found.fill) : s.found.fill;
        if (!f.on || (water && !s.under_water[i])) continue;
        const auto& r = s.layout.panels[i];
        o->rect(o->context, r.x, r.y, r.w, r.h, static_cast<std::uint32_t>(f.r) << 24 | static_cast<std::uint32_t>(f.g) << 16 |
                                                   static_cast<std::uint32_t>(f.b) << 8 | f.a);
    }
}

// BUG-5: Player 2's half is placed for the moment the port shows Player 1's camera at (place_player2).
// The port draws that camera blended between the last two ticks by its own alpha (the time the
// frame is shown, from its pacing): the mod's clock only guesses it, and any miss turns Player 2's
// half by the miss times Player 1's turn in a tick. Here, on the frame drawn, the alpha is found:
// the point ahead of Player 1's camera blended at a guess is in the middle of the picture only at
// the port's. The mod's guess then follows it (`lead`).
inline void measure_alpha(const openrac_overlay* o) {
    auto& k = s.ticks;
    const float used = k.used;
    k.used = -1;
    if (used < 0 || k.have < 2 || k.cut1 || !o->project || (s.perf & kPerfNoSmooth) || k.used_tick != k.tick_no) return;
    // Too little move to see it: no turn, and the eye moved little across the view.
    const logic::Vec3 moved = k.cur.p1.eye - k.prev.p1.eye;
    const logic::Vec3 across = moved - k.cur.p1.b.forward * logic::dot(moved, k.cur.p1.b.forward);
    if (logic::dot(k.prev.p1.b.forward, k.cur.p1.b.forward) > 0.99995f && logic::dot(across, across) < 0.0004f) return;
    auto miss = [&](float a) {
        const auto c = logic::blend_pose(k.prev.p1, k.cur.p1, a);
        const logic::Vec3 w = c.eye + c.b.forward * 8.0f;
        const float xyz[3] = {w.x, w.y, w.z};
        float x = 0, y = 0;
        if (!o->project(o->context, xyz, &x, &y)) return 1e9f;
        return (x - 256) * (x - 256) + (y - 224) * (y - 224);
    };
    float lo = -1, hi = 3;
    for (int i = 0; i < 30; ++i) {   // the miss grows each way from the port's alpha
        const float m1 = lo + (hi - lo) / 3, m2 = hi - (hi - lo) / 3;
        if (miss(m1) < miss(m2)) hi = m2;
        else lo = m1;
    }
    const float port = (lo + hi) / 2;
    if (miss(port) > 4.0f) return;   // not this camera: a cut the mod didn't see
    // (searched past 0 to 1: with the cameras of the wrong tick, as before, it is a tick off)
    const double err = std::clamp(port, 0.0f, 1.0f) - std::clamp(used, 0.0f, 1.0f);
    if ((s.perf & kPerfSmoothLog) && k.n_logged < 400) {   // tests: frame by frame
        static Ticks::clock::time_point t0 = k.used_t;
        char b[200];
        std::snprintf(b, sizeof b, "alpha frame: begin %.2f ms tick %llu due %.2f ms port %.3f read %.3f blends %d mod %.3f from %s", std::chrono::duration<double, std::milli>(k.used_t - t0).count(),
                      static_cast<unsigned long long>(k.used_tick), std::chrono::duration<double, std::milli>(k.cur.t - t0).count(), port, k.read, static_cast<int>(k.blends), used,
                      k.read >= 0 ? "port" : k.port >= 0 && k.port_tick + 2 >= k.used_tick ? "last" : "clock");
        s.mod->info(b);
        ++k.n_logged;
    }
    if (port > 0.02f && port < 0.98f) {   // the next frame starts from it
        k.port = port;
        k.port_t = k.used_t;
        k.port_tick = k.used_tick;
    }
    if (port > 0.02f && port < 0.98f && !(s.perf & kPerfNoAlphaFit)) {   // at the clamp it says little of the lead
        k.fitted = true;
        k.lead += std::clamp(err, -0.5, 0.5) * k.period * 0.2;
        k.lead = std::clamp(k.lead, -0.05, 0.05);
    }
    ++k.n;
    k.sum += err;
    k.sum_abs += std::abs(err);
    k.worst = std::max(k.worst, std::abs(err));
    if (k.n == 120) {   // tests: how far the guess was off
        char b[200];
        std::snprintf(b, sizeof b, "alpha: 120 frames, the mod's place between ticks off the port's by %.3f on average, %.3f apart, at most %.3f (lead %.1f ms)",
                      k.sum / k.n, k.sum_abs / k.n, k.worst, k.lead * 1000);
        s.mod->info(b);
        k.n = 0;
        k.sum = k.sum_abs = k.worst = 0;
    }
}

inline void draw_overlay(const openrac_overlay* o);
inline void overlay(void*, const openrac_overlay* o) {
    if (!(s.perf & kPerfLog)) return draw_overlay(o);
    const auto t0 = std::chrono::steady_clock::now();
    draw_overlay(o);
    s.t.overlay += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

inline void draw_overlay(const openrac_overlay* o) {
    if (o->size >= offsetof(openrac_overlay, aspect) + sizeof o->aspect && o->aspect > 0.5f) s.aspect = o->aspect;
    if (openrac::overlay_layer(o) == OPENRAC_OVERLAY_LAYER_TOP && s.want) measure_alpha(o);
    if (!s.want || !s.half[0].image || !s.half[1].image) return;
    const bool native = s.half[2].image != 0;
    if (openrac::overlay_layer(o) != (native ? OPENRAC_OVERLAY_LAYER_TOP : OPENRAC_OVERLAY_LAYER_UNDER_HUD)) return;
    const float uv[8] = {0, 1, 1, 1, 0, 0, 1, 0};   // GL pictures start at the bottom row
    for (int i = 0; i < 2; ++i) {
        const auto& r = s.layout.panels[i];
        const float quad[8] = {r.x, r.y, r.x + r.w, r.y, r.x, r.y + r.h, r.x + r.w, r.y + r.h};
        openrac::overlay_image_quad(o, s.half[i].image, quad, uv);
    }
    if (native && (s.perf & kPerfNoStrips)) {
        const float xy[] = {0, 0, 512, 0, 0, 448, 512, 448};
        openrac::overlay_image_quad(o, s.half[2].image, xy, uv);
    } else if (native) {
        hud(o, 0);
        hud(o, 1);
        shared_2d(o);
    }
    wheel(o, s.layout.panels[1]);
    const auto& d = s.layout.divider;
    o->rect(o->context, d.x, d.y, d.w, d.h, 0x000000FFu);
    for (int i = 0; i < 2; ++i) {   // US-35: the fallen player's countdown, in the middle of his half
        if (s.down[i] <= 0) continue;
        const auto& r = s.layout.panels[i];
        char line[32];
        std::snprintf(line, sizeof line, "BACK IN %d", s.down[i]);
        const float size = std::max(14.0f, std::min(r.w / 512.0f * s.aspect * (448.0f / 640), r.h / 448.0f) * 40.0f);
        const float width = o->text_width(o->context, size, line);
        const float x = r.x + (r.w - width) / 2, y = r.y + (r.h - size) / 2;
        o->rect(o->context, x - size * 0.6f, y - size * 0.4f, width + size * 1.2f, size * 1.8f, 0x0A1424D0u);
        o->text(o->context, x, y, size, 0xFFD24AFFu, line);
    }
    if (s.message_ticks && s.message) {
        const float width = o->text_width(o->context, 13, s.message);
        const float left = (512 - width) / 2;
        o->rect(o->context, left - 10, 405, width + 20, 25, 0x09131DDDu);
        o->text(o->context, left, 411, 13, 0xFFFFFFFFu, s.message);
    }
}

inline void closing(void*) {
    for (Half& h : s.half)
        if (h.pbo[0] && s.gl.DeleteBuffers) s.gl.DeleteBuffers(2, h.pbo);
    s.usable = false;
}

inline void start(openrac::Mod& mod, int lines) {
    s.mod = &mod;
    s.lines = lines;
    s.perf = mod.setting<int>("debug_perf");
    if (s.perf & kPerfDump) {
        s.dump_dir = mod.data_dir();
        mod.info("perf: dumping frames to " + s.dump_dir);
    }
    s.stacked = mod.setting<std::string>("layout") == "top_bottom";
    {   // BUG-5
        std::string why;
        s.ticks.port_alpha = port_pacing::find_last_alpha(why);
        mod.info(s.ticks.port_alpha ? "found the port's alpha between ticks" : "the port's alpha between ticks is not readable (" + why + "): the mod guesses it");
    }
    openrac_view_source src{};
    src.size = sizeof src;
    src.begin = &begin;
    src.end = &end;
    src.closing = &closing;
    mod.on_views(src);
    mod.on_overlay_phases(&overlay, nullptr, OPENRAC_OVERLAY_PLAYING | OPENRAC_OVERLAY_UNDER_HUD);
}

// The GL functions once the window is open (graphics() has no context before).
inline void bind_gl(openrac::Mod& mod) {
    static bool tried = false;
    if (tried) return;
    const openrac_graphics& gr = mod.graphics();
    if (gr.backend == OPENRAC_GRAPHICS_NONE) return;
    tried = true;
    if (!gr.gl_proc) {
        mod.warn("views: the split screen needs OpenGL (the default); this window uses Vulkan, so no split");
        return;
    }
    auto get = [&](auto& fn, const char* name) { fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(gr.gl_proc(name)); return fn != nullptr; };
    Gl& g = s.gl;
    s.usable = get(g.GetTexImage, "glGetTexImage") && get(g.BindTexture, "glBindTexture") &&
               get(g.GetIntegerv, "glGetIntegerv") && get(g.GenBuffers, "glGenBuffers") &&
               get(g.DeleteBuffers, "glDeleteBuffers") && get(g.BindBuffer, "glBindBuffer") &&
               get(g.BufferData, "glBufferData") && get(g.MapBufferRange, "glMapBufferRange") &&
               get(g.UnmapBuffer, "glUnmapBuffer");
    if (!s.usable) mod.warn("views: this OpenGL lacks what the split screen reads its pictures with, so no split");
}

}  // namespace views
