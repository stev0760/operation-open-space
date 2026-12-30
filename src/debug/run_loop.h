// The message loop of a debug run (ADR 0018 decision 4): it waits for nothing. When the program has
// nothing to do, it moves the manual clock to the next tick at which something is due. Portable: what
// it does to the program goes through LoopHost, which src/app/debug_run.cpp implements over the
// window and a test over nothing.
//
// One turn, in this order; whatever does something begins the next turn, so that the messages it
// posted are handled first:
//   1. every message that waits (LoopHost::drain); an end that a call of the program asked for ends
//      the run, and so does the window's going, and a clock that a call has moved past the limit;
//   2. the window's timer, when its tick is reached;
//   3. the sound up to the clock (LoopHost::sound), which may post the music's notice;
//   4. one event that is due (EventSource::take): a check is compared, an end ends the run, anything
//      else goes to the host (LoopHost::deliver);
//   5. the program's idle step, unless it is paused; then EventSource::stepped;
//   6. the clock moves to the next tick at which something is due.
// So every event of a tick reaches the program before the pass that samples that tick. Time that passes
// inside a call (a hold of the program, an answer that takes its time) delays what falls due meanwhile
// to the next turn; the timer then comes once and keeps its phase.
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "base/clock.h"
#include "debug/event.h"
#include "debug/event_source.h"
#include "debug/result.h"

namespace is::debug {

class LoopHost {
public:
    virtual ~LoopHost() = default;
    // Handles every message that waits. True when the program's window has gone and the loop ends.
    virtual bool drain() = 0;
    // WM_TIMER to the main window.
    virtual void timer() = 0;
    // The sound up to the clock's tick; true when it posted a message.
    virtual bool sound() = 0;
    // Hands the event to the program as a player's would reach it; a note and a driver's line are the
    // host's own, for its log. A text: why it cannot, and the run ends as kUnanswered.
    virtual std::string deliver(const Event& e) = 0;
    // The program's idle step; the milliseconds until it wants the next one, 0 for at once,
    // kRestForever when it waits for a message.
    virtual std::uint32_t idle() = 0;
    // The program runs its idle step: it is not paused (DGROUP:0x8f68).
    virtual bool playing() const = 0;
    virtual StateView view() const = 0;
    // An end that a part of the program asked for in the middle of a call (a question without an
    // answer, an exception in a window procedure); nothing while there is none.
    virtual const std::optional<RunResult>& stopped() const = 0;
    // The clock has moved by `ms` since the last call, in a step or inside a call of the program: a
    // watched run lets the real time pass.
    virtual void moved(std::uint32_t ms) = 0;
};

struct LoopLimits {
    // The script's start tick, from which the run's time counts. The clock may stand past it when the
    // loop begins: a question of the program's start-up can take its time.
    std::uint32_t start_tick = 0;
    std::optional<std::uint32_t> ms;       // of the clock since the start tick
    std::optional<std::uint64_t> frames;   // that the program ran
    // The run is stuck when this much of the clock passed without a frame, a new screen state or a
    // delivered event, and the script has no input left.
    std::uint32_t stuck_ms = 60'000;
};
// The window's timer (app.h kTimerMs) and the longest step of the clock, so that a pause or a waiting
// window keeps the sound and the driver going.
constexpr std::uint32_t kLoopTimerMs = 1000;
constexpr std::uint32_t kLongestStepMs = 50;
// The run is stuck, too, after this many turns in which neither the clock moved nor an event came.
constexpr int kMostTurnsPerTick = 100'000;
// The clock's ticks are compared signed, so a run goes no further than this from its start tick: it
// ends as kLimit.
constexpr std::uint32_t kMostRunMs = 0x7fffffff;

// Runs the loop until the run ends. `delivered` gets every event with the tick it was delivered at,
// before the program does: for the record. The result has its detail.
// The window's going is kEnded when the script's end expects it (EventSource::expects_close), and the
// end that was not taken goes to `delivered` then, one tick later, so that a record of the run has
// it; else it is kClosed.
RunResult run_loop(LoopHost& host, ManualClock& clock, EventSource& source, const LoopLimits& limits,
                   const std::function<void(const Event&, std::uint32_t now)>& delivered);

}  // namespace is::debug
