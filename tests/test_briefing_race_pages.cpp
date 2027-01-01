// The course page of a race's briefing and the debriefing of a race and of a duel (src/briefing): the recorded pages
// [ORACLE race-0001] [ORACLE race-0002] [ORACLE duel-0001] from the recorded numbers, and the rules between them by the
// listing.
#include "doctest.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "briefing/debriefing.h"
#include "formats/race_records.h"
#include "race_strings.h"
#include "world/race_post.h"
#include "world/race_state.h"
#include "world/relations.h"
#include "world/world.h"

using namespace is;
using namespace is::briefing;
using test::race_string;
using world::kFinished;
using world::kRaceStopped;
using world::kRacing;

namespace {

struct RaceStrings final : Strings {
    std::string lang(int id) override { return race_string(id); }
};

std::string page_of(const DebriefInputs& in) {
    return debrief_text(in, race_string, 18, [] { return 0; });
}

// The line of a racer as the page types it: the blanks and the break behind it are the original's.
std::string row(const std::string& time_and_place, const std::string& ship, const std::string& lap) {
    return time_and_place + ship + "\t350BEST LAP: " + lap + " \r\n";
}

// A race of five laps on a test track, and what the page reads of it.
DebriefInputs race_of(std::vector<DebriefRacer> racers, std::uint32_t frames) {
    DebriefInputs in;
    in.kind = world::kRaceWave;
    in.directory = "Lazy Loop";
    in.race = static_cast<int>(racers.size());
    in.pilot = "PILOT";
    in.player = 0;
    in.race_result.laps = 5;
    in.race_result.frames = frames;
    in.race_result.racers = std::move(racers);
    in.race_result.records.category = 1;
    return in;
}

constexpr const char* kNoTime = "---:---:---  ";

}  // namespace

// ---- the course page

TEST_CASE("course page: the recorded pages of the three courses [ORACLE race-0001]") {
    RaceStrings s;
    const auto page = [&s](int course, int laps) { return course_page_text(s, {course, laps, 4}, {}, {0, 0}); };
    CHECK(page(0, 5) ==
          "This race course has long straightaways and few turns. Since there are few turns, go full out for best results. "
          " \r\n \r\nThis is a 5 lap race. You need to be fast, but be careful in the turns. ");
    CHECK(page(1, 1) ==
          "This track is a bit curvy, but also has straightaways where you can go full out. Both speed and handling are "
          "needed for best results.  \r\n \r\nThis is a 1 lap race. Since the race is short, don't hold back. ");
    CHECK(page(2, 10) ==
          "This is a true performance track that tests your handling to the limit. Don't be too cocky on this one.  \r\n "
          "\r\nThis is a 10 lap race. It's a long race. Use strategy and finesse to win. ");
    CHECK(page(0, 3).find("This is a 3 lap race. . ") != std::string::npos);  // no hint for another length
}

TEST_CASE("course page: the guns of a difficult course [BYTES seg17:0x7ae4-0x7b31]") {
    RaceStrings s;
    HazardInputs hz;
    hz.classes = {11, 7};
    hz.table[11].name_id = 200;
    hz.table[7].name_id = 201;
    hz.table[0].name_id = 202;
    struct Named final : Strings {
        std::string lang(int id) override { return id > 10199 && id < 10203 ? "CLASS" + std::to_string(id) : race_string(id); }
    } named;
    const std::string one = course_page_text(named, {0, 5, 4}, hz, {4, 0});
    CHECK(one.find("in the turns. there are 4 hazards on the course. Watch out for CLASS10200 ") != std::string::npos);
    const std::string two = course_page_text(named, {2, 5, 5}, hz, {3, 2});
    CHECK(two.find("there are 5 hazards on the course. Watch out for CLASS10200") != std::string::npos);
    CHECK(two.find("CLASS10201") != std::string::npos);
    // Without guns no sentence, and a class that is none has no name [DESIGN ADR 0016 decision 2].
    CHECK(course_page_text(named, {0, 5, 4}, hz, {0, 0}).find("Watch out") == std::string::npos);
    hz.classes = {-1, -1};
    CHECK(course_page_text(named, {0, 5, 4}, hz, {4, 0}).find("Watch out for ") != std::string::npos);
}

