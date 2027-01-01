// The picture of a race's course, seg10:0x8b1c: on the radar's map while a race is on, and on the briefing's course page
// (docs/re/races.md "The map and the course page"). Portable, no Win32.
#pragma once

#include "world/draw.h"
#include "world/race_course.h"
#include "world/sprite.h"

namespace is::world {
class World;
}  // namespace is::world

namespace is::hud {

class Radar;

// What the picture is made of: the radar's brushes, its RADSHIP cells for the guns and the map's backing, the wave's
// images for the flags, the tanks and the ship, and the red pen DGROUP:0x3b44.
struct CourseTools {
    Radar& radar;
    world::Blitter& out;
    const world::ImageSlotTable& images;
};

// ---- the picture's measures, each of them a part of its width

// A world point in a picture of width x height [BYTES seg10:0x8c43-0x8ccb].
world::Point16 course_point(std::int16_t x, std::int16_t y, int width, int height);

// seg10:0x8b1c(width, height, lined, course, -1, -1, 0) in DC `dst`, from black: the guns, the flags, the gate, in any
// size but the radar's the fuel tanks and the player's ship, the finish line, and the walls as lines, red with `lined`
// and else black, which draws over the marks they cross [BYTES seg10:0x8b1c-0x9468].
void draw_course(const world::World& w, const CourseTools& tools, world::DcId dst, int width, int height, int course,
                 bool lined);

// ---- the radar's map

// seg11:0x488c(lined): the course drawn anew on the map's backing, with its walls or without them, the gun squares
// blacked where the course has no guns, and copied to the radar's bitmap [BYTES seg11:0x488c-0x491b]. The briefing entry,
// which makes the backing, and a race's end call it without walls, the end of the line-up with them [BYTES
// seg9:0x5fcc-0x6081]. The original draws on over what stands there; from black the same picture comes out.
void draw_race_map(const world::World& w, const CourseTools& tools, bool lined);

// [BYTES seg8:0x66f0-0x674a seg8:0x79a5-0x79e2]: the square of the destroyed course gun, pool-8 record `rec`, blacked on
// both, and the walls drawn over it while the race runs.
void erase_course_gun(const world::World& w, const CourseTools& tools, int rec);

// ---- the briefing's course page

// seg17:0x14fc: the course with its walls in a square of `side` at (x, y) of the window [BYTES seg17:0x14fc-0x15b9].
void draw_course_page(const world::World& w, const CourseTools& tools, int x, int y, int side);

}  // namespace is::hud
