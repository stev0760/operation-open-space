// The message loop of a debug run (src/debug/run_loop.h), over a program of the test's own.
#include "debug/run_loop.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "debug/script.h"
#include "doctest.h"

using namespace is::debug;

namespace {

// A program with a frame every `frame_ms`. It writes down every call that does something, each with
// the tick it came at.
class FakeProgram final : public LoopHost {
public:
    explicit FakeProgram(is::ManualClock& clock) : clock_(clock), next_frame_(clock.now()) {}

    bool drain() override {
        ++turns;
        if (messages > 0) {
            --messages;
            note("message");
        }
        return window_gone;
    }
    void timer() override { note("timer"); }
    bool sound() override {
        if (!notice_at || static_cast<std::int32_t>(clock_.now() - *notice_at) < 0) return false;
        notice_at.reset();
        ++messages;
        note("notice");
        return true;
    }
    std::string deliver(const Event& e) override {
        note("event " + std::to_string(e.line));
        return on_event ? on_event(e) : std::string();
    }
    std::uint32_t idle() override {
        note("idle");
        if (on_idle) on_idle();
        if (always_at_once) return 0;
        if (no_frames) return is::kRestForever;
        if (static_cast<std::int32_t>(clock_.now() - next_frame_) >= 0) {
            ++frames;
            next_frame_ = clock_.now() + frame_ms;
        }
        return next_frame_ - clock_.now();
    }
    bool playing() const override { return !paused; }
    StateView view() const override {
        StateView v;
        v.tick = clock_.now();
        v.frames = frames;
        v.state = state;
        v.playing = !paused;
        return v;
    }
    const std::optional<RunResult>& stopped() const override { return asked; }
    void moved(std::uint32_t ms) override { passed.push_back(ms); }

    void note(const std::string& what) { calls.push_back(std::to_string(clock_.now()) + " " + what); }

    std::vector<std::string> calls;
    std::vector<std::uint32_t> passed;
    std::function<std::string(const Event&)> on_event;
    std::function<void()> on_idle;
    std::optional<std::uint32_t> notice_at;
    std::optional<RunResult> asked;
    std::uint64_t frames = 0;
    std::uint32_t frame_ms = 20;
    int turns = 0, messages = 0, state = 0;
    bool paused = false, window_gone = false, no_frames = false, always_at_once = false;

private:
    is::ManualClock& clock_;
    std::uint32_t next_frame_ = 0;
};

struct Run {
    explicit Run(std::uint32_t start = 0) : clock(start), program(clock) {}
    RunResult go(std::vector<Event> events) {
        if (limits.start_tick == 0) limits.start_tick = clock.now();
        ScriptSource source(std::move(events));
        return run_loop(program, clock, source, limits, [this](const Event& e, std::uint32_t now) {
            delivered.push_back(std::to_string(now) + "/" + std::to_string(e.line));
        });
    }
    // The calls of a kind, "TICK KIND" each.
    std::vector<std::string> calls_of(const std::string& kind) const {
        std::vector<std::string> some;
        for (const std::string& call : program.calls)
            if (call.find(" " + kind) != std::string::npos) some.push_back(call);
        return some;
    }
    is::ManualClock clock;
    FakeProgram program;
    LoopLimits limits;
    std::vector<std::string> delivered;
};

using Lines = std::vector<std::string>;

Event key_at(std::uint32_t at, int line) { return {at, KeyEvent{0x41, true}, line}; }
Event end_at(std::uint32_t at, int line = 0, bool closed = false) { return {at, EndEvent{closed}, line}; }

}  // namespace

TEST_CASE("debug loop: frames, timer and end come at their ticks and nothing waits") {
    Run r(500);
    r.program.frame_ms = 300;
    const RunResult end = r.go({end_at(500 + 2100, 1)});
    CHECK(end.outcome == Outcome::kEnded);
    CHECK(end.detail.empty());
    CHECK(end.tick == 2600);
    CHECK(end.elapsed == 2100);
    CHECK(end.frames == 7);  // at 0, 300, ... 1800 of the run; the end comes before the one at 2100
    CHECK(r.calls_of("timer") == Lines{"1500 timer", "2500 timer"});
    CHECK(r.delivered == Lines{"2600/1"});
}

