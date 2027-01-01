// The posting of a race's times (src/world/race_post.h): who posts what, by the listing of seg9:0x2872-0x29c5 and
// seg9:0x75a0-0x7698, and the record files of the recorded races before and after them.
#include "doctest.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "formats/race_records.h"
#include "race_recording.h"
#include "world/race_post.h"
#include "world/setup.h"
#include "world/world.h"
#include "world_from_dump.h"

using namespace is;
using namespace is::world;

namespace {

void name_pilot(World& w, const std::string& name) {
    w.roster[0].name = {};
    for (std::size_t k = 0; k < name.size() && k + 1 < w.roster[0].name.size(); ++k) w.roster[0].name[k] = name[k];
}

// The files of a run, in memory.
struct Files {
    std::map<std::string, std::vector<std::uint8_t>> bytes;
    int reads = 0, writes = 0;
    RaceRecordFiles files() {
        RaceRecordFiles f;
        f.read = [this](const std::string& course) -> std::optional<std::vector<std::uint8_t>> {
            ++reads;
            const auto it = bytes.find(course);
            return it == bytes.end() ? std::nullopt : std::optional(it->second);
        };
        f.write = [this](const std::string& course, const std::vector<std::uint8_t>& file) {
            ++writes;
            bytes[course] = file;
            return true;
        };
        return f;
    }
    std::vector<fmt::RaceRecord> table(const std::string& course) { return fmt::read_race_records(bytes[course]); }
};

// Two ships that have flown a race of `laps` laps: the player in 2697 frames with a best lap of 506, the other in 2564
// with one of 453.
struct FlownRace {
    World w;
    explicit FlownRace(int laps) {
        w.kind = kRaceWave;
        w.wave = 1;
        w.player = 0;
        w.player_game = 1;
        w.last_ship = 1;
        w.handover.race = 2;  // Lazy Loop, two ships
        w.pools.resize(kPoolShips, 4);
        w.pools.set_in_use(kPoolShips, 2);
        w.design_names[0] = "SKY TALON";
        w.design_names[1] = "EXCALIBUR";
        w.roster.resize(2);
        for (int i = 0; i < 2; ++i) {
            w.ship(i).design_index = static_cast<std::int16_t>(i);
            w.ship(i).roster_index = static_cast<std::int16_t>(i);
            w.ship_object(i).race_status = kFinished;
        }
        name_pilot(w, "PILOT");
        w.race.laps = static_cast<std::int16_t>(laps);
        w.race.start = {2697, 2564};
        w.race.timed = {true, true};
        w.race.best_lap = {506, 453};
    }
};

using Times = std::array<std::array<int, 2>, 3>;  // [category][slot]
Times times(const fmt::RaceRecord& r) {
    Times t{};
    for (int c = 0; c < 3; ++c)
        for (int s = 0; s < 2; ++s) t[static_cast<std::size_t>(c)][static_cast<std::size_t>(s)] = r.best(c, s);
    return t;
}

}  // namespace

TEST_CASE("race posting: five laps, the player in both slots and the computer's ship in one") {
    FlownRace race(5);
    Files disk;
    const RacePosting p = post_race(race.w, disk.files());
    CHECK(p.category == fmt::kRaceFiveLaps);
    const auto t = disk.table("LAZYLOOP");
    REQUIRE(t.size() == 2);
    CHECK(t[0].ship() == "SKY TALON");
    CHECK((times(t[0]) == Times{{{506, 506}, {2697, 2697}, {0, 0}}}));
    CHECK(t[0].holder(fmt::kRaceFiveLaps) == "PILOT");
    CHECK(t[0].holder(fmt::kRaceBestLap) == "PILOT");
    CHECK(t[1].ship() == "EXCALIBUR");
    CHECK((times(t[1]) == Times{{{0, 453}, {0, 2564}, {0, 0}}}));
    CHECK(t[1].holder(fmt::kRaceFiveLaps) == "----");
    // The best times before the race, none, and after it.
    CHECK(p.before.race == std::array<std::uint16_t, 2>{0, 0});
    CHECK(p.after.race == std::array<std::uint16_t, 2>{2697, 2564});
    CHECK(p.after.lap == std::array<std::uint16_t, 2>{506, 453});
    CHECK(p.after.ship_race == std::array<std::uint16_t, 2>{2697, 2697});
    CHECK(p.after.ship_lap == std::array<std::uint16_t, 2>{506, 506});
}

