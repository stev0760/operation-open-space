// The race display seg11:0x41bc (src/hud/race_display.h): its lines with their conditions, places and colours by the
// listing, and every line that the recorded races drew [ORACLE race-0002]; the watch's texts of the same races.
#include "doctest.h"

#include <cstdint>
#include <string>
#include <vector>

#include "hud/activity.h"
#include "hud/race_display.h"
#include "hud_fakes.h"
#include "race_recording.h"
#include "race_strings.h"
#include "race_world.h"
#include "world/race_time.h"
#include "world/roster_build.h"

using namespace is;
using namespace is::hud;
using hudtest::Call;
using hudtest::RecordingCanvas;
using test::race_string;

namespace {

// A race of five laps with the player alone in line, before the gun, and its display at (143, 688) of the screen.
struct Display {
    test::RaceWorld race{0, 2, 5};
    RecordingCanvas canvas;
    RaceScreen screen;
    Display() {
        race.w.handover.directory = "Lazy Loop";
        race.w.race.started = 0;
        screen.canvas = &canvas;
        screen.panel = {143, 688, 271, 76};
        screen.play = {68, 78, 956, 663};
        screen.lang = race_string;
    }
    void draw(bool full, bool show) { race_display(race.c, race.w, screen, full, show); }
    std::vector<Call> texts() const { return canvas.of(Call::kText); }
};

// A text at its line of the panel.
bool line_is(const Call& c, int y, Colour colour, const std::string& text) {
    return c.x == 1 && c.y == y && c.colour == colour && c.text == text && c.dst == Img::kScreen && c.align == 0;
}

}  // namespace

TEST_CASE("race display: the repaint before the gun [BYTES seg11:0x41d4-0x439a seg11:0x4605-0x462b]") {
    Display d;
    d.draw(true, true);
    const auto t = d.texts();
    REQUIRE(t.size() == 3);
    CHECK(line_is(t[0], 0, 0x0000ff00, "5 LAP RACE - Lazy Loop"));
    CHECK(line_is(t[1], 18, 0x0000ffff, "1ST PLACE 5 LAPS TO GO   "));
    CHECK(line_is(t[2], 46, 0x0000ff00, "PREPARE TO RACE"));
    for (const Call& c : t) CHECK_FALSE(c.opaque);
    // The view is the repaint's and stays as it is.
    CHECK(d.canvas.of(Call::kView).empty());
    CHECK(d.canvas.of(Call::kNoView).empty());
    // The new place line clears its place first [BYTES seg11:0x436b-0x437b].
    const auto p = d.canvas.of(Call::kPat);
    REQUIRE(p.size() == 1);
    CHECK(p[0].x == 1);
    CHECK(p[0].y == 18);
    CHECK(p[0].w == 270);
    CHECK(p[0].h == 14);
    CHECK(p[0].rop == kBlackness);
}

TEST_CASE("race display: on a display of one bit only the title is white") {
    Display d;
    d.screen.monochrome = true;
    d.draw(true, true);
    CHECK(d.texts()[0].colour == 0x00ffffff);
    CHECK(d.texts()[1].colour == 0x0000ffff);
    CHECK(d.texts()[2].colour == 0x0000ff00);
}

TEST_CASE("race display: the 9th frame draws on black in the panel's view, without the title") {
    Display d;
    d.race.w.race.started = 1;
    d.race.w.race.start[0] = d.race.w.race.crossing[0] = d.race.w.race.crossing_before[0] = 423;
    d.race.at_frame(432);
    d.draw(false, true);
    const auto t = d.texts();
    REQUIRE(t.size() == 3);
    CHECK(line_is(t[0], 18, 0x0000ffff, "1ST PLACE 5 LAPS TO GO   "));
    CHECK(line_is(t[1], 60, 0x0000ff00, "LAP 1  TIME: 00:00:25  "));  // 9 frames of 27.8 ms
    CHECK(line_is(t[2], 46, 0x0000ff00, "RACE TIME: 00:00:25  "));
    for (const Call& c : t) {
        CHECK(c.opaque);
        CHECK(c.back == 0);
    }
    const auto v = d.canvas.of(Call::kView);
    REQUIRE(v.size() == 1);
    CHECK(v[0].x == 143);
    CHECK(v[0].y == 688);
    CHECK(v[0].w == 271);
    CHECK(v[0].h == 76);
    CHECK(d.canvas.of(Call::kNoView).size() == 1);
    // The place line stands as it was and is drawn again without the box.
    d.canvas.calls.clear();
    d.draw(false, true);
    CHECK(d.canvas.of(Call::kPat).empty());
    CHECK(d.texts().size() == 3);
}

