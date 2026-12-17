// The game's 2D picture (its HUD) as the split screen needs it: what the game drew over the world,
// with how much each pixel covers of it, taken back out of a picture the port drew over black.
//
// The port's 2D view (640 x 480) keeps no usable alpha: most of the HUD blends onto black and
// leaves alpha 0, so a translucent part is only a darker colour there. The opacities below are the
// game's own, measured against the same parts on a full screen (PAL, 2026-12-17; BUGS.md BUG-24).
// No game and no SDK in here: tests/logic_test.cpp runs it on pictures of its own.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace hud_picture {

constexpr int kWidth = 640, kHeight = 480;

// The game's fill over its whole picture, the last thing it draws (the tint under water).
struct Fill {
    bool on = false;
    std::uint8_t r = 0, g = 0, b = 0, a = 0;   // the colour itself, and how much it covers
};

// A line of text on its own backing across the picture's middle ("Got 3 Bomb Glove ammo").
struct Box { int x0 = 0, y0 = 0, x1 = 0, y1 = 0; };
constexpr int kMessages = 4;

struct Hints {
    bool wheel = false;         // the quick select is in the picture
    bool puzzle = false;        // the Trespasser's puzzle is
    int spent = 0;              // health cells that are spent, and where (40 x 38 each)
    Box spent_cells[8] = {};
};

struct Found {
    Fill fill;
    Box message[kMessages] = {};
    int messages = 0;
};

constexpr int kStripRows = 96;      // the HUD strip: ammo, health (two rows of cells once upgraded), bolts
constexpr int kMessageRows = 57;    // below the ammo and the bolts: a message starts here or lower ("Transform into Giant Clank": 64)
constexpr float kBacking = 0.5f;    // the rounded backing's opacity, and its grey over black
constexpr int kBackingGrey = 4, kBackingMost = 5;
constexpr float kSpentCell = 1.9f;  // a spent health cell: 0.55 at its 73
constexpr float kWheelHub = 3.4f, kWheelRing = 7.0f;   // the wheel's middle (0.7 at 52) and the rest of it (0.94 at 33)
constexpr float kPuzzleDisc = 0.8f;
constexpr float kPlain = 3.0f;      // all else: opaque but for its soft edges

inline bool inside(float x, float y, float cx, float cy, float rx, float ry) {
    const float dx = (x - cx) / rx, dy = (y - cy) / ry;
    return dx * dx + dy * dy <= 1;
}

