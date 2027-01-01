// The race from its line-up to its end (src/world/race.h; docs/re/races.md "The start", "Flags and laps", "The place",
// "The finish and the end"). The numbers are worked from the listing by hand or by a script of its own, and where a
// recording has them they are the recording's. Portable, no bulk.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "doctest.h"
#include "race_world.h"
#include "world/pilot.h"
#include "world/race.h"
#include "world/roster_build.h"

using namespace is::world;
using is::test::PlacedSound;
using is::test::RaceWorld;

namespace {

// Every frame of the line-up and the countdown's calls of every 9th frame, at the heading `heading` of the last ship.
CountdownShown::What count_with_heading(RaceWorld& r, std::int16_t heading) {
    r.w.ship_object(r.w.last_ship).frame = heading;
    return step_countdown(r.c, r.w).what;
}

// A race before its gun, with the course not shown yet.
void before_the_gun(RaceWorld& r) {
    r.w.race.started = 0;
    r.w.race.phase = kRaceNotShown;
}

}  // namespace

// ---- the start

TEST_CASE("race: a ship climbs to its place above the gate, stops and turns to the right [BYTES seg13:0x545-0x614]") {
    RaceWorld r(0, 4, 5);
    before_the_gun(r);
    // The view stands on the player; gate y 7000. Ship i stops when it is less than gateY - ((90 + 40·(3 - i)) << 1)
    // pixels down the screen: more than 1440 + 640·(3 - i) units above the gate.
    r.view.x0l = 13000 - 512 * 8;
    r.view.y0l = 3640 - 341 * 8;
    for (int i = 0; i < 4; ++i) {
        CAPTURE(i);
        ObjectRecord& o = r.w.ship_object(i);
        const int place = 7000 - 1440 - 640 * (3 - i);
        r.put(i, 12980, 6000, 7, -30);
        o.frame = 2;
        r.at_frame(100);
        line_up_ship(r.c, r.w, i, place);  // not above it yet
        CHECK(o.vy == -30);                // a faster climb is kept
        CHECK(o.frame == 2);
        o.vy = 5;
        line_up_ship(r.c, r.w, i, place);
        CHECK(o.vy == -20);
        CHECK(o.vx == 7);
        r.at_frame(101);
        line_up_ship(r.c, r.w, i, place - 8);
        CHECK(o.vy == 0);
        CHECK(o.vx == 0);
        CHECK(o.frame == 2);  // the heading turns every fifth frame
        for (const std::uint32_t frame : {105u, 110u, 115u}) {
            r.at_frame(frame);
            line_up_ship(r.c, r.w, i, place - 8);
        }
        CHECK(o.frame == 4);  // and no further than to the right
        // The player's picture at each of his three steps, by the line-up and by the redraw seg13:0x6716 after it; none at
        // another ship's [BYTES seg13:0x5e7-0x605].
        CHECK(r.host.player_sprites == 6);
    }
    // While it still appears block by block, a ship does not turn.
    ObjectRecord& o = r.w.ship_object(3);
    o.frame = 0;
    o.vanish_state = 2;
    r.at_frame(120);
    line_up_ship(r.c, r.w, 3, 7000 - 1448);
    CHECK(o.vy == 0);
    CHECK(o.frame == 0);
}

TEST_CASE("race: a ship's place in the line is the same in every window, at every Size and wherever the view stands [DESIGN ADR 0019 decision 5]") {
    struct Window {
        int width = 0, height = 0;
    };
    RaceWorld r(0, 4, 5);
    before_the_gun(r);
    for (const Window window : {Window{1920, 995}, Window{1024, 683}, Window{811, 495}, Window{640, 395}, Window{320, 100}})
        for (std::int16_t size = 0; size <= 2; ++size)
            for (const int view_y : {3580, 5530, 7000, 20000}) {
                CAPTURE(window.height);
                CAPTURE(size);
                CAPTURE(view_y);
                r.set_size(size);
                r.w.W = r.view.play_w = static_cast<std::int16_t>(window.width);
                r.w.H = r.view.play_h = static_cast<std::int16_t>(window.height);
                const int pixel = 16 >> size;
                r.view.x0l = 13000 - window.width * pixel / 2;
                r.view.y0l = view_y - window.height * pixel / 2;
                for (int i = 0; i < 4; ++i) {
                    CAPTURE(i);
                    ObjectRecord& o = r.w.ship_object(i);
                    const auto climbs_from = [&](int y) {
                        r.put(i, 12980, y - 30, 0, -30);
                        o.scr_x = o.scr_y = -1000;  // outside the activity box: no picture
                        line_up_ship(r.c, r.w, i, static_cast<std::int16_t>(y));
                        return o.vy != 0;
                    };
                    const int place = 7000 - 1440 - 640 * (3 - i);
                    CHECK(climbs_from(7000));
                    CHECK(climbs_from(place));
                    CHECK_FALSE(climbs_from(place - pixel));
                    CHECK_FALSE(climbs_from(place - 2000));  // one that was pushed up stays there
                }
            }
}

