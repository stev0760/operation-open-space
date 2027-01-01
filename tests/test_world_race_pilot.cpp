// The computer pilot of a race (src/world/race_pilot.h; docs/re/races.md "The computer pilots in a race"). The expected
// numbers are worked from the listing seg4:0x144c-0x2776, and the recorded race race-0002/keys5 gives the distances, the
// headings, the gaps and the flags of a whole race of five laps; those tests skip without it. Portable.
#include "world/race_pilot.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "base/arith16.h"
#include "base/index.h"
#include "doctest.h"
#include "hazard_dump.h"
#include "race_world.h"
#include "world/pilot.h"
#include "world/pilot_steer.h"
#include "world/race.h"
#include "world/race_course.h"
#include "world/world.h"

using namespace is::world;

namespace {

constexpr int kRacer = 1;  // ship 1, the computer's; ship 0 is the player's

// A race of five laps with its flags' turns and its tanks in place, and the view's origin at the world's corner, so that a
// screen point is the world's / 8. Ship 1 is 28 pixels wide: its centre lies 14 pixels beyond its place, as far as the
// point of a flag or a tank that the pilot flies by.
struct Course : is::test::RaceWorld {
    explicit Course(int which = 0) : RaceWorld(which, 2, 5) {
        const RaceCourse& course = race_course(which);
        g.now = 200000;
        g.served_ship = -1;
        for (int k = 0; k < course.flags; ++k) w.pools.rec(kPoolGatePosts, 2 + k).course_turn = course.turns[is::ix(k)];
        for (int t = 0; t < course.tanks; ++t) {
            ObjectRecord& o = w.pools.rec(kPool4, t);
            o.x = course.entry(course.first_tank() + t).x, o.y = course.entry(course.first_tank() + t).y;
        }
        w.design_ratings[kRacer].tank = 1000;
        ship().design_index = kRacer;
        ship().fuel = 1000;
    }
    // `n` icons in play.
    void fill_icons(int n) {
        w.pools.resize(kPoolIcons, static_cast<std::int16_t>(n));
        w.pools.set_in_use(kPoolIcons, static_cast<std::int16_t>(n));
    }
    ShipRecord& ship() { return w.ship(kRacer); }
    ObjectRecord& object() { return w.pools.rec(kPoolShips, kRacer); }
    void place(int x, int y, int vx, int vy) {
        put(kRacer, x, y, vx, vy);
        object().size = 28;
    }
    // One call for the ship; the number of its rand() draws.
    int fly(bool full = true) {
        is::shell::Rng before = rng;
        race_pilot(c, w, kRacer, full);
        for (int n = 0; n < 16; ++n) {
            if (before.state() == rng.state()) return n;
            (void)before.rand();
        }
        return -1;
    }
    std::int8_t bias() { return ship_sb(ship(), pw::kCheckpointBias); }
};

// A seed whose first draws satisfy the test.
template <class Test>
void seed_where(is::shell::Rng& rng, Test test) {
    for (std::uint16_t s = 1; s != 0; ++s) {
        rng.srand(s);
        is::shell::Rng r = rng;
        if (test(r)) return;
    }
    FAIL("no seed");
}

RunUp up(std::int32_t distance, std::int32_t speed, std::int32_t ahead, std::int32_t side) {
    RunUp r;
    r.distance = distance, r.speed = speed, r.ahead = ahead, r.side = side;
    return r;
}

}  // namespace

TEST_CASE("race pilot: a leg is twice the screen's difference, shifted by Size [BYTES seg4:0x163d-0x165b]") {
    const Point16 a = course_leg({100, 100}, {103, 91}, 0);
    CHECK(a.x == 6);
    CHECK(a.y == -18);
    const Point16 b = course_leg({100, 100}, {103, 91}, 1);
    CHECK(b.x == 3);
    CHECK(b.y == -9);
    const Point16 c = course_leg({100, 100}, {103, 91}, 2);
    CHECK(c.x == 1);
    CHECK(c.y == -5);  // the shift rounds down
}

