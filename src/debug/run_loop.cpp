#include "debug/run_loop.h"

#include <algorithm>
#include <utility>

#include "debug/words.h"
#include "shell/frame_scheduler.h"

namespace is::debug {

namespace {

// "line 4: ", or nothing for an event that comes from no line (a driver's, the end of a script
// without one).
std::string from_line(int line) { return line > 0 ? "line " + std::to_string(line) + ": " : std::string(); }

// "line 4: state is 3, not below 1".
std::string failed_check(const Event& e, const CheckEvent& check, const StateView& view) {
    const std::string relation =
        check.compare == Compare::kEqual ? std::string() : std::string(word_of(kCompareWords, check.compare)) + " ";
    return from_line(e.line) + std::string(word_of(kValueWords, check.value)) + " is " +
           std::to_string(value_of(view, check.value)) + ", not " + relation + std::to_string(check.number);
}

// One run of the loop: what its turns remember.
class Turns {
public:
    Turns(LoopHost& host, ManualClock& clock, EventSource& source, const LoopLimits& limits,
          const std::function<void(const Event&, std::uint32_t now)>& delivered)
        : host_(host), clock_(clock), source_(source), limits_(limits), delivered_(delivered) {}

    RunResult run() {
        for (;;) {
            if (const std::optional<RunResult> end = turn()) return *end;
        }
    }

private:
    // One turn, in the order of run_loop.h; the result when the run ends in it.
    std::optional<RunResult> turn();
    std::optional<RunResult> hand_over(const Event& e, std::uint32_t now);
    // The program's step, and the clock's to the next tick at which something is due.
    std::optional<RunResult> step(std::uint32_t now);

    // Counts the turns at one tick and tells the host of the time that passed.
    void note_time(std::uint32_t now);
    std::uint32_t elapsed(std::uint32_t now) const { return now - limits_.start_tick; }
    bool limit_reached(std::uint32_t now) const {
        return (limits_.ms && elapsed(now) >= *limits_.ms) ||
               (limits_.frames && host_.view().frames >= *limits_.frames);
    }

    RunResult result(Outcome outcome, std::string detail) const {
        return result_at(outcome, std::move(detail), limits_.start_tick, clock_.now(), host_.view().frames);
    }

    LoopHost& host_;
    ManualClock& clock_;
    EventSource& source_;
    const LoopLimits& limits_;
    const std::function<void(const Event&, std::uint32_t now)>& delivered_;

    std::uint32_t next_timer_ = clock_.now() + kLoopTimerMs;
    std::uint32_t told_ = clock_.now();  // the tick of the last note_time()
    int turns_at_tick_ = 0;  // without an event
    // For the check for a hang: the tick of the last frame, new state or event that reached the program.
    std::uint32_t progress_ = clock_.now();
    std::uint64_t frames_ = 0;
    int state_ = -1;
};

void Turns::note_time(std::uint32_t now) {
    if (now == told_) {
        ++turns_at_tick_;
        return;
    }
    host_.moved(now - told_);
    told_ = now;
    turns_at_tick_ = 1;
}

std::optional<RunResult> Turns::turn() {
    const bool window_gone = host_.drain();
    if (const std::optional<RunResult>& asked = host_.stopped()) return result(asked->outcome, asked->detail);
    const std::uint32_t now = clock_.now();
    if (window_gone) {
        if (!source_.expects_close()) return result(Outcome::kClosed, {});
        delivered_({now, EndEvent{true}, 0}, now + 1);
        return result(Outcome::kEnded, {});
    }
    note_time(now);
    // A call has let more time pass than the run has. What is due at the limit's own tick still comes.
    if (limits_.ms && elapsed(now) > *limits_.ms) return result(Outcome::kLimit, {});
    if (elapsed(now) > kMostRunMs) return result(Outcome::kLimit, "the clock has gone as far as a run can");
    if (turns_at_tick_ > kMostTurnsPerTick) return result(Outcome::kStuck, "the clock stands still");
    if (shell::tick_reached(now, next_timer_)) {
        next_timer_ += ((now - next_timer_) / kLoopTimerMs + 1) * kLoopTimerMs;
        host_.timer();
        return std::nullopt;
    }
    if (host_.sound()) return std::nullopt;
    if (const std::optional<Event> e = source_.take(now)) return hand_over(*e, now);
    if (limit_reached(now)) return result(Outcome::kLimit, {});
    return step(now);
}

std::optional<RunResult> Turns::hand_over(const Event& e, std::uint32_t now) {
    turns_at_tick_ = 0;  // the events of a script are counted by its reader
    delivered_(e, now);
    if (const auto* const end = std::get_if<EndEvent>(&e.what)) {
        if (end->closed) return result(Outcome::kCheckFailed, from_line(e.line) + "the window is still open");
        return result(Outcome::kEnded, {});
    }
    if (const auto* const check = std::get_if<CheckEvent>(&e.what)) {
        const StateView view = host_.view();
        if (!holds(*check, view)) return result(Outcome::kCheckFailed, failed_check(e, *check, view));
        return std::nullopt;
    }
    const std::string why = host_.deliver(e);
    if (!why.empty()) return result(Outcome::kUnanswered, from_line(e.line) + why);
    if (reaches_program(e)) progress_ = clock_.now();
    return std::nullopt;
}

std::optional<RunResult> Turns::step(std::uint32_t now) {
    std::uint32_t wait = kLongestStepMs;
    if (host_.playing()) {
        const std::uint32_t wanted = host_.idle();
        if (host_.stopped()) return std::nullopt;  // the next turn ends the run
        wait = std::min(wait, wanted);
    }
    const StateView view = host_.view();
    if (view.frames != frames_ || view.state != state_) progress_ = clock_.now();
    frames_ = view.frames;
    state_ = view.state;
    if (!source_.input_left() && clock_.now() - progress_ >= limits_.stuck_ms)
        return result(Outcome::kStuck, "state " + std::to_string(view.state) + (view.playing ? "" : ", paused"));
    source_.stepped(view);
    // The step let time pass itself, or the program wants another at once.
    if (clock_.now() != now || wait == 0) return std::nullopt;
    wait = std::min(wait, next_timer_ - now);
    if (limits_.ms) wait = std::min(wait, *limits_.ms - elapsed(now));
    if (const std::optional<std::uint32_t> due = source_.next_due())
        wait = shell::tick_reached(now, *due) ? 0 : std::min(wait, *due - now);
    clock_.advance(wait);
    return std::nullopt;
}

}  // namespace

RunResult run_loop(LoopHost& host, ManualClock& clock, EventSource& source, const LoopLimits& limits,
                   const std::function<void(const Event&, std::uint32_t now)>& delivered) {
    return Turns(host, clock, source, limits, delivered).run();
}

}  // namespace is::debug