TEST_CASE("race: the countdown goes by the last ship that is still in play [BYTES seg11:0x4630-0x463e] [DESIGN ADR 0019 decision 5]") {
    RaceWorld r(0, 4, 5);
    before_the_gun(r);
    for (int i = 0; i < 4; ++i) r.w.ship_object(i).frame = 4;
    const auto counts = [&r] {
        r.w.race.countdown = 7;
        (void)step_countdown(r.c, r.w);
        return r.w.race.countdown == 8;
    };
    CHECK(counts());
    // The last ship spins at its end, or is gone: the one before it counts.
    r.w.ship_object(3).frame = 9;
    CHECK_FALSE(counts());
    r.w.ship(3).alive = 0;
    CHECK(counts());
    r.w.ship_object(3).state = 1;
    CHECK(counts());
    r.w.ship_object(2).frame = 3;
    CHECK_FALSE(counts());
    r.w.ship_object(2).state = 1;
    CHECK(counts());
    // A ship that has still to come in is waited for, whatever became of the others.
    r.w.ship_object(3).state = kStateOffWorld;
    r.w.ship_object(3).frame = 4;
    r.w.ship(3).alive = 1;
    CHECK_FALSE(counts());
    // But not an Interceptor that lies off the world after its end: it comes when it is called.
    r.w.ship(3).design_index = 3;
    set_design_team(r.w, 3, kTeamEnforcers);
    set_ship_sb(r.w.ship(3), pw::kClass, 1);
    CHECK(counts());
    // Without a ship in play nothing counts, and the gun goes off for the ships that are left.
    for (int i = 0; i < 2; ++i) r.w.ship_object(i).state = 1;
    CHECK_FALSE(counts());
    r.w.ship_object(0).state = 0;
    for (int k = 0; k < 17; ++k) (void)step_countdown(r.c, r.w);
    CHECK(r.w.race.started == 1);
}

TEST_CASE("race: the countdown runs while the last ship stands in line [BYTES seg11:0x4630-0x487c]") {
    using What = CountdownShown::What;
    RaceWorld r(0, 2, 5);
    before_the_gun(r);
    r.w.race.countdown = 9;
    CHECK(count_with_heading(r, 3) == What::kNothing);
    CHECK(r.w.race.countdown == 0);
    CHECK(r.w.race.phase == kRaceNotShown);
    CHECK(r.host.played.empty());
    // The first count shows the course; a ship that is knocked round sets the count back, and the course stays.
    CHECK(count_with_heading(r, 4) == What::kNothing);
    CHECK(r.w.race.phase == kRaceRuns);
    CHECK(r.host.played == std::vector<int>{0x14});
    CHECK(r.host.maps == std::vector<bool>{true});
    for (int k = 0; k < 5; ++k) (void)count_with_heading(r, 4);
    CHECK(r.w.race.countdown == 6);
    (void)count_with_heading(r, 5);
    CHECK(r.w.race.countdown == 0);
    r.host.played.clear();
    r.host.sounds.clear();
    r.at_frame(700);
    r.w.race.timed.fill(true);  // an older race's finishes
    std::vector<std::pair<int, What>> shown;
    for (int k = 1; k <= 17; ++k) {
        const What what = count_with_heading(r, 4);
        if (what != What::kNothing) shown.emplace_back(k, what);
        CHECK(r.w.race.started == (k == 17 ? 1 : 0));
    }
    CHECK(shown == std::vector<std::pair<int, What>>{{5, What::kThree}, {9, What::kTwo}, {13, What::kOne}, {16, What::kGo}, {17, What::kErase}});
    CHECK(r.host.played == std::vector<int>{0x6e, 0x6e, 0x6e, 0x6e, 0x6e, 0x1f});
    CHECK(r.host.sounds == std::vector<PlacedSound>{{0x75, -80, 341, 4}, {0x75, 1064, 341, 4}, {0x75, 512, 341, 4}});
    CHECK(r.host.tracks == std::vector<std::pair<int, int>>{{4, 1}});
    CHECK(r.host.maps.size() == 1);
    for (const std::size_t i : {std::size_t{0}, std::size_t{1}}) CHECK(r.w.race.start[i] == 700);
    CHECK(std::none_of(r.w.race.timed.begin(), r.w.race.timed.end(), [](bool t) { return t; }));
    // After the gun the step does nothing.
    CHECK(count_with_heading(r, 4) == What::kNothing);
    CHECK(r.w.race.countdown == 17);
}

TEST_CASE("race: a next race whose ships stand in line at the first count never starts, as in the original [BYTES seg11:0x4639-0x487c]") {
    RaceWorld r(0, 2, 5);
    before_the_gun(r);
    r.w.race.countdown = 17;
    for (int k = 0; k < 40; ++k) (void)count_with_heading(r, 4);
    CHECK(r.w.race.started == 0);
    CHECK(r.w.race.countdown == 57);
}

// ---- the flags

