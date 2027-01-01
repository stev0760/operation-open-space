// The three race courses (src/world/race_course.h): every cell against what the original's seg10:0x320a has stored in
// its memory, and the places, the links and the turns against the blocks it has set up on each course, both from
// race-0001's recordings (skipped without them); the turns against the routine that works them out. Portable.
#include "world/race_course.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "base/arith16.h"
#include "base/index.h"
#include "doctest.h"
#include "hazard_dump.h"
#include "world/flight.h"

using namespace is::world;
namespace hd = is::test::hazard_dump;

namespace {

std::set<int> posts_without_wall(const RaceCourse& course) {
    std::set<int> out;
    for (int i = 0; i < course.posts; ++i)
        if (!course.has_wall(i)) out.insert(i);
    return out;
}

// The turns as digits, flag 0 first.
std::string turns_of(const RaceCourse& course) {
    std::string s;
    for (int k = 0; k < course.flags; ++k) s += static_cast<char>('0' + course.turns[is::ix(k)]);
    return s;
}

// One flag's turn as seg9:0x2012 works it out for a play area of w x h and the shift s = 4 - Size: the three flags on
// the screen of a view centred on the middle one [BYTES seg9:0x2084-0x213b seg9:0x2160-0x218a].
int turn_on_screen(const CourseEntry& before, const CourseEntry& flag, const CourseEntry& after, int w, int h, int s) {
    const std::int16_t ox = is::lo16(flag.x - (w << (s - 1))), oy = is::lo16(flag.y - (h << (s - 1)));
    const auto x = [&](const CourseEntry& e) { return is::lo16((std::int32_t{e.x} - ox) >> s); };
    const auto y = [&](const CourseEntry& e) { return is::lo16((std::int32_t{e.y} - oy) >> s); };
    const std::int32_t in_x = x(flag) - x(before), in_y = y(flag) - y(before);
    const std::int32_t out_x = x(after) - x(flag), out_y = y(after) - y(flag);
    const std::int32_t q = (out_y * in_x - out_x * in_y) * 128 / (magnitude(out_x, out_y) * magnitude(in_x, in_y));
    return q > 0 ? 0 : 1;
}

}  // namespace

TEST_CASE("race course: the counts, the lines, the gates and the names of the three [BYTES seg10:0x320a-0x37cf]") {
    const RaceCourse& lazy = race_course(0);
    const RaceCourse& speedway = race_course(1);
    const RaceCourse& prix = race_course(2);
    CHECK(std::array<int, 4>{lazy.flags, lazy.posts, lazy.guns, lazy.tanks} == std::array<int, 4>{8, 22, 4, 3});
    CHECK(std::array<int, 4>{speedway.flags, speedway.posts, speedway.guns, speedway.tanks} == std::array<int, 4>{10, 25, 4, 3});
    CHECK(std::array<int, 4>{prix.flags, prix.posts, prix.guns, prix.tanks} == std::array<int, 4>{14, 31, 5, 4});
    CHECK(std::string(lazy.record_name) + speedway.record_name + prix.record_name == "LAZYLOOPSDISPEEDGRANDPRI");
    CHECK(lazy.first_gun() == 22);
    CHECK(lazy.first_tank() == 26);
    CHECK(prix.first_tank() == 36);
    CHECK(posts_without_wall(lazy).empty());
    CHECK(posts_without_wall(speedway) == std::set<int>{2});
    CHECK(posts_without_wall(prix) == std::set<int>{17, 19, 21, 28});
    // Every link names a post; a tank's names a flag.
    for (int c = 0; c < kCourses; ++c) {
        const RaceCourse& course = race_course(c);
        for (int k = 0; k < course.posts; ++k) CHECK(course.entry(k).link < course.posts);
        for (int t = 0; t < course.tanks; ++t) CHECK(course.entry(course.first_tank() + t).link < course.flags);
    }
}

TEST_CASE("race course: the turn of each flag, whatever the window [BYTES seg9:0x2012-0x21d3]") {
    CHECK(turns_of(race_course(0)) == "01001000");
    CHECK(turns_of(race_course(1)) == "0100110010");
    CHECK(turns_of(race_course(2)) == "11000100100100");
    struct Window {
        int w = 0, h = 0;
    };
    for (const Window at : {Window{640, 400}, Window{1024, 683}, Window{1920, 1000}, Window{801, 455}})
        for (int s = 2; s <= 4; ++s)
            for (int c = 0; c < kCourses; ++c) {
                const RaceCourse& course = race_course(c);
                for (int k = 0; k < course.flags; ++k) {
                    const CourseEntry& before = course.entry(k == 0 ? course.flags - 1 : k - 1);
                    const CourseEntry& after = course.entry(k == course.flags - 1 ? 0 : k + 1);
                    INFO("course ", c, " flag ", k, " window ", at.w, " x ", at.h, " shift ", s);
                    CHECK(turn_on_screen(before, course.entry(k), after, at.w, at.h, s) == course.turns[is::ix(k)]);
                }
            }
}

