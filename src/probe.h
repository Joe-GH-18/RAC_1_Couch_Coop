// Development probe: records game memory and the pad reports while a test script plays, so the
// pad's processed state and other globals can be found by diffing offline (tools/probe_diff.py).
// Only active with the "debug_probe" setting; never in a player's game.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "openrac/mod.hpp"

namespace probe {

struct State {
    bool on = false;
    bool armed = false;  // recording starts when L3 is first held on pad 0
    FILE* out = nullptr;
    uint32_t tick = 0;
    uint32_t taken = 0;
    uint8_t pad0[18] = {};
    uint32_t reports[2] = {};
};

inline State g;

constexpr uint32_t kFrom = 0x00000000u;   // the game's globals live in the low 2 MB
constexpr uint32_t kSize = 0x00200000u;
constexpr uint32_t kEvery = 3;             // a snapshot every 3 ticks
constexpr uint32_t kMax = 150;

inline void start() { g.on = true; }

// From the mod's on_pad (one per mod).
inline void pad(int port, const uint8_t* r, int size) {
    if (port >= 0 && port < 2) ++g.reports[port];
    if (port == 0) std::memcpy(g.pad0, r, size < 18 ? size : 18);
}

inline void frame(openrac::Mod& mod) {
    if (!g.on) return;
    ++g.tick;
    if (g.tick % 120 == 0)
        mod.info("probe: tick " + std::to_string(g.tick) + " reports port0 " + std::to_string(g.reports[0]) +
                 " port1 " + std::to_string(g.reports[1]) + " snapshots " + std::to_string(g.taken));
    if (!g.armed && g.reports[0] > 0 && !(g.pad0[0] & 0x02)) { g.armed = true; mod.info("probe: armed at tick " + std::to_string(g.tick)); }
    if (!g.armed || g.taken >= kMax || g.tick % kEvery) return;
    if (!g.out) {
        const std::string path = mod.data_dir() + "/probe.bin";
        g.out = std::fopen(path.c_str(), "wb");
        if (!g.out) { mod.error("probe: cannot write " + path); g.on = false; return; }
        mod.info("probe: writing " + path);
    }
    // Record: tick, the 18 pad bytes (padded to 32), then the memory.
    uint8_t head[36] = {};
    std::memcpy(head, &g.tick, 4);
    std::memcpy(head + 4, g.pad0, 18);
    std::fwrite(head, 1, sizeof head, g.out);
    std::fwrite(mod.memory().base() + kFrom, 1, kSize, g.out);
    if (++g.taken == kMax) { std::fclose(g.out); g.out = nullptr; mod.info("probe: done"); }
}

}  // namespace probe

// Write-set probe: which bytes of game memory the hero update writes, over many ticks. Before and
// after each update the whole memory is compared; a count per byte goes to writeset.bin.
namespace writeset {

struct State {
    bool on = false;
    std::vector<uint8_t> before;
    std::vector<uint16_t> count;
    uint32_t updates = 0;
};
inline State w;
constexpr size_t kMem = 32u << 20;

inline void begin(openrac::Mod& mod) {
    if (!w.on) return;
    if (w.before.empty()) { w.before.resize(kMem); w.count.assign(kMem, 0); }
    std::memcpy(w.before.data(), mod.memory().base(), kMem);
}

inline void end(openrac::Mod& mod) {
    if (!w.on || w.before.empty()) return;
    const uint8_t* now = mod.memory().base();
    for (size_t i = 0; i < kMem; ++i)
        if (now[i] != w.before[i] && w.count[i] < 0xFFFF) ++w.count[i];
    ++w.updates;
    if (w.updates % 600 == 0) {
        const std::string path = mod.data_dir() + "/writeset.bin";
        if (FILE* f = std::fopen(path.c_str(), "wb")) {
            std::fwrite(&w.updates, 4, 1, f);
            std::fwrite(w.count.data(), 2, kMem, f);
            std::fclose(f);
            mod.info("writeset: " + std::to_string(w.updates) + " updates written to " + path);
        }
    }
}

}  // namespace writeset

// Tests: what the game's camera update writes (debug_camset). After each tick in play the whole
// memory is kept, the camera update (Camera_UpdateFrame) runs once more, every byte it changed is
// counted, and the memory is put back as it was; the counts go to camset.bin.
namespace camset {

inline bool on = false;
inline std::vector<uint8_t> before;
inline std::vector<uint16_t> count;
inline uint32_t runs = 0;

template <class Call>
inline void run(openrac::Mod& mod, Call call) {
    if (!on) return;
    constexpr size_t kMem = 32u << 20;
    if (before.empty()) { before.resize(kMem); count.assign(kMem, 0); }
    uint8_t* mem = mod.memory().base();
    std::memcpy(before.data(), mem, kMem);
    call();
    for (size_t i = 0; i < kMem; ++i)
        if (mem[i] != before[i] && count[i] < 0xFFFF) ++count[i];
    std::memcpy(mem, before.data(), kMem);
    if (++runs % 300 == 0) {
        const std::string path = mod.data_dir() + "/camset.bin";
        if (FILE* f = std::fopen(path.c_str(), "wb")) {
            std::fwrite(&runs, 4, 1, f);
            std::fwrite(count.data(), 2, kMem, f);
            std::fclose(f);
            mod.info("camset: " + std::to_string(runs) + " runs written to " + path);
        }
    }
}

}  // namespace camset