TEST_CASE("race posting: one lap posts the best lap alone, ten laps in their own category") {
    FlownRace one(1);
    Files disk;
    const RacePosting p = post_race(one.w, disk.files());
    CHECK(p.category == 0);
    CHECK((times(disk.table("LAZYLOOP")[0]) == Times{{{506, 506}, {0, 0}, {0, 0}}}));
    CHECK(p.after.race == std::array<std::uint16_t, 2>{0, 0});
    // Nor does the frame of the gun get among the best laps.
    FlownRace stopped(1);
    stopped.w.ship_object(0).race_status = kRaceStopped;
    stopped.w.race.start[0] = 423;
    stopped.w.race.timed[0] = false;
    Files untimed;
    post_race(stopped.w, untimed.files());
    CHECK((times(untimed.table("LAZYLOOP")[0]) == Times{{{506, 506}, {0, 0}, {0, 0}}}));
    FlownRace ten(10);
    Files other;
    CHECK(post_race(ten.w, other.files()).category == 2);
    CHECK((times(other.table("LAZYLOOP")[0]) == Times{{{506, 506}, {0, 0}, {2697, 2697}}}));
}

TEST_CASE("race posting: a length without a record counts as one lap [DESIGN ADR 0016 decision 1]") {
    for (const int laps : {0, 3, 11}) {
        FlownRace race(laps);
        Files disk;
        CHECK(post_race(race.w, disk.files()).category == 0);
        CHECK((times(disk.table("LAZYLOOP")[0]) == Times{{{506, 506}, {0, 0}, {0, 0}}}));
    }
}

TEST_CASE("race posting: a ship that was stopped short of its finish posts its best lap and no time for the race [DESIGN ADR 0019 decision 1]") {
    // The player has left the race behind his first lap; the computer's ship still races. In the original the frame of the
    // gun, 810, is his time and the course's record [BYTES seg9:0x75b5-0x75ea seg9:0x28d9-0x290d].
    for (const int laps : {5, 10}) {
        CAPTURE(laps);
        FlownRace race(laps);
        race.w.ship_object(0).race_status = kRaceStopped;
        race.w.race.start[0] = 810;
        race.w.race.timed[0] = false;
        race.w.ship_object(1).race_status = kRacing;
        Files disk;
        const RacePosting p = post_race(race.w, disk.files());
        const auto t = disk.table("LAZYLOOP");
        REQUIRE(t.size() == 1);  // the computer's ship has no record
        CHECK((times(t[0]) == Times{{{506, 506}, {0, 0}, {0, 0}}}));
        CHECK(p.after.race == std::array<std::uint16_t, 2>{0, 0});
        CHECK(p.after.lap == std::array<std::uint16_t, 2>{506, 506});
        // The wave's end without a debriefing posts by the same rule.
        Files at_end;
        RaceRecordFiles f = at_end.files();
        f.quick_intro = true;
        post_race_at_wave_end(race.w, f);
        CHECK(at_end.bytes == disk.bytes);
    }
    // A true record stands, and a ship without a lap still gets its place in the file.
    FlownRace race(5);
    Files disk;
    post_race(race.w, disk.files());
    race.w.ship_object(0).race_status = race.w.ship_object(1).race_status = kRaceStopped;
    race.w.race.start = {810, 810};
    race.w.race.timed.fill(false);
    race.w.race.best_lap.fill(0);
    race.w.design_names[1] = "MIG 29";
    post_race(race.w, disk.files());
    const auto t = disk.table("LAZYLOOP");
    REQUIRE(t.size() == 3);
    CHECK((times(t[0]) == Times{{{506, 506}, {2697, 2697}, {0, 0}}}));
    CHECK((times(t[1]) == Times{{{0, 453}, {0, 2564}, {0, 0}}}));
    CHECK((times(t[2]) == Times{}));
}