TEST_CASE("race display: the laps that are left [BYTES seg11:0x429c-0x433c]") {
    Display d;
    world::World& w = d.race.w;
    w.race.place = 2;
    const auto text = [&](int laps, int status) {
        w.ship(0).laps = static_cast<std::int16_t>(laps);
        w.ship_object(0).race_status = static_cast<std::uint8_t>(status);
        return place_text(w, race_string);
    };
    CHECK(text(3, 0) == "2ND PLACE 5 LAPS TO GO   ");  // before the gun the lap word does not count
    w.race.started = 1;
    CHECK(text(0, 0) == "2ND PLACE 5 LAPS TO GO   ");
    CHECK(text(-1, 0) == "2ND PLACE 5 LAPS TO GO   ");  // past the last flag, the line ahead
    CHECK(text(1, 0) == "2ND PLACE 4 LAPS TO GO   ");
    CHECK(text(4, 0) == "2ND PLACE  LAST LAP");
    CHECK(text(-5, 0) == "2ND PLACE  LAST LAP");
    CHECK(text(5, 0) == "2ND PLACE");  // none left
    CHECK(text(5, 2) == "2ND PLACE");
    CHECK(text(1, 1) == "2ND PLACE");  // stopped
    CHECK(text(6, 0) == "2ND PLACE -1 LAPS TO GO   ");  // the original tests for 0 alone
    w.race.place = 11;
    CHECK(text(5, 0) == "11TH PLACE");
}

TEST_CASE("race display: the lap's time stands for 140 frames after the line, and after the finish [BYTES seg11:0x4422-0x44d3]") {
    Display d;
    world::World& w = d.race.w;
    w.race.started = 1;
    w.ship(0).laps = 1;
    w.race.start[0] = 423;
    w.race.crossing[0] = 982;
    w.race.crossing_before[0] = 423;
    const auto lap = [&](std::uint32_t frame) { return race_lines(w, frame, race_string)[1].text; };
    CHECK(lap(1000) == "LAP 2  TIME: 00:00:50  ");  // no best lap yet: the running one
    w.race.best_lap[0] = 559;
    CHECK(lap(982) == "LAP 1  TIME: 00:15:54  ");
    CHECK(lap(1121) == "LAP 1  TIME: 00:15:54  ");
    CHECK(lap(1122) == "LAP 2  TIME: 00:03:89  ");
    w.ship_object(0).race_status = world::kFinished;
    w.ship(0).laps = 5;
    CHECK(lap(9000) == "LAP 5  TIME: 00:15:54  ");
    w.race.start[0] = 2697;
    CHECK(race_lines(w, 9000, race_string)[2].text == "FINAL TIME: 01:14:97  ");
    CHECK(race_lines(w, 9000, race_string)[0].text == "BEST LAP: 00:15:54  ");
    CHECK(race_lines(w, 9000, race_string)[0].y == 32);
}

TEST_CASE("race display: a race that ended without the player shows the gun's frame as his time [ORACLE race-0002]") {
    Display d;
    world::World& w = d.race.w;
    w.race.started = 1;
    w.race.start[0] = w.race.crossing[0] = w.race.crossing_before[0] = 810;
    w.ship_object(0).race_status = world::kRaceStopped;
    const auto lines = race_lines(w, 6000, race_string);
    CHECK(lines[0].text.empty());
    CHECK(lines[1].text == "LAP 5  TIME: ---:---:---  ");
    CHECK(lines[2].text == "FINAL TIME: 00:22:51  ");
}