namespace {

// The texts that a briefing draws, and the picture it asks for.
class PageCanvas final : public Canvas {
public:
    struct Text {
        int x = 0, y = 0;
        std::string text;
        Colour colour = 0;
    };
    std::vector<Text> texts;
    void black(int, int, int, int) override {}
    void fill(int, int, int, int, Colour) override {}
    void line(Colour, int, int, int, int) override {}
    void rectangle(Colour, bool, int, int, int, int) override { ++rectangles; }
    void set_pixel(int, int, Colour) override {}
    void text(const Font&, Colour c, unsigned, int x, int y, const std::string& t) override { texts.push_back({x, y, t, c}); }
    int text_width(const Font&, const std::string& t) override { return 6 * static_cast<int>(t.size()); }
    void clip(bool, int, int, int, int) override {}
    void icon(int, int, int, int, int, int, int, int) override {}
    int rectangles = 0;
};
class PageHost final : public Host {
public:
    std::vector<std::string> todos;
    std::vector<std::array<int, 3>> pictures;
    std::string lang(int id) override { return race_string(id); }
    void sound(int) override {}
    void todo(const std::string& what, const char*) override { todos.push_back(what); }
    std::vector<std::uint8_t> page(int) override { return {}; }
    void course_picture(int x, int y, int side) override { pictures.push_back({x, y, side}); }
};

}  // namespace

TEST_CASE("course page: the briefing's second phase, in a race alone [BYTES seg17:0x13ca-0x14f0]") {
    for (const int race : {0, 6}) {
        PageCanvas canvas;
        PageHost host;
        Briefing briefing(canvas, host);
        shell::GameState s;
        Setup setup;
        setup.W = 1024;
        setup.H = 768;
        setup.flags.race = race;
        setup.race = {1, 5, 4};  // SDi Speedway
        shell::Tick t = 1000;
        s.sample(t);
        briefing.enter_text(s, setup, "");
        for (int frame = 0; frame < 2000 && host.pictures.empty(); ++frame) {
            s.sample(t += 50);
            briefing.frame(s);
        }
        if (race == 0) {
            CHECK(host.pictures.empty());
            continue;
        }
        const Box& b = briefing.box();
        REQUIRE(host.pictures.size() == 1);
        CHECK(host.pictures[0] == std::array<int, 3>{b.pl, b.pt, b.pb - b.pt});
        const PageCanvas::Text title = canvas.texts.back();
        CHECK(title.text == "SDi Speedway");
        CHECK(title.x == b.pr - 280);
        CHECK(title.y == b.pt + 20);
        CHECK(title.colour == 0x02FFD600);
        // The page is typed from (R - 280, T + 54).
        canvas.texts.clear();
        while (canvas.texts.size() < 22) {
            s.sample(t += 50);
            briefing.frame(s);
        }
        CHECK(canvas.texts[0].x == b.pr - 280);
        CHECK(canvas.texts[0].y == b.pt + 54);
        std::string typed;
        for (std::size_t k = 0; k < 22; ++k) typed += canvas.texts[k].text;
        CHECK(typed == "This track is a bit cu");
        for (const std::string& what : host.todos) CHECK(what.find("page kind") == std::string::npos);
    }
}

// ---- the race's debriefing

