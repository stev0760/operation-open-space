#include "debug/strategy_wave.h"

#include <algorithm>
#include <array>

#include "debug/keys.h"
#include "debug/wave_sight.h"
#include "shell/frame_scheduler.h"
#include "shell/game_state.h"
#include "world/defenders.h"
#include "world/flight.h"
#include "world/world.h"

namespace is::debug {

namespace {

using world::World;

constexpr std::uint32_t kSecondMs = 1000;
constexpr std::uint32_t kKeyStepMs = 200;        // from one key to the next of one act
constexpr int kMostModeKeys = 10;                // so often F12 is tried on the way out
constexpr int kMostSteps = 8;                    // of a search
constexpr std::uint32_t kAsideOneIn = 12;        // so often a decision goes to something beside the plan,
constexpr std::uint32_t kFlightOneIn = 15;       // and of those one to a turn by hand

// How long an order may take. It ends by its object, not by a deadline (pilots.md "Orders end by
// their object").
constexpr std::uint32_t kCaptureMs = 30'000, kAttackMs = 40'000, kHelpMs = 20'000, kFuelMs = 45'000,
                        kRepairMs = 10'000, kAmbulanceMs = 40'000;
constexpr std::uint32_t kRequestMs = 15'000;     // a request of another ship is answered so long

// The keys that step the mark through the objects of a kind [BYTES seg11:0x7132-0x718b].
constexpr std::uint16_t kNextShip = 'R', kNextIcon = 'I', kNextGun = 'Y', kNextVirus = 'V', kNextDefender = 'U';
constexpr std::uint16_t kKeyEscape = shell::kVkEscape;

// The hold that the end of an order leaves (ShipRecord::order).
constexpr int kHoldOrder = 7;
// What a computer ship may ask the player for (world/commands.h CommandWords::req_order).
constexpr int kAskedHelp = 1, kAskedDefence = 5;

// A wave takes no Esc before its third second (world/viruses.h) [BYTES seg11:0x6c40-0x6c45].
constexpr int kSecondsWithoutEscape = 2;

constexpr std::uint32_t seconds(std::uint32_t s) { return s * kSecondMs; }

// The key that steps through the objects of a pool; 0 where none does.
std::uint16_t key_for(int pool) {
    switch (pool) {
    case world::kPoolShips: return kNextShip;
    case world::kPoolIcons:
    case kPoolOfPods: return kNextIcon;
    case world::kPoolGatePosts: return kNextGun;
    case world::kPool9: return kNextVirus;
    case world::kPoolDefenders: return kNextDefender;
    default: return 0;
    }
}

}  // namespace

// ---- the plan

std::uint32_t StrategyWave::Plan::left() const {
    std::uint32_t all = 0;
    for (const std::uint32_t n : tasks) all += n;
    return all;
}

StrategyWave::Task StrategyWave::Plan::take(std::uint32_t n) {
    std::size_t i = 0;
    while (i + 1 < tasks.size() && n >= tasks[i]) n -= tasks[i++];
    if (tasks[i] > 0) --tasks[i];
    return static_cast<Task>(i);
}

std::string StrategyWave::words_of(const Plan& plan) {
    std::string text = ": capture " + std::to_string(plan.of(Task::kCapture)) + ", attack " +
                       std::to_string(plan.of(Task::kAttackShip)) + " ships, " +
                       std::to_string(plan.of(Task::kAttackIcon)) + " icons, " +
                       std::to_string(plan.of(Task::kAttackGun)) + " guns, ambulance " +
                       std::to_string(plan.of(Task::kAmbulance)) + ", " + std::to_string(plan.limit_s) + " s";
    if (plan.any_ship) text += ", any ship";
    if (plan.stays) text += ", and more";
    if (plan.self_destruct) text += ", self-destruction";
    if (plan.drop_game) text += ", the last of the game";
    return text;
}

void StrategyWave::begin(const StateView& view, bool last, DriverHand& hand, DriverRandom& random) {
    *this = StrategyWave();
    const bool by_hand = view.world != nullptr && flown_by_hand(*view.world);
    plan_.limit_s = 60 + static_cast<int>(random.below(by_hand ? 61 : 181));
    plan_.any_ship = random.one_in(6);
    plan_.stays = random.one_in(2);
    draw_tasks(view, random);
    plan_.of(Task::kAmbulance) = random.one_in(4) ? 1 : 0;
    plan_.self_destruct = random.one_in(25);
    plan_.drop_game = last;
    order_until_ = view.tick;
    needs_after_ = view.tick;
    asides_.begin(view.tick);
    request_seen_ = view.asked_at;
    hand.note("strategy: wave " + std::to_string(view.wave) +
              (by_hand ? ": by hand, " + std::to_string(plan_.limit_s) + " s" : words_of(plan_)));
}

// Crimes in a wave of attacks on any ship: an Enforcer that sees them brings the arrest, and the Hall.
void StrategyWave::draw_tasks(const StateView& view, DriverRandom& random) {
    std::uint32_t icons = view.icons > 0 ? static_cast<std::uint32_t>(view.icons) : 0;
    if (plan_.any_ship) {
        plan_.of(Task::kAttackIcon) = 1 + random.below(icons + 1);
        plan_.of(Task::kAttackShip) = 1 + random.below(4);
        plan_.of(Task::kAttackGun) = random.below(3);
    } else {
        if (view.world != nullptr && any_in_play(*view.world, kPoolOfPods)) ++icons;  // the same order takes a pod
        plan_.of(Task::kCapture) = random.below(icons + 1);
        plan_.of(Task::kAttackShip) = random.below(4);
        plan_.of(Task::kAttackGun) = random.below(2);
    }
}

void StrategyWave::resume(const StateView& view) {
    search_.reset();
    order_until_ = view.tick;
    needs_after_ = view.tick + kNeedsEveryMs;
    if (leaving_) start_leaving(view.tick, Way::kGate);  // the visit took its time
}

// ---- a decision

std::optional<std::uint32_t> StrategyWave::act(const StateView& view, DriverHand& hand, DriverRandom& random) {
    if (view.world == nullptr || view.seconds < kQuietSeconds) return kShortestThoughtMs;
    const World& w = *view.world;
    if (!leaving_ && view.seconds >= plan_.limit_s) {
        const bool drops = plan_.drop_game || flown_by_hand(w);
        start_leaving(view.tick, drops ? Way::kDropGame : plan_.self_destruct ? Way::kSelfDestruct
                                                                              : Way::kGate);
    }
    if (leaving_) return leave(view, hand);
    if (flown_by_hand(w)) return fly_by_hand(hand, random);
    return play(view, hand, random);
}

std::uint32_t StrategyWave::play(const StateView& view, DriverHand& hand, DriverRandom& random) {
    const World& w = *view.world;
    const OwnShip own = own_ship(w, view.tick);
    if (!own.obeys) return thought(random);
    if (w.play_mode == world::PlayMode::kAction) {
        hand.tap(kKeyF12);
        return kModeMs;
    }
    if (search_) return step_search(view, hand);
    if (random.one_in(kAsideOneIn))
        return random.one_in(kFlightOneIn) ? fly_between(hand, random) : asides_.act(view, hand, random);
    if (const auto wait = see_to_needs(view, hand, random)) return *wait;
    if (own.order != kNoOrder && own.order != kHoldOrder && !shell::tick_reached(view.tick, order_until_))
        return thought(random);
    if (const auto wait = answer_request(view, hand, random)) return *wait;
    return next_task(view, hand, random);
}

void StrategyWave::order(std::uint16_t key, std::uint32_t patience_ms, const StateView& view, DriverHand& hand) {
    hand.note("strategy: order " + std::string(1, static_cast<char>(key)));
    hand.tap(key);
    order_until_ = view.tick + patience_ms;
}

std::optional<std::uint32_t> StrategyWave::see_to_needs(const StateView& view, DriverHand& hand, DriverRandom& random) {
    if (!shell::tick_reached(view.tick, needs_after_)) return std::nullopt;
    const World& w = *view.world;
    const OwnShip own = own_ship(w, view.tick);
    const bool can_pay = own.money > kMoneyForRepairs;
    if (own.fuel < kLowFuel && any_in_play(w, world::kPool4)) order('G', kFuelMs, view, hand);
    else if ((own.fuel < kLowFuel || own.weakest < kLowHealth) && can_pay) order('H', kAmbulanceMs, view, hand);
    else if (own.weakest < kLowHealth) order('S', kRepairMs, view, hand);
    else return std::nullopt;
    needs_after_ = view.tick + kNeedsEveryMs;
    return thought(random);
}

std::optional<std::uint32_t> StrategyWave::answer_request(const StateView& view, DriverHand& hand,
                                                          DriverRandom& random) {
    if (view.asked_order == kNoOrder || view.asked_at == request_seen_) return std::nullopt;
    request_seen_ = view.asked_at;
    if (shell::tick_reached(view.tick, view.asked_at + kRequestMs) || random.one_in(2)) return std::nullopt;
    Search s;
    s.key = key_for(view.asked_pool);
    if (s.key == 0) return std::nullopt;
    s.pool = view.asked_pool;
    s.rec = view.asked_rec;
    const bool helps = view.asked_order == kAskedHelp || view.asked_order == kAskedDefence;
    s.order_key = helps ? 'D' : 'A';
    s.patience_ms = helps ? kHelpMs : kAttackMs;
    search_ = s;
    hand.note("strategy: the request for order " + std::to_string(view.asked_order) + " is granted");
    return step_search(view, hand);
}

// One of the things that are left; with none, the time to leave has come.
std::uint32_t StrategyWave::next_task(const StateView& view, DriverHand& hand, DriverRandom& random) {
    if (plan_.left() == 0 && plan_.stays) draw_tasks(view, random);
    else if (plan_.left() == 0) plan_.limit_s = 0;
    if (plan_.left() == 0) return thought(random);
    switch (plan_.take(random.below(plan_.left()))) {
    case Task::kCapture: order('C', kCaptureMs, view, hand); break;
    case Task::kAmbulance: order('H', kAmbulanceMs, view, hand); break;
    case Task::kAttackShip:
        if (any_ship_to_attack(*view.world, plan_.any_ship)) return seek(view.world->roles.ships, view, hand);
        break;
    case Task::kAttackIcon:
        if (any_in_play(*view.world, world::kPoolIcons)) return seek(world::kPoolIcons, view, hand);
        break;
    case Task::kAttackGun:
        if (!no_guns_) return seek(world::kPoolGatePosts, view, hand);
        break;
    case Task::kCount: break;
    }
    return thought(random);
}

// Begins the search for an object of a pool to attack.
std::uint32_t StrategyWave::seek(int pool, const StateView& view, DriverHand& hand) {
    Search s;
    s.key = key_for(pool);
    s.pool = pool;
    s.order_key = 'A';
    s.patience_ms = kAttackMs;
    search_ = s;
    return step_search(view, hand);
}

// The mark is looked at first: it may stand right already.
std::uint32_t StrategyWave::step_search(const StateView& view, DriverHand& hand) {
    const World& w = *view.world;
    const OwnShip own = own_ship(w, view.tick);
    const Search& s = *search_;
    const bool ship = s.pool == w.roles.ships;
    const bool found = own.mark_pool == s.pool && (s.rec == -1 || own.mark_rec == s.rec) &&
                       (ship && s.rec == -1 ? worth_attacking(w, own.mark_rec, plan_.any_ship)
                                            : in_play(w, own.mark_pool, own.mark_rec));
    if (found && s.steps > 0) {  // a key has put the mark's display up
        order(s.order_key, s.patience_ms, view, hand);
        search_.reset();
    } else if (s.steps == kMostSteps) {
        no_guns_ = no_guns_ || s.pool == world::kPoolGatePosts;
        search_.reset();
    } else {
        hand.tap(s.key);
        ++search_->steps;
    }
    return kKeyStepMs;
}

// ---- by hand

// A turn in Action mode and back again.
std::uint32_t StrategyWave::fly_between(DriverHand& hand, DriverRandom& random) {
    constexpr std::uint32_t kFlightMs = 5000;
    hand.tap(kKeyF12);
    for (std::uint32_t at = kModeMs; at < kFlightMs; at += seconds(1)) fly_second(at, hand, random);
    hand.tap(kKeyF12, kFlightMs + kModeMs);
    return kFlightMs + 2 * kModeMs;
}

// A second of flight by hand.
void StrategyWave::fly_second(std::uint32_t after, DriverHand& hand, DriverRandom& random) {
    const auto hold = [&](std::uint16_t vk, std::uint32_t from, std::uint32_t ms) {
        hand.key(vk, true, after + from);
        hand.key(vk, false, after + from + ms);
    };
    if (!random.one_in(4)) hold(world::kVkUp, 0, 200 + random.below(700));
    if (random.one_in(2)) hold(random.one_in(2) ? world::kVkLeft : world::kVkRight, 100, 100 + random.below(600));
    if (random.one_in(2)) hold(kKeySpace, 50, 100 + random.below(700));
}

std::uint32_t StrategyWave::fly_by_hand(DriverHand& hand, DriverRandom& random) {
    fly_second(0, hand, random);
    return seconds(1);
}

// ---- the way out

// The gate three times: the pilot may be busy. A flight in Action mode takes back a pilot who flees and
// follows no order (pilots.md "The flee that sticks"). Then the ends of a game; the exit box may be
// answered with Cancel, so its Esc comes again.
const std::array<StrategyWave::WayOut, 12> StrategyWave::kWaysOut = {{{0, Way::kGate},
                                                                      {seconds(20), Way::kGate},
                                                                      {seconds(40), Way::kGate},
                                                                      {seconds(60), Way::kNewPilot},
                                                                      {seconds(63), Way::kGate},
                                                                      {seconds(80), Way::kGate},
                                                                      {seconds(100), Way::kGate},
                                                                      {seconds(120), Way::kSelfDestruct},
                                                                      {seconds(150), Way::kDropGame},
                                                                      {seconds(160), Way::kDropGame},
                                                                      {seconds(170), Way::kDropGame},
                                                                      {seconds(200), Way::kNone}}};

void StrategyWave::leave_by(const StateView& view, Way first) {
    *this = StrategyWave();
    start_leaving(view.tick, first);
}

void StrategyWave::start_leaving(std::uint32_t tick, Way first) {
    leaving_ = true;
    way_ = 0;
    while (way_ + 1 < kWaysOut.size() && kWaysOut[way_].way != first) ++way_;
    leaving_since_ = tick - kWaysOut[way_].after_ms;
}

std::optional<std::uint32_t> StrategyWave::leave(const StateView& view, DriverHand& hand) {
    const World& w = *view.world;
    const OwnShip own = own_ship(w, view.tick);
    // The orders are Command mode's. Where F12 does not lead there the time of the ways runs on, to the last ones,
    // which every mode knows.
    if (w.play_mode != world::PlayMode::kAction) mode_keys_ = 0;
    else if (own.obeys && !flown_by_hand(w) && mode_keys_ < kMostModeKeys) {
        ++mode_keys_;
        hand.tap(kKeyF12);
        return kModeMs;
    }
    const WayOut& next = kWaysOut[std::min(way_, kWaysOut.size() - 1)];
    if (view.tick - leaving_since_ < next.after_ms) return kShortestThoughtMs;
    if (next.way == Way::kDropGame && view.seconds <= kSecondsWithoutEscape) return kShortestThoughtMs;
    ++way_;
    switch (next.way) {
    case Way::kGate: hand.tap('E'); break;
    case Way::kNewPilot:
        hand.note("strategy: the pilot does not leave");
        hand.tap(kKeyF12);
        hand.tap(kKeyF12, kModeMs);
        return 2 * kModeMs;
    case Way::kSelfDestruct:
        // Alt is held and the program's message brings the Ctrl: the accelerator of Alt+X would take
        // the three keys (pilots.md "Key decode").
        hand.note("strategy: self-destruction");
        hand.key(kKeyAlt, true);
        hand.ctrl('X', 1);
        hand.key(kKeyAlt, false, DriverHand::kTapMs);
        break;
    case Way::kDropGame:
        hand.note("strategy: the game is dropped");
        hand.tap(kKeyEscape);
        break;
    case Way::kNone: return std::nullopt;
    }
    return kShortestThoughtMs;
}

}  // namespace is::debug