TEST_CASE("race: the player's flag test at its edges [BYTES seg4:0x27b6-0x2acf]") {
    // The distance and the verdict by a script from the listing's arithmetic: the cosine toward the flag before must be
    // below 0 and the one toward the next flag above it.
    const struct {
        int course = 0;
        std::int16_t size = 0;
        int flag = 0, x = 0, y = 0;
        int distance = 0;
        bool passes = false;
    } cases[] = {
        {0, 1, 0, 19350, 6000, 19, false},
        {0, 1, 0, 19660, 6000, 20, true},
        {0, 1, 0, 19500, 6300, 38, false},
        {0, 1, 0, 19660, 5840, 28, false},
        {0, 1, 0, 19660, 5500, 65, false},
        {0, 1, 0, 19507, 6000, 1, false},
        {0, 1, 0, 19508, 6000, 1, true},
        {0, 1, 1, 18990, 11090, 11, true},
        {0, 0, 0, 19660, 6000, 20, true},
        {0, 2, 0, 19660, 6000, 20, true},
        {0, 1, 4, 9250, 18563, 339, true},
        {0, 1, 1, 20348, 11147, 169, true},
        {0, 2, 4, 9865, 17844, 220, false},
        {2, 1, 13, 7629, 13145, 346, false},
        {0, 0, 1, 17277, 10968, 216, false},
        {2, 2, 10, 12600, 22528, 320, false},
        {1, 1, 2, 22036, 19151, 69, true},
        {0, 1, 1, 17837, 10982, 146, true},
        {0, 2, 0, 21467, 4218, 332, false},
        {1, 0, 8, 4547, 11994, 68, false},
        {0, 1, 2, 16800, 19138, 338, false},
        {0, 2, 6, 7519, 9017, 189, false},
    };
    for (const auto& t : cases) {
        CAPTURE(t.course);
        CAPTURE(t.size);
        CAPTURE(t.flag);
        CAPTURE(t.x);
        RaceWorld r(t.course, 1, 5);
        r.set_size(t.size);
        r.w.ship(0).checkpoint = static_cast<std::uint8_t>(t.flag);
        r.put(0, t.x, t.y);
        const std::uint32_t before = r.rng.state();
        race_player_flags(r.c, r.w);
        CHECK(r.w.race.flag_distance[0] == t.distance);
        CHECK(r.host.played == (t.passes ? std::vector<int>{2} : std::vector<int>{}));
        CHECK(r.rng.state() == before);  // nearer than 350 no number is drawn
    }
}

TEST_CASE("race: a player 350 pixels and more from his flag draws one number a frame [BYTES seg4:0x2943-0x295a]") {
    RaceWorld r(0, 1, 5);
    r.rng.srand(0x1a21);
    is::shell::Rng same = r.rng;
    int passed = 0;
    for (int k = 0; k < 200; ++k) {
        CAPTURE(k);
        r.w.ship(0).checkpoint = 0;
        r.put(0, 22300, 6000);
        r.host.played.clear();
        race_player_flags(r.c, r.w);
        const bool tested = same.rand() % 5 == 0;
        CHECK(r.rng.state() == same.state());
        CHECK(r.host.played.size() == (tested ? 1u : 0u));
        passed += tested ? 1 : 0;
    }
    CHECK(passed > 20);
    CHECK(r.w.race.flag_distance[0] == 350);
    // One pixel nearer the test runs without a draw.
    r.w.ship(0).checkpoint = 0;
    r.put(0, 22299, 6000);
    race_player_flags(r.c, r.w);
    CHECK(r.rng.state() == same.state());
    CHECK(r.w.ship(0).checkpoint == 1);
}

TEST_CASE("race: the first frame of a race makes the first flag and no lap of the set-up's words [BYTES seg4:0x2798-0x27a4]") {
    RaceWorld r(0, 1, 5);
    r.w.race.phase = kRaceNotShown;
    r.w.ship(0).checkpoint = kCheckpointUnset;
    r.w.ship(0).laps = 90;  // the thrust routine's speed limit
    race_player_flags(r.c, r.w);
    CHECK(r.w.ship(0).checkpoint == 0);
    CHECK(r.w.ship(0).laps == 0);
    r.w.race.phase = kRaceOver;
    r.w.ship(0).checkpoint = kCheckpointOffCourse;
    const std::uint32_t before = r.rng.state();
    race_player_flags(r.c, r.w);  // after the race nothing is tested or drawn
    CHECK(r.w.ship(0).checkpoint == kCheckpointOffCourse);
    CHECK(r.rng.state() == before);
}

