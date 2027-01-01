// The three race courses (docs/re/races.md "The course data"). The original has no resource for them: seg10:0x320a
// stores every cell as a constant into BSS when a race is generated, and nothing changes one afterwards, so they
// are constants here [BYTES seg10:0x320a-0x37cf]. Every cell agrees with the recorded set-ups [ORACLE race-0001].
//
// An entry k stands for a flag, a wall post, a gun or a tank, in this order: flags k < flags, posts k < posts, then
// the guns, then the tanks. In a wave entry k < posts is pool-8 record k + 2, the guns follow when the course has
// them switched on, and tank t is pool-4 record t. Portable.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "world/race_state.h"

namespace is::world {

struct CourseEntry {
    std::int16_t x = 0, y = 0;  // DGROUP:0x9f40 + 160c + 4k, a world point
    // DGROUP:0x9ec2 + 40c + k. Of a flag or a post: the post its wall runs to, its own number for no wall; of a tank:
    // the flag after whose passing a computer ship may head for it; a gun's is read by nothing.
    std::int8_t link = 0;
};

constexpr int kCourses = 3;
constexpr int kMostFlags = 14;  // the Grand Prix's

struct RaceCourse {
    const char* record_name = "";  // DGROUP:0xa12c + 9c, the record file's name without its suffix
    std::int16_t line_top = 0, line_bottom = 0;  // DGROUP:0x9ea8 + 4c, DGROUP:0x9eaa + 4c: the finish line's ends, world y
    std::int16_t gate_x = 0, gate_y = 0;         // DGROUP:0xa120 + 4c, DGROUP:0xa122 + 4c
    std::int8_t flags = 0;  // DGROUP:0x9eb6 + c: a lap's flags
    std::int8_t posts = 0;  // DGROUP:0x9eb9 + c: flags and wall posts together, so also the number of walls
    std::int8_t guns = 0;   // DGROUP:0x9ebc + c: what a course of difficulty 1 or 2 has
    std::int8_t tanks = 0;  // DGROUP:0x9ebf + c
    std::array<std::int8_t, 2> gun_class{};  // DGROUP:0x9f3a + 2c: the guns' class at difficulty 1 and 2
    // What seg9:0x2012 stores into byte +0x52 of each flag's object (ObjectRecord::course_turn): 0 where the course turns
    // right, 1 where it turns left. The original works them out on the screen; they are the same in every window.
    std::array<std::uint8_t, kMostFlags> turns{};
    std::array<CourseEntry, kCourseEntries> entries{};

    int first_gun() const { return posts; }
    int first_tank() const { return posts + guns; }  // also while the course's guns are off [BYTES seg12:0x50c2-0x512a]
    // Entry k; one outside the table is at (0, 0) with the link 0 [DESIGN ADR 0016 decision 2].
    const CourseEntry& entry(int k) const;
    // Whether wall i, 0 ... posts - 1, has a line [BYTES seg12:0x4077-0x4083].
    bool has_wall(int i) const { return entry(i).link != i; }
};

// Course c, DGROUP:0x9322. One outside 0 ... 2, which no box and no draw gives, has no entries [DESIGN ADR 0016
// decision 2].
const RaceCourse& race_course(int c);

// The square of wall i and its link, from the table's points, as seg9:0x2012 stores it at DGROUP:0x67f8 + 8i
// [BYTES seg9:0x21d6-0x224f].
struct WallBox {
    std::int16_t min_x = 0, min_y = 0, max_x = 0, max_y = 0;
};
WallBox wall_box(const RaceCourse& course, int i);

}  // namespace is::world