TEST_CASE("debug loop: an event reaches the program before the pass that samples its tick") {
    Run r;
    r.program.on_event = [&](const Event&) {
        ++r.program.messages;  // the event posts a message
        return std::string();
    };
    const RunResult end = r.go({key_at(30, 1), key_at(30, 2), end_at(40)});
    CHECK(end.outcome == Outcome::kEnded);
    CHECK(r.program.calls == Lines{"0 idle", "20 idle", "30 event 1", "30 message", "30 event 2", "30 message", "30 idle"});
    CHECK(r.delivered == Lines{"30/1", "30/2", "40/0"});
}

TEST_CASE("debug loop: one turn has the timer, the sound, the event and the pass in this order") {
    Run r;
    r.program.notice_at = 1000;
    const RunResult end = r.go({key_at(1000, 1), end_at(1010)});
    CHECK(end.outcome == Outcome::kEnded);
    Lines last(r.program.calls.end() - 5, r.program.calls.end());
    CHECK(last == Lines{"1000 timer", "1000 notice", "1000 message", "1000 event 1", "1000 idle"});
}

TEST_CASE("debug loop: a paused program gets no pass, and the clock goes on") {
    Run r;
    r.program.on_event = [&](const Event& e) {
        r.program.paused = e.line == 1;
        return std::string();
    };
    r.program.notice_at = 1500;
    const RunResult end = r.go({key_at(100, 1), key_at(2100, 2), end_at(2110)});
    CHECK(end.outcome == Outcome::kEnded);
    for (const std::string& call : r.calls_of("idle")) {
        const int tick = std::stoi(call);
        CHECK((tick < 100 || tick >= 2100));
    }
    CHECK(r.calls_of("timer") == Lines{"1000 timer", "2000 timer"});
    CHECK(r.calls_of("notice") == Lines{"1500 notice"});
    for (const std::uint32_t ms : r.program.passed) CHECK(ms <= kLongestStepMs);
}

TEST_CASE("debug loop: a hold inside a pass moves the clock, and what fell due comes after it, once") {
    Run r;
    bool held = false;
    r.program.on_idle = [&] {
        if (held || r.clock.now() < 500) return;
        held = true;
        hold_since(r.clock, r.clock.now(), 3300, is::Rest::kShow, 10);
    };
    const RunResult end = r.go({key_at(600, 1), key_at(700, 2), end_at(5100)});
    CHECK(end.outcome == Outcome::kEnded);
    // The timer comes once for the hold and keeps its phase.
    CHECK(r.calls_of("timer") == Lines{"3800 timer", "4000 timer", "5000 timer"});
    CHECK(r.calls_of("event") == Lines{"3800 event 1", "3800 event 2"});
    std::uint32_t total = 0, longest = 0;
    for (const std::uint32_t ms : r.program.passed) {
        total += ms;
        if (ms > longest) longest = ms;
    }
    CHECK(total == end.elapsed);  // a watched run sees all of the time
    CHECK(longest == 3300);
}

TEST_CASE("debug loop: checks compare the program's values") {
    const auto outcome = [](ValueName value, Compare compare, std::int64_t number) {
        Run r;
        r.program.state = 3;
        const RunResult end = r.go({{50, CheckEvent{value, compare, number}, 7}, end_at(60)});
        return std::pair(end.outcome, end.detail);
    };
    using Pair = std::pair<Outcome, std::string>;
    CHECK(outcome(ValueName::kState, Compare::kEqual, 3) == Pair(Outcome::kEnded, ""));
    CHECK(outcome(ValueName::kState, Compare::kEqual, 1) == Pair(Outcome::kCheckFailed, "line 7: state is 3, not 1"));
    CHECK(outcome(ValueName::kState, Compare::kBelow, 3) ==
          Pair(Outcome::kCheckFailed, "line 7: state is 3, not below 3"));
    CHECK(outcome(ValueName::kFrames, Compare::kAbove, 9) ==
          Pair(Outcome::kCheckFailed, "line 7: frames is 3, not above 9"));
}

