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

#include "logic.h"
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
    Half half[3];               // P1 world, P2 world, native 2D layer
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

inline void announce(const char* message) {
    s.message = message;
    s.message_ticks = 105;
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
    if (k.have) {
        const double dt = std::chrono::duration<double>(now - k.cur.t).count();
        if (dt > 0.008 && dt < 0.06) k.period += (dt - k.period) * 0.05;
        k.prev = k.cur;
    }
    k.cur = {now, p1, p2};
    k.cut1 = !k.have || logic::camera_cut(k.prev.p1, p1);
    k.cut2 = !k.have || logic::camera_cut(k.prev.p2, p2);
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
        a = a < 0 ? 0 : (a > 1 ? 1 : a);
    }
    const logic::CamPose p1 = k.cut1 ? k.cur.p1 : logic::blend_pose(k.prev.p1, k.cur.p1, a);
    const logic::CamPose p2 = k.cut2 ? k.cur.p2 : logic::blend_pose(k.prev.p2, k.cur.p2, a);
    set(logic::relative_view(p1.eye, p1.b, p2.eye, p2.b));
    if ((s.perf & kPerfSmoothLog) && s.smooth_logged < 120) {
        char b[96];
        std::snprintf(b, sizeof b, "smooth: frame at %.2f of the tick (period %.1f ms, shown %.1f ms after begin)", a,
                      k.period * 1000, k.lead * 1000);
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
    if (max < 3 || (s.perf & kPerfNo2D)) return 2;
    v[2].kind = OPENRAC_VIEW_2D;
    v[2].width = 640;
    v[2].height = 480;
    return 3;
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
            // The PAL 2D pass blends onto black, often leaving alpha zero
            // even for visible text and nanotech. Recover its coverage.
            for (std::size_t i = 0; i < n; i += 4) {
                auto* dst = s.pixels.data() + i;
                int peak = std::max({src[i], src[i + 1], src[i + 2]});
                int alpha = std::max<int>(src[i + 3], std::min(255, peak * 3));
                if (!alpha) { std::memset(dst, 0, 4); continue; }
                for (int c = 0; c < 3; ++c) dst[c] = static_cast<std::uint8_t>(src[i+c] * 255 / alpha);
                dst[3] = static_cast<std::uint8_t>(alpha);
            }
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
        if (lead >= 0 && lead < 0.05) s.ticks.lead += (lead - s.ticks.lead) * 0.1;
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
        char b[160];
        std::snprintf(b, sizeof b, "views: %dx%d halves, read-back %.2f ms a frame, %.1f frames a second",
                      s.layout.width, s.layout.height, s.spent_us / 600.0 / 1000.0, 600.0 / wall);
        s.mod->info(b);
        s.spent_us = 0;
        s.since = t1;
    }
}

// Draw the game's own animated HUD strip, preserving its 4:3 pixel shape.
// The centre bank has 40-pixel cells in the 640-wide PAL view. For P2,
// sample a lit or spent cell from the same frame when health differs.
inline void hud(const openrac_overlay* o, int i) {
    const auto& r = s.layout.panels[i];
    const float h = r.w / 512 * s.aspect * (448.0f / 640) * 70;
    auto strip = [&](int x, int w, int source, std::uint32_t colour = 0xFFFFFFFFu) {
        const float l = r.x + r.w * x / 640, right = r.x + r.w * (x + w) / 640;
        const float u = source / 640.0f, v = (source + w) / 640.0f;
        const float quad[] = {l, r.y, right, r.y, l, r.y+h, right, r.y+h};
        const float uv[] = {u, 1, v, 1, u, 1-70.0f/480, v, 1-70.0f/480};
        openrac::overlay_image_quad(o, s.half[2].image, quad, uv, colour);
    };
    if (!i || s.health[0] == s.health[1]) { strip(0, 640, 0); return; }
    const int first = 320 - s.capacity * 20;
    strip(0, first, 0);
    for (int j = 0; j < s.capacity; ++j) {
        const auto cell = logic::health_cell(j, s.capacity, s.health[0], s.health[1]);
        strip(cell.x, 40, cell.source, cell.dim ? 0x535A84AAu : 0xFFFFFFFFu);
    }
    strip(640 - first, first, 640 - first);
}

