// The picture of a race's course (src/hud/course_picture.h) on the radar's map and on the briefing's page, and the image
// of the flags (src/world/rock_images.h): the calls of seg10:0x8b1c, seg11:0x488c, seg17:0x14fc and seg10:0x49d4 with
// numbers worked from the listings.
#include "doctest.h"

#include <cstddef>
#include <vector>

#include "hud/course_picture.h"
#include "hud/radar.h"
#include "race_world.h"
#include "world/rock_images.h"
#include "world/tank.h"
#include "world/tether.h"

using namespace is;
using namespace is::hud;
using world::BlitCall;
using world::DcId;
using world::RecordingBlitter;

namespace {

constexpr DcId kFlags = 0x31e, kTanks = 0x304, kShips = 0x328;
constexpr int kPageSide = 289;  // the page's height at 1024 x 768

// A race of two ships on a course, its radar made, and the images the picture is drawn from.
struct Course {
    test::RaceWorld race;
    RecordingBlitter out;
    world::ImageSlotTable images{};
    Radar radar;
    explicit Course(int course) : race(course, 2, 5) {
        race.w.race.difficulty = 1;
        images[world::kSlotFlag] = kFlags;
        images[world::kSlotTank] = kTanks;
        images[static_cast<std::size_t>(world::kShipImageSlotBase)] = kShips;
        world::ObjectRecord& tank = race.w.pools.rec(world::kPool4, 0);
        tank.size = 19;
        tank.gap = 5;
        world::ObjectRecord& ship = race.w.ship_object(0);
        ship.size = 33;
        ship.gap = 5;
        ship.extent = 264;
        world::make_rope_pens(out, world::tether_state(race.w));
        radar.create(out, true, 7);
        out.calls.clear();
    }
    CourseTools tools() { return {radar, out, images}; }
    // The calls of one kind.
    std::vector<BlitCall> of(BlitCall::Op op) const {
        std::vector<BlitCall> found;
        for (const BlitCall& c : out.calls)
            if (c.op == op) found.push_back(c);
        return found;
    }
    // Squares and bars of one raster operation.
    std::vector<BlitCall> filled(std::uint32_t rop) const {
        std::vector<BlitCall> found;
        for (const BlitCall& c : of(BlitCall::kPatBlt))
            if (c.rop == rop) found.push_back(c);
        return found;
    }
};

bool box_is(const BlitCall& c, int x, int y, int w, int h) { return c.x == x && c.y == y && c.w == w && c.h == h; }

}  // namespace

TEST_CASE("course picture: a world point on the map and on the page [BYTES seg10:0x8c43-0x8ccb]") {
    const auto at = [](int x, int y, int w, int h) {
        const world::Point16 p = course_point(static_cast<std::int16_t>(x), static_cast<std::int16_t>(y), w, h);
        return std::vector<int>{p.x, p.y};
    };
    CHECK(at(19500, 6000, 86, 71) == std::vector<int>{65, 17});
    CHECK(at(16000, 11000, 86, 71) == std::vector<int>{53, 31});
    CHECK(at(19500, 6000, 289, 289) == std::vector<int>{219, 68});
    CHECK(at(16000, 11000, 289, 289) == std::vector<int>{180, 124});
    CHECK(at(12800, 12800, 86, 71) == std::vector<int>{43, 35});  // the world's middle
}