TEST_CASE("debriefing of a race: the recorded page of a race lost to one ship [ORACLE race-0002 keys5]") {
    DebriefInputs in = race_of({{"SKY TALON", false, kFinished, 2697, 506}, {"EXCALIBUR", false, kFinished, 2564, 453}}, 3600);
    in.race_result.records.before = {{0, 2117}, {0, 395}, {0, 2328}, {0, 444}};
    in.race_result.records.after = {{2697, 2117}, {506, 395}, {2697, 2328}, {506, 444}};
    CHECK(page_of(in) ==
          "RACE TRACK: Lazy Loop \r\n\r\n" + row("01:11:27  - 1ST PLACE  ", "EXCALIBUR", "12.59 SECONDS") +
              row("01:14:97  - 2ND PLACE  ", "SKY TALON (YOU)", "14.06 SECONDS") + " \r\n" +
              "OLD RECORDS\t350BEST\t425BEST HUMAN \r\n" + "OVERALL COURSE RECORD (5 LAPS):\t35000:58:85  \t435" + kNoTime +
              " \r\n" + "SKY TALON COURSE RECORD (5 LAPS):\t35001:04:71  \t435" + kNoTime + " \r\n" +
              "OVERALL LAP RECORD: \t35000:10:98  \t435" + kNoTime + " \r\n" + "SKY TALON LAP RECORD: \t35000:12:34  \t435" +
              kNoTime + " \r\n \r\n" +
              "THE EXCALIBUR WON THE RACE AND FINISHED 3.69 SECONDS AHEAD OF YOU. "
              "YOU SET A NEW 5 LAP COURSE RECORD FOR HUMANS FLYING ANY SHIP! "
              "YOU ALSO  SET A NEW LAP RECORD FOR HUMANS FLYING ANY SHIP! ");
}

TEST_CASE("debriefing of a race: the recorded page of a race that ESC ended [ORACLE race-0002 parked]") {
    DebriefInputs in = race_of({{"SKY TALON", false, kRaceStopped, 810, 0},
                                {"SKY TALON", false, kRaceStopped, 2503, 483},
                                {"MIG 29", false, kRaceStopped, 2421, 464},
                                {"SKY TALON", false, kRaceStopped, 2511, 465}},
                               6173);
    in.race_result.records.before = {{0, 2117}, {0, 395}, {0, 2328}, {0, 444}};
    const std::string page = page_of(in);
    // The ships that had finished are shown by the frame count less their time.
    CHECK(page.find(row("01:41:80  -  DID NOT FINISH  ", "SKY TALON", "12.92 SECONDS") +
                    row("01:42:02  -  DID NOT FINISH  ", "SKY TALON", "13.42 SECONDS") +
                    row("01:44:30  -  DID NOT FINISH  ", "MIG 29", "12.89 SECONDS") +
                    row("02:29:09  -  DID NOT FINISH  ", "SKY TALON (YOU)", "---.---  ")) != std::string::npos);
    CHECK(page.substr(page.size() - 6) == " \r\n \r\n");  // no sentence behind the records
}

TEST_CASE("debriefing of a race: the recorded page of a race won against three that did not finish [ORACLE race-0002 gp5]") {
    DebriefInputs in = race_of({{"SKY TALON", false, kFinished, 2891, 574},
                                {"FIRE TALON", false, kRaceStopped, 810, 880},
                                {"FULCRUM", false, kRaceStopped, 810, 1025},
                                {"SKY TALON", false, kRaceStopped, 810, 870}},
                               8388);
    in.directory = "Grand Prix";
    in.race_result.records.before = {{0, 4702}, {0, 867}, {0, 4702}, {0, 867}};
    in.race_result.records.after = {{2891, 810}, {574, 574}, {2891, 810}, {574, 574}};
    const std::string page = page_of(in);
    CHECK(page.find(row("01:20:36  - 1ST PLACE  ", "SKY TALON (YOU)", "15.95 SECONDS") +
                    row("03:30:66  -  DID NOT FINISH  ", "FIRE TALON", "24.46 SECONDS") +
                    row("03:30:66  -  DID NOT FINISH  ", "FULCRUM", "28.49 SECONDS") +
                    row("03:30:66  -  DID NOT FINISH  ", "SKY TALON", "24.18 SECONDS")) != std::string::npos);
    CHECK(page.find("YOU WON THE RACE, PILOT!  YOU SET A NEW 5 LAP COURSE RECORD FOR HUMANS FLYING ANY SHIP! "
                    "YOU ALSO  SET A NEW LAP RECORD FOR ANY SHIP! ") != std::string::npos);
}