TEST_CASE("race pilot: the run-up's distance, speed, cosine and sine [BYTES seg4:0x163d-0x1748]") {
    const RunUp straight = run_up({500, 300}, {500, 100}, 0, -30, 1);
    CHECK(straight.off.x == 0);
    CHECK(straight.off.y == 200);
    CHECK(straight.distance == 200);
    CHECK(straight.speed == 30);
    CHECK(straight.ahead == 128);
    CHECK(straight.side == 0);
    // Flying right, the target above: on the left.
    const RunUp across = run_up({500, 300}, {500, 100}, 30, 0, 1);
    CHECK(across.ahead == 0);
    CHECK(across.side == -128);
    // 20, -20: a length of (30 + 800/30)/2 = 28; 4000·128/5600 = 91.4.
    const RunUp slanting = run_up({500, 300}, {500, 100}, 20, -20, 1);
    CHECK(slanting.speed == 28);
    CHECK(slanting.ahead == 91);
    CHECK(slanting.side == -91);
    // A ship at rest on its flag: both lengths are 1.
    const RunUp still = run_up({500, 100}, {500, 100}, 0, 0, 1);
    CHECK(still.distance == 1);
    CHECK(still.speed == 1);
    CHECK(still.ahead == 0);
}

TEST_CASE("race pilot: the bias past a flag [BYTES seg4:0x1778-0x1b19]") {
    struct Row {
        std::int32_t distance = 0, side = 0;
        std::int16_t handicap = 0, bias = 0;
    };
    const std::vector<Row> rows = {
        // The wrong side: 2, 3 beyond 35, and the brake within 400 beyond distance/7 - 5.
        {500, -1, 2, 2},
        {500, -35, 2, 2},
        {500, -36, 2, 3},
        {400, -60, 2, 3},
        {399, -52, 2, 3},
        {399, -53, 2, 4},
        {140, -15, 2, 2},
        {140, -16, 2, 4},
        // The right side, h = 2: 1000/500 + 12 + 14 = 28, 12 + 40 = 52, 12 + 52 = 64, 12 + 65 = 77.
        {500, 0, 2, 2},
        {500, 27, 2, 2},
        {500, 28, 2, 1},
        {500, 51, 2, 1},
        {500, 52, 2, 0},
        {500, 64, 2, 0},
        {500, 65, 2, -1},
        {500, 77, 2, -1},
        {500, 78, 2, -2},
        // The distances' bounds.
        {799, 0, 2, 2},
        {800, 0, 2, 1},
        {999, 0, 2, 1},
        {1000, 0, 2, 0},
        {70, 100, 2, 0},
        {71, 100, 2, -2},
        // The handicap: a ship that flies its best keeps closer to the line.
        {500, 27, 0, 1},
        {500, 40, 0, 0},
        {500, 53, 0, -1},
        {500, 66, 0, -2},
        {500, 66, 4, 0},
        {500, 63, 4, 1},
    };
    for (const Row& row : rows) {
        CAPTURE(row.distance);
        CAPTURE(row.side);
        CAPTURE(row.handicap);
        CHECK(flag_bias(up(row.distance, 40, 100, row.side), false, row.handicap) == row.bias);
        CHECK(flag_bias(up(row.distance, 40, 100, -row.side), true, row.handicap) == row.bias);  // the mirror of a left turn
    }
}

TEST_CASE("race pilot: the hard turn and the drift [BYTES seg4:0x1b1e-0x1b72 seg4:0x1cf8-0x1d46]") {
    // 60/4 - 14 + 80 = 81 and 140 - 20 = 120.
    CHECK(turns_hard(up(60, 40, 82, 0), 2));
    CHECK_FALSE(turns_hard(up(60, 40, 81, 0), 2));
    CHECK(turns_hard(up(119, 40, 96, 0), 2));
    CHECK_FALSE(turns_hard(up(120, 40, 128, 0), 2));
    CHECK_FALSE(turns_hard(up(119, 42, 128, 0), 2));
    // 40/3 - 10 + 37 = 40 and 30 + 130 = 160.
    CHECK(drifts_to_flag(up(159, 40, 41, 0), 2));
    CHECK_FALSE(drifts_to_flag(up(159, 40, 40, 0), 2));
    CHECK_FALSE(drifts_to_flag(up(160, 40, 128, 0), 2));
    CHECK(drifts_to_flag(up(160, 40, 128, 0), 3));
}

