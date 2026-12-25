// The port's time (ADR 0018 decisions 1 and 3): the millisecond tick that stands for
// GetCurrentTime and timeGetTime, and the rests in which that time passes. The app owns the one
// clock (src/app/app.h, App::doors) and hands it down. Portable; includes the standard library only.
#pragma once

#include <cstdint>

namespace is {

// How a rest lets its time pass.
enum class Rest : std::uint8_t {
    kMessages,  // until a message waits in the queue or the time is up (the message loop)
    kShow,      // no message wakes it, and the display driver shows the surface meanwhile
    kSleep,     // the thread sleeps
    kSpin,      // nothing at all: the caller looks at the clock again at once
};
// The length of a Rest::kMessages with no due time (Win32's INFINITE).
constexpr std::uint32_t kRestForever = 0xffffffffu;

class Clock {
public:
    virtual ~Clock() = default;
    // The tick, counted from the program's start (ADR 0001 decision 5).
    virtual std::uint32_t now() const = 0;
    // The milliseconds since the machine's start, as GetCurrentTime itself counts them.
    virtual std::uint32_t since_boot() const = 0;
    // One rest of `ms`. It may end early (a message, the timer's grain), never on purpose late.
    virtual void rest(Rest how, std::uint32_t ms) = 0;
};

// Rests until `ms` have passed since the tick `start`. Each rest is `slice` long, or as long as
// what is left when `slice` is 0.
void hold_since(Clock& clock, std::uint32_t start, std::uint32_t ms, Rest how, std::uint32_t slice = 0);
// Rests until the tick `due`, compared signed, so a `due` in the past does not rest.
void hold_until(Clock& clock, std::uint32_t due, Rest how, std::uint32_t slice = 0);

// A performance counter's reading as milliseconds since `start`, truncated; a frequency of 0
// counts as 1.
constexpr std::uint32_t counter_ms(std::int64_t count, std::int64_t start, std::int64_t frequency) {
    const auto ms = static_cast<unsigned long long>(count - start) * 1000ull /
                    static_cast<unsigned long long>(frequency ? frequency : 1);
    return static_cast<std::uint32_t>(ms);
}

// The clock that moves only when it is told to: every rest takes no real time and moves the tick
// by its length (ADR 0018 decision 4).
class ManualClock final : public Clock {
public:
    explicit ManualClock(std::uint32_t start = 0) : tick_(start) {}
    std::uint32_t now() const override { return tick_; }
    std::uint32_t since_boot() const override { return tick_; }
    // A Rest::kMessages of kRestForever has no end to step to: the tick stays, and the loop that
    // owns the clock sees that nothing is due.
    void rest(Rest how, std::uint32_t ms) override {
        if (how == Rest::kMessages && ms == kRestForever) return;
        tick_ += ms;
    }
    void advance(std::uint32_t ms) { tick_ += ms; }

private:
    std::uint32_t tick_ = 0;
};

}  // namespace is