TEST_CASE("race: the player's passages, the others' gaps and his laps [BYTES seg4:0x2aed-0x2c0c]") {
    RaceWorld r(0, 4, 5);
    RaceState& s = r.w.race;
    s.set_passage(1, 0, 0, 480);  // ship 1 was there first, ship 2 not yet, ship 3 is out of play
    s.set_passage(3, 0, 0, 470);
    s.gap = {kGapNone, kGapNone, -7, -9};
    r.w.ship_object(3).state = 1;
    r.at_frame(500);
    r.put_past_flag(0, 160);
    race_player_flags(r.c, r.w);
    CHECK(r.w.ship(0).checkpoint == 1);
    CHECK(s.passage(0, 0, 0) == 500);
    CHECK(s.gap[0] == kGapNone);
    CHECK(s.gap[1] == -20);
    CHECK(s.gap[2] == kGapYouPassed);
    CHECK(s.gap[3] == kGapYouPassed);
    for (std::uint32_t f = 1; f < 8; ++f) {
        r.at_frame(500 + 100 * f);
        r.put_past_flag(0, 160);
        race_player_flags(r.c, r.w);
    }
    CHECK(r.w.ship(0).checkpoint == 0);
    CHECK(r.w.ship(0).laps == -1);
    CHECK(s.passage(0, 0, 7) == 1200);
    // All flags again without the line: the lap has to be done once more.
    for (std::uint32_t f = 0; f < 8; ++f) {
        r.at_frame(1300 + 100 * f);
        r.put_past_flag(0, 160);
        race_player_flags(r.c, r.w);
    }
    CHECK(r.w.ship(0).laps == 0);
    CHECK(s.passage(0, 0, 0) == 1300);
    // A finished player's flags count no more, and he hears each.
    r.w.ship_object(0).race_status = kFinished;
    r.put_past_flag(0, 160);
    r.host.played.clear();
    race_player_flags(r.c, r.w);
    race_player_flags(r.c, r.w);
    CHECK(r.w.ship(0).checkpoint == 0);
    CHECK(r.host.played == std::vector<int>{2, 2});
}

TEST_CASE("race: a computer ship at its flag: the sound, its gap, its handicap and its next goal [BYTES seg4:0x1f25-0x21a7]") {
    RaceWorld r(0, 2, 5);
    RaceState& s = r.w.race;
    // The gap to the player at the flag, and the handicap it gives over the base 2.
    const std::pair<int, std::int16_t> steps[] = {{-211, 5}, {-210, 4}, {-91, 4}, {-90, 3}, {-11, 3}, {-10, 2}, {0, 2}, {40, 2}, {41, 1}, {300, 1}};
    for (const auto& step : steps) {
        CAPTURE(step.first);
        r.w.ship(1).checkpoint = 3;
        s.set_passage(0, 0, 3, 5000);
        r.at_frame(static_cast<std::uint32_t>(5000 + step.first));
        r.host.sounds.clear();
        pass_flag(r.c, r.w, 1);
        CHECK(s.gap[1] == step.first);
        CHECK(s.handicap[1] == step.second);
        CHECK(r.w.ship(1).checkpoint == 4);
        CHECK(r.w.ship(1).goal_pool == 8);
        CHECK(r.w.ship(1).goal_rec == 6);
        CHECK(r.host.sounds == std::vector<PlacedSound>{{2, 8, 5, 1}});
    }
    // Where the player has not been, a ship that was behind has passed him, and one ahead keeps its gap.
    pass_flag(r.c, r.w, 1);
    CHECK(s.gap[1] == kGapPassedYou);
    CHECK(s.handicap[1] == 5);
    s.gap[1] = -40;
    pass_flag(r.c, r.w, 1);
    CHECK(s.gap[1] == -40);
    // In the demo a ship flies its best.
    r.w.player_game = r.g.player_game = 0;
    pass_flag(r.c, r.w, 1);
    CHECK(s.handicap[1] == 0);
    // The last flag: the line is ahead.
    CHECK(r.w.ship(1).checkpoint == 7);
    pass_flag(r.c, r.w, 1);
    CHECK(r.w.ship(1).checkpoint == 0);
    CHECK(r.w.ship(1).goal_rec == 2);
    CHECK(r.w.ship(1).laps == -1);
    // After its finish it flies on round the course, and nothing is written down.
    r.w.ship_object(1).race_status = kFinished;
    r.w.ship(1).laps = 84;
    s.gap[1] = 12;
    for (int k = 0; k < 8; ++k) pass_flag(r.c, r.w, 1);
    CHECK(r.w.ship(1).checkpoint == 0);
    CHECK(r.w.ship(1).laps == -85);
    CHECK(s.gap[1] == 12);
    CHECK(s.handicap[1] == 0);
}

// ---- the line

