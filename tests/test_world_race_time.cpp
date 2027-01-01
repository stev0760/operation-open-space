// A race's times as text, seg11:0x4928 (src/world/race_time.h), with the values that race-0002 showed on the screen and
// in the debriefing [ORACLE race-0002]. Portable.
#include "world/race_time.h"

#include "doctest.h"

using is::world::race_time;
using is::world::RaceTimeForm;

TEST_CASE("race time: minutes, seconds and hundredths, 27.8 ms a frame [BYTES seg11:0x4935-0x4af4]") {
    CHECK(race_time(RaceTimeForm::kClock, 2697) == "01:14:97  ");  // the final time of the recorded race
    CHECK(race_time(RaceTimeForm::kClock, 810) == "00:22:51  ");   // the gun's frame, shown as a time after ESC
    CHECK(race_time(RaceTimeForm::kClock, 982 - 423) == "00:15:54  ");  // the best lap after lap 1, and after lap 2
    CHECK(race_time(RaceTimeForm::kClock, 1488 - 982) == "00:14:06  ");
    CHECK(race_time(RaceTimeForm::kClock, 1000) == "00:27:80  ");
    CHECK(race_time(RaceTimeForm::kClock, 36) == "00:01:00  ");  // 1000.8 ms
    CHECK(race_time(RaceTimeForm::kClock, 1) == "00:00:02  ");   // the hundredths are cut
    CHECK(race_time(RaceTimeForm::kClock, 220000) == "101:56:00  ");
}

TEST_CASE("race time: seconds alone, with their word and without") {
    CHECK(race_time(RaceTimeForm::kSecondsWord, 587, "SECONDS") == "16.31 SECONDS");
    CHECK(race_time(RaceTimeForm::kSecondsWord, 3, "SECONDS") == "0.08 SECONDS");
    CHECK(race_time(RaceTimeForm::kSecondsWord, 16, "SECONDS") == "0.44 SECONDS");
    CHECK(race_time(RaceTimeForm::kSeconds, 1000) == "27.80");
    CHECK(race_time(RaceTimeForm::kSeconds, 2697) == "74.97");  // no minutes
}

TEST_CASE("race time: no time gives dashes, and the product wraps in 32 bits") {
    CHECK(race_time(RaceTimeForm::kClock, 0) == "---:---:---  ");
    CHECK(race_time(RaceTimeForm::kSecondsWord, 0, "SECONDS") == "---.---  ");
    CHECK(race_time(RaceTimeForm::kSeconds, 0) == "---.---  ");
    // 278 · 15449945 = 2^32 + 117414: 11741 ms.
    CHECK(race_time(RaceTimeForm::kSeconds, 15449945u) == "11.74");
}