TEST_CASE("race posting: a ship that Esc stopped behind its finish posts its time [BYTES seg11:0x6bfe-0x6c31 seg9:0x75b5-0x75ea]") {
    FlownRace race(5);
    race.w.ship_object(0).race_status = race.w.ship_object(1).race_status = kRaceStopped;
    Files disk;
    post_race(race.w, disk.files());
    const auto t = disk.table("LAZYLOOP");
    REQUIRE(t.size() == 2);
    CHECK((times(t[0]) == Times{{{506, 506}, {2697, 2697}, {0, 0}}}));
    CHECK((times(t[1]) == Times{{{0, 453}, {0, 2564}, {0, 0}}}));
}

TEST_CASE("race posting: a time above 64000 frames is cut to it") {
    FlownRace race(5);
    race.w.race.start[0] = 70000;
    race.w.race.best_lap[0] = 0x12345;
    Files disk;
    post_race(race.w, disk.files());
    CHECK((times(disk.table("LAZYLOOP")[0]) == Times{{{64000, 64000}, {64000, 64000}, {0, 0}}}));
}

TEST_CASE("race posting: in the demo the first ship is a computer's") {
    FlownRace race(5);
    race.w.player_game = 0;
    Files disk;
    post_race(race.w, disk.files());
    const auto t = disk.table("LAZYLOOP");
    CHECK((times(t[0]) == Times{{{0, 506}, {0, 2697}, {0, 0}}}));
    CHECK(t[0].holder(fmt::kRaceFiveLaps) == "----");
}

TEST_CASE("race posting: the debriefing leaves out a ship that came later, the wave's end does not") {
    FlownRace race(5);
    race.w.last_ship = 2;  // an Interceptor after the two racers
    race.w.pools.set_in_use(kPoolShips, 3);
    race.w.design_names[2] = "INTERCEPTOR";
    race.w.ship(2).design_index = 2;
    race.w.ship_object(2).race_status = kRaceStopped;
    race.w.race.start[2] = 1900;  // an older race's, in which ship 2 did not finish
    Files disk;
    post_race(race.w, disk.files());
    CHECK(disk.table("LAZYLOOP").size() == 2);
    Files at_end;
    RaceRecordFiles f = at_end.files();
    f.quick_intro = true;
    post_race_at_wave_end(race.w, f);
    REQUIRE(at_end.table("LAZYLOOP").size() == 3);
    CHECK((times(at_end.table("LAZYLOOP")[2]) == Times{}));
}

TEST_CASE("race posting at the wave's end: a race of a played wave, with QuickIntro or in the demo [BYTES seg9:0x2872-0x2890]") {
    const auto posts = [](bool quick, int player_game, int kind, int wave) {
        FlownRace race(5);
        race.w.player_game = static_cast<std::int16_t>(player_game);
        race.w.kind = static_cast<std::int16_t>(kind);
        race.w.wave = static_cast<std::int16_t>(wave);
        Files disk;
        RaceRecordFiles f = disk.files();
        f.quick_intro = quick;
        post_race_at_wave_end(race.w, f);
        CHECK(disk.reads == disk.writes);
        return disk.writes == 1;
    };
    CHECK(posts(true, 1, 6, 1));
    CHECK(posts(false, 0, 6, 1));
    CHECK_FALSE(posts(false, 1, 6, 1));
    CHECK_FALSE(posts(true, 1, 3, 1));
    CHECK_FALSE(posts(true, 1, 6, 0));
}

TEST_CASE("race posting: each course has its file") {
    for (const auto& [course, name] : std::map<int, std::string>{{0, "LAZYLOOP"}, {1, "SDISPEED"}, {2, "GRANDPRI"}}) {
        FlownRace race(5);
        race.w.race.course = static_cast<std::int16_t>(course);
        Files disk;
        post_race(race.w, disk.files());
        CHECK(disk.bytes.count(name) == 1);
    }
}