TEST_CASE("race: where and how the line counts [BYTES seg4:0x2c5f-0x2cdd seg4:0x24a7-0x2523]") {
    // Lazy Loop: the gate's right post column at 13000, the line from y 3000 to 6000, a ship of 264 units.
    const struct {
        int x = 0, y = 0, vx = 0;
        bool counts = false;
    } cases[] = {
        {13350 - 264, 4000, 10, false},
        {13351 - 264, 4000, 10, true},
        {14999, 4000, 10, true},
        {15000, 4000, 10, false},
        {14000, 3000 - 264, 10, false},
        {14000, 3001 - 264, 10, true},
        {14000, 5999, 10, true},
        {14000, 6000, 10, false},
        {14000, 4000, 0, false},
        {14000, 4000, -10, false},
        {14000, 4000, 1, true},
    };
    for (const auto& t : cases) {
        CAPTURE(t.x);
        CAPTURE(t.y);
        CAPTURE(t.vx);
        for (const int ship : {0, 1}) {
            CAPTURE(ship);
            RaceWorld r(0, 2, 5);
            r.w.ship(ship).laps = -1;
            r.w.race.crossing[static_cast<std::size_t>(ship)] = 400;
            r.at_frame(1000);
            r.put(ship, t.x, t.y, t.vx);
            if (ship == 0)
                race_player_flags(r.c, r.w);
            else
                cross_line(r.c, r.w, 1);
            CHECK(r.w.ship(ship).laps == (t.counts ? 1 : -1));
            CHECK(r.w.race.best_lap[static_cast<std::size_t>(ship)] == (t.counts ? 600 : 0));
            // A ship without all its flags does not count.
            r.w.ship(ship).laps = 0;
            cross_line(r.c, r.w, ship);
            CHECK(r.w.ship(ship).laps == 0);
        }
    }
}

TEST_CASE("race: the laps, the best of them and the voice before the last [BYTES seg4:0x2ce1-0x2d66]") {
    RaceWorld r(0, 2, 5);
    RaceState& s = r.w.race;
    s.start[0] = s.crossing[0] = s.crossing_before[0] = 423;
    // The player's crossings of the recorded race keys5 [ORACLE race-0002].
    const struct {
        std::uint32_t frame = 0, best = 0;
    } laps[] = {{982, 559}, {1488, 506}, {2104, 506}, {2613, 506}};
    std::int16_t lap = 0;
    std::uint32_t last = 423;
    for (const auto& l : laps) {
        r.w.ship(0).laps = static_cast<std::int16_t>(-1 - lap);
        r.at_frame(l.frame);
        r.put_on_line(0);
        r.host.played.clear();
        race_player_flags(r.c, r.w);
        ++lap;
        CHECK(r.w.ship(0).laps == lap);
        CHECK(s.crossing[0] == l.frame);
        CHECK(s.crossing_before[0] == last);
        CHECK(s.best_lap[0] == l.best);
        last = l.frame;
        CHECK(r.host.played == (lap == 4 ? std::vector<int>{0x72, 0x4f} : std::vector<int>{0x72}));
        race_player_flags(r.c, r.w);  // in the strip still, and no crossing more
        CHECK(r.w.ship(0).laps == lap);
    }
    // A computer ship's crossing sounds at the ship, and the voice is not for it.
    r.w.ship(1).laps = -4;
    r.put_on_line(1);
    r.host.played.clear();
    cross_line(r.c, r.w, 1);
    CHECK(r.host.sounds == std::vector<PlacedSound>{{0x72, 14, 1, 1}});
    CHECK(r.host.played.empty());
    // Its step ends with the next think 60 ms on [BYTES seg4:0x2754-0x276a].
    r.g.now = 5000;
    cross_line(r.c, r.w, 1);
    CHECK(r.w.ship(1).replan_at.get() == 5060);
}

// ---- the place

TEST_CASE("race: the place counts the ships further on, and at one flag the nearer [BYTES seg4:0x8b82-0x8c77]") {
    RaceWorld r(0, 4, 5);
    RaceState& s = r.w.race;
    const auto stand = [&r](int ship, int laps, int flag, int distance) {
        r.w.ship(ship).laps = static_cast<std::int16_t>(laps);
        r.w.ship(ship).checkpoint = static_cast<std::uint8_t>(flag);
        r.w.race.flag_distance[static_cast<std::size_t>(ship)] = static_cast<std::int16_t>(distance);
    };
    stand(0, 1, 3, 100);
    stand(1, 1, 4, 900);  // a flag ahead
    stand(2, 1, 3, 99);   // nearer to the same flag
    stand(3, 1, 3, 100);  // level: not ahead
    count_place(r.w);
    CHECK(s.place == 3);
    CHECK(race_leader(r.w) == 1);
    // The line ahead counts as the lap done: -2 and flag 0 is two laps.
    stand(3, -2, 0, 500);
    count_place(r.w);
    CHECK(s.place == 4);
    CHECK(race_leader(r.w) == 3);
    // Ships that are gone or dead do not count.
    r.w.ship_object(3).state = 1;
    r.w.ship(1).alive = 0;
    count_place(r.w);
    CHECK(s.place == 2);
    CHECK(race_leader(r.w) == 2);
    // A finished computer ship's speed limit puts it far ahead for the guns.
    r.w.ship(1).alive = 1;
    stand(1, 90, 0, 0);
    CHECK(race_leader(r.w) == 1);
    // After the player's finish the place stands.
    s.place = 2;
    r.w.ship_object(0).race_status = kFinished;
    stand(0, 0, 0, 0);
    count_place(r.w);
    CHECK(s.place == 2);
}