// Player 2's own weapon over his half (US-27): his item's name and ammo over the ammo panel the
// game draws for Player 1's. (His weapon wheel is the game's own: shared_2d.)
inline void wheel(const openrac_overlay* o, const logic::Rect& r) {
    const auto& w = s.wheel;
    const float scale = std::min(r.w / 512.0f * s.aspect * (448.0f / 640), r.h / 448.0f) * 1.6f;
    const float size = std::max(8.0f, 11.0f * scale);
    if (w.selected > 0) {
        char line[48];
        if (w.ammo >= 0) std::snprintf(line, sizeof line, "%s  %d", logic::item_name(w.selected), w.ammo);
        else std::snprintf(line, sizeof line, "%s", logic::item_name(w.selected));
        const float h = r.w / 512 * s.aspect * (448.0f / 640) * 70;   // the HUD strip's height
        const float width = o->text_width(o->context, size, line);
        const float right = r.x + r.w - r.w * 12 / 640;
        o->rect(o->context, right - width - 8, r.y + h * 0.12f, width + 12, size + 8, 0x0A1424E6u);
        o->text(o->context, right - width - 2, r.y + h * 0.12f + 4, size, 0xFFFFFFFFu, line);
    }
}

// Where the game draws its quick select (the weapon wheel) in its 640x480 2D picture: the eight
// slots, the item's name and its ammo (measured from the game's own, PAL).
constexpr float kWheelBox[4] = {24, 124, 292, 360};
// Its middle's two lines, as the game writes them: x, the name's y and the ammo's on the 4:3
// screen (0 to 1), and their size.
constexpr float kWheelText[4] = {157.0f / 640, 220.0f / 480, 260.0f / 480, 0.85f};

// Part of the 2D picture (x0, y0 to x1, y1 in its 640x480) at `to` (x, y, width, height).
inline void picture_2d(const openrac_overlay* o, float x0, float y0, float x1, float y1, const float to[4]) {
    if (x1 <= x0 || y1 <= y0) return;
    const float xy[] = {to[0], to[1], to[0] + to[2], to[1], to[0], to[1] + to[3], to[0] + to[2], to[1] + to[3]};
    const float tex[] = {x0 / 640, 1 - y0 / 480, x1 / 640, 1 - y0 / 480, x0 / 640, 1 - y1 / 480, x1 / 640, 1 - y1 / 480};
    openrac::overlay_image_quad(o, s.half[2].image, xy, tex);
}

// The 2D picture below the HUD strips (subtitles, messages) stays in the whole window. While the
// game's wheel shows, Player 1's (US-33) or drawn for Player 2 (US-32), it is cut out of that and
// drawn in its player's half instead, at his HUD's scale, where the game puts it on a full screen.
inline void shared_2d(const openrac_overlay* o) {
    auto whole = [&](float x0, float y0, float x1, float y1) {
        const float to[4] = {512 * x0 / 640, 448 * y0 / 480, 512 * (x1 - x0) / 640, 448 * (y1 - y0) / 480};
        picture_2d(o, x0, y0, x1, y1, to);
    };
    if (s.wheel.game <= 0) {
        whole(0, 70, 640, 480);
        return;
    }
    const float x0 = kWheelBox[0], y0 = kWheelBox[1], x1 = kWheelBox[2], y1 = kWheelBox[3];
    whole(0, 70, 640, y0);
    whole(0, y1, 640, 480);
    whole(0, y0, x0, y1);
    whole(x1, y0, 640, y1);
    const auto& r = s.layout.panels[s.wheel.panel ? 1 : 0];
    const float sx = r.w / 640, sy = r.w / 512 * s.aspect * (448.0f / 640);   // as hud()
    const float to[4] = {r.x + x0 * sx, r.y + r.h / 2 + (y0 - 240) * sy, (x1 - x0) * sx, (y1 - y0) * sy};
    picture_2d(o, x0, y0, x1, y1, to);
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
