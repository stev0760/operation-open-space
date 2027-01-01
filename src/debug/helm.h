// The ship's controls in a driver's hand: the arrow keys, Space and Ctrl, or the stick where the program reads a
// joystick (docs/re/world.md "Polled keys", "Joystick"), the heading that leads somewhere, and the keys of the
// weapon systems. For the players of waves that fly by hand (action_wave.h, race_wave.h, duel_wave.h). Portable.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "debug/driver_hand.h"
#include "debug/driver_random.h"
#include "world/world.h"

namespace is::debug {

constexpr int kHeadings = 16;
constexpr std::uint32_t kGlanceMs = 60;  // from one look at the course to the next

// ---- the course

// A way in units of the world.
struct Delta {
    int x = 0, y = 0;
};
// A place of the world.
struct Point {
    int x = 0, y = 0;
};
// The longer side of a way: what the drivers take for its length.
int length(const Delta& d);
// The way between two objects, the short one round the world but in a race, which has edges.
Delta way(const world::World& w, const world::ObjectRecord& from, const world::ObjectRecord& to);
// The heading of 0 ... 15 that points nearest along `d`.
int heading_of(const Delta& d);

const world::ObjectRecord* own_object(const world::World& w);
// The middle of the gate nearest to the player's ship, a record of pool 12; nothing when the wave has none.
std::optional<int> nearest_gate(const world::World& w);

// ---- the controls

// The controls as they are to stand until the next decision.
enum Control : std::uint8_t { kLeft,
                              kRight,
                              kThrust,
                              kBrake,
                              kFire,
                              kOverThrust,
                              kControls };
struct Controls {
    std::array<bool, kControls> held{};
    std::optional<int> heading;  // 0 ... 15, where the stick points; nothing: it stands in the middle
};

// The ship turns until it heads along `d`, against its own drift. `turn`: how many of the 16 headings it has still to
// turn to the right, which the caller's thrust and fire go by.
struct Course {
    Controls controls;
    int turn = 0;
    bool on_course() const { return turn <= 1 || turn == kHeadings - 1; }
};
Course course_along(const world::ObjectRecord& own, const Delta& d);
// The controls of a ship that flies into what stands at the end of `d`, or, to `attack` it, near it and shoots. Now
// and then it takes the OverThruster for a long way.
Controls approach(const world::ObjectRecord& own, const Delta& d, bool attack, DriverRandom& random);

// What is held at the moment, and the events that change it.
class Helm {
public:
    void set(const Controls& controls, bool stick, DriverHand& hand);
    void let_go(DriverHand& hand);

private:
    std::array<bool, kControls> held_{};  // the keys that are down
    std::optional<int> stick_;            // the heading of the stick
    std::uint32_t stick_buttons_ = 0;
};

// The keys of the weapon systems, and now and then another system, or the cloak and the shield.
class WeaponKeys {
public:
    void begin(std::uint32_t tick) { weapon_after_ = change_after_ = tick; }
    void use(std::uint32_t tick, DriverHand& hand, DriverRandom& random);

private:
    std::uint32_t weapon_after_ = 0, change_after_ = 0;
};

}  // namespace is::debug
