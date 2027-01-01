// A race from its line-up to its end (docs/re/races.md "Placement", "The start", "Flags and laps", "The place", "The
// finish and the end"), without the walls (race_walls.h), the computer pilots (race_pilot.h) and the display
// (hud/race_display.h). The words it keeps are World::race (race_state.h), the courses race_course.h's.
//
// The routines that run in the wave frame take its context. A key and the repaint of a panel run between two frames;
// the program makes them a context of their own (flight_hooks.h with_frame_ctx). Portable, no Win32.
#pragma once

#include <cstdint>

#include "world/race_course.h"

namespace is::world {

class World;
struct UpdateCtx;

// The course of the wave, race_course(World::race.course).
const RaceCourse& placed_course(const World& w);

// Whether pool-8 record `rec` of a race is one of its course's guns, which stand behind its posts and the gate's two
// [BYTES seg8:0x66f0-0x670b seg8:0x7988-0x79a3].
bool is_course_gun(const World& w, int rec);

// ---- the start

// seg13:0x545-0x614, ship i's line-up above the gate, in place of its turn until the gun (races.md "The line-up"). `from_y`
// is the ship's height in the world before this frame's step: the one that its last picture shows.
void line_up_ship(UpdateCtx& c, World& w, int i, std::int16_t from_y);

// What a step of the countdown shows beside the finish line.
struct CountdownShown {
    enum class What : std::uint8_t {
        kNothing,
        kThree,  // "3" (DGROUP:0xada), 0x000000ff
        kTwo,    // "2" (DGROUP:0xadc), 0x000000ff
        kOne,    // "1" (DGROUP:0xade), 0x000080ff
        kGo,     // string 2204 "GO", 0x0000ff80
        kErase,  // a black box of 50 x 30 over the text
    };
    What what = What::kNothing;
    std::int16_t x = 0, y = 0;  // its place on the wave's screen [BYTES seg11:0x4693-0x46fa]
};
// seg11:0x4630-0x487c, the tail of the race display's routine while DGROUP:0x9eb4 = 0: one step of the countdown, with
// its sounds, the course shown at its first step, and the gun at its last. Only what it draws is left to the caller,
// hud/race_display.h, which calls it every time, whatever it draws itself.
CountdownShown step_countdown(UpdateCtx& c, World& w);

// ---- the run

// Inside this distance to its flag, in the pixels of Size 1, a ship's every step asks whether the flag is passed; further
// away one in five, by a draw [BYTES seg4:0x2943-0x295a seg4:0x1d55-0x1d6e].
constexpr std::int32_t kFlagNear = 350;

// seg4:0x277a, every frame for the player who flies his ship himself: the flag he passes, the finish line he crosses and
// his finish.
void race_player_flags(UpdateCtx& c, World& w);
// seg4:0x1f25-0x21a7, computer ship i passes its flag: the sound, the passage, the gap and the handicap, and its next
// flag as its goal (races.md "A computer ship", "The handicap h").
void pass_flag(UpdateCtx& c, World& w, int i);
// seg4:0x2462-0x276a, the finish line for a ship that the pilot flies, with its finish and the race's end. The pilot
// calls it at the end of every step on the course, whether the ship has passed a flag or not.
void cross_line(UpdateCtx& c, World& w, int i);

// seg4:0x8b82, the player's place among the ships in play, into RaceState::place.
void count_place(World& w);
// seg4:0x8c80, the ship furthest on, which the course's guns aim at, or -1.
std::int16_t race_leader(const World& w);

// ---- the end

// seg4:0x2da2, the player's finish, from race_player_flags and from the cheat key '1'.
void finish_player(UpdateCtx& c, World& w);
// seg11:0x6bb7-0x6c31, ESC ends the race of a test track (viruses.h KeyUpExit::kRaceEnd).
void end_race_by_key(UpdateCtx& c, World& w);
// seg4:0x8d3a, the ship in play that has finished in the least time: the one that may take the icons (law.md, "The race
// winner"). Without one the original returns a word of its stack that nothing wrote, which reads 0, the player in a
// player's game [DESIGN ADR 0016 decision 1] [BYTES seg4:0x8d47-0x8db0].
std::int16_t race_winner(const World& w);
// seg9:0x6be3-0x6c59, at the wave's end: a computer winner gets the icons that are left.
void credit_race_icons(World& w);

}  // namespace is::world