TEST_CASE("course picture: the radar's map at the end of the line-up [BYTES seg11:0x488c-0x491b]") {
    Course c(0);
    draw_race_map(c.race.w, c.tools(), true);
    REQUIRE(c.radar.dots_dc != world::kDcNone);
    // From black, then the guns, the flags, the gate with its bar, the finish line.
    CHECK(box_is(c.filled(world::kBlackness)[0], 0, 0, 86, 71));
    const auto s = c.of(BlitCall::kStretchBlt);
    REQUIRE(s.size() == 4 + 8);  // no tank and no ship on the map
    CHECK(box_is(s[0], 70 - 1, 22 - 1, 4, 4));  // gun 22 at (21000, 8000)
    CHECK(s[0].src == c.radar.ship_dc);
    CHECK(s[0].sx == 80);
    CHECK(s[0].sw == 4);
    CHECK(s[0].rop == world::kMergeCopy);
    CHECK(box_is(s[4], 65 - 1, 17 - 1, 3, 3));  // flag 0
    CHECK(s[4].src == kFlags);
    CHECK(s[4].sx == 4);
    CHECK(s[4].sy == 4);
    CHECK(s[4].sw == 14);
    CHECK(s[4].rop == world::kSrcCopy);
    const auto f = c.filled(world::kPatCopy);
    REQUIRE(f.size() == 4);
    CHECK(box_is(f[0], 40 - 1, 19 - 1, 3, 3));
    CHECK(box_is(f[1], 48 - 1, 19 - 1, 3, 3));
    CHECK(box_is(f[2], 40 + 1, 19, 48 - 3 - 40, 1));
    CHECK(box_is(f[3], 44, 8, 1, 17 - 8));
    // The walls in the red pen, one for each post that does not link to itself.
    const auto pens = c.of(BlitCall::kSelectPen);
    CHECK(pens[0].pen == world::tether_state(c.race.w).pens[0]);
    const auto from = c.of(BlitCall::kMoveTo), to = c.of(BlitCall::kLineTo);
    int walls = 0;
    for (int k = 0; k < 22; ++k) walls += world::race_course(0).has_wall(k) ? 1 : 0;
    CHECK(from.size() == static_cast<std::size_t>(walls));
    CHECK(from[0].x == 65);  // flag 0 to post 8
    CHECK(from[0].y == 17);
    CHECK(to[0].x == 53);
    CHECK(to[0].y == 31);
    // And the whole on the radar's bitmap.
    const auto shown = c.of(BlitCall::kBitBlt);
    REQUIRE(shown.size() == 1);
    CHECK(shown[0].dst == c.radar.dc);
    CHECK(shown[0].src == c.radar.dots_dc);
    CHECK(box_is(shown[0], 0, 0, 86, 71));
}

TEST_CASE("course picture: the walls leave the map with the black pen, and a normal course has no guns [BYTES seg11:0x48b6-0x48fc]") {
    Course c(0);
    c.race.w.race.difficulty = 0;
    draw_race_map(c.race.w, c.tools(), false);
    for (const BlitCall& p : c.of(BlitCall::kSelectPen)) CHECK(p.pen != world::tether_state(c.race.w).pens[0]);
    const auto black = c.filled(world::kBlackness);
    REQUIRE(black.size() == 1 + 4);
    CHECK(box_is(black[1], 69, 21, 4, 4));
    // With the walls each blacked gun has them drawn over it.
    c.out.calls.clear();
    draw_race_map(c.race.w, c.tools(), true);
    int red = 0;
    for (const BlitCall& p : c.of(BlitCall::kSelectPen))
        if (p.pen == world::tether_state(c.race.w).pens[0]) ++red;
    CHECK(red == 1 + 4);
}

TEST_CASE("course picture: a destroyed gun leaves the map [BYTES seg8:0x66f0-0x674a]") {
    Course c(0);
    erase_course_gun(c.race.w, c.tools(), 2 + 22);  // no map yet
    CHECK(c.out.calls.empty());
    draw_race_map(c.race.w, c.tools(), true);
    const auto lines_for = [&c](std::uint8_t phase, int rec) {
        c.race.w.race.phase = phase;
        c.out.calls.clear();
        erase_course_gun(c.race.w, c.tools(), rec);
        return c.of(BlitCall::kLineTo).size();
    };
    CHECK(lines_for(world::kRaceRuns, 2 + 22) > 0);
    CHECK(c.filled(world::kBlackness).size() == 1);
    CHECK(box_is(c.filled(world::kBlackness)[0], 69, 21, 4, 4));
    CHECK(c.of(BlitCall::kBitBlt).size() == 1);
    CHECK(lines_for(world::kRaceOver, 2 + 22) == 0);
    CHECK(lines_for(world::kRaceNotShown, 2 + 22) > 0);  // 0xff counts as not over: the walls show early
    // No gun of the course: a post, and a record behind the last.
    CHECK(lines_for(world::kRaceRuns, 2 + 21) == 0);
    CHECK(c.out.calls.empty());
    CHECK(lines_for(world::kRaceRuns, 2 + 26) == 0);
    CHECK(c.out.calls.empty());
}