TEST_CASE("race pilot: when a flag is rounded [BYTES seg4:0x1d7c-0x1f21]") {
    // The flag before lies 400 below, the next 400 to the right.
    const Point16 behind{0, 400}, beyond{400, 0};
    const auto at = [](std::int16_t x, std::int16_t y, std::int32_t speed = 0) {
        RunUp r;
        r.off = {x, y};
        r.distance = magnitude(x, y);
        r.speed = speed;
        return r;
    };
    CHECK_FALSE(rounds_flag(at(10, 100), behind, beyond, 2));  // still on its way
    CHECK(rounds_flag(at(60, -40), behind, beyond, 2));        // above it and to the right
    CHECK(rounds_flag(at(-30, -60), behind, beyond, 2));       // above it: -114 and -57
    CHECK_FALSE(rounds_flag(at(-60, -40), behind, beyond, 2));  // more to the left than above: -71 and -106
    // -89 behind and -92 beyond: the speed gives the 1 that is missing, 1 for each 24.
    CHECK_FALSE(rounds_flag(at(-72, -70, 47), behind, beyond, 2));
    CHECK(rounds_flag(at(-72, -70, 48), behind, beyond, 2));
    // The handicap moves the first line: 128·40·10/(401·...) is 3 for (100, 2) and h - 2 must be above it.
    CHECK(rounds_flag(at(100, 2), behind, beyond, 5));
    CHECK_FALSE(rounds_flag(at(100, 2), behind, beyond, 4));
}

TEST_CASE("race pilot: clear of the flag for the OverThruster [BYTES seg4:0x226b-0x239f]") {
    const Point16 back{0, 60};  // the flag passed lies below the ship
    CHECK(clear_of_flag(back, 0, 0, -30, 30, 2));   // the nose and the way straight from it
    CHECK(clear_of_flag(back, 4, 30, 0, 30, 2));    // across
    CHECK_FALSE(clear_of_flag(back, 8, 0, -30, 30, 2));  // the nose on it: 100, and 7·6 = 42
    CHECK_FALSE(clear_of_flag(back, 0, 0, 20, 20, 2));   // flying back to it: 100, and 38 - 10 = 28
    // (16, 0) and (6, ·): heading 5 is (15, 6): 360·10/96 = 37, below 7·(8 - 2) and not below 7·(8 - 3).
    CHECK(clear_of_flag(back, 5, 30, 0, 30, 2));
    CHECK_FALSE(clear_of_flag(back, 5, 30, 0, 30, 3));
    // The way back to the flag, 100·vy/speed here, against 38 - 5h: 28 for h = 2 and 23 for h = 3.
    CHECK(clear_of_flag(back, 0, 0, 27, 100, 2));
    CHECK_FALSE(clear_of_flag(back, 0, 0, 28, 100, 2));
    CHECK(clear_of_flag(back, 0, 0, 22, 100, 3));
    CHECK_FALSE(clear_of_flag(back, 0, 0, 23, 100, 3));
    // At rest on the flag the divisor is 0, and the way reads 0.
    CHECK(clear_of_flag({1, 0}, 0, 0, 0, 1, 2));
    CHECK_FALSE(clear_of_flag({1, 0}, 0, 0, 0, 1, 8));  // 7·(8 - 8) is not above the 0 of its nose
}

TEST_CASE("race pilot: a ship on its way to a flag [BYTES seg4:0x150e-0x1d4f]") {
    Course r;
    // Flag 0 of the Lazy Loop at (19500, 6000): the screen's (2451, 764) with the 14 pixels more. From the left and above:
    // off (-375, -63), 381 away, straight on to the right, the flag 21/128 to the right, where the course turns.
    r.place(16500, 5500, 40, 0);
    CHECK(r.fly() == 1);  // 350 away or more: the draw of the flag test
    CHECK(r.w.race.flag_distance[kRacer] == 381);
    CHECK(r.ship().goal_pool == kPoolGatePosts);
    CHECK(r.ship().goal_rec == 2);
    CHECK(r.ship().goal_act == 2);
    CHECK(r.ship().goal_app == 2);
    CHECK(r.bias() == 1);  // 16 is not above 21, 40 is
    CHECK(r.ship().replan_at.get() == r.g.now + 60);
    r.w.race.handicap[kRacer] = 3;
    (void)r.fly();
    CHECK(r.bias() == 2);  // 2 + 18 + 14 = 34
    // Before the gun the bias is 0.
    r.w.race.started = 0;
    (void)r.fly();
    CHECK(r.bias() == 0);
}

