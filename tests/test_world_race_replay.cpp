// The flags, laps, times, gaps and places of whole recorded races (oracle/digests/race-0002.md) replayed on the port. The
// recordings' watch logs every change of the race's words with its frame: wherever a ship's flag or its crossing changes,
// the port's ship is put there and the routine runs, and every word of every ship must then read as the recording's.
// What is left out: where the ships were (they are put at the flag or on the line), the lap word of a computer ship that
// has finished (its speed limit, races.md "Speed cap and the laps word"), and the distances, which the place takes from
// the recording. Skipped without the bulk. Portable.
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "doctest.h"
#include "hazard_dump.h"
#include "race_world.h"
#include "world/race.h"

using namespace is::world;
using is::test::RaceWorld;
namespace fs = std::filesystem;

namespace {

// A line of the watch: the race's words by name, and the same for each ship.
struct Watched {
    std::uint32_t frame = 0;
    std::map<std::string, int> race;
    std::vector<std::map<std::string, int>> ships;
};

// "name value name value ..."; a value that is a pair, "goal 8,2", gives its first number.
std::map<std::string, int> words_of(std::istringstream& in) {
    std::map<std::string, int> words;
    std::string name, value;
    while (in >> name && name != "|" && in >> value) words[name] = std::stoi(value);
    return words;
}

// The lines of the wave, the last one of each frame: a line can have been read while the frame still ran.
std::vector<Watched> read_watch(const fs::path& file) {
    std::vector<Watched> lines;
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("E ", 0) != 0) continue;
        std::istringstream words(line);
        std::string skip;
        words >> skip >> skip >> skip;  // the mark and the two clocks
        Watched w;
        w.race = words_of(words);
        w.frame = static_cast<std::uint32_t>(w.race.at("f"));
        while (words >> skip) w.ships.push_back(words_of(words));  // "s0", then its words
        if (w.race.at("st") != 1) continue;  // state 1, the wave
        if (!lines.empty() && lines.back().frame == w.frame) lines.pop_back();
        lines.push_back(w);
    }
    return lines;
}

using Words = std::map<std::string, int>;

// What happened to ship i between two lines, done on the port. A flag word that goes up by one, or from the last flag to
// the first, is a flag passed; one that goes down is a ship that a wall has thrown back, which the walls do and not the
// race. A crossing shows in its frame, and the one that closes the race in the lap word alone.
void step_ship(RaceWorld& r, int i, const Words& before, const Words& now) {
    const int was = before.at("cp"), is_now = now.at("cp"), flags = r.w.race.flags;
    const int closing = r.w.race.laps + 1;
    const bool passed = is_now == (was + 1) % flags && was >= 0;
    const bool crossed = before.at("ls") != now.at("ls") || (before.at("lap") == -closing && now.at("lap") == closing);
    if (passed) r.put_past_flag(i, 160);
    if (passed && i != 0) pass_flag(r.c, r.w, i);
    if (passed && i == 0) race_player_flags(r.c, r.w);
    if (crossed) r.put_on_line(i);
    if (crossed && i != 0) cross_line(r.c, r.w, i);
    // The player's routine runs in every frame, and it is what lets him close the race 600 frames after his finish. He
    // stands before his flag then, which no test passes.
    if (i == 0 && !passed) {
        if (!crossed) r.put_past_flag(0, -160);
        race_player_flags(r.c, r.w);
    }
    r.put(i, 3000, 23000);
    if (is_now >= 0 && !passed) r.w.ship(i).checkpoint = static_cast<std::uint8_t>(is_now);
}

void compare_ship(const RaceWorld& r, int i, const Words& now, int gun) {
    const std::size_t k = static_cast<std::size_t>(i);
    const RaceState& s = r.w.race;
    const ShipRecord& ship = r.w.ships[k];
    const int status = r.w.pools.rec(kPoolShips, i).race_status;
    CHECK(status == now.at("b51"));
    CHECK(static_cast<std::int8_t>(ship.checkpoint) == now.at("cp"));
    if (i == 0 || status == kRacing) CHECK(ship.laps == now.at("lap"));
    CHECK(static_cast<int>(s.start[k]) == now.at("t"));
    CHECK(s.timed[k] == (now.at("t") != gun));  // a time in place of the gun's frame, behind Esc too
    CHECK(static_cast<int>(s.crossing[k]) == now.at("ls"));
    CHECK(static_cast<int>(s.crossing_before[k]) == now.at("pl"));
    CHECK(static_cast<int>(s.best_lap[k]) == now.at("best"));
    CHECK(s.gap[k] == now.at("gap"));
}