// `raw`: kWidth x kHeight RGBA, the bottom row first (as OpenGL gives it). `out`: the same size
// and order, straight alpha, without the fill (Found::fill says what it was).
inline Found recover(const std::uint8_t* raw, std::uint8_t* out, const Hints& hints) {
    Found found;
    auto at = [&](int x, int y) { return raw + (static_cast<std::size_t>(kHeight - 1 - y) * kWidth + x) * 4; };
    {   // a fill is in all four corners alike, where the game draws nothing else
        const std::uint8_t* c[4] = {at(1, 1), at(kWidth - 2, 1), at(1, kHeight - 2), at(kWidth - 2, kHeight - 2)};
        bool same = c[0][3] > 0 && c[0][3] < 255;
        for (int i = 1; i < 4; ++i)
            for (int k = 0; k < 4; ++k) same = same && std::abs(c[i][k] - c[0][k]) <= 1;
        if (same) {
            const int a = c[0][3];
            auto whole = [&](int v) { return static_cast<std::uint8_t>(std::min(255, v * 255 / a)); };
            found.fill = {true, whole(c[0][0]), whole(c[0][1]), whole(c[0][2]), static_cast<std::uint8_t>(a)};
        }
    }
    const std::uint8_t* tint = at(1, 1);
    std::uint8_t under[3][256];   // what was there before the fill went over it, for each value it left
    if (found.fill.on) {
        const int left = 255 - found.fill.a;
        for (int k = 0; k < 3; ++k)
            for (int v = 0; v < 256; ++v)
                under[k][v] = static_cast<std::uint8_t>(std::clamp(((v - tint[k]) * 255 + left / 2) / left, 0, 255));
    }

    Box message;
    int gap = 0;
    auto message_ends = [&] {
        if (message.y1 - message.y0 >= 12 && message.y0 >= kMessageRows && found.messages < kMessages) found.message[found.messages++] = message;
        message = Box{};
        gap = 0;
    };
    std::uint8_t line[kWidth][4];
    int peak[kWidth];
    bool grey[kWidth];
    for (int y = 0; y < kHeight; ++y) {
        const std::uint8_t* src = at(0, y);
        std::uint8_t* dst = out + (static_cast<std::size_t>(kHeight - 1 - y) * kWidth) * 4;
        std::memset(dst, 0, static_cast<std::size_t>(kWidth) * 4);
        bool any = false;
        static constexpr std::uint8_t kNothing[kWidth * 4] = {};
        const bool empty = !found.fill.on && !std::memcmp(src, kNothing, sizeof kNothing);   // most rows
        for (int x = 0; !empty && x < kWidth; ++x) {
            std::memcpy(line[x], src + x * 4, 4);
            if (found.fill.on) {
                for (int k = 0; k < 3; ++k) line[x][k] = under[k][line[x][k]];
                line[x][3] = 0;    // the fill's own
            }
            const int r = line[x][0], g = line[x][1], b = line[x][2];
            peak[x] = std::max({r, g, b});
            grey[x] = peak[x] > 0 && peak[x] <= kBackingMost && peak[x] - std::min({r, g, b}) <= 1;
            any = any || peak[x] || line[x][3];
        }
        bool middle = false;   // a backing runs through the picture's middle on this row
        for (int from = 0; any && from < kWidth;) {
            if (!peak[from] && !line[from][3]) { ++from; continue; }
            int to = from, shades[kBackingMost + 1] = {}, backing = 0;
            for (; to < kWidth && (peak[to] || line[to][3]); ++to)
                if (grey[to]) { ++shades[peak[to]]; ++backing; }
            const bool backed = backing >= 10 && !hints.puzzle;
            const int level = static_cast<int>(std::max_element(shades, shades + kBackingMost + 1) - shades);
            if (backed && from < kWidth / 2 && to > kWidth / 2 && to - from >= 60) {
                middle = true;
                if (message.y1 == 0) message = {from, y, to, y + 1};
                message.x0 = std::min(message.x0, from);
                message.x1 = std::max(message.x1, to);
                message.y1 = y + 1;
            }
            for (int x = from; x < to; ++x) {
                float covers = std::min(1.0f, peak[x] * kPlain / 255);
                if (backed) {
                    const float back = kBacking * std::min(1.0f, static_cast<float>(grey[x] ? peak[x] : level) / kBackingGrey);
                    covers = grey[x] ? back : covers + (1 - covers) * back;
                } else if (hints.puzzle && inside(x + 0.5f, y + 0.5f, 320, 240, 226, 212)) {
                    covers += (1 - covers) * kPuzzleDisc;
                } else if (hints.wheel && y >= 130 && x < 296 && y < 360) {
                    covers = std::min(1.0f, peak[x] * (inside(x + 0.5f, y + 0.5f, 158, 242, 60, 54) ? kWheelHub : kWheelRing) / 255);
                } else if (y < kStripRows) {
                    for (int i = 0; i < hints.spent; ++i) {
                        const Box& c = hints.spent_cells[i];
                        if (x >= c.x0 && x < c.x1 && y >= c.y0 && y < c.y1) covers = std::min(1.0f, peak[x] * kSpentCell / 255);
                    }
                }
                const int alpha = std::max<int>(line[x][3], static_cast<int>(std::lround(covers * 255)));
                if (!alpha) continue;
                for (int k = 0; k < 3; ++k) dst[x * 4 + k] = static_cast<std::uint8_t>(std::min(255, line[x][k] * 255 / alpha));
                dst[x * 4 + 3] = static_cast<std::uint8_t>(alpha);
            }
            from = to;
        }
        if (message.y1 && !middle && ++gap > 2) message_ends();
        else if (middle) gap = 0;
    }
    message_ends();
    for (int i = 0; i < found.messages; ++i) {   // the letters' ends past the backing
        Box& m = found.message[i];
        m = {std::max(0, m.x0 - 2), std::max(kMessageRows, m.y0 - 4), std::min(kWidth, m.x1 + 2), std::min(kHeight, m.y1 + 4)};
    }
    return found;
}

}  // namespace hud_picture