TEST_CASE("race pilot: close to a flag the ship drifts or turns hard [BYTES seg4:0x1b1e-0x1bdc seg4:0x1cb0-0x1d4f]") {
    Course r;
    // 115 away, 124/128 ahead, 27/128 to the right.
    r.place(18600, 5800, 30, 0);
    CHECK(r.fly() == 0);
    CHECK(r.w.race.flag_distance[kRacer] == 115);
    CHECK(r.ship().goal_app == 4);  // 108 and 125: the hard turn to the right
    CHECK(r.bias() == 0);
    CHECK(r.ship().goal_act == 2);
    r.place(18600, 5800, 60, 0);  // too fast for it: 110
    CHECK(r.fly() == 0);
    CHECK(r.ship().goal_app == 2);
    CHECK(r.bias() == 1);
    CHECK(r.ship().goal_act == 5);  // the drift: 57 and 130
}

TEST_CASE("race pilot: a left turn, on its right and on its wrong side [BYTES seg4:0x1778-0x18d1]") {
    Course r;
    r.ship().checkpoint = 1;  // (19000, 11000), where the course turns left
    r.place(18200, 10100, 0, 30);  // flying down, the flag on the left: 84/128
    CHECK(r.fly() == 0);
    CHECK(r.w.race.flag_distance[kRacer] == 151);
    CHECK(r.bias() == -2);
    CHECK(r.object().vy == 30);
    r.place(19800, 10100, -7, 30);  // the flag on the right: too sharp to reach
    CHECK(r.fly() == 0);
    CHECK(r.bias() == 4);
    CHECK(r.object().vx == -5);  // five sixths: -35/6 and 150/6
    CHECK(r.object().vy == 25);
    // Without `full` nothing but the distance and the flag test.
    r.place(19800, 10100, 0, 30);
    set_ship_b(r.ship(), pw::kCheckpointBias, 9);
    r.ship().goal_act = 7;
    CHECK(r.fly(false) == 0);
    CHECK(r.object().vy == 30);
    CHECK(r.bias() == 9);
    CHECK(r.ship().goal_act == 7);
}

TEST_CASE("race pilot: the way to a tank [BYTES seg4:0x1549-0x159c seg4:0x1be2-0x1cf2]") {
    Course r;
    r.ship().checkpoint = 1;
    r.ship().fuel = 100;
    r.w.race.tank[kRacer] = 0;  // (18500, 10000)
    r.place(18500, 11500, 0, -30);
    CHECK(r.fly(false) == 0);
    CHECK(r.w.race.flag_distance[kRacer] == 187);  // the tank's, its 14 pixels included
    CHECK(r.fly() == 0);                           // no draw at 90, and no flag test on the way to a tank
    CHECK(r.w.race.flag_distance[kRacer] == 90);   // the flag's own place, measured last
    CHECK(r.ship().goal_pool == kPool4);
    CHECK(r.ship().goal_rec == 0);
    CHECK(r.ship().goal_act == 2);
    CHECK(r.ship().checkpoint == 1);
    // Passed: with more than a fifth of the fuel the tank is given up, with a fifth it is not.
    r.place(18200, 9000, 0, -30);
    r.ship().fuel = 209;
    (void)r.fly();
    CHECK(r.w.race.tank[kRacer] == 0);
    r.ship().fuel = 210;
    (void)r.fly();
    CHECK(r.w.race.tank[kRacer] == -1);
    CHECK(r.ship().goal_pool == kPoolGatePosts);
    CHECK(r.ship().goal_rec == 3);
    // Far from the flag a ship on its way to a tank draws the flag test's number and drops it.
    r.w.race.tank[kRacer] = 0;
    r.place(18500, 14500, 0, -30);
    CHECK(r.fly() == 1);
    CHECK(r.w.race.tank[kRacer] == 0);
}

