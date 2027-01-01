// The debriefing of a race and of a duel (debriefing_page.h; docs/re/races.md "The debriefing's race block", "The
// debriefing's duel block"). Portable.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "base/arith16.h"
#include "base/guard.h"
#include "briefing/debriefing.h"
#include "briefing/debriefing_page.h"
#include "formats/race_records.h"
#include "world/race_state.h"
#include "world/race_time.h"
#include "world/record_checks.h"
#include "world/relations.h"
#include "world/roster_build.h"
#include "world/world.h"

namespace is::briefing {

namespace {

constexpr std::size_t kAny = fmt::kRaceSlotAny, kHuman = fmt::kRaceSlotPlayer;

std::string seconds(const PageText& t, std::uint32_t frames) {
    return world::race_time(world::RaceTimeForm::kSecondsWord, frames, t.load(world::kStrSeconds));
}

bool finished(const DebriefRacer& r) { return r.status == world::kFinished; }

// A racer's time on the page: the race's for one that has finished, else how long ago the gun went when the wave ended.
// After ESC a ship that had finished is among the others, and its time is taken from the frame count all the same, which
// gives no time at all; the original prints it so [BYTES seg9:0x7240-0x728e] [ORACLE race-0002].
std::uint32_t time_shown(const DebriefRace& race, const DebriefRacer& r) { return finished(r) ? r.start : race.frames - r.start; }

// The ships by their time, the quickest first; of two alike the one with the lower number [BYTES seg9:0x7290-0x72f4].
std::vector<std::size_t> finishing_order(const DebriefRace& race) {
    std::vector<std::size_t> order;
    for (std::size_t i = 0; i < race.racers.size(); ++i) order.push_back(i);
    std::stable_sort(order.begin(), order.end(), [&race](std::size_t a, std::size_t b) {
        return time_shown(race, race.racers[a]) < time_shown(race, race.racers[b]);
    });
    return order;
}

// A row for each ship [BYTES seg9:0x72fe-0x7473].
std::string race_rows(const DebriefInputs& in, const std::vector<std::size_t>& order, const PageText& t) {
    std::string s;
    for (std::size_t place = 0; place < order.size(); ++place) {
        // An Enforcer's row is left out, but the ship that is asked is the one whose number is the place, not the one that
        // took it: a fault of the original, kept. With an Interceptor among the racers another ship's row can be missing
        // in its stead [BYTES seg9:0x73ec-0x73fb].
        if (in.race_result.racers[place].enforcer) continue;
        const DebriefRacer& r = in.race_result.racers[order[place]];
        s += world::race_clock(time_shown(in.race_result, r)) + "- ";  // DGROUP:0xa13, DGROUP:0xa16
        s += finished(r) ? ordinal(static_cast<std::int16_t>(place + 1), t.lang) + t.load(2249) : t.load(2250);
        s += r.name + (static_cast<int>(order[place]) == in.player ? t.load(2214) : std::string());
        s += "\t350" + t.load(2198) + seconds(t, r.best_lap) + kPageBreak;
    }
    return s;
}

// One line of the old records: the best of any ship and the best of a human [BYTES seg9:0x76b4-0x7940].
std::string record_row(const std::string& whose, const std::string& what, const std::array<std::uint16_t, 2>& best) {
    return whose + what + "\t350" + world::race_clock(best[kAny]) + "\t435" + world::race_clock(best[kHuman]) + kPageBreak;
}

// The records as they stood before this race [BYTES seg9:0x769b-0x794d].
std::string old_records(const DebriefRace& race, const std::string& own_ship, const PageText& t) {
    const world::CourseBests& b = race.records.before;
    std::string s = t.load(2256) + kPageBreak;
    if (race.records.category > 0) {
        const std::string course = t.load(2252) + std::to_string(race.laps) + t.load(2251) + "S):";  // DGROUP:0xa1e
        s += record_row(t.load(2255), course, b.race) + record_row(own_ship, course, b.ship_race);
    }
    const std::string lap = t.load(2253) + t.load(kStrColon);
    return s + record_row(t.load(2255), lap, b.lap) + record_row(own_ship, lap, b.ship_lap) + kPageBreak;
}

// Who has won, for a player who has finished a race with others [BYTES seg9:0x7968-0x7a6c].
std::string winner_line(const DebriefInputs& in, const std::vector<std::size_t>& order, const PageText& t) {
    const DebriefRace& race = in.race_result;
    const DebriefRacer& first = race.racers[order[0]];
    if (static_cast<int>(order[0]) != in.player) {
        const DebriefRacer& player = race.racers[static_cast<std::size_t>(in.player)];
        return t.format(3009, {FArg(first.name), FArg(seconds(t, player.start - first.start))});
    }
    const DebriefRacer& second = race.racers[order[1]];
    if (!finished(second)) return t.format(3008, {FArg(in.pilot), FArg(0), FArg(""), FArg("")});
    return t.format(3008, {FArg(in.pilot), FArg(1), FArg(second.name), FArg(seconds(t, second.start - first.start))});
}

// What a time of the player's is worth against the tables, which hold it already, so that a new best is one that is no
// worse than the best; the same time as an old record counts too, and one longer than the tables' longest never
// [BYTES seg9:0x7ba3-0x7c3a seg9:0x7c9e-0x7d2d].
struct NewRecord {
    bool set = false;
    bool any_ship = false;  // among all ships, else among those of the player's design
    bool human = false;     // no better than the best of all, but the best that a human has flown
};
NewRecord new_record(std::uint32_t time, const std::array<std::uint16_t, 2>& all, const std::array<std::uint16_t, 2>& ship) {
    NewRecord r;
    if (time <= all[kAny]) {
        r.set = r.any_ship = true;
    } else if (time <= all[kHuman]) {
        r.set = r.any_ship = r.human = true;
    }
    if (time <= ship[kAny]) {
        r.set = true;
    } else if (time <= ship[kHuman]) {
        r.set = r.human = true;
    }
    return r;
}

// The sentences about the player's new records [BYTES seg9:0x7ba3-0x7d90].
std::string new_records(const DebriefRace& race, const DebriefRacer& player, const PageText& t) {
    const auto whose = [&](const NewRecord& r) { return r.any_ship ? t.load(2263) : player.name + "S!  "; };  // DGROUP:0xa4c
    const world::CourseBests& b = race.records.after;
    std::string s;
    NewRecord course;
    if (race.records.category > 0) course = new_record(player.start, b.race, b.ship_race);
    if (course.set) s += t.format(3015, {FArg(race.laps), FArg(course.human ? 1 : 0), FArg(whose(course))});
    const NewRecord lap = new_record(player.best_lap, b.lap, b.ship_lap);
    if (lap.set) s += t.format(3016, {FArg(course.set ? 1 : 0), FArg(lap.human ? 1 : 0), FArg(whose(lap))});
    return s;
}

// How the duel went, by the mean damage of an opponent against the player's own, and whether it went well [BYTES
// seg9:0x7e53-0x7f66].
struct Verdict {
    int text = 0;
    bool good = false;
};
Verdict duel_verdict(const DebriefDuel& d) {
    // A duel without an opponent divides by 0 in the original: the damage stays as it is [DESIGN ADR 0016 decision 4] [BYTES
    // seg9:0x7e5e]. Enter hands none over (nav/boxes.h value_in_list).
    if (d.opponents == 0) base::guard_todo_site("a duel without opponents: the damage is not divided", "seg9:0x7e5e");
    const std::int32_t each = d.opponents == 0 ? d.damage : div32(d.damage, d.opponents);
    const std::int32_t taken = d.damage_taken;
    const bool one = d.opponents == 1;
    if (each < mul32(taken, 3) / 4) return {1995, false};
    if (each > mul32(taken, 6)) return {one ? 1987 : 1988, true};
    if (each > mul32(taken, 3)) return {one ? 1985 : 1986, true};
    if (each > mul32(taken, 3) / 2) return {one ? 1983 : 1984, true};
    return {1996, false};
}

// The last sentence, by the state of the ship: 1606, 1608 and 1610 after a poor verdict, the next after a good one
// [BYTES seg9:0x7f6c-0x7fa0].
int duel_remark(const DebriefDuel& d, bool good) {
    const int text = d.engine < 40 ? 1606 : d.engine < 70 ? 1608
                                                          : 1610;
    return good ? text + 1 : text;
}

}  // namespace

std::string race_block(const DebriefInputs& in, const PageText& t) {
    const DebriefRace& race = in.race_result;
    if (in.player < 0 || static_cast<std::size_t>(in.player) >= race.racers.size()) return {};  // [DESIGN ADR 0016 decision 2]
    const DebriefRacer& player = race.racers[static_cast<std::size_t>(in.player)];
    const std::vector<std::size_t> order = finishing_order(race);
    std::string s = race_rows(in, order, t) + kPageBreak + old_records(race, player.name, t);
    if (order.size() > 1 && finished(player)) s += winner_line(in, order, t);
    if (finished(player)) return s + new_records(race, player, t);
    return player.status == world::kRacing ? s + t.load(2267) : s;  // a stopped player gets no word of it
}

// The page says that the player has won. It asks nobody: a player who leaves before the gate shuts reads the same, his
// opponents alive, as in the original [BYTES seg9:0x7e0e-0x7e21].
std::string duel_block(const DebriefInputs& in, const PageText& t) {
    const DebriefDuel& d = in.duel;
    const Verdict v = duel_verdict(d);
    return t.format(3011, {}) +
           t.format(3018, {FArg(d.hits), FArg(2512), FArg(d.damage), FArg(d.hits_taken), FArg(2513), FArg(d.damage_taken)}) +
           t.load(v.text) + t.load(duel_remark(d, v.good));
}

DebriefRace debrief_race(const world::World& w, const DebriefNames& names, const world::RacePosting& records) {
    DebriefRace race;
    race.laps = w.race.laps;
    race.frames = w.frames;
    race.records = records;
    for (int i = 0; i <= world::last_racer(w) && world::ship_ok(i); ++i) {
        const std::size_t k = static_cast<std::size_t>(i);
        DebriefRacer r;
        if (names.object) r.name = names.object(0, world::kPoolShips, i, 0);  // [BYTES seg9:0x7351-0x7366]
        r.enforcer = world::ship_team(w, i) == world::kTeamEnforcers;
        if (world::rec_ok(w.pools, world::kPoolShips, i)) r.status = w.pools.rec(world::kPoolShips, i).race_status;
        r.start = w.race.start[k];
        r.best_lap = w.race.best_lap[k];
        race.racers.push_back(std::move(r));
    }
    return race;
}

}  // namespace is::briefing