TEST_CASE("course picture: the briefing's page has the tanks and the ship, and the guns of any course [BYTES seg17:0x14fc-0x15b9]") {
    Course c(0);
    c.race.w.race.difficulty = 0;
    draw_course_page(c.race.w, c.tools(), 212, 54, kPageSide);
    const auto s = c.of(BlitCall::kStretchBlt);
    REQUIRE(s.size() == 4 + 8 + 3 + 1);
    CHECK(box_is(s[0], 236 - 3, 90 - 3, 5, 5));
    CHECK(box_is(s[4], 219 - 2, 68 - 2, 5, 5));
    CHECK(box_is(s[12], 208 - 2, 113 - 2, 5, 5));  // tank 26 at (18500, 10000)
    CHECK(s[12].src == kTanks);
    CHECK(s[12].sx == 5);
    CHECK(s[12].sw == 19);
    CHECK(box_is(s[15], 146 - 2, 68 - 11, 5, 5));
    CHECK(s[15].src == kShips);
    CHECK(s[15].sx == 4 * 33 + 5 * 5);  // the fifth cell, east
    CHECK(s[15].sy == 5);
    CHECK(s[15].sw == 33);
    const auto f = c.filled(world::kPatCopy);
    CHECK(box_is(f[0], 131 - 3, 79 - 3, 5, 5));
    CHECK(box_is(f[2], 131 + 3, 79 - 1, 161 - 5 - 131, 2));
    CHECK(box_is(f[3], 149, 34, 2, 68 - 34));
    // On the window, and the picture's image is gone again.
    const auto shown = c.of(BlitCall::kBitBlt);
    REQUIRE(shown.size() == 1);
    CHECK(shown[0].dst == world::kDcHudWindow);
    CHECK(box_is(shown[0], 212, 54, kPageSide, kPageSide));
    REQUIRE(c.out.deleted.size() == 1);
    CHECK(c.out.deleted[0] == shown[0].src);
    c.out.calls.clear();
    draw_course_page(c.race.w, c.tools(), 0, 0, 0);
    CHECK(c.out.calls.empty());
}

TEST_CASE("course picture: each course has its own marks") {
    for (const int course : {1, 2}) {
        Course c(course);
        draw_race_map(c.race.w, c.tools(), true);
        const world::RaceCourse& on = world::race_course(course);
        CHECK(c.of(BlitCall::kStretchBlt).size() == static_cast<std::size_t>(on.guns + on.flags));
    }
}

TEST_CASE("the flag image: graphic 420 in four cells, made once [BYTES seg10:0x49d4-0x4b27]") {
    RecordingBlitter out;
    world::ImageSlotTable images{};
    world::build_flag_image(out, images, 1);
    const DcId made = images[world::kSlotFlag];
    REQUIRE(made != world::kDcNone);
    REQUIRE(out.images.size() == 2);
    CHECK(out.images[0].graphic == 420);
    CHECK(out.images[1].w == 76);
    CHECK(out.images[1].h == 22);
    CHECK(box_is(out.calls[0], 0, 0, 76, 22));
    for (int k = 0; k < 4; ++k) {
        const BlitCall& b = out.calls[static_cast<std::size_t>(k + 1)];
        CHECK(box_is(b, 4 + 18 * k, 4, 14, 14));
        CHECK(b.sx == 14 * k);
        CHECK(b.sy == 0);
    }
    CHECK(out.deleted == std::vector<DcId>{out.images[0].id});
    const std::size_t calls = out.calls.size();
    world::build_flag_image(out, images, 1);
    CHECK(out.calls.size() == calls);
    CHECK(images[world::kSlotFlag] == made);
}