TEST_CASE("race display: the title cuts the directory for the next repaint [BYTES seg11:0x4223-0x4249]") {
    Display d;
    const auto next = [&](const std::string& directory) {
        d.race.w.handover.directory = directory;
        d.draw(true, true);
        return d.race.w.handover.directory;
    };
    CHECK(next("E:\\TOOLS\\") == "E:\\TOOLS\\");
    CHECK(next("D:\\FAST - RACE\\") == "D:\\FAST");
    CHECK(next("D:\\A-B-C\\") == "D:\\A-");  // the last '-', and the character before it goes too
    CHECK(next("A--") == "A--");             // not in the first three
    CHECK(next("ABC-") == "AB");
    // The line shows the directory as it was before the cut.
    d.canvas.calls.clear();
    next("D:\\FAST - RACE\\");
    CHECK(d.texts()[0].text == "5 LAP RACE - D:\\FAST - RACE\\");
    // The 9th frame has no title and cuts nothing.
    d.race.w.handover.directory = "D:\\FAST - RACE\\";
    d.draw(false, true);
    CHECK(d.race.w.handover.directory == "D:\\FAST - RACE\\");
}

TEST_CASE("race display: a place line of more than 30 characters is kept cut [BYTES seg11:0x4357-0x4366]") {
    Display d;
    d.race.w.race.laps = 12345;
    d.screen.lang = [](int id) { return id == 2195 ? std::string(" PLACE OF ALL") : race_string(id); };
    d.draw(false, true);
    CHECK(d.race.w.race.place_line == "1ST PLACE OF ALL 12345 LAPS TO");
}

TEST_CASE("race display: the countdown's texts beside the line, cut at the play rectangle [BYTES seg11:0x4736-0x4836]") {
    Display d;
    world::World& w = d.race.w;
    w.race.phase = world::kRaceNotShown;
    w.ship_object(1).frame = 4;  // the last ship is in line
    w.ship_object(0).x = 12980;
    w.ship_object(0).scr_x = 511;
    w.ship_object(0).scr_y = 342;
    w.ship_object(0).size = 33;
    std::vector<Call> shown;
    std::vector<int> at;
    for (int call = 1; call <= 17; ++call) {
        d.canvas.calls.clear();
        d.draw(false, call % 2 == 0);  // it goes on whether the panel shows it or not
        for (const Call& c : d.canvas.of(Call::kFont)) shown.push_back(c), at.push_back(call);
        for (const Call& c : d.canvas.of(Call::kPat))
            if (c.w == 50) shown.push_back(c), at.push_back(call);
    }
    CHECK(at == std::vector<int>{5, 9, 13, 16, 17});
    REQUIRE(shown.size() == 5);
    // x = ((13000 - 12980) >> 4 << 1) + 511 + (25 << 1), y = 342 + 33/4, in the view of the play rectangle.
    for (const Call& c : shown) {
        CHECK(c.x == 2 + 511 + 50 - 68);
        CHECK(c.y == 342 + 8 - 78);
    }
    CHECK(shown[0].text == "3");
    CHECK(shown[1].text == "2");
    CHECK(shown[2].text == "1");
    CHECK(shown[3].text == "GO");
    CHECK(shown[0].colour == 0x000000ff);
    CHECK(shown[1].colour == 0x000000ff);
    CHECK(shown[2].colour == 0x000080ff);
    CHECK(shown[3].colour == 0x0000ff80);
    CHECK(shown[0].style == 1);  // the bitmap font 1, from the left
    CHECK(shown[0].align == 0);
    CHECK(shown[4].h == 30);
    CHECK(shown[4].rop == kBlackness);
    CHECK(w.race.started == 1);
    const auto v = d.canvas.of(Call::kView);
    CHECK(v.back().x == 68);
    CHECK(v.back().y == 78);
    CHECK(v.back().w == 888);
    CHECK(v.back().h == 585);
}

TEST_CASE("race display: in the repaint the countdown leaves the panel's view as it was") {
    Display d;
    d.race.w.ship_object(1).frame = 4;
    d.race.w.race.countdown = 4;
    d.draw(true, true);
    std::vector<Call> views;
    for (const Call& c : d.canvas.calls)
        if (c.op == Call::kView || c.op == Call::kNoView) views.push_back(c);
    REQUIRE(views.size() == 4);
    CHECK(views[0].op == Call::kNoView);  // the panel's
    CHECK(views[1].x == 68);              // the play rectangle
    CHECK(views[2].op == Call::kNoView);
    CHECK(views[3].x == 143);  // the panel's again
}