TEST_CASE("race: the leader of ships at one flag is the nearest, the first of two level ones [BYTES seg4:0x8cbe-0x8ced]") {
    RaceWorld r(0, 3, 5);
    r.w.race.flag_distance = {40, 30, 30};
    CHECK(race_leader(r.w) == 1);
    // Before a ship's first flag test its flag is none, -1, where the search starts: no ship leads.
    for (int i = 0; i < 3; ++i) r.w.ship(i).checkpoint = kCheckpointUnset;
    CHECK(race_leader(r.w) == -1);
    for (int i = 0; i < 3; ++i) r.w.ship_object(i).state = 100;
    CHECK(race_leader(r.w) == -1);
}

// ---- the finish

namespace {

// The player over the line with his last lap behind him, at frame 2400 of a race that began at 810, as the place `place`.
void finish_as(RaceWorld& r, std::int16_t place) {
    r.w.race.start.fill(810);
    r.w.race.place = place;
    r.w.ship(0).laps = static_cast<std::int16_t>(-r.w.race.laps);
    r.at_frame(2400);
    r.put_on_line(0);
    race_player_flags(r.c, r.w);
}

struct Ended {
    int goal_pool = 0, goal_rec = 0, status = 0;
    bool operator==(const Ended& o) const { return goal_pool == o.goal_pool && goal_rec == o.goal_rec && status == o.status; }
};
Ended ended(RaceWorld& r, int ship) {
    CHECK(r.w.ship(ship).checkpoint == kCheckpointOffCourse);
    return {r.w.ship(ship).goal_pool, r.w.ship(ship).goal_rec, r.w.ship_object(ship).race_status};
}

}  // namespace

TEST_CASE("race: the bonus by place, ships, difficulty and the competitors' speed [BYTES seg4:0x2e98-0x2efc] [ORACLE race-0002]") {
    const struct {
        std::int16_t place = 0;
        int ships = 0;
        std::int16_t difficulty = 0, opponent = 0;
        std::uint32_t bonus = 0;
    } cases[] = {
        {1, 2, 0, 2, 13500},  // placed5: first of two
        {1, 4, 0, 2, 20500},  // gp5: first of four
        {2, 2, 0, 2, 0},      // keys5: second of two
        {2, 4, 0, 2, 7600},
        {2, 3, 2, 0, 8200},
        {1, 4, 2, 0, 27500},
        {1, 2, 0, 5, 12000},
        {1, 1, 0, 2, 0},      // alone
        {3, 4, 0, 2, 0},
        {4, 4, 2, 0, 0},
    };
    for (const auto& t : cases) {
        CAPTURE(t.place);
        CAPTURE(t.ships);
        RaceWorld r(0, t.ships, 5);
        r.w.race.difficulty = t.difficulty;
        r.w.race.opponent = t.opponent;
        r.w.rating = 1953;
        finish_as(r, t.place);
        CHECK(r.w.score == t.bonus);
        CHECK(r.w.rating == 1953 + t.bonus);
        CHECK(r.w.race.start[0] == 1590);  // the gun's frame has become the time
        CHECK(r.w.ship_object(0).race_status == kFinished);
        // The place the race display counted last decides, not the ships' places now.
        CHECK(r.host.played == std::vector<int>(t.ships == 1 ? std::vector<int>{0x72, t.place == 1 ? 0x74 : 0x42, 0x14}
                                                             : std::vector<int>{0x72, t.place == 1 ? 0x74 : 0x42}));
    }
}

TEST_CASE("race: on a test track the race goes on until every ship in play has finished [BYTES seg4:0x2db0-0x2e02]") {
    RaceWorld r(0, 4, 5);
    r.w.ship(1).laps = -5;  // on its last lap's line: four laps done
    r.w.ship(2).laps = 84;  // finished, its laps word a speed limit
    r.w.ship_object(2).race_status = kFinished;
    r.w.ship(3).laps = 0;
    r.w.ship_object(3).state = 1;  // gone
    finish_as(r, 1);
    CHECK(r.w.race.phase == kRaceRuns);
    CHECK(r.host.messages.empty());
    CHECK(r.w.race.won == 0);
    CHECK(r.w.ship(0).checkpoint == 0);  // he goes on round the course
    // The last one's finish ends it, for every ship.
    r.w.race.start[1] = 810;
    r.at_frame(2500);
    r.put_on_line(1);
    r.host.played.clear();
    r.host.sounds.clear();
    cross_line(r.c, r.w, 1);
    CHECK(r.w.race.phase == kRaceOver);
    CHECK(r.w.race.start[1] == 1690);
    CHECK(r.host.sounds == std::vector<PlacedSound>{{0x72, 14, 1, 1}, {0x42, 14, 1, 1}});
    CHECK(r.host.played == std::vector<int>{0x69, 0x14});
    CHECK(r.host.maps == std::vector<bool>{false});
    for (const int ship : {0, 1, 2}) CHECK(ended(r, ship) == Ended{12, 0, kFinished});
    CHECK(ended(r, 3) == Ended{12, 0, kRaceStopped});
    CHECK(r.w.ship(3).goal_act == 2);
    CHECK(r.w.ship(3).goal_app == 2);
}