TEST_CASE("race pilot: a tank that is gone is given up, and the flag's own place decides in that call [BYTES seg4:0x1c1b-0x1c6d]") {
    Course r;
    r.ship().checkpoint = 1;
    r.ship().fuel = 1000;
    r.w.race.tank[kRacer] = 0;
    r.w.pools.rec(kPool4, 0).state = 1;
    r.place(18500, 11500, 0, -30);  // below flag 1, round it
    (void)r.fly();
    CHECK(r.w.race.tank[kRacer] == -1);
    CHECK(r.ship().checkpoint == 2);  // passed in the same call
    CHECK(r.ship().goal_pool == kPoolGatePosts);
    CHECK(r.ship().goal_rec == 4);
    CHECK(r.w.race.flag_distance[kRacer] == 90);  // its place's; by the far corner it is 88
}

TEST_CASE("race pilot: the draws and the OverThruster at a flag [BYTES seg4:0x21ab-0x23a6]") {
    struct Row {
        std::int16_t base = 0;  // the handicap is 3 more: the ship is the first at the flag
        std::int16_t fuel = 0;  // of 1000
        std::uint8_t status = kRacing;
        std::int16_t draw = 0;  // what rand() % 110 gives, -1 for no draw
        bool burst = false;
    };
    // Flag 2 is 931 pixels from the ship: above 40·4 + 700, not above 40·6 + 700.
    for (const Row& row : std::vector<Row>{{1, 500, kRacing, 49, true},
                                           {1, 500, kRacing, 50, false},
                                           {3, 500, kRacing, -1, false},
                                           {1, 200, kRacing, 5, false},
                                           {1, 201, kRacing, 5, true}}) {
        CAPTURE(row.base);
        CAPTURE(row.fuel);
        CAPTURE(row.draw);
        Course r;
        r.ship().checkpoint = 1;
        r.ship().fuel = row.fuel;
        r.w.race.base_handicap = row.base;
        r.object().race_status = row.status;
        r.w.race.gap[kRacer] = 5;  // no passage of the player's: it has just passed him
        r.place(18500, 11500, 0, 30);
        r.object().frame = 8;
        if (row.draw >= 0) seed_where(r.rng, [&](is::shell::Rng& d) { return d.rand() % 110 == row.draw; });
        CHECK(r.fly() == (row.draw >= 0 ? 2 : 1));
        CHECK(r.ship().checkpoint == 2);
        CHECK(r.w.race.gap[kRacer] == kGapPassedYou);
        CHECK(r.w.race.handicap[kRacer] == row.base + 3);
        CHECK((r.g.overthrust_requested == 1) == row.burst);
    }
    // A finished ship flies on round the course, draws the same and never bursts.
    Course r;
    r.ship().checkpoint = 1;
    r.object().race_status = kFinished;
    r.w.race.handicap[kRacer] = 2;
    r.place(18500, 11500, 0, 30);
    r.object().frame = 8;
    seed_where(r.rng, [](is::shell::Rng& d) { return d.rand() % 110 == 0; });
    CHECK(r.fly() == 2);
    CHECK(r.ship().checkpoint == 2);
    CHECK(r.g.overthrust_requested == 0);
    CHECK(r.w.race.handicap[kRacer] == 2);  // its handicap stays
}

