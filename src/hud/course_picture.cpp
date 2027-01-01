#include "hud/course_picture.h"

#include <algorithm>

#include "hud/radar.h"
#include "world/record_checks.h"
#include "world/rock_images.h"
#include "world/tank.h"
#include "world/tether.h"
#include "world/world.h"

namespace is::hud {

namespace {

using world::add16;
using world::div32;
using world::idiv16;
using world::mul16;
using world::sub16;

// The radar's brushes, as the picture uses them (radar_brush_colour).
constexpr std::size_t kGatePostBrush = 1, kGateBarBrush = 2, kLineBrush = 4;  // DGROUP:0x5006, 0x5008, 0x500c
// The cell of RADSHIP that stands for a hazard on the radar [BYTES seg10:0x8bf3-0x8bff].
constexpr int kGunCellX = 80, kGunCell = 4;
constexpr std::int16_t kGatePostCells = 170;  // the gate's posts stand so far beside its centre, in 1/8 units
constexpr std::int16_t kLineCells = 40;       // the finish line, to the right of it

// What a course's picture is drawn on, and its size.
struct Sheet {
    const world::World& w;
    const CourseTools& tools;
    world::DcId dc = world::kDcNone;
    int width = 0, height = 0;
    const world::RaceCourse& course;

    // width / n, at least `least` [BYTES seg10:0x8be0-0x8bee].
    int part(int n, int least) const { return std::max(width / n, least); }
    world::DcId image(int slot) const { return tools.images[static_cast<std::size_t>(slot)]; }
    // A square filled with one of the radar's brushes.
    void fill(std::size_t brush, int x, int y, int w_px, int h_px) const {
        tools.out.select_brush(dc, tools.radar.brushes[brush]);
        tools.out.pat_blt(dc, x, y, w_px, h_px, world::kPatCopy);
    }
};

// One coordinate: the 1/8-unit cell of it, from the world's middle, as a part of the picture's size [BYTES
// seg10:0x8c43-0x8c8e].
std::int16_t scaled(std::int16_t cells_from_middle, int size) {
    const std::int32_t part = div32(mul32(cells_from_middle, size), world::kWorldCells);
    return world::lo16(part + size / 2);
}
std::int16_t from_middle(std::int16_t world_unit) { return sub16(idiv16(world_unit, 8), world::kWorldCells / 2); }

world::Point16 entry_point(const Sheet& s, int k) {
    const world::CourseEntry& e = s.course.entry(k);
    return course_point(e.x, e.y, s.width, s.height);
}

// The square of the course's gun k, drawn as the radar marks a hazard or blacked [BYTES seg10:0x8bca-0x8d11].
void draw_gun(const Sheet& s, int k, bool there) {
    const world::Point16 p = entry_point(s, s.course.first_gun() + k);
    const int inset = s.width / -80;
    const int side = s.part(50, 4);
    if (!there) {
        s.tools.out.pat_blt(s.dc, p.x + inset, p.y + inset, side, side, world::kBlackness);
        return;
    }
    s.tools.out.select_brush(s.dc, s.tools.radar.brushes[kLineBrush]);
    s.tools.out.stretch_blt(s.dc, p.x + inset, p.y + inset, side, side, s.tools.radar.ship_dc, kGunCellX, 0, kGunCell,
                            kGunCell, world::kMergeCopy);
}

// The middle of the flag image's first cell, at the slot's Size [BYTES seg10:0x8d2b-0x8dff].
void draw_flags(const Sheet& s) {
    const int inset = s.part(100, 1), side = s.part(50, 3);
    const std::int16_t from = world::sprite_side(world::kFlagGap, s.w.size);
    const std::int16_t cell = world::sprite_side(world::kFlagCell, s.w.size);
    for (int k = 0; k < s.course.flags; ++k) {
        const world::Point16 p = entry_point(s, k);
        s.tools.out.stretch_blt(s.dc, p.x - inset, p.y - inset, side, side, s.image(world::kSlotFlag), from, from, cell,
                                cell, world::kSrcCopy);
    }
}

// The gate: its two posts and the bar between them [BYTES seg10:0x8e11-0x8f85].
void draw_gate(const Sheet& s) {
    const std::int16_t middle = from_middle(s.course.gate_x);
    const std::int16_t left = scaled(sub16(middle, kGatePostCells), s.width);
    const std::int16_t right = scaled(add16(middle, kGatePostCells), s.width);
    const std::int16_t y = scaled(from_middle(s.course.gate_y), s.height);
    const int inset = s.width / -80, side = s.part(50, 3);
    s.fill(kGatePostBrush, left + inset, y + inset, side, side);
    s.fill(kGatePostBrush, right + inset, y + inset, side, side);
    s.fill(kGateBarBrush, left + s.width / 80, y + s.width / -280, right - side - left, s.part(140, 1));
}

// The tanks, each a whole cell of the tank's image as pool-4 record 0 has its measures [BYTES seg10:0x8f94-0x907c].
void draw_tanks(const Sheet& s) {
    if (!world::rec_ok(s.w.pools, world::kPool4, 0)) return;
    const world::ObjectRecord& tank = s.w.pools.rec(world::kPool4, 0);
    const int inset = s.part(100, 2), side = s.part(50, 3);
    for (int t = 0; t < s.course.tanks; ++t) {
        const world::Point16 p = entry_point(s, s.course.first_tank() + t);
        s.tools.out.stretch_blt(s.dc, p.x - inset, p.y - inset, side, side, s.image(world::kSlotTank), tank.gap, tank.gap,
                                tank.size, tank.size, world::kSrcCopy);
    }
}

// The player's ship as it will stand when the gun goes, its heading east: over the gate, level with the first flag
// [BYTES seg10:0x908b-0x9183].
void draw_player(const Sheet& s) {
    if (!world::rec_ok(s.w.pools, world::kPoolShips, s.w.player)) return;
    const world::ObjectRecord& ship = s.w.pools.rec(world::kPoolShips, s.w.player);
    const world::Point16 p = course_point(s.course.gate_x, s.course.entry(0).y, s.width, s.height);
    const std::int16_t extent = mul16(idiv16(ship.extent, 8), world::lo16(s.width));
    const std::int16_t side = idiv16(extent, 1600);
    const std::int16_t heading_east = add16(world::shl16(ship.size, 2), mul16(ship.gap, 5));
    s.tools.out.stretch_blt(s.dc, sub16(p.x, idiv16(extent, 3200)), sub16(p.y, idiv16(extent, 800)), side, side,
                            s.image(world::kShipImageSlotBase + s.w.player), heading_east, ship.gap, ship.size, ship.size,
                            world::kSrcCopy);
}

// The finish line, to the right of the gate [BYTES seg10:0x9188-0x9287].
void draw_line(const Sheet& s) {
    const std::int16_t x = scaled(add16(from_middle(s.course.gate_x), kLineCells), s.width);
    const std::int16_t top = scaled(from_middle(s.course.line_top), s.height);
    const std::int16_t bottom = scaled(from_middle(s.course.line_bottom), s.height);
    s.fill(kLineBrush, x, top, s.part(140, 1), bottom - top);
}

// The walls as lines from each post to the one its wall runs to [BYTES seg10:0x929a-0x9412].
void draw_walls(const Sheet& s, bool lined) {
    world::Blitter& out = s.tools.out;
    const world::PenId before =
        out.select_pen(s.dc, lined ? world::tether_state(s.w).pens[0] : world::kPenBlack);  // [BYTES seg10:0x8b92-0x8bac]
    for (int i = 0; i < s.course.posts; ++i) {
        if (!s.course.has_wall(i)) continue;
        const world::Point16 from = entry_point(s, i), to = entry_point(s, s.course.entry(i).link);
        out.move_to(s.dc, from.x, from.y);
        out.line_to(s.dc, to.x, to.y);
    }
    if (before != world::kPenNone) out.select_pen(s.dc, before);
}

Sheet map_sheet(const world::World& w, const CourseTools& tools) {
    return Sheet{w, tools, tools.radar.dots_dc, kRadarW, kRadarH, world::race_course(w.race.course)};
}

// The backing on the radar's bitmap [BYTES seg11:0x48fe-0x491b].
void show_map(const CourseTools& tools) {
    tools.out.bit_blt(tools.radar.dc, 0, 0, kRadarW, kRadarH, tools.radar.dots_dc, 0, 0, world::kSrcCopy);
}

}  // namespace

world::Point16 course_point(std::int16_t x, std::int16_t y, int width, int height) {
    return {scaled(from_middle(x), width), scaled(from_middle(y), height)};
}

void draw_course(const world::World& w, const CourseTools& tools, world::DcId dst, int width, int height, int course,
                 bool lined) {
    const Sheet s{w, tools, dst, width, height, world::race_course(course)};
    tools.out.pat_blt(dst, 0, 0, width, height, world::kBlackness);
    for (int k = 0; k < s.course.guns; ++k) draw_gun(s, k, true);
    tools.out.set_stretch_mode(dst, world::kColorOnColor);  // [BYTES seg10:0x8d19-0x8d1e]
    draw_flags(s);
    draw_gate(s);
    if (width != kRadarW) {
        draw_tanks(s);
        draw_player(s);
    }
    draw_line(s);
    draw_walls(s, lined);
}

void draw_race_map(const world::World& w, const CourseTools& tools, bool lined) {
    if (tools.radar.dots_dc == world::kDcNone) tools.radar.dots_dc = tools.out.create_image(kRadarW, kRadarH);
    draw_course(w, tools, tools.radar.dots_dc, kRadarW, kRadarH, w.race.course, lined);
    if (w.race.difficulty == 0) {
        const Sheet map = map_sheet(w, tools);
        for (int k = 0; k < map.course.guns; ++k) {
            draw_gun(map, k, false);
            if (lined) draw_walls(map, true);
        }
    }
    show_map(tools);
}

void erase_course_gun(const world::World& w, const CourseTools& tools, int rec) {
    if (tools.radar.dots_dc == world::kDcNone) return;  // no race has drawn its course
    const Sheet map = map_sheet(w, tools);
    const int k = rec - map.course.posts - 2 * w.gates;
    if (k < 0 || k >= map.course.guns) return;
    draw_gun(map, k, false);
    // `lined` is 1 less the phase as a signed byte: not 0 while the race runs and during the line-up (0xff), 0 once it is
    // over [BYTES seg8:0x6715-0x671c seg8:0x79ad-0x79b4].
    if (w.race.phase != world::kRaceOver) draw_walls(map, true);
    show_map(tools);
}

void draw_course_page(const world::World& w, const CourseTools& tools, int x, int y, int side) {
    if (side <= 0) return;
    const world::DcId picture = tools.out.create_image(side, side);
    if (picture == world::kDcNone) return;
    draw_course(w, tools, picture, side, side, w.race.course, true);
    tools.out.bit_blt(world::kDcHudWindow, x, y, side, side, picture, 0, 0, world::kSrcCopy);
    tools.out.delete_image(picture);
}

}  // namespace is::hud