TEST_CASE("race display: the race goes on alike without a canvas and with the panel taken by a message") {
    Display seen, unseen, hidden;
    unseen.screen.canvas = nullptr;
    for (Display* d : {&seen, &unseen, &hidden}) {
        d->race.w.ship_object(1).frame = 4;
        d->race.w.race.place = 9;  // an old race's
    }
    for (int call = 0; call < 20; ++call) {
        seen.draw(call % 5 == 0, true);
        unseen.draw(call % 5 == 0, true);
        hidden.draw(false, false);
    }
    CHECK(seen.race.w.race.started == 1);
    CHECK(unseen.race.w.race.started == 1);
    CHECK(hidden.race.w.race.started == 1);
    CHECK(seen.race.w.race.place == 1);
    CHECK(unseen.race.w.race.place == 1);
    CHECK(hidden.race.w.race.place == 9);  // counted only where it shows [BYTES seg11:0x41cc-0x4274]
    CHECK(unseen.race.w.race.place_line == seen.race.w.race.place_line);
    CHECK(unseen.race.w.handover.directory == seen.race.w.handover.directory);
    CHECK(hidden.texts().empty());
    CHECK(hidden.race.w.race.place_line.empty());
}

// ---- the recorded races

namespace {

// The words that stood at a frame or a tick: the last line before it.
const test::RecordedRace* at_frame(const std::vector<test::RecordedRace>& race, std::uint32_t frame) {
    const test::RecordedRace* found = nullptr;
    for (const auto& r : race)
        if (r.ships[0].start != 0 && r.frame <= frame) found = &r;
    return found;
}

// The frame that a running time was drawn in, a 9th one or that of a repaint. No two frames have the same hundredths.
std::uint32_t frame_of(const std::string& time, std::uint32_t gun) {
    for (std::uint32_t frame = gun; frame < gun + 20000; ++frame)
        if (world::race_time(world::RaceTimeForm::kClock, frame - gun) == time) return frame;
    return 0;
}

}  // namespace

TEST_CASE("race display: every line of the recorded races [ORACLE race-0002]") {
    int groups = 0, other = 0;
    for (const char* const run : {"keys5", "parked", "placed5"}) {
        const auto race = test::recorded_race(run);
        const auto texts = test::drawn_texts(run);
        if (race.empty() || texts.empty()) continue;
        std::uint32_t gun = 0;
        for (const auto& r : race)
            if (r.ships[0].start != 0 && gun == 0) gun = r.ships[0].start;
        // A call of the display: its lines from the place line to the next.
        std::vector<test::DrawnText> drawn;
        const std::string running = "RACE TIME: ";
        for (const auto& t : texts) {
            if (t.x != 1) continue;
            if (t.y == 18) drawn.clear();
            drawn.push_back(t);
            if (t.y != 46 || t.text.rfind(running, 0) != 0 || drawn[0].y != 18) continue;
            const std::uint32_t frame = frame_of(t.text.substr(running.size()), gun);
            REQUIRE(frame != 0);
            // The words of this frame, or the ones before it where the frame changed them after the display was drawn.
            bool matches = false;
            for (const std::uint32_t upto : {frame, frame - 1}) {
                const test::RecordedRace* const r = at_frame(race, upto);
                if (!r) continue;
                world::World w;
                test::race_from(w, *r);
                std::vector<RaceLine> lines{{18, kRaceYellow, place_text(w, race_string)}};
                for (const RaceLine& l : race_lines(w, frame, race_string))
                    if (!l.text.empty()) lines.push_back(l);
                bool same = lines.size() == drawn.size();
                for (std::size_t k = 0; same && k < lines.size(); ++k)
                    same = lines[k].y == drawn[k].y && lines[k].text == drawn[k].text;
                matches = matches || same;
            }
            ++groups;
            if (!matches) {
                ++other;
                CAPTURE(run);
                CAPTURE(frame);
                CAPTURE(drawn[0].text);
                CHECK(matches);
            }
        }
    }
    if (groups == 0) {
        MESSAGE("skipped: work/oracle/race-0002 not available");
        return;
    }
    CHECK(groups > 500);
    CHECK(other == 0);
}

// ---- the watch