TEST_CASE("debriefing of a race: a race won, the second ship behind, and the records of all [ORACLE race-0002 placed5]") {
    DebriefInputs in = race_of({{"SKY TALON", false, kFinished, 1400, 279}, {"SKY TALON", false, kFinished, 2381, 444}}, 3000);
    in.race_result.records.after = {{1400, 1400}, {279, 279}, {1400, 1400}, {279, 279}};
    CHECK(page_of(in).find("YOU WON THE RACE, PILOT!  THE SKY TALON WAS 27.27 SECONDS BEHIND YOU. "
                           "YOU SET A NEW 5 LAP COURSE RECORD FOR ANY SHIP! YOU ALSO  SET A NEW LAP RECORD FOR ANY SHIP! ") !=
          std::string::npos);
}

TEST_CASE("debriefing of a race: a player who left the race [ORACLE race-0002 acts]") {
    DebriefInputs in = race_of({{"SKY TALON", false, kRacing, 810, 0}, {"MIG 29", false, kRacing, 810, 0}}, 2000);
    const std::string page = page_of(in);
    CHECK(page.find(row("00:33:08  -  DID NOT FINISH  ", "SKY TALON (YOU)", "---.---  ")) != std::string::npos);
    CHECK(page.find("WON THE RACE") == std::string::npos);
    CHECK(page.substr(page.size() - 20) == "YOU DID NOT FINISH. ");
}

TEST_CASE("debriefing of a race: alone there is no winner's line, and one lap has no course record [BYTES seg9:0x76ab seg9:0x794e]") {
    DebriefInputs in = race_of({{"SKY TALON", false, kFinished, 500, 500}}, 1000);
    in.race_result.laps = 1;
    in.race_result.records.category = 0;
    in.race_result.records.after.lap = {500, 500};
    in.race_result.records.after.ship_lap = {500, 500};
    const std::string page = page_of(in);
    CHECK(page.find("WON THE RACE") == std::string::npos);
    CHECK(page.find("COURSE RECORD") == std::string::npos);
    CHECK(page.find("OVERALL LAP RECORD: ") != std::string::npos);
    CHECK(page.find("YOU  SET A NEW LAP RECORD FOR ANY SHIP! ") != std::string::npos);  // without ALSO
}

TEST_CASE("debriefing of a race: whose record the player's time is [BYTES seg9:0x7ba3-0x7c9b]") {
    const auto sentence = [](std::uint32_t time, world::CourseBests after) {
        DebriefInputs in = race_of({{"SKY TALON", false, kFinished, time, 9999}}, 20000);
        in.race_result.records.after = after;
        in.race_result.records.after.lap = in.race_result.records.after.ship_lap = {1, 1};  // no lap record
        const std::string page = page_of(in);
        const std::size_t at = page.find("YOU SET A NEW");
        return at == std::string::npos ? std::string() : page.substr(at);
    };
    // No better than the best of all ships, and of all humans; the same time counts as a new one.
    CHECK(sentence(2000, {{2000, 2000}, {}, {2000, 2000}, {}}) == "YOU SET A NEW 5 LAP COURSE RECORD FOR ANY SHIP! ");
    CHECK(sentence(2000, {{2000, 1900}, {}, {2000, 2000}, {}}) ==
          "YOU SET A NEW 5 LAP COURSE RECORD FOR HUMANS FLYING ANY SHIP! ");
    // The best of this design, whoever flew it, and the best a human flew it.
    CHECK(sentence(2000, {{1800, 1700}, {}, {2000, 2000}, {}}) == "YOU SET A NEW 5 LAP COURSE RECORD FOR SKY TALONS!  ");
    CHECK(sentence(2000, {{1800, 1700}, {}, {2000, 1900}, {}}) ==
          "YOU SET A NEW 5 LAP COURSE RECORD FOR HUMANS FLYING SKY TALONS!  ");
    CHECK(sentence(2000, {{1800, 1700}, {}, {1900, 1900}, {}}).empty());
    // A time longer than the tables' longest is no record even where it stands cut in them.
    CHECK(sentence(70000, {{64000, 64000}, {}, {64000, 64000}, {}}).empty());
}