TEST_CASE("race pilot: the next tank [BYTES seg4:0x23ab-0x244c]") {
    Course r;
    r.place(19800, 6700, 0, 30);  // round flag 0; flag 1 is 537 away, so nothing but the tank's draw
    r.ship().fuel = 199;          // 19 percent, below the least of 20
    r.w.race.tank[kRacer] = -1;
    CHECK(r.fly() == 1);
    CHECK(r.ship().checkpoint == 1);
    CHECK(r.w.race.tank[kRacer] == 0);  // linked with flag 1
    // 30 percent takes a draw of 11 or more.
    for (const std::int16_t draw : {std::int16_t{10}, std::int16_t{11}}) {
        r.ship().checkpoint = 0;
        r.w.race.tank[kRacer] = -1;
        r.ship().fuel = 300;
        seed_where(r.rng, [draw](is::shell::Rng& d) { return d.rand() % 27 == draw; });
        CHECK(r.fly() == 1);
        CHECK(r.w.race.tank[kRacer] == (draw > 10 ? 0 : -1));
    }
    // A tank that is gone is no goal.
    r.ship().checkpoint = 0;
    r.ship().fuel = 100;
    r.w.pools.rec(kPool4, 0).state = 1;
    CHECK(r.fly() == 1);
    CHECK(r.w.race.tank[kRacer] == -1);
    // The links stand behind the course's guns, whether it has them or not: the Grand Prix's first tank is for flag 5.
    Course p(2);
    p.ship().checkpoint = 4;
    p.ship().fuel = 100;
    p.place(14300, 4300, 20, 0);
    (void)p.fly();
    CHECK(p.ship().checkpoint == 5);
    CHECK(p.w.race.tank[kRacer] == 0);
}

TEST_CASE("race pilot: a ship that the set-up left without a flag starts at the first [BYTES seg4:0x14fe-0x1508]") {
    Course r;
    r.ship().checkpoint = kCheckpointUnset;
    r.ship().laps = 77;
    r.place(16500, 5500, 40, 0);
    (void)r.fly();
    CHECK(r.ship().checkpoint == 0);
    CHECK(r.ship().laps == 0);
}

TEST_CASE("race pilot: after the race the winner goes from icon to icon, the others to the gate [BYTES seg4:0x1460-0x14fb]") {
    Course r;
    r.fill_icons(4);
    r.ship().checkpoint = kCheckpointOffCourse;
    r.ship().goal_pool = kPoolIcons;
    r.ship().goal_rec = 1;
    r.ship().goal_act = r.ship().goal_app = 0;
    CHECK(r.fly() == 0);
    CHECK(r.ship().goal_rec == 1);  // still there
    CHECK(r.ship().goal_act == 2);
    CHECK(r.ship().goal_app == 2);
    CHECK(r.ship().replan_at.get() == 0);  // the routine ends before the finish line
    for (const int k : {0, 1}) r.w.pools.rec(kPoolIcons, k).state = 1;
    (void)r.fly();
    CHECK(r.ship().goal_pool == kPoolIcons);
    CHECK(r.ship().goal_rec == 2);
    for (const int k : {2, 3}) r.w.pools.rec(kPoolIcons, k).state = 1;
    (void)r.fly();
    CHECK(r.ship().goal_pool == kPoolGateCentres);
    CHECK(r.ship().goal_rec == 0);
    r.ship().goal_pool = kPoolGatePosts;
    r.ship().goal_rec = 5;
    (void)r.fly();
    CHECK(r.ship().goal_pool == kPoolGateCentres);
    CHECK(r.ship().goal_rec == 0);
}

