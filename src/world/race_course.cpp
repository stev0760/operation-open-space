#include "world/race_course.h"

#include <algorithm>

#include "base/guard.h"

namespace is::world {

namespace {

// clang-format off
constexpr RaceCourse kLazyLoop = {
    "LAZYLOOP", 3000, 6000, 13000, 7000, 8, 22, 4, 3, {11, 10},
    {0, 1, 0, 0, 1, 0, 0, 0},
    {{
        // flags 0 ... 7
        {19500, 6000, 8}, {19000, 11000, 13}, {19500, 19000, 3}, {14000, 19000, 10}, {11000, 16500, 18},
        {6000, 15000, 6}, {6000, 9000, 7}, {9000, 6000, 0},
        // wall posts 8 ... 21
        {16000, 11000, 9}, {16000, 15000, 2}, {13000, 13000, 5}, {22000, 3000, 12}, {22000, 8000, 1},
        {21000, 14000, 14}, {22000, 17000, 15}, {22000, 19000, 16}, {19000, 22000, 17}, {12000, 22000, 4},
        {5000, 18000, 19}, {3000, 15000, 20}, {3000, 7000, 21}, {7000, 3000, 11},
        // guns 22 ... 25
        {21000, 8000, 1}, {14500, 19500, 2}, {19000, 21500, 3}, {5500, 12000, 6},
        // tanks 26 ... 28
        {18500, 10000, 1}, {12000, 15000, 4}, {7000, 7000, 7},
    }},
};

// Posts 10 and 12 share one place, from which two walls run.
constexpr RaceCourse kSdiSpeedway = {
    "SDISPEED", 1000, 4000, 12000, 5000, 10, 25, 4, 3, {5, 8},
    {0, 1, 0, 0, 1, 1, 0, 0, 1, 0},
    {{
        // flags 0 ... 9
        {21000, 4000, 10}, {20500, 16000, 16}, {21500, 19000, 2}, {18000, 22000, 11}, {15000, 15000, 5},
        {12000, 15000, 20}, {11000, 21000, 7}, {3500, 21000, 14}, {4000, 12000, 23}, {3500, 4000, 0},
        // wall posts 10 ... 24
        {18000, 12000, 11}, {18000, 19000, 2}, {18000, 12000, 13}, {8000, 12000, 6}, {7500, 12000, 9},
        {24000, 1000, 16}, {24000, 16000, 17}, {24000, 21000, 18}, {21000, 24000, 21}, {15000, 24000, 20},
        {15000, 21000, 4}, {1000, 24000, 22}, {1000, 16000, 8}, {1000, 8000, 24}, {1000, 1000, 15},
        // guns 25 ... 28
        {18500, 12500, 1}, {13500, 14700, 5}, {3000, 15000, 8}, {4000, 13600, 8},
        // tanks 29 ... 31
        {15100, 14400, 5}, {21600, 20500, 3}, {4700, 11000, 9},
    }},
};

constexpr RaceCourse kGrandPrix = {
    "GRANDPRI", 11000, 14000, 10000, 15000, 14, 31, 5, 4, {10, 12},
    {1, 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0},
    {{
        // flags 0 ... 13
        {17000, 11000, 1}, {10000, 9500, 14}, {5000, 9000, 3}, {5000, 5000, 4}, {14000, 5000, 25},
        {17000, 6000, 17}, {20000, 5000, 7}, {20000, 14000, 28}, {16000, 17000, 19}, {20000, 20000, 10},
        {13000, 20000, 28}, {10000, 19000, 21}, {7000, 20000, 30}, {5000, 14000, 28},
        // wall posts 14 ... 30
        {7250, 11000, 0}, {2000, 11000, 14}, {2000, 2000, 18}, {17000, 2000, 17}, {23000, 2000, 20},
        {23000, 17000, 19}, {23000, 23000, 22}, {10000, 23000, 21}, {4000, 23000, 23}, {2000, 19000, 16},
        {20000, 9000, 25}, {14000, 8000, 26}, {8000, 7000, 2}, {13000, 16000, 29}, {13000, 14000, 28},
        {7000, 16000, 12}, {5000, 16000, 13},
        // guns 31 ... 35
        {14000, 10000, 1}, {4000, 3000, 3}, {17000, 14500, 8}, {17000, 19500, 9}, {4500, 19000, 13},
        // tanks 36 ... 39
        {16000, 5000, 5}, {22000, 16000, 7}, {10000, 17500, 11}, {3000, 14000, 13},
    }},
};
// clang-format on

constexpr RaceCourse kNoCourse = {};
constexpr CourseEntry kNoEntry = {};

}  // namespace

const CourseEntry& RaceCourse::entry(int k) const {
    if (k >= 0 && k < first_tank() + tanks) return entries[static_cast<std::size_t>(k)];
    base::guard_todo_site("an entry outside the race's course reads as none", "seg9:0x2268");
    return kNoEntry;
}

const RaceCourse& race_course(int c) {
    switch (c) {
    case 0: return kLazyLoop;
    case 1: return kSdiSpeedway;
    case 2: return kGrandPrix;
    default: break;
    }
    base::guard_todo_site("a race course outside the three has no entries", "seg9:0x40fc");
    return kNoCourse;
}

WallBox wall_box(const RaceCourse& course, int i) {
    const CourseEntry& a = course.entry(i);
    const CourseEntry& b = course.entry(a.link);
    return WallBox{std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x), std::max(a.y, b.y)};
}

}  // namespace is::world
