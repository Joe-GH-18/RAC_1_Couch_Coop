// Test-only companion loaded before the release mod by tests/play_session.py.
#include "openrac/mod.hpp"

namespace {
int tick = 0;
bool started = false;
void load(openrac::Mod& mod) {
    mod.on_frame([&mod] {
        if (mod.play_status().phase == OPENRAC_PLAY_PLAYING) ++tick;
        else if (!started) tick = 0;
    });
    mod.on_pad([](int port, std::uint8_t* r, int size) {
        if (port != 1 || size < 6) return;
        unsigned buttons = 0;
        if ((tick >= 140 && tick < 146) || (tick >= 515 && tick < 521)) {
            started = true;
            buttons = OPENRAC_PAD_START;
        }
        if (tick >= 180 && tick < 188) buttons = OPENRAC_PAD_CROSS;
        if (tick >= 250 && tick < 320) buttons = OPENRAC_PAD_DOWN;
        if (tick >= 345 && tick < 480) buttons = OPENRAC_PAD_SELECT;
        r[0] = static_cast<std::uint8_t>(~buttons);
        r[1] = static_cast<std::uint8_t>(~(buttons >> 8));
        r[2] = r[3] = r[4] = r[5] = 128;
    });
}
}
OPENRAC_MOD_CPP("split-pad-test", "0.1.0", load)