TEST_CASE("debug loop: an end that expects the window closed") {
    Run open;
    const RunResult still_open = open.go({key_at(10, 1), end_at(20, 2, true)});
    CHECK(still_open.outcome == Outcome::kCheckFailed);
    CHECK(still_open.detail == "line 2: the window is still open");

    Run closes;
    closes.program.on_event = [&](const Event&) {
        closes.program.window_gone = true;
        return std::string();
    };
    const RunResult closed = closes.go({key_at(10, 1), end_at(500, 2, true)});
    CHECK(closed.outcome == Outcome::kEnded);
    CHECK(closed.tick == 10);
    CHECK(closes.delivered == Lines{"10/1", "11/0"});  // the record's end stands one tick later
}

TEST_CASE("debug loop: a window that goes before the script's end") {
    Run r;
    r.program.on_event = [&](const Event&) {
        r.program.window_gone = true;
        return std::string();
    };
    const RunResult end = r.go({key_at(10, 1), key_at(20, 2), end_at(500, 3, true)});
    CHECK(end.outcome == Outcome::kClosed);
    CHECK(end.tick == 10);
    CHECK(r.delivered == Lines{"10/1"});
}

TEST_CASE("debug loop: an event that cannot be delivered ends the run") {
    Run r;
    r.program.on_event = [](const Event&) { return std::string("the Navigation window is not open"); };
    const RunResult end = r.go({key_at(10, 4), end_at(500)});
    CHECK(end.outcome == Outcome::kUnanswered);
    CHECK(end.detail == "line 4: the Navigation window is not open");
    CHECK(end.tick == 10);
}

TEST_CASE("debug loop: an end asked for inside a call wins over the window's going") {
    Run r;
    r.program.on_idle = [&] {
        if (r.clock.now() < 40) return;
        RunResult asked;
        asked.outcome = Outcome::kUnanswered;
        asked.detail = "dialog 244";
        r.program.asked = asked;
        r.program.window_gone = true;
    };
    const RunResult end = r.go({end_at(500, 1, true)});
    CHECK(end.outcome == Outcome::kUnanswered);
    CHECK(end.detail == "dialog 244");
    CHECK(end.tick == 40);
    CHECK(end.frames == 3);
}

TEST_CASE("debug loop: the limits of time and frames") {
    Run time;
    time.limits.ms = 95;
    const RunResult by_time = time.go({key_at(95, 1), end_at(500)});
    CHECK(by_time.outcome == Outcome::kLimit);
    CHECK(by_time.elapsed == 95);
    CHECK(time.calls_of("event").size() == 1);  // what is due at the limit's tick still comes

    Run frames;
    frames.limits.frames = 4;
    const RunResult by_frames = frames.go({end_at(500)});
    CHECK(by_frames.outcome == Outcome::kLimit);
    CHECK(by_frames.frames == 4);
}