TEST_CASE("debriefing of a race: an Enforcer's row is left out by its number, not its place [BYTES seg9:0x73ec-0x73fb]") {
    DebriefInputs in = race_of({{"SKY TALON", false, kFinished, 2000, 400},
                                {"INTERCEPTOR", true, kFinished, 1500, 300},
                                {"MIG 29", false, kFinished, 1800, 350}},
                               9000);
    const std::string page = page_of(in);
    // The Interceptor is first and shown; the second place, whose number is the Interceptor's, is not.
    CHECK(page.find("1ST PLACE  INTERCEPTOR") != std::string::npos);
    CHECK(page.find("2ND PLACE") == std::string::npos);
    CHECK(page.find("3RD PLACE  SKY TALON (YOU)") != std::string::npos);
}

TEST_CASE("debriefing of a race: a race in a directory has its title and no counts of icons [BYTES seg9:0x70c5-0x70d3]") {
    DebriefInputs in = race_of({{"SKY TALON", false, kRacing, 100, 0}}, 200);
    in.directory = "E:\\TOOLS\\";
    in.icons = 4;
    CHECK(page_of(in).rfind("DIRECTORY: E:\\TOOLS\\ \r\n\r\n00:02:78", 0) == 0);
}

TEST_CASE("debriefing of a race: the racers of the World") {
    world::World w;
    w.kind = world::kRaceWave;
    w.player = 0;
    w.last_ship = 2;      // an Interceptor came
    w.handover.race = 6;  // SDi Speedway, two ships
    w.frames = 5000;
    w.race.laps = 10;
    w.pools.resize(world::kPoolShips, 4);
    w.race.start = {1000, 2000, 3000};
    w.race.best_lap = {100, 200, 300};
    w.ship_object(1).race_status = kFinished;
    w.ship(1).design_index = 1;
    w.design_ratings[1].team = 7;
    DebriefNames names;
    names.object = [](int caps, int pool, int rec, int mode) {
        return std::to_string(caps) + "," + std::to_string(pool) + "," + std::to_string(rec) + "," + std::to_string(mode);
    };
    world::RacePosting p;
    p.category = 2;
    const DebriefRace r = debrief_race(w, names, p);
    CHECK(r.laps == 10);
    CHECK(r.frames == 5000);
    CHECK(r.records.category == 2);
    REQUIRE(r.racers.size() == 2);
    CHECK(r.racers[1].name == "0,14,1,0");
    CHECK(r.racers[1].status == kFinished);
    CHECK(r.racers[1].enforcer);
    CHECK_FALSE(r.racers[0].enforcer);
    CHECK(r.racers[1].start == 2000);
    CHECK(r.racers[1].best_lap == 200);
}

