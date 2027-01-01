// How the drivers of whole games play a race and a duel (src/debug/race_wave.h, duel_wave.h), and how they choose them in
// Navigation (src/debug/strategy_navigation.h): over the real courses with the original's tests of a flag and of the line
// but without walls that hold a ship, and over Worlds that stand still.
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "debug/event_source.h"
#include "debug/race_wave.h"
#include "debug/record.h"
#include "debug/wave_sight.h"
#include "doctest.h"
#include "driver_game.h"
#include "nav/boxes.h"
#include "nav/files.h"
#include "nav/tree.h"
#include "shell/game_state.h"
#include "world/race_course.h"
#include "world/record_checks.h"
#include "world/world.h"

using namespace is::debug;
using namespace is::test;
namespace nav = is::nav;
namespace shell = is::shell;
namespace world = is::world;

namespace {

Delta way_to(const Point& from, const Point& to) { return {to.x - from.x, to.y - from.y}; }
Point place_of(const world::CourseEntry& entry) { return {entry.x, entry.y}; }

// 128 times the cosine between two ways, as the passage test has it [BYTES seg4:0x295e-0x2a6e].
int cosine(const Delta& a, const Delta& b) {
    const double lengths = std::hypot(a.x, a.y) * std::hypot(b.x, b.y);
    return lengths == 0 ? 0 : static_cast<int>((double{1} * a.x * b.x + double{1} * a.y * b.y) * 128 / lengths);
}
// Whether a ship at a place has passed flag `f` (races.md "The player").
bool passes(const world::RaceCourse& course, int f, const Point& ship) {
    const Point flag = place_of(course.entry(f));
    const Point before = place_of(course.entry(f == 0 ? course.flags - 1 : f - 1));
    const Point behind = place_of(course.entry(f + 1 == course.flags ? 0 : f + 1));
    const int q1 = cosine(way_to(flag, before), way_to(flag, ship)), q2 = cosine(way_to(flag, behind), way_to(flag, ship));
    return q1 < 0 && q2 > q1;
}

double distance_to_wall(const world::RaceCourse& course, int i, const Point& at) {
    const Point a = place_of(course.entry(i)), b = place_of(course.entry(course.entry(i).link));
    const Delta u = way_to(a, b), v = way_to(a, at);
    const double along = std::clamp((double{1} * u.x * v.x + double{1} * u.y * v.y) / (double{1} * u.x * u.x + double{1} * u.y * u.y), 0.0, 1.0);
    return std::hypot(v.x - along * u.x, v.y - along * u.y);
}
double distance_to_walls(const world::RaceCourse& course, const Point& at) {
    double least = 1e9;
    for (int i = 0; i < course.posts; ++i)
        if (course.has_wall(i)) least = std::min(least, distance_to_wall(course, i, at));
    return least;
}

// The player's ship alone on a course, its race begun.
void furnish_race(world::World& w, int course, int laps) {
    furnish(w);
    w.kind = world::kRaceWave;
    w.play_mode = world::PlayMode::kAction;
    w.last_ship = 0;
    w.icons_b = 0;
    w.pools.set_in_use(world::kPoolIcons, 0);
    w.handover.directory = "Lazy Loop";
    const world::RaceCourse& c = world::race_course(course);
    w.race.course = static_cast<std::int16_t>(course);
    w.race.laps = static_cast<std::int16_t>(laps);
    w.race.flags = c.flags;
    w.race.started = 1;
    w.race.phase = world::kRaceRuns;
    w.ship(0).checkpoint = 0;
    // The gate as the placement has it, and the ship below the finish line, as it lines up.
    for (const int rec : {0, 1}) {
        world::ObjectRecord& o = w.pools.rec(world::kPoolGateCentres, rec);
        o.x = static_cast<std::int16_t>(c.gate_x - 760 + 600 * rec);
        o.y = c.gate_y;
    }
    world::ObjectRecord& own = w.pools.rec(world::kPoolShips, 0);
    own.x = c.gate_x;
    own.y = static_cast<std::int16_t>(c.line_bottom - 500);
    own.frame = 4;
}

// A flight in a race by the original's rules for a flag, the line and the finish (races.md "Flags and laps"), with
// walls that a ship does not get through.
class RaceFlight final : public Flight {
public:
    RaceFlight(std::uint32_t seed, world::World& w, bool stick)
        : Flight(seed, w, stick, "races"), before_{w.pools.rec(world::kPoolShips, 0).x, w.pools.rec(world::kPoolShips, 0).y} {}
    int flags_passed = 0;

protected:
    void rules() override {
        world::World& w = world();
        const world::RaceCourse& course = world::race_course(w.race.course);
        world::ShipRecord& ship = w.ship(0);
        world::ObjectRecord& own = w.pools.rec(world::kPoolShips, 0);
        if (w.race.phase != world::kRaceRuns) return;
        const Point at{own.x, own.y}, past = round_the_walls(course, before_, at);
        if (past.x != at.x || past.y != at.y) {  // a wall throws it back with three quarters of its speed
            own.x = static_cast<std::int16_t>(before_.x);
            own.y = static_cast<std::int16_t>(before_.y);
            own.vx = static_cast<std::int16_t>(-own.vx * 3 / 4);
            own.vy = static_cast<std::int16_t>(-own.vy * 3 / 4);
        }
        before_ = {own.x, own.y};
        if (passes(course, ship.checkpoint, {own.x, own.y})) {
            ++flags_passed;
            ship.checkpoint = static_cast<std::uint8_t>((ship.checkpoint + 1) % course.flags);
            if (ship.checkpoint == 0) ship.laps = static_cast<std::int16_t>(-1 - ship.laps);
        }
        const int line = w.pools.rec(world::kPoolGateCentres, 1).x;
        const bool on_line = own.x > line + 350 && own.x < line + 2000 && own.y > course.line_top && own.y < course.line_bottom;
        if (ship.laps >= 0 || !on_line || own.vx <= 0) return;
        ship.laps = static_cast<std::int16_t>(-ship.laps);
        if (ship.laps < w.race.laps) return;
        own.race_status = world::kFinished;
        w.race.place = 1;
        w.race.phase = world::kRaceOver;
    }

private:
    Point before_;  // where the ship was a frame ago
};

// The first seed of the driver "races" whose race has `plan` in its first note.
std::uint32_t seed_with(const std::string& plan, const world::World& w) {
    for (std::uint32_t seed = 1; seed < 500; ++seed) {
        Standstill game(seed, in_wave(w), "races");
        const std::vector<std::string> said = lines_of(game.pass(kStepMs));
        if (!said.empty() && said[0].find(plan) != std::string::npos) return seed;
    }
    FAIL("no seed plans: ", plan);
    return 0;
}

std::string note_with(const std::vector<Event>& events, const std::string& piece) {
    for (const std::string& line : lines_of(events))
        if (line.find(" note ") != std::string::npos && line.find(piece) != std::string::npos) return line.substr(line.find('"'));
    return "";
}

}  // namespace