TEST_CASE("debug loop: the run's time counts from the script's start tick, not from the loop's") {
    Run r(3000);  // the start-up has taken 2000 ms
    r.limits.start_tick = 1000;
    r.limits.ms = 5000;
    const RunResult end = r.go({end_at(100'000)});
    CHECK(end.outcome == Outcome::kLimit);
    CHECK(end.tick == 6000);
    CHECK(end.elapsed == 5000);
}

TEST_CASE("debug loop: a call that takes more time than the run has ends it, whatever is due") {
    for (const std::uint32_t takes : {5000u, 5001u}) {
        CAPTURE(takes);
        Run r;
        r.limits.ms = 5000;
        r.program.on_event = [&](const Event&) {
            if (r.clock.now() == 0) r.clock.advance(takes);
            return std::string();
        };
        const RunResult end = r.go({key_at(0, 1), key_at(1000, 2), end_at(2000, 3)});
        // At the limit's own tick what is due still comes.
        CHECK(end.outcome == (takes == 5000 ? Outcome::kEnded : Outcome::kLimit));
        CHECK(end.elapsed == takes);
        CHECK(r.calls_of("event").size() == (takes == 5000 ? 2u : 1u));
    }
}

TEST_CASE("debug loop: a run ends before its ticks no longer compare") {
    Run r(1);
    r.program.on_event = [&](const Event&) {
        r.clock.advance(3'600'000);
        return std::string();
    };
    std::vector<Event> events;
    for (int line = 1; line <= 700; ++line) events.push_back(key_at(1, line));
    events.push_back(end_at(2));
    const RunResult end = r.go(std::move(events));
    CHECK(end.outcome == Outcome::kLimit);
    CHECK(end.detail == "the clock has gone as far as a run can");
    CHECK(end.elapsed == 597u * 3'600'000u);  // the first hour past 2^31 ms
}

TEST_CASE("debug loop: nothing happens and no input is left") {
    Run waits;
    waits.program.no_frames = true;
    waits.program.state = 2;
    waits.limits.stuck_ms = 5000;
    const RunResult stuck = waits.go({key_at(1000, 1), end_at(100'000)});
    CHECK(stuck.outcome == Outcome::kStuck);
    CHECK(stuck.detail == "state 2");
    CHECK(stuck.elapsed == 6000);

    Run paused;
    paused.program.paused = true;
    paused.limits.stuck_ms = 5000;
    CHECK(paused.go({end_at(100'000)}).detail == "state 0, paused");

    // Input that is still to come keeps the run going: a check does not.
    Run later;
    later.program.no_frames = true;
    later.limits.stuck_ms = 5000;
    CHECK(later.go({key_at(20'000, 1), end_at(21'000)}).outcome == Outcome::kEnded);
    Run check;
    check.program.no_frames = true;
    check.limits.stuck_ms = 5000;
    CHECK(check.go({{20'000, CheckEvent{ValueName::kState, Compare::kEqual, 0}, 1}, end_at(21'000)}).outcome ==
          Outcome::kStuck);
    // Nor are a note and a driver's line a sign of life.
    Run notes;
    notes.program.no_frames = true;
    notes.limits.stuck_ms = 5000;
    const RunResult silent = notes.go({{3000, NoteEvent{"x"}, 1}, {4000, DriverEvent{}, 2}, end_at(21'000)});
    CHECK(silent.outcome == Outcome::kStuck);
    CHECK(silent.elapsed == 5000);
    CHECK(notes.delivered == Lines{"3000/1", "4000/2"});
}

TEST_CASE("debug loop: a script without an end line cannot call a game that stands still a good end") {
    for (const char* const last : {"+0 focus away", "+0 tap a for 60000", "+0 answer box manual after 90000 with ok"}) {
        CAPTURE(last);
        const ScriptResult read = parse_script(std::string("open-space script 1\n+1000 start\n") + last + "\n");
        REQUIRE(read.script);
        Run r;
        r.program.on_event = [&](const Event& e) {
            r.program.paused = true;
            // The game asks at once, and the answer takes its time.
            if (std::holds_alternative<StartEvent>(e.what) && !read.script->answers.empty())
                r.clock.advance(read.script->answers.front().takes);
            return std::string();
        };
        const RunResult end = r.go(read.script->events);
        CHECK(end.outcome == Outcome::kStuck);
        CHECK(end.detail == "state 0, paused");
    }
}

TEST_CASE("debug loop: any number of events may stand at one tick") {
    Run r;
    std::vector<Event> events(static_cast<std::size_t>(kMostTurnsPerTick) + 50'000, key_at(10, 1));
    const std::size_t sent = events.size();
    events.push_back(end_at(20));
    const RunResult end = r.go(std::move(events));
    CHECK(end.outcome == Outcome::kEnded);
    CHECK(r.calls_of("event").size() == sent);
}

TEST_CASE("debug loop: a program that lets no time pass") {
    Run r;
    r.program.always_at_once = true;
    const RunResult end = r.go({end_at(500)});
    CHECK(end.outcome == Outcome::kStuck);
    CHECK(end.detail == "the clock stands still");
    CHECK(r.program.turns == kMostTurnsPerTick + 1);
}

TEST_CASE("debug loop: the ticks go on across the wrap of the clock") {
    constexpr std::uint32_t kStart = 0xffffff00u;
    Run r(kStart);
    r.program.frame_ms = 100;
    r.limits.ms = 3000;
    const RunResult end = r.go({key_at(kStart + 200, 1), key_at(kStart + 1500, 2), end_at(kStart + 2500, 3)});
    CHECK(end.outcome == Outcome::kEnded);
    CHECK(end.elapsed == 2500);
    CHECK(end.frames == 25);
    CHECK(r.calls_of("timer").size() == 2);
    CHECK(r.calls_of("event") == Lines{std::to_string(kStart + 200) + " event 1", "1244 event 2"});
}
