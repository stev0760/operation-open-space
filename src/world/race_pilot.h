// How a computer ship flies a race: seg4:0x144c, with its tank, its OverThruster and its place on the line past a flag
// (docs/re/races.md "The computer pilots in a race"). What a ship does at a flag it passes and on the finish line is
// race.h's (pass_flag, cross_line). Portable, no Win32.
//
// The routine measures in the pixels of Size 1, whatever Size is: a leg is twice the difference of two screen points,
// shifted right by Size. The steps that only reckon stand here by themselves, for the tests; race_pilot runs them in the
// original's order.
#pragma once

#include <cstdint>

#include "world/sprite.h"

namespace is::world {

class World;
struct UpdateCtx;

// seg4:0x144c(i, full), cdecl: ship i's goal, its approach and its bias in a race, and after the race the goal it keeps.
// The steer calls it while the race runs or the goal is an icon, `full` by `Detail` or its own count [BYTES
// seg4:0xc13-0xc56]; the ship mover calls it for a tumbling ship without `full` [BYTES seg13:0x1f7-0x21c]. It runs for
// the player's ship too while the computer flies it, in the demo [OPEN M6] and while a virus has the ship.
void race_pilot(UpdateCtx& c, World& w, int i, bool full);

// ---- its reckoning

// The leg from one screen point to another, in the pixels of Size 1: 2·(to - from) sar Size on each axis, in 16 bits
// [BYTES seg4:0x163d-0x165b].
Point16 course_leg(Point16 from, Point16 to, std::int16_t size);

// How the ship comes up to its flag or its tank [BYTES seg4:0x163d-0x1748].
struct RunUp {
    Point16 off;                // [bp-0xa], [bp-8]: the leg from the target to the ship
    std::int32_t distance = 1;  // [bp-0x2e]: its length, never 0
    std::int32_t speed = 1;     // [bp-0x2a]: the length of the velocity, never 0
    // [bp-0x32] and [bp-0x3a]: 128 times the cosine and the sine of the angle from the ship's velocity to the target. 128
    // and 0 is straight at it; a sine above 0 has the target on the ship's right.
    std::int32_t ahead = 0;
    std::int32_t side = 0;
};
RunUp run_up(Point16 ship, Point16 target, std::int16_t vx, std::int16_t vy, std::int16_t size);

// The bias of the heading past the flag, in sixteenths of a turn away from the side on which the ship rounds it, by the
// handicap h (RaceState::handicap): a lower h keeps the ship closer to the best line. 2 ... 4 with the flag on the wrong
// side, else 2 ... -2. kBiasBrake also slows the ship [BYTES seg4:0x1778-0x1b19].
constexpr std::int16_t kBiasBrake = 4;
std::int16_t flag_bias(const RunUp& r, bool left_turn, std::int16_t h);
// Whether the ship turns hard round the flag: close by and straight at it [BYTES seg4:0x1b1e-0x1b72].
bool turns_hard(const RunUp& r, std::int16_t h);
// Whether the ship drifts to its flag without thrust [BYTES seg4:0x1cf8-0x1d46].
bool drifts_to_flag(const RunUp& r, std::int16_t h);
// Whether the ship has rounded its flag: `behind` and `beyond` are the legs from the flag to the one before it and to the
// next [BYTES seg4:0x1d7c-0x1f21].
bool rounds_flag(const RunUp& r, Point16 behind, Point16 beyond, std::int16_t h);
// Whether the ship lies well enough for the OverThruster out of a flag: `back` is the leg from the ship to the flag it has
// passed. Its heading points away from that leg, and its velocity does not run along it [BYTES seg4:0x226b-0x239f].
bool clear_of_flag(Point16 back, std::int16_t heading, std::int16_t vx, std::int16_t vy, std::int32_t speed, std::int16_t h);

}  // namespace is::world