// ---- the course

TEST_CASE("race waves: the place beside each flag passes it on the way to the next, far from every wall") {
    for (int c = 0; c < world::kCourses; ++c) {
        const world::RaceCourse& course = world::race_course(c);
        for (int f = 0; f < course.flags; ++f) {
            CAPTURE(c);
            CAPTURE(f);
            const Point beside = beside_flag(course, f), next = beside_flag(course, (f + 1) % course.flags);
            CHECK(distance_to_walls(course, beside) > 800);
            const Delta leg = way_to(beside, next);
            CHECK(passes(course, f, {beside.x + leg.x / 20, beside.y + leg.y / 20}));
            CHECK_FALSE(passes(course, f, beside_flag(course, (f + course.flags - 1) % course.flags)));
        }
    }
    CHECK(beside_flag(world::race_course(0), -1).x == 0);
    CHECK(beside_flag(world::race_course(7), 3).x == 0);
}

TEST_CASE("race waves: the way to the next flag goes straight, or round the post of a wall that stands in it") {
    int detours = 0;
    for (int c = 0; c < world::kCourses; ++c) {
        const world::RaceCourse& course = world::race_course(c);
        for (int f = 0; f < course.flags; ++f) {
            CAPTURE(c);
            CAPTURE(f);
            const Point to = beside_flag(course, f);
            Point at = beside_flag(course, (f + course.flags - 1) % course.flags);
            int posts = 0;
            for (Point next = round_the_walls(course, at, to); next.x != to.x || next.y != to.y; next = round_the_walls(course, at, to)) {
                at = next;
                REQUIRE(++posts <= 2);
            }
            detours += posts;
        }
    }
    CHECK(detours == 1);  // the Grand Prix's way from flag 12 to flag 13, whose wall has a post between them
    // From the other side of a wall: Lazy Loop's from flag 0 to post 8.
    const world::RaceCourse& course = world::race_course(0);
    const Point other{17'000, 9500}, to{18'500, 7500};
    const Point past = round_the_walls(course, other, to);
    CHECK((past.x != to.x || past.y != to.y));
}

