// What a World keeps of a race (src/world/race_state.h): the words before the first race, and the table of the flags
// passed with its bounds. Portable.
#include "world/race_state.h"

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "base/guard.h"
#include "doctest.h"
#include "world/world.h"

using namespace is::world;

TEST_CASE("race state: before the first race") {
    const World w;
    CHECK(w.race.phase == kRaceRuns);  // DGROUP:0x9eb5 is 0 until a race is set up
    CHECK(w.race.started == 0);
    CHECK(w.race.laps == 0);
    CHECK(w.race.centres_unset == 1);
    // The original's four words are 0 until a briefing stores -1; a fifth ship has no tank at any time.
    CHECK(w.race.tank == std::array<std::int16_t, kShipCount>{0, 0, 0, 0, -1, -1, -1, -1});
    CHECK(w.race.passages.empty());
    CHECK(w.race.passage(0, 0, 0) == 0);
}

TEST_CASE("race state: each ship, lap and flag has an entry of its own [BYTES seg4:0x2b10-0x2b38]") {
    RaceState race;
    race.laps = 5;
    race.flags = 8;
    race.make_passages();
    std::uint32_t frame = 0;
    for (int i = 0; i < kShipCount; ++i)
        for (int l = 0; l < race.laps; ++l)
            for (int f = 0; f < race.flags; ++f) race.set_passage(i, l, f, ++frame);
    frame = 0;
    bool kept = true;
    for (int i = 0; i < kShipCount; ++i)
        for (int l = 0; l < race.laps; ++l)
            for (int f = 0; f < race.flags; ++f) kept = kept && race.passage(i, l, f) == ++frame;
    CHECK(kept);
    // Entry (laps·i + l)·flags + f + 1, as the original counts it.
    CHECK(race.passages[(5 * 1 + 2) * 8 + 3 + 1] == race.passage(1, 2, 3));
    race.make_passages();
    CHECK(race.passage(1, 2, 3) == 0);
}

TEST_CASE("race state: a flag outside the table reads 0 and is not stored [DESIGN ADR 0016 decision 2]") {
    RaceState race;
    race.laps = 1;
    race.flags = 8;
    race.make_passages();
    const auto all_zero = [&race] {
        return std::all_of(race.passages.begin(), race.passages.end(), [](std::uint32_t v) { return v == 0; });
    };
    race.set_passage(0, 1, 0, 7);  // a lap too many would be ship 1's entry
    race.set_passage(0, 0, 8, 7);
    race.set_passage(8, 0, 0, 7);
    race.set_passage(-1, 0, 0, 7);
    CHECK(all_zero());
    CHECK(race.passage(0, 1, 0) == 0);
    // An INI that leaves the laps at 0: no entry at all.
    race.laps = 0;
    race.make_passages();
    race.set_passage(0, 0, 0, 7);
    CHECK(all_zero());
    CHECK(race.passage(0, 0, 0) == 0);
}