TEST_CASE("race: a finished player ends the race with a crossing more than 600 frames on [BYTES seg4:0x2c18-0x2c5b seg4:0x2e04-0x2e1a]") {
    RaceWorld r(2, 2, 5);
    finish_as(r, 1);
    CHECK(r.w.race.phase == kRaceRuns);
    CHECK(r.w.score == 13500);
    r.w.race.start[1] = 810;
    r.at_frame(3000);
    r.put(0, 3000, 23000);
    race_player_flags(r.c, r.w);
    CHECK(r.w.ship(0).laps == 5);
    r.at_frame(3001);
    race_player_flags(r.c, r.w);
    CHECK(r.w.ship(0).laps == -6);  // gp5 reads -6 too, 601 frames after the finish [ORACLE race-0002]
    CHECK(r.w.race.phase == kRaceRuns);
    // From the other side, which a racing ship may not.
    r.put_on_line(0);
    r.w.ship_object(0).vx = -40;
    r.host.played.clear();
    race_player_flags(r.c, r.w);
    CHECK(r.w.ship(0).laps == 6);
    CHECK(r.w.race.phase == kRaceOver);
    CHECK(r.w.score == 13500);               // worth nothing
    CHECK(r.w.race.start[0] == 1590);        // and no new time
    CHECK(r.w.race.crossing[0] == 2400);
    CHECK(r.host.played == std::vector<int>{0x72, 0x14});
    CHECK(ended(r, 0) == Ended{12, 0, kFinished});
    // The ship that had laps to go is stopped. Its start stays the gun's frame and is no time of its own.
    CHECK(ended(r, 1) == Ended{12, 0, kRaceStopped});
    CHECK(r.w.race.start[1] == 810);
    CHECK_FALSE(r.w.race.timed[1]);
    CHECK(r.w.race.timed[0]);
}

TEST_CASE("race: the first to finish ends a race for icons [BYTES seg4:0x2e24-0x2e93 seg4:0x2684-0x26aa]") {
    SUBCASE("the player first") {
        RaceWorld r(1, 3, 10);
        r.w.icons_b = 4;
        finish_as(r, 1);
        CHECK(r.w.race.phase == kRaceOver);
        CHECK(r.w.race.won == 1);
        CHECK(r.host.messages == std::vector<PlacedSound>{{0xba, 0, 7, 0}});
        CHECK(r.host.played == std::vector<int>{0x72, 0x74, 0x14});
        CHECK(ended(r, 0) == Ended{12, 0, kFinished});
        CHECK(ended(r, 1) == Ended{12, 0, kRaceStopped});
        CHECK(race_winner(r.w) == 0);
    }
    SUBCASE("the player first at the line with an older place") {
        RaceWorld r(1, 3, 10);
        r.w.icons_b = 4;
        finish_as(r, 2);
        CHECK(r.w.race.won == 0);
        CHECK(r.host.messages == std::vector<PlacedSound>{{0xbb, 0, 7, 0}});
        CHECK(r.w.score == 8 * 500 + (8 - 2) * 2 * 200);
    }
    SUBCASE("a computer ship first: the icons are its goal") {
        RaceWorld r(1, 3, 10);
        r.w.icons_b = 4;
        r.w.race.start.fill(810);
        r.w.ship(2).laps = -10;
        r.at_frame(6000);
        r.put_on_line(2);
        cross_line(r.c, r.w, 2);
        CHECK(r.w.race.phase == kRaceOver);
        CHECK(ended(r, 2) == Ended{0, 0, kFinished});
        CHECK(r.w.ship(2).goal_act == 2);
        CHECK(r.w.ship(2).goal_app == 2);
        CHECK(ended(r, 0) == Ended{12, 0, kRaceStopped});
        CHECK(ended(r, 1) == Ended{12, 0, kRaceStopped});
        CHECK(race_winner(r.w) == 2);
        // The player's own finish does not come any more.
        r.w.ship(0).laps = -10;
        r.put_on_line(0);
        race_player_flags(r.c, r.w);
        CHECK(r.w.ship_object(0).race_status == kRaceStopped);
    }
}

TEST_CASE("race: a player whose ship the computer flies gets the sounds of his place alone [BYTES seg4:0x260c-0x263e]") {
    RaceWorld r(0, 2, 1);
    r.w.race.start.fill(810);
    r.w.race.place = 1;
    r.w.ship(0).laps = -1;
    r.at_frame(1300);
    r.put_on_line(0);
    cross_line(r.c, r.w, 0);
    CHECK(r.host.played == std::vector<int>{0x74});
    CHECK(r.w.race.start[0] == 490);
    CHECK(r.w.score == 0);
    CHECK(r.w.race.phase == kRaceRuns);
    // His second crossing closes the race, here also without a look at whether it runs.
    r.at_frame(1901);
    cross_line(r.c, r.w, 0);
    CHECK(r.w.race.phase == kRaceOver);
    CHECK(r.w.race.start[0] == 490);
}

