#include "debug/action_wave.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

#include "base/index.h"
#include "debug/keys.h"
#include "debug/wave_sight.h"
#include "shell/frame_scheduler.h"
#include "world/flight.h"
#include "world/record_checks.h"
#include "world/world.h"

namespace is::debug {

namespace {

using world::World;

constexpr std::uint32_t kGlanceMs = 60;       // from one look at the course to the next
constexpr std::uint32_t kPauseMs = 300;       // while the ship does not obey
constexpr int kShortestWaveS = 40;
constexpr std::uint32_t kWaveSpreadS = 140;
constexpr std::uint32_t kAimMs = 15'000, kAimSpreadMs = 15'000;
constexpr std::uint32_t kToGateMs = 45'000;   // the patience with the way to the gate by hand
constexpr int kLatestS = 60;                  // so long after its time a wave is left in Command mode
constexpr std::uint32_t kWeaponMs = 1500, kWeaponSpreadMs = 4000;
constexpr std::uint32_t kChangeMs = 4000, kChangeSpreadMs = 9000;
constexpr std::uint32_t kAsideMs = 8000, kAsideSpreadMs = 17'000;

// Distances in units of the world.
constexpr int kGunRange = 4000;
constexpr int kNear = 700;                    // here the ship brakes, where it is to shoot
constexpr int kDriftSteps = 20;               // so many steps of its own drift it steers against

constexpr int kHeadings = 16;
constexpr std::uint16_t kKeyTab = 0x09, kKeyEnter = 0x0d;
// The keys of the controls, in the order of ActionWave::Control.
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

struct Delta {
    int x = 0, y = 0;
};

// The way from one object to another, the short one round the world but in a race, which has edges.
Delta way(const World& w, const world::ObjectRecord& from, const world::ObjectRecord& to) {
    const auto across = [&](int d) {
        if (w.kind == world::kRaceWave) return d;
        if (d > world::kWorldUnits / 2) return d - world::kWorldUnits;
        return d < -world::kWorldUnits / 2 ? d + world::kWorldUnits : d;
    };
    return {across(to.x - from.x), across(to.y - from.y)};
}

int length(const Delta& d) { return std::max(std::abs(d.x), std::abs(d.y)); }

// The heading of 0 ... 15 that points nearest along `d`.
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

// The flag of the race that the player's ship has to pass next (ShipRecord::checkpoint): the pool of the
// gate posts holds the flags behind the posts.
int next_flag(const World& w) {
    return world::ship_ok(w.player) ? w.ships[ix(w.player)].checkpoint + 2 * w.gates : -1;
}

}  // namespace

void ActionWave::begin(const StateView& view, bool last, DriverHand& hand, DriverRandom& random) {
    *this = ActionWave();
    limit_s_ = kShortestWaveS + static_cast<int>(random.below(kWaveSpreadS));
    last_ = last;
    any_ship_ = random.one_in(4);
    self_destruct_ = random.one_in(25);
    weapon_after_ = change_after_ = needs_after_ = view.tick;
    aside_after_ = view.tick + kAsideMs;
    asides_.begin(view.tick);
    hand.note("action: wave " + std::to_string(view.wave) + ": " + std::to_string(limit_s_) + " s" +
              (any_ship_ ? ", any ship" : "") + (self_destruct_ ? ", self-destruction" : "") +
              (last_ ? ", the last of the game" : ""));
}

void ActionWave::resume(const StateView& view) {
    aim_.reset();
    needs_after_ = view.tick + kNeedsEveryMs;
    if (out_until_) out_until_ = view.tick + kToGateMs;
    if (handed_over_) way_out_.resume(view);
}

// ---- the controls

void ActionWave::set(const Controls& controls, bool stick, DriverHand& hand) {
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

void ActionWave::let_go(DriverHand& hand) { set({}, stick_.has_value() || stick_buttons_ != 0, hand); }

ActionWave::Controls ActionWave::steer(const StateView& view, DriverRandom& random) const {
    Controls c;
    const World& w = *view.world;
    const world::ObjectRecord* const own = own_object(w);
    if (own == nullptr || !aim_ || !world::rec_ok(w.pools, aim_->pool, aim_->rec)) return c;
    const Delta d = way(w, *own, w.pools.rec(aim_->pool, aim_->rec));
    const int to = heading_of({d.x - own->vx * kDriftSteps, d.y - own->vy * kDriftSteps});
    const int turn = (to - own->frame) & (kHeadings - 1);
    c.heading = to;
    c.held[kRight] = turn > 0 && turn <= kHeadings / 2;
    c.held[kLeft] = turn > kHeadings / 2;
    const bool on_course = turn <= 1 || turn == kHeadings - 1;
    const bool close = aim_->attack && length(d) < kNear;
    c.held[kThrust] = on_course && !close;
    c.held[kBrake] = close;
    c.held[kFire] = aim_->attack && on_course && length(d) < kGunRange;
    c.held[kOverThrust] = on_course && length(d) > kGunRange && random.one_in(8);
    return c;
}

// ---- what to head for

bool ActionWave::aim_holds(const StateView& view) const {
    if (!aim_ || shell::tick_reached(view.tick, aim_->until)) return false;
    const World& w = *view.world;
    return in_play(w, aim_->pool, aim_->rec) && (w.kind != world::kRaceWave || aim_->rec == next_flag(w));
}

void ActionWave::draw_aim(const StateView& view, DriverRandom& random) {
    struct Kind {
        int pool = 0;
        bool attack = false;
        std::size_t weight = 0;
    };
    constexpr std::array<Kind, 7> kKinds = {{{world::kPoolIcons, false, 6},
                                             {kPoolOfPods, false, 3},
                                             {world::kPoolShips, true, 5},
                                             {world::kPool9, true, 3},  // the viruses
                                             {world::kPoolGatePosts, true, 2},
                                             {world::kPoolRocks, true, 1},
                                             {world::kPoolIcons, true, 1}}};
    const World& w = *view.world;
    aim_.reset();
    Aim aim;
    aim.until = view.tick + kAimMs + random.below(kAimSpreadMs);
    if (w.kind == world::kRaceWave) {
        aim.pool = world::kPoolGatePosts;
        aim.rec = next_flag(w);
        if (in_play(w, aim.pool, aim.rec)) aim_ = aim;
        return;
    }
    if (own_ship(w, view.tick).fuel < kLowFuel && any_in_play(w, world::kPool4)) {
        for (aim.pool = world::kPool4; !in_play(w, aim.pool, aim.rec); ++aim.rec) {
        }
        aim_ = aim;
        return;
    }
    std::vector<Kind> kinds;
    for (const Kind& kind : kKinds) {
        const bool is_there = kind.pool == w.roles.ships ? any_ship_to_attack(w, any_ship_) : any_in_play(w, kind.pool);
        if (is_there) kinds.insert(kinds.end(), kind.weight, kind);
    }
    if (kinds.empty()) return;
    const Kind kind = kinds[random.below(static_cast<std::uint32_t>(kinds.size()))];
    std::vector<int> records;
    for (int rec = 0; rec < w.pools.in_use(kind.pool); ++rec)
        if (in_play(w, kind.pool, rec) && (kind.pool != w.roles.ships || worth_attacking(w, rec, any_ship_)))
            records.push_back(rec);
    if (records.empty()) return;
    aim.pool = kind.pool;
    aim.attack = kind.attack;
    aim.rec = records[random.below(static_cast<std::uint32_t>(records.size()))];
    aim_ = aim;
}

bool ActionWave::aim_at_gate(const StateView& view) {
    const World& w = *view.world;
    const world::ObjectRecord* const own = own_object(w);
    if (own == nullptr) return false;
    int nearest = std::numeric_limits<int>::max();
    // Every other record of the pool is a gate's middle (pilots.md "Strategy keys", E) [BYTES seg13:0xa3c8].
    for (int rec = 0; rec < 2 * w.gates; rec += 2) {
        if (!in_play(w, world::kPoolGateCentres, rec)) continue;
        const int far = length(way(w, *own, w.pools.rec(world::kPoolGateCentres, rec)));
        if (far >= nearest) continue;
        nearest = far;
        aim_ = Aim{world::kPoolGateCentres, rec, false, view.tick + kToGateMs};
    }
    return nearest != std::numeric_limits<int>::max();
}

// ---- beside the course

void ActionWave::use_weapons(const StateView& view, DriverHand& hand, DriverRandom& random) {
    if (shell::tick_reached(view.tick, weapon_after_)) {
        weapon_after_ = view.tick + kWeaponMs + random.below(kWeaponSpreadMs);
        hand.tap(random.one_in(2) ? kKeyEnter : 'Z');
    }
    if (!shell::tick_reached(view.tick, change_after_)) return;
    change_after_ = view.tick + kChangeMs + random.below(kChangeSpreadMs);
    hand.tap(random.one_in(4) ? kKeyCapsLock : kKeyTab, 2 * DriverHand::kTapMs);
}

void ActionWave::see_to_needs(const StateView& view, DriverHand& hand) {
    if (!shell::tick_reached(view.tick, needs_after_)) return;
    needs_after_ = view.tick + kNeedsEveryMs;
    const OwnShip own = own_ship(*view.world, view.tick);
    const bool needs = own.fuel < kLowFuel || own.weakest < kLowHealth;
    if (!needs || own.money <= kMoneyForRepairs || flown_by_hand(*view.world)) return;
    hand.note("action: the ambulance is called");
    hand.tap('H');
}

// ---- a decision

std::optional<std::uint32_t> ActionWave::hand_over(const StateView& view, DriverHand& hand, DriverRandom& random,
                                                   StrategyWave::Way way) {
    let_go(hand);
    handed_over_ = true;
    way_out_.leave_by(view, way);
    return way_out_.act(view, hand, random);
}

std::optional<std::uint32_t> ActionWave::act(const StateView& view, DriverHand& hand, DriverRandom& random) {
    if (handed_over_) return way_out_.act(view, hand, random);
    if (view.world == nullptr || view.seconds < kQuietSeconds) return kPauseMs;
    const World& w = *view.world;
    // The ship may not obey for as long as the wave lasts.
    if (view.seconds >= limit_s_ + kLatestS) return hand_over(view, hand, random, StrategyWave::Way::kGate);
    if (!own_ship(w, view.tick).obeys) {
        let_go(hand);
        return kPauseMs;
    }
    if (w.play_mode != world::PlayMode::kAction) {
        let_go(hand);
        hand.tap(kKeyF12);
        return kModeMs;
    }
    if (view.seconds >= limit_s_ && !out_until_) {
        if (last_ || flown_by_hand(w)) return hand_over(view, hand, random, StrategyWave::Way::kDropGame);
        if (self_destruct_) return hand_over(view, hand, random, StrategyWave::Way::kSelfDestruct);
        hand.note("action: to the gate");
        out_until_ = view.tick + kToGateMs;
        aim_.reset();
    }
    if (out_until_ && (shell::tick_reached(view.tick, *out_until_) || !(aim_holds(view) || aim_at_gate(view))))
        return hand_over(view, hand, random, StrategyWave::Way::kGate);
    if (!out_until_ && !aim_holds(view)) draw_aim(view, random);
    if (!out_until_ && shell::tick_reached(view.tick, aside_after_)) {
        aside_after_ = view.tick + kAsideMs + random.below(kAsideSpreadMs);
        let_go(hand);
        return asides_.act(view, hand, random);
    }
    see_to_needs(view, hand);
    set(steer(view, random), view.joystick, hand);
    if (aim_ && aim_->attack) use_weapons(view, hand, random);
    return kGlanceMs;
}

}  // namespace is::debug
