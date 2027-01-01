#include "world/race_post.h"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "base/arith16.h"
#include "base/guard.h"
#include "formats/race_records.h"
#include "world/race_course.h"
#include "world/record_checks.h"
#include "world/roster.h"
#include "world/world.h"

namespace is::world {

namespace {

using Table = std::vector<fmt::RaceRecord>;

constexpr std::uint32_t kLongestTime = 0xfa00;  // a longer one is cut to it [BYTES seg9:0x75d5-0x75dd]

// DGROUP:0x9742 + 0xad·n, the name of ship i's design, its record's key.
std::string design_name(const World& w, int i) {
    const int n = w.ships[static_cast<std::size_t>(i)].design_index;
    return ship_ok(n) ? w.design_names[static_cast<std::size_t>(n)] : std::string();
}

// seg6:0x8b90 and seg6:0x8dfe on the file of the race's course.
Table read_table(const World& w, const RaceRecordFiles& files) {
    const auto file = files.read ? files.read(race_course(w.race.course).record_name) : std::nullopt;
    return file ? fmt::read_race_records(*file) : Table();
}
void write_table(const World& w, const RaceRecordFiles& files, const Table& table) {
    if (files.write) (void)files.write(race_course(w.race.course).record_name, fmt::write_race_records(table));
}

// The lower of two times, 0 being none [BYTES seg9:0x74c2-0x74f6].
void take_lower(std::uint16_t& best, std::uint16_t time) {
    if (time != 0 && (time < best || best == 0)) best = time;
}

CourseBests course_bests(const Table& table, std::size_t own, int category) {
    CourseBests b;
    for (std::size_t slot = 0; slot < b.lap.size(); ++slot) {
        const int s = static_cast<int>(slot);
        for (const fmt::RaceRecord& r : table) {
            if (category > 0) take_lower(b.race[slot], r.best(category, s));
            take_lower(b.lap[slot], r.best(fmt::kRaceBestLap, s));
        }
        if (category > 0) b.ship_race[slot] = table[own].best(category, s);
        b.ship_lap[slot] = table[own].best(fmt::kRaceBestLap, s);
    }
    return b;
}

// One ship's times on their way into the table.
struct ShipPosting {
    Table& table;
    std::string design, holder;
    bool human = false;  // the player's ship in a player's game

    // seg6:0x8cb2(course, ship, time, category, slot) for the slot of any ship and, for a human, his own. No time adds a
    // record of the ship all the same [BYTES seg6:0x8cb2-0x8dfc].
    void post(int category, std::uint32_t frames) const {
        const std::uint16_t time = static_cast<std::uint16_t>(std::min(frames, kLongestTime));
        fmt::RaceRecord& r = table[fmt::race_record_of(table, design)];
        for (const int slot : {fmt::kRaceSlotAny, fmt::kRaceSlotPlayer}) {
            if (slot == fmt::kRaceSlotPlayer && !human) continue;
            if (r.improves(category, slot, time)) r.set_best(category, slot, time, holder);
        }
    }
};

// Each ship whose race has ended posts its best lap, and one that has finished the race its time for 5 or 10 laps, as a
// time of any ship and, the player's ship in a player's game, as a human's [BYTES seg9:0x28d1-0x299f
// seg9:0x75a0-0x7698].
//
// In the original a ship that the race's end stopped short of its finish posts a time as well, and its word
// RaceState::start still holds the frame of the gun. That number, a few hundred, beat every true time and stood as the
// course's record from then on [BYTES seg9:0x28d9-0x290d seg9:0x75b5-0x75ea] [ORACLE race-0002]. The port posts its best
// lap alone, which is a true one [DESIGN ADR 0019 decision 1].
void post_ships(const World& w, const RaceRecordFiles& files, int category, int last, Table& table) {
    for (int i = 0; i <= last && ship_ok(i); ++i) {
        const std::size_t ship = static_cast<std::size_t>(i);
        if (!rec_ok(w.pools, kPoolShips, i) || w.pools.rec(kPoolShips, i).race_status == kRacing) continue;
        const bool human = i == w.player && w.player_game != 0;
        // seg17:0x8e60, the pilot's name, for the human; "----" (DGROUP:0xfe3) for the computer's ships.
        const ShipPosting posting{table, design_name(w, i),
                                  human ? ship_pilot_name(w, w.ships[ship], i, files.officer).text : "----", human};
        if (category > 0 && w.race.timed[ship]) posting.post(category, w.race.start[ship]);
        posting.post(fmt::kRaceBestLap, w.race.best_lap[ship]);
    }
}

}  // namespace

RaceRecordFiles::Read first_found(RaceRecordFiles::Read first, RaceRecordFiles::Read second) {
    return [first = std::move(first), second = std::move(second)](const std::string& course) {
        std::optional<std::vector<std::uint8_t>> file = first(course);
        return file ? file : second(course);
    };
}

int last_racer(const World& w) { return imod16(sub16(w.handover.race, 1), 4); }

// Another length leaves the local unwritten in the original; it reads 0, so the race posts its best laps alone [DESIGN ADR
// 0016 decision 1] [BYTES seg9:0x720e]. Enter and the generator give none (nav/boxes.h value_in_list).
int race_category(int laps) {
    switch (laps) {
    case 1: return fmt::kRaceBestLap;
    case 5: return fmt::kRaceFiveLaps;
    case 10: return fmt::kRaceTenLaps;
    default: base::guard_todo_site("a race of a length without a record: the category reads 0", "seg9:0x720e"); return 0;
    }
}

RacePosting post_race(const World& w, const RaceRecordFiles& files) {
    RacePosting p;
    p.category = race_category(w.race.laps);
    Table table = read_table(w, files);
    // The player's ship has a record from here on, whether it has a time or not [BYTES seg9:0x720e-0x7226].
    const std::size_t own = fmt::race_record_of(table, ship_ok(w.player) ? design_name(w, w.player) : std::string());
    p.before = course_bests(table, own, p.category);
    post_ships(w, files, p.category, last_racer(w), table);
    p.after = course_bests(table, own, p.category);
    write_table(w, files, table);
    return p;
}

void post_race_at_wave_end(const World& w, const RaceRecordFiles& files) {
    if (w.kind != kRaceWave || w.wave == 0 || (!files.quick_intro && w.player_game != 0)) return;  // [BYTES seg9:0x2872-0x2890]
    Table table = read_table(w, files);
    post_ships(w, files, race_category(w.race.laps), w.last_ship, table);
    write_table(w, files, table);
}

}  // namespace is::world