// ---- a race

TEST_CASE("race waves: each course is flown to its finish, by the keys and by the stick, and left by the gate") {
    for (int c = 0; c < world::kCourses; ++c) {
        for (const bool stick : {false, true}) {
            CAPTURE(c);
            CAPTURE(stick);
            const auto w = std::make_unique<world::World>();
            furnish_race(*w, c, 1);
            const std::uint32_t seed = seed_with("to the finish, then a wait", *w);
            RaceFlight flight(seed, *w, stick);
            const auto finished = [&] { return w->race.phase == world::kRaceOver; };
            CHECK(flight.flies_until(finished, 150'000));
            CHECK(flight.flags_passed == world::race_course(c).flags);
            CHECK(flight.reaches(w->pools.rec(world::kPoolGateCentres, 0), 500, 40'000));
            CHECK(count(flight.said(), "\"race: to the gate\"") == 1);
            CHECK(count(flight.said(), "key down f12") == 0);
        }
    }
}

TEST_CASE("race waves: a ship that runs low takes the tank near its way, and none on the other side of the course") {
    for (const bool near : {true, false}) {
        CAPTURE(near);
        const auto w = std::make_unique<world::World>();
        furnish_race(*w, 0, 5);
        w->design_ratings[0].tank = 1320;
        w->ship(0).fuel = 250;
        w->pools.resize(world::kPool4, 1);
        w->pools.set_in_use(world::kPool4, 1);
        const world::RaceCourse& course = world::race_course(0);
        const world::CourseEntry& place = course.entry(course.first_tank() + (near ? 0 : 1));
        world::ObjectRecord& tank = w->pools.rec(world::kPool4, 0);
        tank.x = place.x, tank.y = place.y;
        RaceFlight flight(seed_with("to the finish", *w), *w, false);
        CHECK(flight.reaches(tank, 300, 12'000) == near);
        if (!near) w->ship(0).fuel = 1000;  // a tank that gives nothing is left after a while
        CHECK(flight.flies_until([&] { return flight.flags_passed >= 3; }, 40'000));
    }
}

TEST_CASE("race waves: the end is told, for the soak to count") {
    const auto w = std::make_unique<world::World>();
    furnish_race(*w, 2, 5);
    struct Case {
        int state = 0;
        bool finished = false;
        const char* said = "";
    };
    const std::vector<Case> cases = {{shell::kDebriefing, true, "\"race: over: course 2: finished, place 3 after 0 s\""},
                                     {shell::kDebriefing, false, "\"race: over: course 2: left by the gate\""},
                                     {shell::kGameOver, false, "\"race: over: course 2: died\""},
                                     {shell::kHighScores, false, "\"race: over: course 2: died\""},
                                     {shell::kIntro, false, "\"race: over: course 2: left by the exit box\""}};
    for (const Case& c : cases) {
        CAPTURE(c.said);
        world::ObjectRecord& own = w->pools.rec(world::kPoolShips, 0);
        own.race_status = c.finished ? world::kFinished : world::kRacing;
        w->race.place = 3;
        Standstill game(3, in_wave(*w), "action");
        std::vector<Event> said = game.pass(1500);
        CHECK(note_with(said, "race: wave").find("\"race: wave 1: course 2, 5 laps, 1 ships, ") == 0);
        game.view().state = shell::kHelp;  // it goes on behind the help
        CHECK(note_with(game.pass(1000), "race: over").empty());
        game.view().state = shell::kWave;
        CHECK(note_with(game.pass(1000), "race: ").find("race: wave") == std::string::npos);
        game.view().state = c.state;
        CHECK(note_with(game.pass(100), "race: over") == c.said);
        CHECK(note_with(game.pass(5000), "race: over").empty());
    }
}

TEST_CASE("race waves: Esc ends the race first, and the exit box comes behind it") {
    const auto w = std::make_unique<world::World>();
    furnish_race(*w, 0, 5);
    const std::uint32_t seed = seed_with(", Esc after", *w);
    SUBCASE("before the gun it is the exit box at once") {
        w->race.started = 0;
        w->race.phase = world::kRaceNotShown;
        Standstill game(seed, in_wave(*w), "races");
        const std::vector<Event> said = game.pass(125'000);
        CHECK(count(said, "\"race: Esc\"") == 0);
        CHECK(count(said, "key down esc") >= 1);
        CHECK(count(said, "key down up") == 0);  // no ship thrusts
    }
    SUBCASE("on a test track it goes to the race, until that is over") {
        Standstill game(seed, in_wave(*w), "races");
        std::vector<Event> said;
        while (count(said, "\"race: Esc\"") == 0) {
            REQUIRE(game.view().seconds < 125);
            said = game.pass(kStepMs);
        }
        CHECK(count(said, "key down esc") == 1);
        w->race.phase = world::kRaceOver;
        said = game.pass(3000);
        CHECK(count(said, "key down esc") + count(said, "\"race: to the gate\"") == 1);
    }
    SUBCASE("a race in a directory knows the exit box alone") {
        w->handover.directory = "T:\\BASIC\\";
        Standstill game(seed, in_wave(*w), "races");
        CHECK(count(game.pass(125'000), "\"race: Esc\"") == 0);
    }
}

TEST_CASE("race waves: behind its finish it waits for the others, crosses the line again, or ends the race by Esc") {
    const auto w = std::make_unique<world::World>();
    furnish_race(*w, 0, 1);
    const auto seed = [&](const char* after) { return seed_with(std::string("to the finish, then ") + after, *w); };
    std::uint32_t with = 0;
    std::size_t escapes = 0;
    bool soon = false, later = false;  // it flies to the line in the first ten seconds in which a crossing counts, and after
    SUBCASE("a wait") {
        with = seed("a wait");
        later = true;
    }
    SUBCASE("the line again") {
        with = seed("the line again");
        soon = later = true;
    }
    SUBCASE("Esc") {
        with = seed("Esc");
        escapes = 3;  // this race does not end by it
    }
    world::ObjectRecord& own = w->pools.rec(world::kPoolShips, 0);
    own.race_status = world::kFinished;
    own.x = static_cast<std::int16_t>(own.x - 1500);  // on the left of the line
    w->ship(0).laps = 1;
    Standstill game(with, in_wave(*w), "races");
    std::vector<Event> said = game.pass(5000);
    CHECK(count(said, "key down up") == 0);
    w->ship(0).laps = -2;  // now a crossing counts, from either side
    const std::vector<Event> next = game.pass(10'000), last = game.pass(40'000);
    CHECK((count(next, "key down up") > 0) == soon);
    if (escapes == 0) CHECK((count(last, "key down up") > 0) == later);
    CHECK(count(said, "key down esc") + count(next, "key down esc") + count(last, "key down esc") == escapes);
}

TEST_CASE("race waves: with the exit box as its way out it leaves by it when others end the race, and does not fly to the gate") {
    const auto w = std::make_unique<world::World>();
    furnish_race(*w, 0, 5);
    for (const char* const after : {"the exit box", "a wait"}) {
        const bool by_box = std::string(after) == "the exit box";
        CAPTURE(after);
        w->race.phase = world::kRaceRuns;
        Standstill game(seed_with(std::string("to the finish, then ") + after, *w), in_wave(*w), "races");
        (void)game.pass(2000);
        w->race.phase = world::kRaceOver;
        const std::vector<Event> said = game.pass(5000);
        CHECK(note_with(said, "race: to the gate").empty() == by_box);
        CHECK((count(said, "key down esc") > 0) == by_box);
    }
}

TEST_CASE("race waves: what takes too long is given up, told and left by the exit box") {
    const auto w = std::make_unique<world::World>();
    furnish_race(*w, 0, 5);
    const std::uint32_t seed = seed_with("to the finish, then a wait", *w);
    const char* why = "";
    SUBCASE("no gun") {
        w->race.started = 0;
        why = "no gun in 120 s";
    }
    SUBCASE("no flag") { why = "flag 0 of lap 0 not passed in 90 s"; }
    SUBCASE("no way through the gate") {
        w->race.phase = world::kRaceOver;
        why = "no way through the gate in 60 s";
    }
    SUBCASE("the others never finish") {
        w->pools.rec(world::kPoolShips, 0).race_status = world::kFinished;
        why = "the race goes on 140 s after the finish";
    }
    SUBCASE("the ship does not obey") {
        w->pools.rec(world::kPoolShips, 0).state = 1;
        why = "flag 0 of lap 0 not passed in 90 s";
    }
    CAPTURE(why);
    Standstill game(seed, in_wave(*w), "races");
    std::vector<Event> said = game.pass(200'000);
    CHECK(note_with(said, "race: stopped") == "\"race: stopped: " + std::string(why) + "\"");
    CHECK(count(said, "key down esc") >= 3);
    CHECK(count(said, "check state is -1") == 1);  // this game never ends, so the driver does
    game.view().state = shell::kIntro;
}

TEST_CASE("race waves: a race that goes on for ever is left in the time of its laps") {
    const auto w = std::make_unique<world::World>();
    furnish_race(*w, 0, 1);
    const std::uint32_t seed = seed_with("to the finish", *w);
    Standstill game(seed, in_wave(*w), "races");
    std::vector<Event> said;
    while (note_with(said, "race: stopped").empty() && game.view().seconds < 400) {
        w->ship(0).checkpoint = static_cast<std::uint8_t>(game.view().seconds / 20 % 8);  // flag after flag, and no line
        said = game.pass(1000);
    }
    CHECK(game.view().seconds >= 188);
    CHECK(game.view().seconds <= 200);
    CHECK(note_with(said, "race: stopped") == "\"race: stopped: lap 0 too late\"");
}

// ---- a duel

namespace {

// The player's ship and two others, one of them still behind the gate.
void furnish_duel(world::World& w, bool in_command) {
    furnish(w);
    w.kind = world::kDuelWave;
    w.play_mode = in_command ? world::PlayMode::kCommand : world::PlayMode::kAction;
    w.pools.resize(world::kPoolShips, 3);
    w.pools.set_in_use(world::kPoolShips, 3);
    w.pools.set_in_use(world::kPoolIcons, 0);
    w.last_ship = 2;
    w.ship(2).alive = 1;
    w.pools.rec(world::kPoolShips, 2).state = 100;
    w.pools.rec(world::kPoolShips, 1).y = 25'000;  // over the edge of the world, straight ahead
}

std::uint32_t duel_seed_with(const std::string& plan, const world::World& w, const char* driver) {
    for (std::uint32_t seed = 1; seed < 500; ++seed) {
        Standstill game(seed, in_wave(w), driver);
        const std::string note = note_with(game.pass(kStepMs), "duel: wave");
        if (note.find(plan) != std::string::npos && note.find("last of the game") == std::string::npos) return seed;
    }
    FAIL("no seed plans: ", plan);
    return 0;
}

}  // namespace

TEST_CASE("duel waves: in Command mode an opponent is marked and attacked, the last one's end leads to the gate") {
    const auto w = std::make_unique<world::World>();
    furnish_duel(*w, true);
    Standstill game(duel_seed_with("opponents 2, by orders, to the end", *w, "strategy"), in_wave(*w));
    std::vector<Event> said = game.pass(5000);
    CHECK(count(said, "key down r") >= 2);
    CHECK(count(said, "key down a") == 0);
    w->ship(0).target_pool = world::kPoolShips;
    w->ship(0).target_rec = 2;  // it has not entered yet
    CHECK(count(game.pass(5000), "key down a") == 0);
    w->ship(0).target_rec = 1;
    CHECK(count(game.pass(5000), "key down a") >= 1);
    w->pools.rec(world::kPoolShips, 1).state = 1;
    said = game.pass(5000);
    CHECK(note_with(said, "duel: no opponent").empty());  // the one behind the gate is to come
    w->ship(2).alive = 0;
    said = game.pass(3000);
    CHECK(note_with(said, "duel: no opponent") == "\"duel: no opponent is left\"");
    CHECK(count(said, "key down e") == 1);
    game.view().state = shell::kDebriefing;
    CHECK(note_with(game.pass(100), "duel: over").find("\"duel: over: opponents 2: won after ") == 0);
}

TEST_CASE("duel waves: by hand it shoots at the nearest opponent and flies out by the gate") {
    const auto w = std::make_unique<world::World>();
    furnish_duel(*w, false);
    const std::uint32_t seed = duel_seed_with("by hand, to the end", *w, "action");
    Standstill game(seed, in_wave(*w), "action");
    std::vector<Event> said = game.pass(10'000);
    CHECK(count(said, "key down space") >= 1);
    CHECK(count(said, "key down f12") == 0);
    const world::ObjectRecord& gate = w->pools.rec(world::kPoolGateCentres, 0);
    w->pools.rec(world::kPoolGateCentres, 0).x = 9000;
    Flight flight(seed, *w, false);
    flight.reaches(gate, 1, 2000);
    w->pools.rec(world::kPoolShips, 1).state = w->pools.rec(world::kPoolShips, 2).state = 1;
    CHECK(flight.reaches(gate, 500, 60'000));
    CHECK(note_with(flight.said(), "duel: no opponent") == "\"duel: no opponent is left\"");
}

TEST_CASE("duel waves: where F12 does not lead to Command mode it is fought by hand") {
    const auto w = std::make_unique<world::World>();
    furnish_duel(*w, false);
    Standstill game(duel_seed_with("by orders, to the end", *w, "strategy"), in_wave(*w));
    const std::vector<Event> said = game.pass(20'000);
    CHECK(count(said, "key down f12") == 4);
    CHECK(count(said, "key down a") == 0);
    CHECK(count(said, "key down space") >= 1);
}

TEST_CASE("duel waves: one that does not end is given up, told and left by the exit box") {
    const auto w = std::make_unique<world::World>();
    furnish_duel(*w, true);
    Standstill game(duel_seed_with("to the end", *w, "duels"), in_wave(*w), "duels");
    CHECK(note_with(game.pass(400'000), "duel: stopped").empty());
    const std::vector<Event> said = game.pass(60'000);
    CHECK(note_with(said, "duel: stopped") == "\"duel: stopped: 2 left after 420 s\"");
    CHECK(count(said, "key down esc") == 3);
    // The INI's Duelers outside its box: nobody comes, and the gate is shut for good.
    w->last_ship = 0;
    Standstill alone(duel_seed_with("opponents 0, by orders, to the end", *w, "duels"), in_wave(*w), "duels");
    CHECK(note_with(alone.pass(32'000), "duel: stopped") == "\"duel: stopped: 0 left after 30 s\"");
}

TEST_CASE("duel waves: now and then it is left before the gate shuts, by Esc, or by the ship's own end") {
    const auto w = std::make_unique<world::World>();
    furnish_duel(*w, true);
    Standstill early(duel_seed_with("out before the gate shuts", *w, "strategy"), in_wave(*w));
    CHECK(count(early.pass(1000), "key down e") == 1);
    early.view().state = shell::kDebriefing;
    CHECK(note_with(early.pass(100), "duel: over") == "\"duel: over: opponents 2: left by the gate\"");
    Standstill escape(duel_seed_with("Esc after", *w, "strategy"), in_wave(*w));
    CHECK(count(escape.pass(95'000), "key down esc") >= 1);
    Standstill dies(duel_seed_with("self-destruction after", *w, "strategy"), in_wave(*w));
    CHECK(count(dies.pass(95'000), "message ctrl x") == 1);
}

// ---- Navigation

namespace {

NavigationRow row(int state, nav::RowKind kind) {
    NavigationRow r;
    r.state = state;
    r.kind = kind;
    return r;
}
StateView navigation(std::vector<NavigationRow> rows) {
    StateView v = on_screen(shell::kDebriefing);
    v.navigation = true;
    v.navigation_list = std::move(rows);
    return v;
}

}  // namespace

TEST_CASE("game drivers: a race and a duel get the choices of their box, all of them in time") {
    for (const nav::RowKind kind : {nav::RowKind::kRace, nav::RowKind::kDuel}) {
        const nav::BoxKind box = kind == nav::RowKind::kRace ? nav::BoxKind::kRace : nav::BoxKind::kDuel;
        std::size_t as_set = 0;
        std::array<std::set<std::string>, 7> chosen{};
        for (std::uint32_t seed = 1; seed <= 200; ++seed) {
            CAPTURE(seed);
            Standstill game(seed, navigation({row(nav::kStateNew, kind)}));
            const std::vector<std::string> said = lines_of(game.pass(3600));
            REQUIRE(said.size() >= 2);
            CHECK(said[0].find(" navigate row 101 0") != std::string::npos);
            if (said[1].find(" navigate press 1") != std::string::npos) {
                ++as_set;
                continue;
            }
            std::size_t line = 1;
            for (std::size_t i = 0; i < nav::combos().size(); ++i) {
                const nav::Combo& combo = nav::combos()[i];
                if (combo.box != box) continue;
                const std::string act = " navigate row " + std::to_string(combo.id) + " ";
                REQUIRE(said[line].find(act) != std::string::npos);
                const std::string number = said[line].substr(said[line].find(act) + act.size());
                ++line;
                CHECK(std::stoul(number) < combo.strings.size());
                chosen[i].insert(number);
            }
            CHECK(said[line].find(" navigate press 1") != std::string::npos);
        }
        CHECK(as_set > 20);
        CHECK(as_set < 100);
        for (std::size_t i = 0; i < nav::combos().size(); ++i)
            CHECK(chosen[i].size() == (nav::combos()[i].box == box ? nav::combos()[i].strings.size() : 0));
    }
}

TEST_CASE("game drivers: the ones that look for races and duels mostly find them") {
    const std::vector<NavigationRow> rows = {
        row(nav::kStateNew, nav::RowKind::kDirectory), row(nav::kStateNew, nav::RowKind::kDirectory),
        row(nav::kStateNew, nav::RowKind::kRace), row(nav::kStateLocked, nav::RowKind::kRace),
        row(nav::kStateNew, nav::RowKind::kDuel)};
    const auto chosen = [&](const char* driver, const char* act) {
        int times = 0;
        for (std::uint32_t seed = 1; seed <= 100; ++seed) {
            Standstill game(seed, navigation(rows), driver);
            const std::vector<std::string> said = lines_of(game.pass(3100));
            times += !said.empty() && said[0].find(act) != std::string::npos;
        }
        return times;
    };
    CHECK(chosen("races", " navigate row 101 2") > 60);
    CHECK(chosen("races", " navigate row 101 3") == 0);  // it is locked
    CHECK(chosen("duels", " navigate row 101 4") > 60);
    CHECK(chosen("action", " navigate row 101 2") < 15);
    CHECK(chosen("strategy", " navigate row 101 4") < 15);
}