TEST_CASE("race posting: another directory's records come along until the port has its own of the course, and are never written [DESIGN ADR 0004 decision 5]") {
    FlownRace race(5);
    Files own, games;
    fmt::RaceRecord old("MIG 29");
    old.set_best(fmt::kRaceBestLap, fmt::kRaceSlotAny, 400, "SOMEBODY");
    games.bytes["LAZYLOOP"] = fmt::write_race_records({old});
    const std::vector<std::uint8_t> before = games.bytes["LAZYLOOP"];
    RaceRecordFiles f = own.files();
    f.read = first_found(own.files().read, games.files().read);
    CHECK(post_race(race.w, f).before.lap[fmt::kRaceSlotAny] == 400);
    CHECK(own.table("LAZYLOOP").size() == 3);  // the old one and the race's two
    CHECK(games.bytes["LAZYLOOP"] == before);
    CHECK(games.writes == 0);
    CHECK(games.reads == 1);
    post_race(race.w, f);
    CHECK(games.reads == 1);  // the own file is there now
    CHECK(own.writes == 2);
}

TEST_CASE("race posting: no file to read or write is no fault") {
    FlownRace race(5);
    const RacePosting p = post_race(race.w, {});
    CHECK(p.after.race == std::array<std::uint16_t, 2>{2697, 2564});
}

TEST_CASE("the wave start's track by the codes of the hand-over [BYTES seg9:0x65b1-0x65d4]") {
    World w;
    const auto track = [&w](int race, int demons_gate, int duel) {
        w.handover.race = static_cast<std::int16_t>(race);
        w.handover.demons_gate = static_cast<std::int16_t>(demons_gate);
        w.handover.duel = static_cast<std::int16_t>(duel);
        return wave_music(w);
    };
    CHECK(track(0, 0, 0) == 1);
    CHECK(track(2, 0, 0) == 3);
    CHECK(track(0, 1, 0) == 7);
    CHECK(track(0, 0, 2) == 7);
    CHECK(track(3, 0, 2) == 3);  // a duel's directory that was drawn as a race
}

// The recorded races, from the words at their end and the file before to the file after.
TEST_CASE("race posting: the record files of the recorded races [ORACLE race-0002]") {
    struct Run {
        const char* name = "";
        std::vector<std::string> designs{};
    };
    int runs = 0;
    for (const Run& run : {Run{"keys5", {"SKY TALON", "EXCALIBUR"}}, Run{"placed5", {"SKY TALON", "SKY TALON"}}}) {
        const auto words = test::recorded_race(run.name);
        const auto before = test::file_bytes(test::race_run(run.name) / "LAZYLOOP-before.rac");
        const auto after = test::file_bytes(test::race_run(run.name) / "LAZYLOOP-after.rac");
        // The words as the wave ended: the last with a race's phase before the debriefing.
        const test::RecordedRace* last = nullptr;
        for (const auto& r : words)
            if (r.ships[0].start != 0 && r.ships[0].status != 0) last = &r;
        if (!last || before.empty() || after.empty()) continue;
        ++runs;
        CAPTURE(run.name);
        World w;
        test::race_from(w, *last);
        w.wave = 1;
        w.handover.race = static_cast<std::int16_t>(run.designs.size());
        w.roster.resize(1);
        for (std::size_t i = 0; i < run.designs.size(); ++i) {
            w.design_names[i] = run.designs[i];
            w.ships[i].design_index = static_cast<std::int16_t>(i);
        }
        const auto expected = fmt::read_race_records(after);
        name_pilot(w, expected[0].holder(fmt::kRaceFiveLaps));  // the pilot of the recording
        w.ships[0].roster_index = 0;
        Files disk;
        disk.bytes["LAZYLOOP"] = before;
        post_race(w, disk.files());
        CHECK((disk.bytes["LAZYLOOP"] == after));
    }
    if (runs == 0) MESSAGE("skipped: work/oracle/race-0002 not available");
}