TEST_CASE("race course: a wall's box, and an index outside the tables [DESIGN ADR 0016 decision 2]") {
    // Lazy Loop's wall 7 runs from flag 7 (9000, 6000) to flag 0 (19500, 6000); wall 5 from (6000, 15000) up to (6000, 9000).
    const WallBox level = wall_box(race_course(0), 7);
    CHECK(std::array<int, 4>{level.min_x, level.min_y, level.max_x, level.max_y} == std::array<int, 4>{9000, 6000, 19500, 6000});
    const WallBox upright = wall_box(race_course(0), 5);
    CHECK(std::array<int, 4>{upright.min_x, upright.min_y, upright.max_x, upright.max_y} ==
          std::array<int, 4>{6000, 9000, 6000, 15000});
    CHECK(race_course(0).entry(29).x == 0);
    CHECK(race_course(0).entry(-1).link == 0);
    CHECK(race_course(3).posts == 0);
    CHECK(race_course(-1).tanks == 0);
}

TEST_CASE("race course: every cell is the original's [ORACLE race-0001]") {
    const auto dir = hd::run_dir("ll-def", "race-0001");
    const auto d = dir.empty() ? std::nullopt : hd::read_dump(dir / "ish-W0.bin");
    if (!d) {
        MESSAGE("skipped: no work/oracle/race-0001");
        return;
    }
    for (int c = 0; c < kCourses; ++c) {
        INFO("course ", c);
        const RaceCourse& course = race_course(c);
        CHECK(course.line_top == d->word(0x9ea8 + 4 * c));
        CHECK(course.line_bottom == d->word(0x9eaa + 4 * c));
        CHECK(course.gate_x == d->word(0xa120 + 4 * c));
        CHECK(course.gate_y == d->word(0xa122 + 4 * c));
        CHECK(course.flags == d->byte(0x9eb6 + c));
        CHECK(course.posts == d->byte(0x9eb9 + c));
        CHECK(course.guns == d->byte(0x9ebc + c));
        CHECK(course.tanks == d->byte(0x9ebf + c));
        CHECK(course.gun_class[0] == d->byte(0x9f3a + 2 * c));
        CHECK(course.gun_class[1] == d->byte(0x9f3b + 2 * c));
        CHECK(course.record_name == d->cstr(0xa12c + 9 * c));
        for (int k = 0; k < course.first_tank() + course.tanks; ++k) {
            INFO("entry ", k);
            CHECK(course.entry(k).x == d->word(0x9f40 + 160 * c + 4 * k));
            CHECK(course.entry(k).y == d->word(0x9f42 + 160 * c + 4 * k));
            CHECK(course.entry(k).link == d->byte(0x9ec2 + 40 * c + k));
        }
    }
}

TEST_CASE("race course: the flags, posts and guns of a wave stand where the course has them [ORACLE race-0001]") {
    constexpr int kObject = 0x70;  // a pool record: x +0x04, y +0x06, extent +0x20, byte +0x51, byte +0x52
    struct Run {
        const char* name = nullptr;
        int course = 0;
    };
    int runs = 0;
    for (const Run run : {Run{"ll-def", 0}, Run{"sd-def", 1}, Run{"gp-def", 2}, Run{"sd-d2", 1}, Run{"gp-d2", 2}}) {
        const auto dir = hd::run_dir(run.name, "race-0001");
        const auto words = dir.empty() ? std::nullopt : hd::read_dump(dir / "ish-W0.bin");
        const auto pool8 = dir.empty() ? std::nullopt : hd::read_dump(dir / "ish-W0-pool8.bin");
        if (!words || !pool8) continue;
        ++runs;
        INFO("run ", run.name);
        const RaceCourse& course = race_course(run.course);
        REQUIRE(words->word(0x9322) == run.course);
        const int guns = words->word(0x9ea6);
        REQUIRE(pool8->b.size() >= static_cast<std::size_t>(kObject * (2 + course.posts + guns)));
        for (int k = 0; k < course.posts + guns; ++k) {
            INFO("entry ", k);
            const int at = kObject * (k + 2);
            const int corner = k < course.posts ? 0 : pool8->word(at + 0x20) / 2;  // a gun stands on its point
            CHECK(pool8->word(at + 0x04) == course.entry(k).x - corner);
            CHECK(pool8->word(at + 0x06) == course.entry(k).y - corner);
            CHECK(pool8->byte(at + 0x51) == course.entry(k).link + 2);
            if (k < course.flags) CHECK(pool8->byte(at + 0x52) == course.turns[is::ix(k)]);
        }
        for (int i = 0; i < course.posts; ++i) {  // DGROUP:0x67f8 + 8i
            INFO("wall ", i);
            const WallBox box = wall_box(course, i);
            CHECK(box.min_x == words->word(0x67f8 + 8 * i));
            CHECK(box.min_y == words->word(0x67fa + 8 * i));
            CHECK(box.max_x == words->word(0x67fc + 8 * i));
            CHECK(box.max_y == words->word(0x67fe + 8 * i));
        }
    }
    if (runs == 0) MESSAGE("skipped: no work/oracle/race-0001");
}