// What a replay has compared, so that a test sees that it has compared something.
struct Counts {
    int flags = 0, crossings = 0, places = 0;
    std::uint32_t over = 0;  // the frame of the race's end
};

// Replays a run from its gun to the race's end. `places`: the run's watch is dense enough to hold the distances that the
// original counted the place with, in every 9th frame.
Counts replay(const char* run, int course, bool places) {
    Counts counts;
    const fs::path dir = is::test::hazard_dump::run_dir(run, "race-0002");
    if (dir.empty()) {
        MESSAGE("work/oracle/race-0002 absent: skipped");
        return counts;
    }
    INFO(std::string(run));
    std::vector<Words> before;
    std::unique_ptr<RaceWorld> r;
    int gun = 0;
    for (const Watched& now : read_watch(dir / "race.txt")) {
        CAPTURE(now.frame);
        const int ships = static_cast<int>(now.ships.size());
        if (!r) {
            if (ships == 0 || now.ships[0].at("t") == 0) continue;  // the gun is still to come
            r = std::make_unique<RaceWorld>(course, ships, now.race.at("laps"));
            gun = now.ships[0].at("t");
            r->w.race.opponent = static_cast<std::int16_t>(now.race.at("ropp"));
            for (const auto& ship : now.ships) {
                const std::size_t k = static_cast<std::size_t>(&ship - now.ships.data());
                r->w.race.start[k] = r->w.race.crossing[k] = r->w.race.crossing_before[k] = static_cast<std::uint32_t>(ship.at("t"));
            }
            before = now.ships;
            continue;
        }
        r->at_frame(now.frame);
        // ESC: every ship is stopped at once, the player's too.
        if (now.ships[0].at("b51") == kRaceStopped) end_race_by_key(r->c, r->w);
        for (int i = 0; i < ships && r->w.race.phase == kRaceRuns; ++i) {
            CAPTURE(i);
            const std::size_t k = static_cast<std::size_t>(i);
            r->w.ship_object(i).state = static_cast<std::int16_t>(now.ships[k].at("st"));
            counts.flags += before[k].at("cp") != now.ships[k].at("cp") ? 1 : 0;
            counts.crossings += before[k].at("ls") != now.ships[k].at("ls") ? 1 : 0;
            step_ship(*r, i, before[k], now.ships[k]);
        }
        for (int i = 0; i < ships; ++i) {
            CAPTURE(i);
            const std::size_t k = static_cast<std::size_t>(i);
            compare_ship(*r, i, now.ships[k], gun);
            r->w.race.flag_distance[k] = static_cast<std::int16_t>(now.ships[k].at("e48"));
        }
        CHECK(r->w.race.phase == now.race.at("eb5"));
        CHECK(static_cast<int>(r->w.score) == now.race.at("score"));
        if (places && now.frame % 9 == 0) {
            count_place(r->w);
            CHECK(r->w.race.place == now.race.at("place"));
            ++counts.places;
        }
        if (!places) r->w.race.place = static_cast<std::int16_t>(now.race.at("place"));
        if (now.race.at("eb5") != kRaceRuns) {
            counts.over = now.frame;
            for (int i = 0; i < ships; ++i) CHECK(r->w.ship(i).goal_pool == now.ships[static_cast<std::size_t>(i)].at("goal"));
            return counts;
        }
        before = now.ships;
    }
    return counts;
}

// The frames of a race's end are the digest's.
void check_replay(const char* run, int course, bool places, const Counts& expected) {
    const Counts c = replay(run, course, places);
    if (c.over == 0) return;  // the bulk is absent
    CHECK(c.over == expected.over);
    CHECK(c.flags >= expected.flags);
    CHECK(c.crossings == expected.crossings);
    CHECK(c.places >= expected.places);
}

}  // namespace

TEST_CASE("race replay: three ships to the finish and a player who stands still, until ESC [ORACLE race-0002]") {
    check_replay("parked", 0, true, {180, 15, 180, 5547});
}

TEST_CASE("race replay: the player flown by keys, second of two [ORACLE race-0002]") {
    check_replay("keys5", 0, false, {80, 10, 0, 3120});
}

TEST_CASE("race replay: the player first of two, and the race goes on to the other's finish [ORACLE race-0002]") {
    check_replay("placed5", 0, true, {80, 10, 10, 2804});
}

TEST_CASE("race replay: the player wins the Grand Prix and closes it under the others [ORACLE race-0002]") {
    check_replay("gp5", 2, true, {240, 15, 40, 4715});
}
