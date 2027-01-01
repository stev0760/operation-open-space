#include "debug/helm.h"

#include <algorithm>
#include <cstdlib>
#include <limits>

#include "base/index.h"
#include "debug/keys.h"
#include "debug/wave_sight.h"
#include "shell/frame_scheduler.h"
#include "world/flight.h"
#include "world/record_checks.h"

namespace is::debug {

namespace {

using world::World;

constexpr int kDriftSteps = 20;  // so many steps of its own drift the ship steers against
// Distances in units of the world.
constexpr int kGunRange = 4000;
constexpr int kNear = 700;       // here the ship brakes, where it is to shoot
constexpr std::uint32_t kWeaponMs = 1500, kWeaponSpreadMs = 4000;
constexpr std::uint32_t kChangeMs = 4000, kChangeSpreadMs = 9000;

constexpr std::uint16_t kKeyTab = 0x09, kKeyEnter = 0x0d;
// The keys of the controls, in the order of Control.
constexpr std::array<std::uint16_t, 6> kControlKeys = {world::kVkLeft, world::kVkRight, world::kVkUp,
                                                       world::kVkDown, world::kVkSpace, world::kVkControl};
// The buttons of the stick for the last two of them, as the INI's JBtn0 and JBtn3 have them by default.
constexpr std::uint32_t kFireButton = 1u << 0, kOverThrustButton = 1u << 3;

// The stick's cell, of five across and five down, for each heading (world.md "Joystick") [BYTES DGROUP:0x1018].
struct Cell {
    std::uint32_t x = 0, y = 0;
};
constexpr std::array<Cell, kHeadings> kStickCells = {{{2, 0}, {3, 0}, {4, 0}, {4, 1}, {4, 2}, {4, 3}, {4, 4}, {3, 4}, {2, 4}, {1, 4}, {0, 4}, {0, 3}, {0, 2}, {0, 1}, {0, 0}, {1, 0}}};
constexpr std::uint32_t kCellWidth = 0x3444, kCellMiddle = kCellWidth / 2;
constexpr Cell kStickMiddle = {2, 2};

}  // namespace

// ---- the course

int length(const Delta& d) { return std::max(std::abs(d.x), std::abs(d.y)); }

Delta way(const World& w, const world::ObjectRecord& from, const world::ObjectRecord& to) {
    const auto across = [&](int d) {
        if (w.kind == world::kRaceWave) return d;
        if (d > world::kWorldUnits / 2) return d - world::kWorldUnits;
        return d < -world::kWorldUnits / 2 ? d + world::kWorldUnits : d;
    };
    return {across(to.x - from.x), across(to.y - from.y)};
}

int heading_of(const Delta& d) {
    int best = 0;
    std::int64_t most = std::numeric_limits<std::int64_t>::min();
    for (int h = 0; h < kHeadings; ++h) {
        const std::int64_t along = std::int64_t{d.x} * world::heading_dx(h) + std::int64_t{d.y} * world::heading_dy(h);
        if (along > most) {
            most = along;
            best = h;
        }
    }
    return best;
}

const world::ObjectRecord* own_object(const World& w) {
    return world::rec_ok(w.pools, w.roles.ships, w.player) ? &w.pools.rec(w.roles.ships, w.player) : nullptr;
}

std::optional<int> nearest_gate(const World& w) {
    const world::ObjectRecord* const own = own_object(w);
    if (own == nullptr) return std::nullopt;
    std::optional<int> gate;
    int nearest = std::numeric_limits<int>::max();
    // Every other record of the pool is a gate's middle (pilots.md "Strategy keys", E) [BYTES seg13:0xa3c8].
    for (int rec = 0; rec < 2 * w.gates; rec += 2) {
        if (!in_play(w, world::kPoolGateCentres, rec)) continue;
        const int far = length(way(w, *own, w.pools.rec(world::kPoolGateCentres, rec)));
        if (far >= nearest) continue;
        nearest = far;
        gate = rec;
    }
    return gate;
}

// ---- the controls

Course course_along(const world::ObjectRecord& own, const Delta& d) {
    Course course;
    const int to = heading_of({d.x - own.vx * kDriftSteps, d.y - own.vy * kDriftSteps});
    course.turn = (to - own.frame) & (kHeadings - 1);
    course.controls.heading = to;
    course.controls.held[kRight] = course.turn > 0 && course.turn <= kHeadings / 2;
    course.controls.held[kLeft] = course.turn > kHeadings / 2;
    return course;
}

Controls approach(const world::ObjectRecord& own, const Delta& d, bool attack, DriverRandom& random) {
    const Course course = course_along(own, d);
    const bool on_course = course.on_course(), close = attack && length(d) < kNear;
    Controls c = course.controls;
    c.held[kThrust] = on_course && !close;
    c.held[kBrake] = close;
    c.held[kFire] = attack && on_course && length(d) < kGunRange;
    c.held[kOverThrust] = on_course && length(d) > kGunRange && random.one_in(8);
    return c;
}

void Helm::set(const Controls& controls, bool stick, DriverHand& hand) {
    for (std::size_t i = 0; i < kControls; ++i) {
        // By the stick the game turns the ship itself, and thrusts once it heads there.
        const bool down = controls.held[i] && !stick;
        if (down != held_[i]) hand.key(kControlKeys[i], down);
        held_[i] = down;
    }
    const std::optional<int> heading = stick ? controls.heading : std::nullopt;
    const std::uint32_t buttons = !stick ? 0 : (controls.held[kFire] ? kFireButton : 0) | (controls.held[kOverThrust] ? kOverThrustButton : 0);
    if (heading == stick_ && buttons == stick_buttons_) return;
    const Cell cell = heading ? kStickCells[ix(*heading)] : kStickMiddle;
    hand.act(JoystickEvent{JoystickReading{cell.x * kCellWidth + kCellMiddle, cell.y * kCellWidth + kCellMiddle, buttons}});
    stick_ = heading;
    stick_buttons_ = buttons;
}

void Helm::let_go(DriverHand& hand) { set({}, stick_.has_value() || stick_buttons_ != 0, hand); }

void WeaponKeys::use(std::uint32_t tick, DriverHand& hand, DriverRandom& random) {
    if (shell::tick_reached(tick, weapon_after_)) {
        weapon_after_ = tick + kWeaponMs + random.below(kWeaponSpreadMs);
        hand.tap(random.one_in(2) ? kKeyEnter : 'Z');
    }
    if (!shell::tick_reached(tick, change_after_)) return;
    change_after_ = tick + kChangeMs + random.below(kChangeSpreadMs);
    hand.tap(random.one_in(4) ? kKeyCapsLock : kKeyTab, 2 * DriverHand::kTapMs);
}

}  // namespace is::debug
