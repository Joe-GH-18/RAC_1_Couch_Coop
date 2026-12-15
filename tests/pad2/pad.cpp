// Test-only companion loaded before the release mod by the tests: it plays controller 2.
// Setting "script": entries "FROM-TO:token+token" separated by ';', in ticks of play counted by
// this fixture. Tokens: start select cross square circle triangle up down left right l1 r1 l2 r2,
// and sticks lx=V ly=V rx=V ry=V (0..255, 128 at rest; ly=0 is forward). Empty: the session test's.
// Setting "script1": the same for controller 1 (Player 1), only while one of its steps runs (US-40:
// both players doing the same, to compare).
// Setting "give": an item id given to Player 1 and put in his hand at tick 60 (rac1.item.give).
// Setting "also": more item ids, "a,b,...", given at tick 58 without equipping (the quick select's slots).
#include <cstdlib>
#include <string>
#include <vector>

#include "openrac/mod.hpp"
#include "openrac/games/rac1.hpp"

namespace {
struct Step { int from, to; unsigned buttons; int stick[4]; };   // rx ry lx ly, -1 untouched
std::vector<Step> steps, steps1;
int tick = 0;
bool started = false;
int give = 0;
std::string also;
bool in_menus = false;   // setting "in_menus": once started, ticks count in menus too

unsigned button(const std::string& t) {
    static const struct { const char* n; unsigned b; } names[] = {
        {"select", OPENRAC_PAD_SELECT}, {"start", OPENRAC_PAD_START}, {"up", OPENRAC_PAD_UP},
        {"right", OPENRAC_PAD_RIGHT}, {"down", OPENRAC_PAD_DOWN}, {"left", OPENRAC_PAD_LEFT},
        {"l2", 1u << 8}, {"r2", 1u << 9}, {"l1", 1u << 10}, {"r1", 1u << 11},
        {"triangle", 1u << 12}, {"circle", 1u << 13}, {"cross", OPENRAC_PAD_CROSS}, {"square", 1u << 15}};
    for (const auto& n : names) if (t == n.n) return n.b;
    throw openrac::Error("pad fixture: unknown token " + t);
}

void parse(std::string s, std::vector<Step>& steps) {
    while (!s.empty()) {
        const auto semi = s.find(';');
        std::string e = s.substr(0, semi);
        s = semi == std::string::npos ? "" : s.substr(semi + 1);
        const auto dash = e.find('-'), colon = e.find(':');
        if (dash == std::string::npos || colon == std::string::npos) continue;
        Step st{std::stoi(e.substr(0, dash)), std::stoi(e.substr(dash + 1, colon - dash - 1)), 0, {-1, -1, -1, -1}};
        std::string toks = e.substr(colon + 1);
        while (!toks.empty()) {
            const auto plus = toks.find('+');
            const std::string t = toks.substr(0, plus);
            toks = plus == std::string::npos ? "" : toks.substr(plus + 1);
            const auto eq = t.find('=');
            if (eq == std::string::npos) { st.buttons |= button(t); continue; }
            static const char* axes[] = {"rx", "ry", "lx", "ly"};
            for (int a = 0; a < 4; ++a) if (t.substr(0, eq) == axes[a]) st.stick[a] = std::stoi(t.substr(eq + 1));
        }
        steps.push_back(st);
    }
}

void load(openrac::Mod& mod) {
    std::string script = mod.setting<std::string>("script");
    if (script.empty())
        script = "140-146:start;180-188:cross;250-320:down;345-480:select;515-521:start";
    parse(script, steps);
    parse(mod.setting<std::string>("script1"), steps1);
    mod.info("pad fixture: " + std::to_string(steps.size()) + " steps");
    give = mod.setting<int>("give");
    also = mod.setting<std::string>("also");
    in_menus = mod.setting<bool>("in_menus");
    mod.on_frame([&mod] {
        if (mod.play_status().phase == OPENRAC_PLAY_PLAYING || (started && in_menus)) ++tick;
        else if (!started) tick = 0;
        if (!also.empty() && tick == 58) {
            if (auto entry = mod.hook_entry<openrac::rac1::Item_Give>()) {
                std::size_t at = 0;
                while (at < also.size()) {
                    const int id = std::atoi(also.c_str() + at);
                    if (id > 0) entry(id, 0);
                    const std::size_t comma = also.find(',', at);
                    at = comma == std::string::npos ? also.size() : comma + 1;
                }
                mod.info("pad fixture: also gave " + also);
            }
            also.clear();
        }
        if (give > 0 && tick == 60) {
            if (auto entry = mod.hook_entry<openrac::rac1::Item_Give>()) {
                entry(give, 1);
                mod.info("pad fixture: gave item " + std::to_string(give));
            } else {
                mod.warn("pad fixture: no rac1.item.give");
            }
            give = 0;
        }
    });
    mod.on_pad([](int port, std::uint8_t* r, int size) {
        if ((port != 1 && port != 0) || size < 6) return;
        unsigned buttons = 0;
        int stick[4] = {128, 128, 128, 128};
        bool any = false;
        for (const auto& st : port ? steps : steps1) {
            if (tick < st.from || tick >= st.to) continue;
            if (port) started = true;
            any = true;
            buttons |= st.buttons;
            for (int a = 0; a < 4; ++a) if (st.stick[a] >= 0) stick[a] = st.stick[a];
        }
        if (!port && !any) return;   // controller 1 is the player's (the driver's) between its steps
        r[0] = static_cast<std::uint8_t>(~buttons);
        r[1] = static_cast<std::uint8_t>(~(buttons >> 8));
        for (int a = 0; a < 4; ++a) r[2 + a] = static_cast<std::uint8_t>(stick[a]);
    });
}
}
OPENRAC_MOD_CPP("split-pad-test", "0.1.0", load)