namespace {

// ---- race-0002: keys5, the Lazy Loop in five laps, a SKY TALON flown by keys against the computer's EXCALIBUR; and
// parked, the same against three computer ships with the player left at the line

// A ship in a line of the watcher's log: an `E` line holds the race's words of every ship at each change, a `P` line the
// places ten times a second.
struct LoggedShip {
    int lap = 0, flag = 0, gap = 0, goal_pool = 0, goal_rec = 0;            // E
    int x = 0, y = 0, vx = 0, vy = 0, heading = 0, fuel = 0, distance = 0;  // P
};
struct LogLine {
    char kind = 0;
    int frame = 0;
    int phase = 0;
    std::array<LoggedShip, 4> ship{};
    int ships = 0;
};

// What stands after `key` in a log line's part, "" without it.
const char* after(const std::string& part, const std::string& key) {
    const std::size_t at = part.find(" " + key + " ");
    return at == std::string::npos ? "" : part.c_str() + at + key.size() + 2;
}
int number_after(const std::string& part, const std::string& key) { return std::atoi(after(part, key)); }

LoggedShip logged_ship(const std::string& p, char kind) {
    LoggedShip s;
    if (kind == 'E') {
        s.lap = number_after(p, "lap"), s.flag = number_after(p, "cp"), s.gap = number_after(p, "gap");
        std::istringstream goal(after(p, "goal"));
        char comma = 0;
        goal >> s.goal_pool >> comma >> s.goal_rec;
    } else {
        std::istringstream words(p);
        std::string name, v;
        words >> name >> s.x >> s.y >> v >> s.vx >> s.vy;
        s.heading = number_after(p, "h"), s.fuel = number_after(p, "fuel"), s.distance = number_after(p, "d");
    }
    return s;
}

std::vector<LogLine> read_race_log(const std::string& run) {
    std::vector<LogLine> out;
    const std::filesystem::path dir = is::test::hazard_dump::run_dir(run, "race-0002");
    std::ifstream f(dir / "race.txt");
    std::string line;
    while (!dir.empty() && std::getline(f, line)) {
        if (line.empty() || (line[0] != 'E' && line[0] != 'P')) continue;
        std::istringstream split(line);
        std::string part;
        std::getline(split, part, '|');
        LogLine l;
        l.kind = line[0];
        l.frame = number_after(part, "f");
        l.phase = number_after(part, "eb5");
        while (l.ships < 4 && std::getline(split, part, '|')) l.ship[is::ix(l.ships++)] = logged_ship(part, l.kind);
        out.push_back(l);
    }
    const std::string skipped = "race-0002/" + run + " absent: skipped";
    if (out.empty()) MESSAGE(skipped);
    return out;
}

// The handicap that the gap rule gives after a flag, with the base of INI `Complex` 4 (races.md "The handicap h").
std::int16_t handicap_for(int gap) {
    return gap < -210 ? 4 : gap < -90 ? 3
                        : gap < -10   ? 2
                        : gap <= 40   ? 1
                                      : 0;
}

// Steers ship 1 without its threat search, its touches and its thrust's sounds.
class RacePilotOnly : public SteerHost {
public:
    explicit RacePilotOnly(Course& course) : r(course) {}
    void race_pilot(int ship, int full) override { ::is::world::race_pilot(r.c, r.w, ship, full != 0); }
    void hazard_step(int) override {}
    void touch(World&, int, std::int16_t) override {}
    Course& r;
};

}  // namespace

TEST_CASE("race pilot: the recorded ships' distances to their flags [ORACLE race-0002]") {
    // The word of a sample was stored by the last steer, up to three frames before it: on the way to a flag the distance
    // to its far corner, on the way to a tank the distance to the flag's own place.
    struct Count {
        int samples = 0, same = 0;
    };
    const auto distances = [](const std::string& run, int goal_pool) {
        Course r;
        r.ship().fuel = 100;  // so that no tank passed is given up
        Count n;
        LogLine at;
        for (const LogLine& l : read_race_log(run)) {
            if (l.kind == 'E') {
                at = l;
                continue;
            }
            for (std::size_t k = 1; k < 4 && static_cast<int>(k) < l.ships; ++k) {
                const LoggedShip &s = l.ship[k], &words = at.ship[k];
                if (at.phase != kRaceRuns || words.flag < 0 || words.goal_pool != goal_pool) continue;
                ++n.samples;
                bool found = false;
                for (int back = 0; back < 4 && !found; ++back) {
                    r.ship().checkpoint = static_cast<std::uint8_t>(words.flag);
                    r.w.race.tank[kRacer] = goal_pool == kPool4 ? static_cast<std::int16_t>(words.goal_rec) : std::int16_t{-1};
                    r.place(s.x - back * s.vx, s.y - back * s.vy, s.vx, s.vy);
                    r.object().size = 33;  // the EXCALIBUR's
                    (void)r.fly(goal_pool == kPool4);
                    found = std::abs(r.w.race.flag_distance[kRacer] - s.distance) <= 2;
                }
                n.same += found ? 1 : 0;
            }
        }
        return n;
    };
    const Count flags = distances("keys5", kPoolGatePosts);
    if (flags.samples == 0) return;
    CHECK(flags.samples == 638);
    CHECK(flags.same >= 580);  // the others fall on a flag just passed or on a wall
    const Count tanks = distances("parked", kPool4);
    CHECK(tanks.samples == 49);
    CHECK(tanks.same >= 38);  // measured to the far corner too, 11 would agree
}

