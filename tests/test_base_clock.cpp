// The clock and its rests (src/base/clock.h) on the manual clock: what each rest moves, where the
// two holds end, and the arithmetic of the performance counter.
#include "base/clock.h"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "doctest.h"

using is::Clock;
using is::counter_ms;
using is::hold_since;
using is::hold_until;
using is::kRestForever;
using is::ManualClock;
using is::Rest;

namespace {

struct RestCall {
    Rest how = Rest::kSpin;
    std::uint32_t ms = 0;
    bool operator==(const RestCall& o) const { return how == o.how && ms == o.ms; }
};

// A clock that gives a list of readings and keeps the rests asked of it: the system's clock as a
// hold meets it, whose rests end early or late.
class ScriptedClock final : public Clock {
public:
    explicit ScriptedClock(std::vector<std::uint32_t> readings) : readings_(std::move(readings)) {}
    std::uint32_t now() const override {
        REQUIRE(reads < readings_.size());
        return readings_[reads++];
    }
    std::uint32_t since_boot() const override { return now(); }
    void rest(Rest how, std::uint32_t ms) override { rests.push_back({how, ms}); }

    mutable std::size_t reads = 0;
    std::vector<RestCall> rests;

private:
    std::vector<std::uint32_t> readings_;
};

}  // namespace

TEST_CASE("base clock: the manual clock stands still until it is told to move") {
    ManualClock c(100);
    CHECK(c.now() == 100);
    CHECK(c.now() == 100);
    CHECK(c.since_boot() == 100);
    c.advance(7);
    CHECK(c.now() == 107);
    CHECK(c.since_boot() == 107);
    CHECK(ManualClock().now() == 0);
}

TEST_CASE("base clock: each rest moves the manual clock by its length") {
    ManualClock c;
    std::uint32_t want = 0;
    for (const Rest how : {Rest::kMessages, Rest::kShow, Rest::kSleep, Rest::kSpin}) {
        c.rest(how, 25);
        want += 25;
        CHECK(c.now() == want);
        c.rest(how, 0);
        CHECK(c.now() == want);
    }
    c.rest(Rest::kMessages, kRestForever);  // no due time: nothing to step to
    CHECK(c.now() == want);
}

TEST_CASE("base clock: the manual clock across the wrap, and the longest rest") {
    ManualClock c(0xfffffffeu);
    c.advance(5);
    CHECK(c.now() == 3);
    c.rest(Rest::kSleep, 10);
    CHECK(c.now() == 13);
    CHECK(c.since_boot() == 13);
    // Only a Rest::kMessages has no end; for the others 0xffffffff is a length like any other.
    for (const Rest how : {Rest::kShow, Rest::kSleep, Rest::kSpin}) {
        ManualClock longest(100);
        longest.rest(how, kRestForever);
        CHECK(longest.now() == 99);
        CHECK(longest.since_boot() == 99);
    }
}

TEST_CASE("base clock: hold_since ends when the time has passed") {
    for (const std::uint32_t slice : {0u, 1u, 10u}) {
        CAPTURE(slice);
        ManualClock c(1000);
        hold_since(c, 1000, 45, Rest::kShow, slice);
        CHECK(c.now() == (slice == 10 ? 1050u : 1045u));  // the fifth slice of 10 overshoots
        hold_since(c, 1000, 45, Rest::kShow, slice);      // passed: no rest
        CHECK(c.now() == (slice == 10 ? 1050u : 1045u));
        hold_since(c, c.now(), 0, Rest::kShow, slice);
        CHECK(c.now() == (slice == 10 ? 1050u : 1045u));
    }
}

TEST_CASE("base clock: hold_until ends at the due tick") {
    for (const std::uint32_t slice : {0u, 1u, 10u}) {
        CAPTURE(slice);
        ManualClock c(1000);
        hold_until(c, 1045, Rest::kSleep, slice);
        const std::uint32_t end = slice == 10 ? 1050 : 1045;
        CHECK(c.now() == end);
        hold_until(c, 1045, Rest::kSleep, slice);
        hold_until(c, 3, Rest::kSleep, slice);  // a due tick long past does not rest
        CHECK(c.now() == end);
    }
}

TEST_CASE("base clock: the holds work across the 32-bit wrap") {
    for (const std::uint32_t slice : {0u, 1u, 10u}) {
        CAPTURE(slice);
        ManualClock a(0xfffffff0u);
        hold_since(a, 0xfffffff0u, 40, Rest::kShow, slice);
        CHECK(a.now() == 24);
        ManualClock b(0xfffffff0u);
        hold_until(b, 24, Rest::kShow, slice);
        CHECK(b.now() == 24);
        ManualClock past(5);
        hold_until(past, 0xfffffff0u, Rest::kShow, slice);  // due before the wrap: past
        CHECK(past.now() == 5);
    }
}

TEST_CASE("base clock: a hold reads the clock once before each rest and once at its end") {
    // Rests that end early (0 and 3 ms gone) and one that ends late.
    ScriptedClock left({100, 100, 103, 151});
    hold_since(left, 100, 50, Rest::kShow);
    CHECK(left.rests == std::vector<RestCall>{{Rest::kShow, 50}, {Rest::kShow, 50}, {Rest::kShow, 47}});
    CHECK(left.reads == 4);

    ScriptedClock sliced({100, 109, 150});
    hold_since(sliced, 100, 50, Rest::kShow, 10);
    CHECK(sliced.rests == std::vector<RestCall>{{Rest::kShow, 10}, {Rest::kShow, 10}});
    CHECK(sliced.reads == 3);

    ScriptedClock until({100, 103, 150});
    hold_until(until, 150, Rest::kShow);
    CHECK(until.rests == std::vector<RestCall>{{Rest::kShow, 50}, {Rest::kShow, 47}});
    CHECK(until.reads == 3);

    ScriptedClock sleeps({149, 151});
    hold_until(sleeps, 150, Rest::kSleep, 1);
    CHECK(sleeps.rests == std::vector<RestCall>{{Rest::kSleep, 1}});
    CHECK(sleeps.reads == 2);
}

TEST_CASE("base clock: the performance counter in milliseconds") {
    CHECK(counter_ms(1000, 1000, 10000000) == 0);
    CHECK(counter_ms(10009999, 0, 10000000) == 1000);  // truncated
    CHECK(counter_ms(10010000, 0, 10000000) == 1001);
    CHECK(counter_ms(2999, 1000, 1000000) == 1);
    CHECK(counter_ms(7, 0, 0) == 7000);  // a frequency of 0 counts as 1
    // 2^32 ms and 5 more: the tick wraps.
    CHECK(counter_ms(4294967301LL * 10000, 0, 10000000) == 5);
}
