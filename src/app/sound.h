// The program's sound calls: the audio call with the original's arguments, then one log line per
// call ("sound 0x<id> ...") for the headless comparisons. `now` is the program's GetCurrentTime
// sample (app::now_tick). Header-only so that every part that plays a sound (dialogs, briefing,
// desk, the intro host) calls the same code without linking another part [DESIGN].
#pragma once

#include <cstdint>
#include <cstdio>

#include "app/app.h"
#include "audio/audio.h"

namespace is::sound {

// seg10:0x744c(id): 0x69, then id [BYTES seg10:0x745f seg10:0x7475].
inline int play(int id) {
    const int r = app::g.sound->play(id);
    char buf[96] = {};
    std::snprintf(buf, sizeof buf, "sound 0x%x seg10:0x744c -> %d at %lu ms", id, r,
                  static_cast<unsigned long>(app::now_tick()));
    app::log(buf);
    return r;
}

// seg10:0x754a(id, x, y, mode).
inline int play_at(int id, int x, int y, int mode) {
    const std::uint32_t now = app::now_tick();
    const int r = app::g.sound->play_at(id, x, y, mode, now);
    // q is seg10:0x7896's result and `played` whether the sound started: r is 1 only for a
    // priority play (sound.md "Playing" step 8), so r = 0 is not a refusal [DESIGN].
    int q = -2;
    bool played = false;
    app::g.sound->last_call(q, played);
    char buf[160] = {};
    std::snprintf(buf, sizeof buf, "sound 0x%x seg10:0x754a(%d, %d, %d) -> %d at %lu ms q=%d played=%d",
                  id, x, y, mode, r, static_cast<unsigned long>(now), q, played ? 1 : 0);
    app::log(buf);
    return r;
}

// ISPACE.DLL seg9:0x298c(id) calls ordinal 9 directly with p = (-6000, -6000), q = 1, r = s = 0
// and the area (-6000, -6000) [BYTES ISPACE.DLL seg9:0x2999-0x29b5]. audio.h has no entry for
// ordinal 9 without INSPACE's wrapper; seg10:0x754a mode 0 passes the same p and q, so the
// port calls that [OPEN ISPACE.DLL seg9:0x298c: r, s and the area differ, and the wrapper's
// DGROUP:0x920c = 3 test and last-played words apply].
inline int play_ispace(int id) {
    const std::uint32_t now = app::now_tick();
    const int r = app::g.sound->play_at(id, 0, 0, 0, now);
    char buf[96] = {};
    std::snprintf(buf, sizeof buf, "sound 0x%x ISPACE.DLL seg9:0x298c -> %d at %lu ms", id, r,
                  static_cast<unsigned long>(now));
    app::log(buf);
    return r;
}

// seg10:0x7480(code, flag).
inline void music(int code, int wait = 1) {
    app::g.sound->music(code, wait);
    char buf[96] = {};
    std::snprintf(buf, sizeof buf, "music seg10:0x7480(%d, %d) at %lu ms", code, wait,
                  static_cast<unsigned long>(app::now_tick()));
    app::log(buf);
}

}  // namespace is::sound