TEST_CASE("race: the cheat key's finish takes the laps as they are [BYTES seg11:0x73b2-0x73b9]") {
    RaceWorld r(0, 2, 5);
    r.w.race.start.fill(423);
    r.w.race.place = 1;
    r.w.icons_b = 1;
    r.at_frame(523);
    finish_player(r.c, r.w);
    CHECK(r.w.race.won == 1);
    CHECK(r.w.race.start[0] == 100);
    CHECK(r.w.score == 13500);
    CHECK(r.w.race.phase == kRaceOver);
    CHECK(race_winner(r.w) == 0);
}

TEST_CASE("race: ESC stops every ship, the finished ones too [BYTES seg11:0x6bb7-0x6c31] [ORACLE race-0002]") {
    RaceWorld r(0, 4, 5);
    r.w.race.start = {810, 2421, 2503, 810};
    for (const int ship : {1, 2}) r.w.ship_object(ship).race_status = kFinished;
    for (int i = 0; i < 4; ++i) r.w.ship(i).goal_act = r.w.ship(i).goal_app = 7;
    r.at_frame(3500);
    end_race_by_key(r.c, r.w);
    CHECK(r.w.race.phase == kRaceOver);
    CHECK(r.host.played == std::vector<int>{0x14});
    CHECK(r.host.maps == std::vector<bool>{false});
    for (int i = 0; i < 4; ++i) {
        CAPTURE(i);
        CHECK(ended(r, i) == Ended{12, 0, kRaceStopped});
        CHECK(r.w.ship(i).est_act == 2);
        CHECK(r.w.ship(i).est_app == 2);
        CHECK(r.w.ship(i).goal_act == 7);
        CHECK(r.w.ship(i).goal_app == 7);
    }
    // No time is made of the gun's frame.
    CHECK(r.w.race.start[0] == 810);
    CHECK(r.w.race.start[1] == 2421);
    CHECK(race_winner(r.w) == 0);  // nobody has finished any more, which reads 0
}

TEST_CASE("race: the end takes every wall's line off the screen [BYTES seg4:0x2f17-0x2f3d seg12:0x3efc-0x3f53]") {
    for (const bool by_key : {false, true}) {
        CAPTURE(by_key);
        RaceWorld r(0, 2, 5);
        const int posts = race_course(0).posts;
        for (int k = 0; k < posts; ++k) r.w.race.lines[static_cast<std::size_t>(k)].frames_left = 4;
        r.w.icons_b = 1;
        if (by_key)
            end_race_by_key(r.c, r.w);
        else
            finish_as(r, 1);
        // One pass for each post: the longest a line has still to stand is 4.
        for (int k = 0; k < posts; ++k) CHECK(r.w.race.lines[static_cast<std::size_t>(k)].frames_left == 4 - posts);
    }
}

TEST_CASE("race: the winner is the finished ship in play with the least time [BYTES seg4:0x8d47-0x8db0]") {
    RaceWorld r(0, 4, 5);
    r.w.race.start = {2600, 2500, 2400, 2500};
    for (int i = 0; i < 4; ++i) r.w.ship_object(i).race_status = kFinished;
    CHECK(race_winner(r.w) == 2);
    r.w.ship_object(2).state = 1;
    CHECK(race_winner(r.w) == 1);  // the first of two equal times
    r.w.ship(1).alive = 0;
    CHECK(race_winner(r.w) == 3);
    r.w.ship_object(3).race_status = kRaceStopped;
    CHECK(race_winner(r.w) == 0);
    // A time of 1000000 frames and more is none.
    r.w.ship_object(0).race_status = kRaceStopped;
    r.w.ship_object(3).race_status = kFinished;
    r.w.race.start[3] = 1000000;
    CHECK(race_winner(r.w) == 0);
    r.w.race.start[3] = 999999;
    CHECK(race_winner(r.w) == 3);
}

TEST_CASE("race: at the wave's end a computer winner gets the icons that are left [BYTES seg9:0x6be3-0x6c59]") {
    RaceWorld r(0, 3, 5);
    r.w.pools.resize(kPoolIcons, 3);
    r.w.pools.set_in_use(kPoolIcons, 3);
    r.w.pools.rec(kPoolIcons, 1).state = 1;  // taken
    r.w.pools.rec(kPoolIcons, 2).damage = 105;
    for (int i = 0; i < 3; ++i) r.w.ship(i).goal_pool = 12;
    r.w.ship(0).goal_pool = 0;  // never the player
    r.w.ship(2).goal_pool = 0;
    r.w.ship(2).resources = 5;
    r.w.ship_object(2).state = 1;  // it need not be there
    credit_race_icons(r.w);
    CHECK(r.w.ship(2).resources == 5 + 100 + 55);
    CHECK(r.w.ship(2).captured == 2);
    CHECK(r.w.ship(0).captured == 0);
    CHECK(r.w.ship(1).captured == 0);
    CHECK(r.w.icons_captured == 2);
}
