#include "debug/duel_wave.h"

#include <array>
#include <limits>

#include "base/index.h"
#include "debug/keys.h"
#include "debug/wave_sight.h"
#include "shell/frame_scheduler.h"
#include "shell/game_state.h"
#include "world/record_checks.h"
#include "world/world.h"

namespace is::debug {

namespace {

using world::World;

constexpr std::uint32_t kPauseMs = 300;    // while the ship does not obey, or has nobody to fight yet
constexpr int kLongestS = 420;             // of the wave's seconds,
constexpr int kAloneS = 30;                // and without an opponent, where the gate shuts behind the player for good
constexpr std::uint32_t kToGateMs = 60'000;  // the gate takes five seconds to open
constexpr int kEarliestStepS = 4;
constexpr std::uint32_t kStepSpreadS = 90;
constexpr std::uint32_t kAsideMs = 15'000, kAsideSpreadMs = 30'000;
constexpr std::uint32_t kKeyStepMs = 200;  // from the key that steps the mark to the look at it
constexpr std::uint32_t kAttackMs = 20'000, kFuelMs = 45'000;
constexpr int kMostModeKeys = 4;           // so often F12 is tried for the mode that the plan has
constexpr std::uint16_t kNextShip = 'R';   // [BYTES seg11:0x7132-0x718b]

// The object of a pool in play that is nearest to the player's ship, for which `wanted` holds.
template <typename Wanted>
std::optional<int> nearest_of(const World& w, int pool, const Wanted& wanted) {
    const world::ObjectRecord* const own = own_object(w);
    std::optional<int> found;
    int nearest = std::numeric_limits<int>::max();
    for (int rec = 0; own != nullptr && rec < w.pools.in_use(pool); ++rec) {
        if (!in_play(w, pool, rec) || !wanted(rec)) continue;
        const int far = length(way(w, *own, w.pools.rec(pool, rec)));
        if (far >= nearest) continue;
        nearest = far;
        found = rec;
    }
    return found;
}

}  // namespace

void DuelWave::begin(const StateView& view, bool last, DriverHand& hand, DriverRandom& random) {
    constexpr std::array<Plan, 12> kPlans = {Plan::kFight, Plan::kFight, Plan::kFight, Plan::kFight, Plan::kFight, Plan::kFight, Plan::kFight, Plan::kFight, Plan::kFight, Plan::kLeaveEarly, Plan::kEscape, Plan::kDies};
    *this = DuelWave(by_orders_);
    plan_ = last ? Plan::kEscape : kPlans[random.below(static_cast<std::uint32_t>(kPlans.size()))];
    in_command_ = by_orders_ && !random.one_in(4);
    step_s_ = kEarliestStepS + static_cast<int>(random.below(kStepSpreadS));
    opponents_ = view.world != nullptr ? opponents_left(*view.world) : 0;
    order_until_ = view.tick;
    weapons_.begin(view.tick);
    asides_.begin(view.tick);
    aside_after_ = view.tick + kAsideMs;
    std::string text = "duel: wave " + std::to_string(view.wave) + ": opponents " + std::to_string(opponents_) +
                       (in_command_ ? ", by orders" : ", by hand");
    switch (plan_) {
    case Plan::kFight: text += ", to the end"; break;
    case Plan::kLeaveEarly: text += ", out before the gate shuts"; break;
    case Plan::kEscape: text += ", Esc after " + std::to_string(step_s_) + " s"; break;
    case Plan::kDies: text += ", self-destruction after " + std::to_string(step_s_) + " s"; break;
    }
    hand.note(text + (last ? ", the last of the game" : ""));
}

void DuelWave::resume(const StateView& view) {
    order_until_ = view.tick;
    if (out_until_) out_until_ = view.tick + kToGateMs;
    if (handed_over_) way_out_.resume(view);
}

void DuelWave::ended(const StateView& view, DriverHand& hand) {
    std::string text = "duel: over: opponents " + std::to_string(opponents_) + ": ";
    if (won_s_) text += "won after " + std::to_string(*won_s_) + " s";
    else if (!stopped_.empty()) text += "not finished in its time";
    else if (view.state == shell::kDebriefing) text += "left by the gate";
    else if (view.state == shell::kGameOver || view.state == shell::kHighScores) text += "died";
    else text += "left by the exit box";
    hand.note(text + (stopped_.empty() ? "" : ", " + stopped_));
}

// ---- a decision

std::optional<StrategyWave::Way> DuelWave::way_out(const StateView& view) const {
    if (plan_ == Plan::kEscape && view.seconds >= step_s_) return StrategyWave::Way::kDropGame;
    if (plan_ == Plan::kDies && view.seconds >= step_s_) return StrategyWave::Way::kSelfDestruct;
    return std::nullopt;
}

std::optional<std::uint32_t> DuelWave::act(const StateView& view, DriverHand& hand, DriverRandom& random) {
    if (handed_over_) return way_out_.act(view, hand, random);
    if (view.world == nullptr || view.seconds < kQuietSeconds) return kPauseMs;
    const World& w = *view.world;
    if (!won_s_ && opponents_ > 0 && opponents_left(w) == 0 && own_ship(w, view.tick).obeys) {
        won_s_ = view.seconds;
        hand.note("duel: no opponent is left");
    }
    if (const auto way = way_out(view)) return leave(view, *way, hand, random);
    if (!won_s_ && view.seconds >= (opponents_ > 0 ? kLongestS : kAloneS)) {
        stopped_ = std::to_string(opponents_left(w)) + " left after " + std::to_string(view.seconds) + " s";
        hand.note("duel: stopped: " + stopped_);
        return leave(view, StrategyWave::Way::kDropGame, hand, random);
    }
    if (!own_ship(w, view.tick).obeys) {
        helm_.let_go(hand);
        return kPauseMs;
    }
    if (won_s_ || plan_ == Plan::kLeaveEarly) {
        // The pilot finds the way by the order E, which Command mode takes, and the ways behind it end every wave.
        if (w.play_mode != world::PlayMode::kAction || !flies_out(view, hand, random))
            return leave(view, StrategyWave::Way::kGate, hand, random);
        return kGlanceMs;
    }
    if (in_command_ != (w.play_mode != world::PlayMode::kAction)) {
        helm_.let_go(hand);
        if (mode_keys_++ == kMostModeKeys) {  // the game's question about Command mode may be answered with No
            in_command_ = !in_command_;
            return kPauseMs;
        }
        hand.tap(kKeyF12);
        return kModeMs;
    }
    mode_keys_ = 0;
    if (shell::tick_reached(view.tick, aside_after_)) {
        aside_after_ = view.tick + kAsideMs + random.below(kAsideSpreadMs);
        helm_.let_go(hand);
        return asides_.act(view, hand, random);
    }
    return in_command_ ? fight_by_orders(view, hand, random) : fight_by_hand(view, hand, random);
}

std::optional<std::uint32_t> DuelWave::leave(const StateView& view, StrategyWave::Way way, DriverHand& hand,
                                             DriverRandom& random) {
    helm_.let_go(hand);
    handed_over_ = true;
    way_out_.leave_by(view, way);
    return way_out_.act(view, hand, random);
}

// ---- the fight

// The mark is stepped on to an opponent in the wave, which then gets the order. The pilot sees to the fight itself, and
// the order ends with its object.
std::uint32_t DuelWave::fight_by_orders(const StateView& view, DriverHand& hand, DriverRandom& random) {
    const World& w = *view.world;
    const OwnShip own = own_ship(w, view.tick);
    if (own.order != kNoOrder && !shell::tick_reached(view.tick, order_until_)) return thought(random);
    if (low_on_fuel(w) && any_in_play(w, world::kPool4)) {
        hand.tap('G');
        order_until_ = view.tick + kFuelMs;
        return thought(random);
    }
    if (!any_ship_to_attack(w, true)) return thought(random);  // the next one waits behind the gate
    if (own.mark_pool == w.roles.ships && worth_attacking(w, own.mark_rec, true)) {
        hand.tap('A');
        order_until_ = view.tick + kAttackMs;
        return thought(random);
    }
    hand.tap(kNextShip);
    return kKeyStepMs;
}

std::uint32_t DuelWave::fight_by_hand(const StateView& view, DriverHand& hand, DriverRandom& random) {
    const World& w = *view.world;
    const world::ObjectRecord& own = w.pools.rec(w.roles.ships, w.player);
    const std::optional<int> tank = low_on_fuel(w) ? nearest_of(w, world::kPool4, [](int) { return true; }) : std::nullopt;
    const std::optional<int> opponent =
        nearest_of(w, w.roles.ships, [&](int rec) { return worth_attacking(w, rec, true); });
    if (!tank && !opponent) {
        helm_.let_go(hand);
        return kPauseMs;
    }
    const Delta d = way(w, own, tank ? w.pools.rec(world::kPool4, *tank) : w.pools.rec(w.roles.ships, *opponent));
    helm_.set(approach(own, d, !tank, random), view.joystick, hand);
    if (opponent) weapons_.use(view.tick, hand, random);
    return kGlanceMs;
}

bool DuelWave::flies_out(const StateView& view, DriverHand& hand, DriverRandom& random) {
    const World& w = *view.world;
    const std::optional<int> gate = nearest_gate(w);
    if (!out_until_) out_until_ = view.tick + kToGateMs;
    if (!gate || shell::tick_reached(view.tick, *out_until_)) return false;
    const world::ObjectRecord& own = w.pools.rec(w.roles.ships, w.player);
    const Delta d = way(w, own, w.pools.rec(world::kPoolGateCentres, *gate));
    helm_.set(approach(own, d, false, random), view.joystick, hand);
    return true;
}

}  // namespace is::debug
