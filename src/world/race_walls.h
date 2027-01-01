// The walls of a race course (docs/re/races.md "The wall pass"): their lines, the collisions with them, the finish line
// and the bounce of the gun's shots. A wall runs from pool-8 record i + 2 to the record that byte +0x51 of it names
// (ObjectRecord::race_status), i = 0 ... posts - 1 (race_course.h). The words kept from frame to frame are
// RaceState's. Portable, no Win32.
#pragma once

#include <cstdint>

namespace is::world {

class World;
struct ShotCtx;
struct UpdateCtx;

// seg12:0x3e98, the last of the frame's movers: nothing outside a race; else the race's tanks (tank.h return_race_tanks),
// the lines due erased, and while the race runs the walls drawn and every loose object tested against them. At a race's
// end it runs once more for each wall (RaceState::phase is then kRaceOver), which takes every line off the screen; the
// original's argument is read by nothing [BYTES seg12:0x3ea8-0x3eaf seg12:0x3ee5 seg4:0x2f17-0x2f3d]. An object that has
// gone over a wall is pushed back and flies off it with three quarters of its speed; a ship takes no damage but tumbles,
// anything else takes 50; a computer ship that keeps hitting walls at one flag is destroyed, and one that the wall now
// parts from its goal goes back a flag.
void wall_pass(UpdateCtx& c, World& w);

// seg12:0x4d8e, the finish line, drawn in a race's frame before the movers [BYTES seg7:0xcb4-0xcbb]: two white pixels wide,
// 22 << Size pixels right of the gate's middle, black again at its old place first; none before the course shows, and
// taken away once the race is over.
void draw_finish_line(UpdateCtx& c, World& w);

// seg11:0x5626(j): the first wall that the shot of slot j will meet, when, and the velocity it then flies off with, into
// the slot's words kRicoAt, kRicoVx and kRicoVy (shots.h). Nothing unless a race runs, and nothing when it meets none
// within 50,000 sub-steps [BYTES seg11:0x563d-0x5649 seg11:0x58fb-0x5903].
void aim_ricochet(ShotCtx& c, int j);

}  // namespace is::world