TEST_CASE("race pilot: the recorded ship turns as the steer wants it to [ORACLE race-0002]") {
    // From each sample to the next, four frames on, the recorded heading against the step that the steer takes at the
    // first, with the handicap that the logged gaps give, and with one that is 5 worse.
    const std::vector<LogLine> log = read_race_log("keys5");
    if (log.empty()) return;
    struct Turns {
        int same = 0, opposite = 0;
    };
    const auto turns = [&log](std::int16_t worse) {
        Course r;
        r.w.race.laps = 100;  // never at its finish
        r.ship().turn = 20;
        RacePilotOnly host(r);
        Turns t;
        LoggedShip at;
        const LoggedShip* from = nullptr;
        int phase = kRaceNotShown;
        std::int16_t h = 0;
        for (const LogLine& l : log) {
            const LoggedShip& s = l.ship[kRacer];
            if (l.kind == 'E') {
                if (s.flag != at.flag && at.flag >= 0) h = handicap_for(s.gap);
                at = s;
                phase = l.phase;
                from = nullptr;
                continue;
            }
            if (phase != kRaceRuns || at.flag < 0 || at.lap >= 5) continue;
            if (from != nullptr) {
                r.w.race.tank[kRacer] = -1;
                r.w.race.handicap[kRacer] = add16(h, worse);
                r.ship().checkpoint = static_cast<std::uint8_t>(at.flag);
                r.place(from->x, from->y, from->vx, from->vy);
                r.object().size = 33;
                r.object().frame = static_cast<std::int16_t>(from->heading);
                steer_frame(r.w, r.c.flight, host, kRacer);
                const int step = (r.object().frame - from->heading + 24) % 16 - 8;
                const int recorded = (s.heading - from->heading + 24) % 16 - 8;
                if (step * recorded > 0) ++t.same;
                if (step * recorded < 0) ++t.opposite;
            }
            from = &s;
        }
        return t;
    };
    const Turns own = turns(0), worse = turns(5);
    CHECK(own.same >= 180);
    CHECK(own.opposite <= 15);
    CHECK(worse.opposite >= 50);
}

TEST_CASE("race pilot: the gaps and the handicap of a whole recorded race [ORACLE race-0002]") {
    // Every flag of both ships at the frame at which the log has it passed: the flags, the laps and the gap must follow.
    const std::vector<LogLine> log = read_race_log("keys5");
    if (log.empty()) return;
    Course r;
    r.w.race.base_handicap = 1;
    r.w.ship(0).checkpoint = 0;
    std::array<int, 2> flags{};
    for (const LogLine& l : log) {
        if (l.kind != 'E' || l.ship[kRacer].flag < 0) continue;
        CAPTURE(l.frame);
        r.g.game_frames = static_cast<std::uint32_t>(l.frame);
        for (int i = 0; i < 2; ++i) {
            const LoggedShip& s = l.ship[is::ix(i)];
            ShipRecord& own = r.w.ship(i);
            if (own.laps >= 5) continue;  // finished: a computer ship flies on, its laps word the thrust's limit
            if (ship_sb(own, pw::kCheckpoint) != s.flag && s.flag >= 0) {
                pass_flag(r.c, r.w, i);
                ++flags[is::ix(i)];
                CHECK(ship_sb(own, pw::kCheckpoint) == s.flag);
                const int gap = l.ship[kRacer].gap;
                CHECK(std::abs(r.w.race.gap[kRacer] - gap) <= 2);
                if (i == kRacer && std::abs(r.w.race.gap[kRacer] - gap) == 0) CHECK(r.w.race.handicap[kRacer] == handicap_for(gap));
            }
            if (own.laps < 0 && s.lap > 0) own.laps = sub16(0, own.laps);  // the line
            CHECK(own.laps == (s.lap > 5 ? 5 : s.lap));
        }
        if (l.phase == kRaceOver) break;
    }
    CHECK(flags[0] == 40);
    CHECK(flags[1] == 40);
}
