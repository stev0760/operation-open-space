// The race record files (src/formats/race_records.h): the layout of docs/re/formats.md "Race records", the files of the
// recorded races read and written back byte for byte, and the rule by which a time takes another's place.
#include "doctest.h"

#include <cstdint>
#include <string>
#include <vector>

#include "formats/race_records.h"
#include "race_recording.h"
#include "world_from_dump.h"

using namespace is;
using namespace is::fmt;

TEST_CASE("race records: a record's fields at the original's offsets") {
    RaceRecord r("SKY TALON");
    CHECK(r.ship() == "SKY TALON");
    CHECK(r.holder(kRaceFiveLaps).empty());
    r.set_best(kRaceTenLaps, kRaceSlotAny, 0x1234, "----");
    r.set_best(kRaceFiveLaps, kRaceSlotPlayer, 0xfa00, "PILOT");
    const auto& b = r.bytes();
    CHECK(b[0] == 'S');
    CHECK(b[9] == 0);
    CHECK(b[0x14 + 10] == 'P');  // the holder of category 1
    CHECK(b[0x14 + 20] == '-');  // of category 2
    CHECK(b[0x32 + 4] == 0x00);  // category 1, slot 0, low byte first
    CHECK(b[0x32 + 5] == 0xfa);
    CHECK(b[0x32 + 10] == 0x34);  // category 2, slot 1
    CHECK(b[0x32 + 11] == 0x12);
    CHECK(r.best(kRaceTenLaps, kRaceSlotAny) == 0x1234);
    CHECK(r.best(kRaceTenLaps, kRaceSlotPlayer) == 0);
    CHECK(r.best(kRaceBestLap, kRaceSlotAny) == 0);
    CHECK(r.holder(kRaceFiveLaps) == "PILOT");
}

TEST_CASE("race records: a lower time takes the place, a time of 0 never, the same not [BYTES seg6:0x8d5f-0x8d8a]") {
    RaceRecord r("VIPER");
    CHECK_FALSE(r.improves(kRaceBestLap, kRaceSlotAny, 0));
    CHECK(r.improves(kRaceBestLap, kRaceSlotAny, 64000));
    r.set_best(kRaceBestLap, kRaceSlotAny, 444, "----");
    CHECK(r.improves(kRaceBestLap, kRaceSlotAny, 443));
    CHECK_FALSE(r.improves(kRaceBestLap, kRaceSlotAny, 444));
    CHECK_FALSE(r.improves(kRaceBestLap, kRaceSlotAny, 445));
    CHECK(r.improves(kRaceBestLap, kRaceSlotPlayer, 9999));  // the slots are apart
    r.set_best(kRaceBestLap, kRaceSlotAny, 40000, "----");
    CHECK(r.improves(kRaceBestLap, kRaceSlotAny, 39999));  // unsigned
}

TEST_CASE("race records: a name longer than its field is cut [DESIGN ADR 0016 decision 2]") {
    RaceRecord r("A SHIP OF MORE THAN NINETEEN");
    CHECK(r.ship() == "A SHIP OF MORE THAN");
    r.set_best(kRaceBestLap, kRaceSlotPlayer, 500, "TWELVE CHARS");
    CHECK(r.holder(kRaceBestLap) == "TWELVE CH");
    CHECK(r.holder(kRaceFiveLaps).empty());  // the next holder is untouched
    std::vector<RaceRecord> table{r};
    CHECK(race_record_of(table, "A SHIP OF MORE THAN NINETEEN") == 0);  // and the ship finds its record again
}

TEST_CASE("race records: no category and no slot outside the record") {
    RaceRecord r("VIPER");
    const auto before = r.bytes();
    r.set_best(3, 0, 1, "X");
    r.set_best(0, 2, 1, "X");
    r.set_best(-1, 0, 1, "X");
    CHECK(r.bytes() == before);
    CHECK(r.best(3, 0) == 0);
    CHECK(r.holder(-1).empty());
    CHECK_FALSE(r.improves(3, 0, 5));
}

TEST_CASE("race records: a ship's record is found by its whole name, or added at the end") {
    std::vector<RaceRecord> table;
    CHECK(race_record_of(table, "SKY TALON") == 0);
    CHECK(race_record_of(table, "VIPER") == 1);
    CHECK(race_record_of(table, "SKY TALON") == 0);
    CHECK(race_record_of(table, "Viper") == 2);
    CHECK(table.size() == 3);
}

TEST_CASE("race records: a file of any length gives whole records") {
    CHECK(read_race_records({}).empty());
    CHECK(read_race_records(std::vector<std::uint8_t>(65)).empty());
    CHECK(read_race_records(std::vector<std::uint8_t>(3 * 66 + 10)).size() == 3);
    CHECK(read_race_records(std::vector<std::uint8_t>(60000)).size() == kRaceRecordsMost);
}

TEST_CASE("race records: the original's files read and written back are the same bytes [ORACLE race-0002]") {
    int files = 0;
    for (const char* const name : {"parked/LAZYLOOP-before.rac", "parked/LAZYLOOP-after.rac", "keys5/LAZYLOOP-after.rac",
                                   "placed5/LAZYLOOP-after.rac", "gp5/GRANDPRI-before.rac", "gp5/GRANDPRI-after.rac"}) {
        const std::vector<std::uint8_t> file = test::file_bytes(test::race_run(name));
        if (file.empty()) continue;
        ++files;
        CAPTURE(name);
        CHECK((write_race_records(read_race_records(file)) == file));
    }
    if (files == 0) {
        MESSAGE("skipped: work/oracle/race-0002 not available");
        return;
    }
    const auto before = read_race_records(test::file_bytes(test::race_run("parked/LAZYLOOP-before.rac")));
    REQUIRE(before.size() == 2);
    CHECK(before[0].ship() == "SKY TALON");
    CHECK(before[0].best(kRaceBestLap, kRaceSlotAny) == 444);
    CHECK(before[0].best(kRaceFiveLaps, kRaceSlotAny) == 2328);
    CHECK(before[0].best(kRaceFiveLaps, kRaceSlotPlayer) == 0);
    CHECK(before[0].holder(kRaceFiveLaps) == "----");
    CHECK(before[1].ship() == "VIPER");
    CHECK(before[1].best(kRaceBestLap, kRaceSlotAny) == 395);
    CHECK(before[1].best(kRaceFiveLaps, kRaceSlotAny) == 2117);
}
