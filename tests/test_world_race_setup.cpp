// The set-up of a race on its own (docs/re/races.md "The race branch and the counts", "Placement"), beside the whole
// chains of test_world_race_chain.cpp: the class of the course's guns, a race drawn in one of the generator's two runs,
// the posts on their course, a revisit, and the sounds loaded ahead. Portable, no bulk.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "doctest.h"
#include "nav/dir_offsets.h"
#include "nav/fs.h"
#include "world/hazard_classes.h"
#include "world/race_course.h"
#include "world/setup.h"

using namespace is::world;

namespace {

class NoIcons final : public IconReader {
public:
    int count(const std::string&) override { return 0; }
    std::optional<is::fmt::IconCell> cell(const std::string&, int) override { return std::nullopt; }
};

// A test track's wave 3 as Navigation's Enter hands it over, with the class table filled.
struct Track {
    World w;
    is::shell::Rng rng;
    is::nav::MemFs files;
    is::nav::Walker walker{files};
    NoIcons icons;
    SetupHost host{rng, walker, icons};
    std::vector<int> loaded;
    int maps = 0;                             // seg9:0x5fcc, the course on the map
    std::vector<std::pair<int, int>> tracks;  // seg10:0x7480

    Track(int course, int competitors, std::int16_t difficulty) {
        power_on(w);
        fill_hazard_classes(w.classes);
        w.warrant = -1;
        w.complex = 3;  // DGROUP:0x9000 = 2, which the guns need
        w.detail = 3;
        w.wave = 2;
        w.added = 1;
        w.size = 1;
        w.shift = 3;
        w.W = 1024;
        w.H = 683;
        w.dir();
        w.handover.directory = "a test track";
        w.handover.race = static_cast<std::int16_t>(4 * course + competitors + 1);
        w.race.difficulty = difficulty;
        w.race.laps = 5;
        rng.srand(0x1a21);
        host.preload_sound = [this](int id) { loaded.push_back(id); };
        host.race_map = [this](World&) { ++maps; };
        host.music = [this](int track, int flag) { tracks.emplace_back(track, flag); };
    }
};

}  // namespace

TEST_CASE("race set-up: the guns are of the course's class, by its difficulty [BYTES seg9:0x4119-0x4131 seg9:0x4206-0x4221]") {
    const struct {
        int course = 0;
        std::int16_t difficulty = 0, count = 0, gun_class = 0;
    } cases[] = {{0, 0, 0, 0}, {1, 0, 0, 0}, {2, 0, 0, 0}, {0, 1, 4, 11}, {0, 2, 4, 10}, {1, 1, 4, 5}, {1, 2, 4, 8}, {2, 1, 5, 10}, {2, 2, 5, 12}};
    for (const auto& t : cases) {
        CAPTURE(t.course);
        CAPTURE(t.difficulty);
        for (std::uint16_t seed = 1; seed < 40; ++seed) {
            Track track(t.course, 1, t.difficulty);
            World& w = track.w;
            track.rng.srand(seed);
            generate(w, track.rng);
            CHECK(w.kind == kRaceWave);
            CHECK(w.race.course == t.course);
            CHECK(w.race.guns == t.count);
            CHECK(w.categories[4] == t.count);
            CHECK(w.gun_counts[0] == t.count);  // both picks are the same class, and the counts merge
            CHECK(w.gun_counts[1] == 0);
            if (t.count != 0) CHECK(w.hazard_class[0] == t.gun_class);
            CHECK(w.race.phase == kRaceNotShown);
            CHECK(w.race.started == 0);
        }
    }
    // Without INI `Complex` 3 or 4 a dangerous course has no guns.
    Track easy(1, 1, 2);
    easy.w.complex = 2;
    generate(easy.w, easy.rng);
    CHECK(easy.w.race.guns == 0);
}

TEST_CASE("race set-up: a difficulty past the course's two classes of guns picks any class and no neighbour's [DESIGN ADR 0016 decision 2]") {
    Track track(0, 1, 3);
    generate(track.w, track.rng);
    CHECK(track.w.race.guns == 4);
    CHECK(track.w.hazard_class[0] >= 5);
    CHECK(track.w.hazard_class[0] <= 12);
}

TEST_CASE("race set-up: a race that one run of the generator draws stays one in the next [BYTES seg9:0x3b12 seg9:0x3db6-0x3dbd]") {
    // A new directory in wave 12, whose chance is 12 in 100 and more: the two runs of a first wave, and what the second
    // leaves of the first's race when its own chance fails.
    int kept = 0, drawn_again = 0;
    for (std::uint16_t seed = 1; seed < 400; ++seed) {
        Track track(0, 0, 0);
        World& w = track.w;
        w.handover.race = 0;
        w.race.laps = 0;
        w.handover.directory = "D:\\GAMES\\";
        w.program_path = "C:\\SPACE\\";
        w.directory_icons = 9;
        w.wave = 12;
        w.race.last_wave = 3;
        w.teaching_waves.fill(0);
        w.rating = 26001;
        w.ship(0).engine_health = 100;
        w.ship(0).thruster_health = 100;
        track.rng.srand(seed);
        generate(w, track.rng);
        if (w.handover.race == 0) continue;
        CAPTURE(seed);
        const std::int16_t code = w.handover.race, laps = w.race.laps, opponent = w.race.opponent;
        w.race.started = 1;
        generate(w, track.rng);
        CHECK(w.kind == kRaceWave);
        CHECK(w.race.started == 0);
        const bool same = w.handover.race == code && w.race.laps == laps && w.race.opponent == opponent;
        (same ? kept : drawn_again) += 1;
        CHECK(w.race.course == (w.handover.race - 1) / 4);
        CHECK(w.opponents == (w.handover.race - 1) % 4);
    }
    CHECK(kept > 20);
    CHECK(drawn_again > 0);
}