namespace {

struct RaceStrings final : ActivityHost {
    bool load(int id, std::string& buf, int cap) override {
        const std::string text = race_string(id);
        if (text.empty()) return false;
        buf = text.substr(0, static_cast<std::size_t>(cap - 1));
        return true;
    }
};

// Line 1 of the watch on ship `ship`, as the player sees it.
std::string watch_line(world::World& w, int ship) {
    RaceStrings strings;
    ActivityState text;
    activity_text(w, strings, text, ship == w.player ? 100 : w.player, ship, 3);
    CHECK(text.watch_line2.empty());  // always [BYTES seg3:0x20a9-0x20b5]
    return text.watch_line1;
}

}  // namespace

TEST_CASE("the watch in a race: the tests in the original's order [BYTES seg3:0x1ede-0x20ba]") {
    test::RaceWorld race(0, 2, 5);
    world::World& w = race.w;
    w.race.gap[1] = 16;
    w.ship(0).checkpoint = 3;
    CHECK(watch_line(w, 1) == "I'M TRAILING YOU BY 0.44 SECONDS.");  // 16 frames of 27.8 ms
    CHECK(watch_line(w, 0) == "YOU ARE RACING AROUND FLAG 3.");
    w.race.gap[1] = -3;
    CHECK(watch_line(w, 1) == "I'M 0.08 SECONDS AHEAD OF YOU.");
    w.race.gap[1] = 0;
    CHECK(watch_line(w, 1) == "I'M TRAILING YOU BY ---.---  .");  // no time at a tie
    w.race.gap[1] = world::kGapNone;
    CHECK(watch_line(w, 1) == "OFF AND RUNNING.");
    w.race.gap[1] = world::kGapPassedYou;
    CHECK(watch_line(w, 1) == "I PASSED YOU.");
    w.race.gap[1] = world::kGapYouPassed;
    CHECK(watch_line(w, 1) == "YOU PASSED ME.");
    w.ship_object(1).race_status = world::kFinished;
    CHECK(watch_line(w, 1) == "I'M PRACTICING UNTIL OTHER RACERS FINISH.");
    w.race.phase = world::kRaceOver;
    CHECK(watch_line(w, 1) == "I'M LEAVING THE COURSE.");
    CHECK(watch_line(w, 0) == "YOU ARE LEAVING THE COURSE.");
    w.race.started = 0;
    CHECK(watch_line(w, 1) == "I'M AWAITING THE START GUN.");
    CHECK(watch_line(w, 0) == "YOU ARE AWAITING THE START GUN.");
    w.player_game = 0;
    CHECK(watch_line(w, 0) == "I'M AWAITING THE START GUN.");
}

TEST_CASE("the watch in a race: an Enforcer, who comes for a thief, has the texts of any wave [BYTES seg3:0x1ec2-0x1edb]") {
    test::RaceWorld race(0, 3, 5);
    world::World& w = race.w;
    for (int i = 0; i < 3; ++i) w.ship(i).design_index = static_cast<std::int16_t>(i);
    world::set_design_team(w, 1, 7);
    w.race.gap[1] = w.race.gap[2] = world::kGapNone;
    CHECK(watch_line(w, 2) == "OFF AND RUNNING.");
    CHECK(watch_line(w, 1) != "OFF AND RUNNING.");
}

TEST_CASE("the watch in a race: every text on the opponent in the recorded races [ORACLE race-0002]") {
    int texts = 0;
    for (const char* const run : {"keys5", "placed5"}) {
        const auto race = test::recorded_race(run);
        for (const auto& t : test::drawn_texts(run)) {
            // Line 1 of the watch, drawn after the gun; the message display writes elsewhere.
            if (race.empty() || t.x != 48 || t.y != 16) continue;
            bool raced = false, matches = false;
            for (std::size_t k = 0; k < race.size(); ++k) {
                // The words that stood at some time from 60 ms before the text on: the rig reads them every 10 ms.
                const std::uint32_t until = k + 1 < race.size() ? race[k + 1].tick : 0xffffffffu;
                if (race[k].tick > t.tick + 20 || until + 60 < t.tick || race[k].ships[0].start == 0) continue;
                raced = true;
                world::World w;
                test::race_from(w, race[k]);
                matches = matches || watch_line(w, 1) == t.text;
            }
            if (!raced) continue;
            ++texts;
            CAPTURE(run);
            CAPTURE(t.tick);
            CAPTURE(t.text);
            CHECK(matches);
        }
    }
    if (texts == 0) {
        MESSAGE("skipped: work/oracle/race-0002 not available");
        return;
    }
    CHECK(texts > 50);
}
