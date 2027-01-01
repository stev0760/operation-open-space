// The gate of the main window's input path, seg2:0x74a-0x763: it drops a key or joystick message, in every
// state, before the game sees it. Portable.
#pragma once

#include "shell/frame_scheduler.h"

namespace is::shell {

// After a box of ordinal 10, Save Game or Options the input is dropped for so long: the key that closed the
// box comes up on the main window [BYTES seg10:0x7f67-0x7f75 seg10:0x83f6-0x8404 seg10:0x8619-0x8627].
constexpr Tick kInputHoldMs = 500;
constexpr Tick input_held_until(Tick now) { return now + kInputHoldMs; }

// The words the gate reads. `frame` is DGROUP:0x1e50, the time of the last pass and not the message's: the
// hold ends with the first pass that has reached `held_until`.
struct InputGate {
    bool calibrated = false;  // DGROUP:0x1212
    bool running = false;     // DGROUP:0x8f68: not paused
    Tick held_until = 0;      // DGROUP:0x3b94
    Tick frame = 0;           // DGROUP:0x1e50
};

// True when the message goes on to the game. The times compare unsigned and equal ones pass [BYTES
// seg2:0x74a-0x761].
constexpr bool input_passes(const InputGate& g) {
    return g.calibrated && g.running && g.held_until <= g.frame;
}

}  // namespace is::shell