TEST_CASE("debriefing of a race: the sentence on a new record goes by the times that the race has posted [ORACLE race-0002 gp5] [DESIGN ADR 0019 decision 1]") {
    // The recorded race above, its records posted by the port. The original takes the frame of the gun for the times of
    // the three that did not finish, so that it says "FOR HUMANS": the best of any ship is 810 there.
    world::World w;
    w.kind = world::kRaceWave;
    w.player = 0;
    w.player_game = 1;
    w.last_ship = 3;
    w.handover.race = 12;  // Grand Prix, four ships
    w.frames = 8388;
    w.race.course = 2;
    w.race.laps = 5;
    w.pools.resize(world::kPoolShips, 4);
    w.pools.set_in_use(world::kPoolShips, 4);
    w.design_names = {"SKY TALON", "FIRE TALON", "FULCRUM", "MIG 29"};
    w.race.start = {2891, 810, 810, 810};
    w.race.timed = {true};
    w.race.best_lap = {574, 880, 1025, 870};
    for (int i = 0; i < 4; ++i) {
        w.ship(i).design_index = static_cast<std::int16_t>(i);
        w.ship_object(i).race_status = i == 0 ? kFinished : kRaceStopped;
    }
    std::vector<fmt::RaceRecord> table;
    fmt::RaceRecord& own = table[fmt::race_record_of(table, "SKY TALON")];
    own.set_best(fmt::kRaceFiveLaps, fmt::kRaceSlotAny, 4702, "----");
    own.set_best(fmt::kRaceBestLap, fmt::kRaceSlotAny, 867, "----");
    world::RaceRecordFiles files;
    files.read = [&table](const std::string&) { return std::optional(fmt::write_race_records(table)); };
    files.write = [](const std::string&, const std::vector<std::uint8_t>&) { return true; };
    const world::RacePosting posted = world::post_race(w, files);
    CHECK(posted.after.race == std::array<std::uint16_t, 2>{2891, 2891});
    DebriefNames names;
    names.object = [&w](int, int, int rec, int) { return w.design_names[static_cast<std::size_t>(rec)]; };
    DebriefInputs in = race_of({}, 8388);
    in.race = w.handover.race;
    in.race_result = debrief_race(w, names, posted);
    const std::string page = page_of(in);
    CHECK(page.find(row("03:30:66  -  DID NOT FINISH  ", "FULCRUM", "28.49 SECONDS")) != std::string::npos);
    CHECK(page.find("YOU WON THE RACE, PILOT!  YOU SET A NEW 5 LAP COURSE RECORD FOR ANY SHIP! ") != std::string::npos);
}

// ---- the duel's debriefing

namespace {

DebriefInputs duel_of(const DebriefDuel& d, int seconds) {
    DebriefInputs in;
    in.kind = 7;
    in.directory = "Dodge City";
    in.score = 4900;
    in.seconds = seconds;
    in.duel = d;
    return in;
}

// The verdict and the remark for so much damage to each of two opponents against so much taken.
std::string verdict(std::int32_t damage, std::int32_t taken, int opponents = 2, int engine = 100) {
    const std::string page = page_of(duel_of({opponents, 1, damage, 1, taken, engine}, 10));
    return page.substr(page.rfind("DAMAGE. ") + 8);
}

}  // namespace

TEST_CASE("debriefing of a duel: the recorded pages [ORACLE duel-0001]") {
    CHECK(page_of(duel_of({1, 21, 344, 7, 25, 100}, 78)) ==
          "DUEL: Dodge City \r\nSCORE: 4900\r\n\r\n"
          "YOU FOUGHT FOR 1 MINUTE, 18 SECONDS. IF YOU ARE READING THIS, YOU HAVE WON THE DUEL. \r\n\r\n"
          "YOU CONNECTED WITH 21 SHOTS FOR 344 POINTS OF DAMAGE. YOUR ENEMY HAD 7 HITS FOR 25 POINTS OF DAMAGE. "
          "YOU TOTALLY DECIMATED HIM! AND EMERGED IN GREAT SHAPE.");
    const std::string three = page_of(duel_of({3, 76, 1044, 28, 54, 100}, 244));
    CHECK(three.find("YOU FOUGHT FOR 4 MINUTES, 4 SECONDS. ") != std::string::npos);
    CHECK(three.find("YOU CONNECTED WITH 76 SHOTS FOR 1044 POINTS OF DAMAGE. YOUR ENEMY HAD 28 HITS FOR 54 POINTS OF DAMAGE. "
                     "THEY NEEDED A LOT MORE HELP! AND EMERGED IN GREAT SHAPE.") != std::string::npos);
}

