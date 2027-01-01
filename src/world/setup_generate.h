// The parts of the wave generator seg9:0x3202 that stand on their own (setup_generate.cpp; the rest is
// declared in setup.h). Portable.
#pragma once

#include <cstdint>

#include "shell/rng.h"

namespace is::world {

// The opponent and the difficulty of a drawn race.
struct RaceDraw {
    std::int16_t opponent = 0;    // DGROUP:0x94aa, 0 ... 5
    std::int16_t difficulty = 0;  // DGROUP:0x94a8, 0 ... 2
};
// They hang on the races the player has won (DGROUP:0x967c), the rating level DGROUP:0x9334, the class of
// INI `Complex` DGROUP:0x9000 and the number of racers, 1 ... 3, with up to four rand() (docs/re/ships.md,
// "The race chance and the race") [BYTES seg9:0x3b15-0x3cba].
RaceDraw draw_race_opponent(shell::Rng& rng, std::int16_t races_won, std::int16_t level, std::int16_t complex_class,
                            std::int16_t racers);

}  // namespace is::world