TEST_CASE("race set-up: posts, guns and turns stand as the course has them, and a revisit finds the same course [BYTES seg9:0x2012-0x22a9 seg9:0x3a98-0x3ab4 seg9:0x1fa4-0x1fbb]") {
    for (int course = 0; course < kCourses; ++course) {
        CAPTURE(course);
        Track track(course, 2, 2);
        World& w = track.w;
        w.handover.directory = "D:\\GAMES\\";  // a drive's path, as a race the generator draws has
        enter_briefing(w, track.host);
        const RaceCourse& on = race_course(course);
        const auto check_posts = [&w, &on](int guns) {
            REQUIRE(w.pools.in_use(kPoolGatePosts) == 2 + on.posts + guns);
            for (int k = 0; k < on.posts + guns; ++k) {
                CAPTURE(k);
                const ObjectRecord& post = w.pools.rec(kPoolGatePosts, k + 2);
                const int half = k < on.posts ? 0 : post.extent / 2;  // a gun stands on its middle
                CHECK(post.x == on.entry(k).x - half);
                CHECK(post.y == on.entry(k).y - half);
                CHECK(post.race_status == on.entry(k).link + 2);
                CHECK(post.fixed == 1);
                if (k < on.flags) CHECK(post.course_turn == on.turns[static_cast<std::size_t>(k)]);
            }
        };
        check_posts(on.guns);
        CHECK(w.pools.in_use(kPool4) == on.tanks);
        for (int t = 0; t < on.tanks; ++t) CHECK(w.pools.rec(kPool4, t).state == 1);
        CHECK(track.loaded == std::vector<int>{0x4f, 0x28, 0x42});
        CHECK(w.race.last_wave == 3);
        CHECK(w.dir().sbyte(is::nav::kDirGates) == -1 - course);
        // The next visit: Enter hands over no race, and the directory's record makes one. Its difficulty is drawn anew, and
        // a player who has won no race gets a course without guns.
        w.added = 0;
        w.handover.race = 0;
        w.pools.rec(kPoolGatePosts, 5).damage = 77;
        w.dir().set_word(is::nav::kDirHazardDamage + 2 * 5, 77);
        enter_briefing(w, track.host);
        CHECK(w.kind == kRaceWave);
        CHECK(w.race.course == course);
        CHECK(w.pools.rec(kPoolGatePosts, 5).damage == 77);
        check_posts(0);
    }
}

TEST_CASE("race set-up: the computer pilots' base handicap by INI `Complex` and the level [BYTES seg9:0x25aa-0x25e3]") {
    struct Row {
        std::int16_t complexity = 0, level = 0, base = 0;
    };
    for (const Row& k : {Row{0, 0, 2}, Row{0, 3, 2}, Row{0, 4, 2}, Row{0, 20, 2}, Row{1, 0, 2}, Row{1, 3, 2}, Row{1, 4, 3},
                         Row{1, 8, 3}, Row{1, 9, 1}, Row{1, 20, 1}, Row{2, 0, 1}, Row{2, 5, 1}, Row{2, 20, 1}}) {
        CAPTURE(k.complexity);
        CAPTURE(k.level);
        CHECK(race_base_handicap(k.complexity, k.level) == k.base);
    }
    // The load stores it for a race alone. `Complex` 0 makes DGROUP:0x9000 0, whose base is 2 at every level.
    for (const bool race : {true, false}) {
        CAPTURE(race);
        Track track(0, 1, 1);
        track.w.complex = 0;
        if (!race) track.w.handover.race = 0;
        track.w.race.base_handicap = 9;
        enter_briefing(track.w, track.host);
        REQUIRE((track.w.kind == kRaceWave) == race);
        REQUIRE(track.w.complex_class == 0);
        CHECK(track.w.race.base_handicap == (race ? 2 : 9));
    }
}

TEST_CASE("race set-up: the briefing's entry shows a race's course on the map and lets no wall count before the first pass, and the wave starts with its track [BYTES seg9:0x5dba seg9:0x5fcc-0x6081 seg9:0x65b1-0x65de]") {
    for (const bool race : {true, false}) {
        CAPTURE(race);
        Track track(1, 2, 1);
        if (!race) track.w.handover.race = 0;
        track.w.race.centres_unset = 0;  // as a race before leaves it
        enter_briefing(track.w, track.host);
        REQUIRE((track.w.kind == kRaceWave) == race);
        CHECK(track.maps == (race ? 1 : 0));
        CHECK(track.w.race.centres_unset == 1);
        CHECK(track.tracks.empty());
        start_wave(track.w, track.host);
        CHECK(track.tracks == std::vector<std::pair<int, int>>{{race ? 3 : 1, 1}});
    }
}
