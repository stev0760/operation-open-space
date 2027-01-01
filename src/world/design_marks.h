// Three marks of a ship's design, by which the designs of a race's and a duel's computer ships are picked: seg14:0x2300
// works them out for the player's design and for each that it weighs, once for a race and once for a duel
// (docs/re/races.md "Which ships race", "The duel's opponents"). Portable.
#pragma once

#include <cstdint>

namespace is::fmt {
struct ShipRecord;
struct BodyRecord;
}  // namespace is::fmt

namespace is::world {

struct DesignMarks {
    // (10·thruster - drag)·10 / (mass + 2·fuel tank), all in 16 bits. A race weighs it as it is; a duel takes 1 for
    // anything below [BYTES seg14:0x2760-0x2772 seg14:0x2946-0x2973].
    std::int16_t acceleration = 0;
    // The low word of 5·thruster·345 / drag, 1 at least [BYTES seg14:0x2775-0x278d seg14:0x297a-0x2991].
    std::int16_t top_speed = 1;
    // mass·armour / 360 in 32 bits, 1 at least; only a duel reads it [BYTES seg14:0x2997-0x29c5].
    std::int32_t toughness = 1;
};

// The marks of a design and its body, mass = 10·strength·(armour / 4 + 100) / 100 in 32 bits [BYTES
// seg14:0x26f6-0x273f seg14:0x28d1-0x292d]. A Ship Factory design can make a divisor 0, where the original stops with
// a division error: the acceleration is then 0 and the top speed 1 [DESIGN ADR 0016 decision 4].
DesignMarks design_marks(const fmt::ShipRecord& design, const fmt::BodyRecord& body);

}  // namespace is::world