TEST_CASE("debriefing of a duel: the verdict by the mean damage of an opponent [BYTES seg9:0x7e53-0x7f66]") {
    // Against 100 taken: below 75, above 600, above 300, above 150, and the rest.
    CHECK(verdict(149, 100).rfind("I'M SURPRISED YOU MADE IT OUT!", 0) == 0);  // 74 each
    CHECK(verdict(150, 100).rfind("IT WAS A GOOD, CLOSE BATTLE.", 0) == 0);
    CHECK(verdict(301, 100).rfind("IT WAS A GOOD, CLOSE BATTLE.", 0) == 0);  // 150
    CHECK(verdict(302, 100).rfind("YOU KICKED SOME BUTT.", 0) == 0);
    CHECK(verdict(601, 100).rfind("YOU KICKED SOME BUTT.", 0) == 0);  // 300
    CHECK(verdict(602, 100).rfind("THEY WERE NO MATCH FOR YOU!", 0) == 0);
    CHECK(verdict(1201, 100).rfind("THEY WERE NO MATCH FOR YOU!", 0) == 0);  // 600
    CHECK(verdict(1202, 100).rfind("THEY NEEDED A LOT MORE HELP!", 0) == 0);
    // One opponent.
    CHECK(verdict(151, 100, 1).rfind("YOU BEAT HIM HANDILY.", 0) == 0);
    CHECK(verdict(301, 100, 1).rfind("YOU REALLY OUTCLASSED HIM!", 0) == 0);
    CHECK(verdict(601, 100, 1).rfind("YOU TOTALLY DECIMATED HIM!", 0) == 0);
    // Nothing done and nothing taken is a close battle.
    CHECK(verdict(0, 0).rfind("IT WAS A GOOD, CLOSE BATTLE.", 0) == 0);
}

TEST_CASE("debriefing of a duel: the remark by the player's engine and the verdict [BYTES seg9:0x7f6c-0x7fa0]") {
    const auto remark = [](int engine, bool good) {
        const std::string v = verdict(good ? 1000 : 0, 1, 2, engine);
        return v.substr(v.find_first_of("!.") + 1);
    };
    CHECK(remark(39, false) == " THERE'S SURE NOT MUCH LEFT OF YOU!");
    CHECK(remark(39, true) == " AND YET YOU'RE IN TERRIBLE SHAPE.");
    CHECK(remark(40, false) == " BUT YOU CAME OUT OKAY.");
    CHECK(remark(69, true) == " BUT YOU GOT A FEW BUMPS AND BRUISES.");
    CHECK(remark(70, false) == " BUT YOU BARELY SUFFERED A SCRATCH!");
    CHECK(remark(100, true) == " AND EMERGED IN GREAT SHAPE.");
}

TEST_CASE("debriefing of a duel: no opponent leaves the damage undivided [DESIGN ADR 0016 decision 4]") {
    CHECK(verdict(0, 0, 0).rfind("IT WAS A GOOD, CLOSE BATTLE.", 0) == 0);
    CHECK(verdict(1000, 1, 0).rfind("THEY NEEDED A LOT MORE HELP!", 0) == 0);
}

TEST_CASE("debriefing of a duel: the counters of the World") {
    world::World w;
    w.kind = 7;
    w.player = 0;
    w.last_ship = 2;
    world::ContactWords& cw = world::contact_words(w);
    cw.hits_dealt = 21;
    cw.damage_dealt = 344;
    cw.hits_taken = 7;
    cw.damage_taken = 25;
    w.ship(0).engine_health = 63;
    const DebriefDuel d = debrief_inputs(w, {}).duel;
    CHECK(d.opponents == 2);
    CHECK(d.hits == 21);
    CHECK(d.damage == 344);
    CHECK(d.hits_taken == 7);
    CHECK(d.damage_taken == 25);
    CHECK(d.engine == 63);
}
