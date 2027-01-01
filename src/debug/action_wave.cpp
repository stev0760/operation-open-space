#include "debug/action_wave.h"

#include <string>
#include <vector>

#include "debug/keys.h"
#include "debug/wave_sight.h"
#include "shell/frame_scheduler.h"
#include "world/flight.h"
#include "world/record_checks.h"
#include "world/world.h"

namespace is::debug {

namespace {

using world::World;

constexpr std::uint32_t kPauseMs = 300;       // while the ship does not obey
constexpr int kShortestWaveS = 40;
constexpr std::uint32_t kWaveSpreadS = 140;
constexpr std::uint32_t kAimMs = 15'000, kAimSpreadMs = 15'000;
constexpr std::uint32_t kToGateMs = 45'000;   // the patience with the way to the gate by hand
constexpr int kLatestS = 60;                  // so long after its time a wave is left in Command mode
constexpr std::uint32_t kAsideMs = 8000, kAsideSpreadMs = 17'000;

}  // namespace

void ActionWave::begin(const StateView& view, bool last, DriverHand& hand, DriverRandom& random) {
    *this = ActionWave();
    limit_s_ = kShortestWaveS + static_cast<int>(random.below(kWaveSpreadS));
    last_ = last;
    any_ship_ = random.one_in(4);
    self_destruct_ = random.one_in(25);
    weapons_.begin(view.tick);
    needs_after_ = view.tick;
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

void ActionWave::let_go(DriverHand& hand) { helm_.let_go(hand); }

Controls ActionWave::steer(const StateView& view, DriverRandom& random) const {
    const World& w = *view.world;
    const world::ObjectRecord* const own = own_object(w);
    if (own == nullptr || !aim_ || !world::rec_ok(w.pools, aim_->pool, aim_->rec)) return {};
    return approach(*own, way(w, *own, w.pools.rec(aim_->pool, aim_->rec)), aim_->attack, random);
}

// ---- what to head for

bool ActionWave::aim_holds(const StateView& view) const {
    if (!aim_ || shell::tick_reached(view.tick, aim_->until)) return false;
    return in_play(*view.world, aim_->pool, aim_->rec);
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
    const std::optional<int> gate = nearest_gate(*view.world);
    if (gate) aim_ = Aim{world::kPoolGateCentres, *gate, false, view.tick + kToGateMs};
    return gate.has_value();
}

// ---- beside the course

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
    helm_.set(steer(view, random), view.joystick, hand);
    if (aim_ && aim_->attack) weapons_.use(view.tick, hand, random);
    return kGlanceMs;
}

}  // namespace is::debug
