#include "debug/event_source.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

#include "base/arith16.h"
#include "base/index.h"
#include "debug/action_wave.h"
#include "debug/game_driver.h"
#include "debug/key_driver.h"
#include "debug/strategy_wave.h"
#include "debug/wave_sight.h"
#include "shell/frame_scheduler.h"
#include "world/record_checks.h"
#include "world/world.h"

namespace is::debug {

namespace {

constexpr std::string_view kKeyDriverName = "keys";

// The drivers that play whole games (game_driver.h), by their names.
struct GameDriverKind {
    std::string_view name;
    std::unique_ptr<WavePlayer> (*wave)() = nullptr;
    GameDriver::Taste taste;
};
std::unique_ptr<WavePlayer> by_orders() { return std::make_unique<StrategyWave>(); }
std::unique_ptr<WavePlayer> by_hand() { return std::make_unique<ActionWave>(); }
constexpr std::array<GameDriverKind, 4> kGameDrivers = {{{"strategy", by_orders, {true, std::nullopt}},
                                                         {"action", by_hand, {false, std::nullopt}},
                                                         {"races", by_hand, {false, nav::RowKind::kRace}},
                                                         {"duels", by_orders, {true, nav::RowKind::kDuel}}}};

// Whether an event is a key or a button that goes up.
bool is_release(const Event& e) {
    if (const auto* const key = std::get_if<KeyEvent>(&e.what)) return !key->down;
    const auto* const button = std::get_if<ButtonEvent>(&e.what);
    return button != nullptr && button->press == Press::kUp;
}

// The values of the World, 0 where the view has none.
std::int64_t world_value(const world::World* w, ValueName name) {
    if (w == nullptr) return 0;
    const bool in_race = w->kind == world::kRaceWave;
    const bool has_ship = world::ship_ok(w->player);
    switch (name) {
    case ValueName::kKind: return w->kind;
    case ValueName::kRace:
        if (!in_race) return 0;
        if (w->race.started == 0) return 1;
        return w->race.phase == world::kRaceOver ? 3 : 2;
    case ValueName::kLaps: {
        // Below 0 the ship has only the line before it (docs/re/races.md "Flags and laps").
        const int laps = has_ship ? w->ships[ix(w->player)].laps : 0;
        return laps < 0 ? -1 - laps : laps;
    }
    case ValueName::kFlag: return has_ship ? w->ships[ix(w->player)].checkpoint : 0;
    case ValueName::kPlace: return w->race.place;
    case ValueName::kOpponents: return opponents_left(*w);
    default: return 0;
    }
}

}  // namespace

std::int64_t value_of(const StateView& view, ValueName name) {
    switch (name) {
    case ValueName::kState: return view.state;
    case ValueName::kWave: return view.wave;
    case ValueName::kFrames: return static_cast<std::int64_t>(view.frames);
    case ValueName::kSeconds: return view.seconds;
    case ValueName::kScore: return view.score;
    case ValueName::kCredit: return view.credit;
    case ValueName::kShips: return view.ships;
    case ValueName::kIcons: return view.icons;
    case ValueName::kPlaying: return view.playing ? 1 : 0;
    case ValueName::kNavigation: return view.navigation ? 1 : 0;
    case ValueName::kEdition: return view.edition;
    case ValueName::kTrialDay: return view.trial_day;
    case ValueName::kKind:
    case ValueName::kRace:
    case ValueName::kLaps:
    case ValueName::kFlag:
    case ValueName::kPlace:
    case ValueName::kOpponents: return world_value(view.world, name);
    }
    return 0;
}

bool reaches_program(const Event& e) {
    return !std::holds_alternative<CheckEvent>(e.what) && !std::holds_alternative<NoteEvent>(e.what) &&
           !std::holds_alternative<DriverEvent>(e.what) && !std::holds_alternative<EndEvent>(e.what);
}

bool holds(const CheckEvent& check, const StateView& view) {
    const std::int64_t value = value_of(view, check.value);
    switch (check.compare) {
    case Compare::kEqual: return value == check.number;
    case Compare::kBelow: return value < check.number;
    case Compare::kAbove: return value > check.number;
    }
    return false;
}

std::unique_ptr<Driver> make_driver(std::string_view name, std::uint32_t seed) {
    if (name == kKeyDriverName) return std::make_unique<KeyDriver>(seed);
    for (const GameDriverKind& kind : kGameDrivers)
        if (name == kind.name) return std::make_unique<GameDriver>(seed, kind.wave(), kind.taste);
    return nullptr;
}

bool is_driver(std::string_view name) {
    return name == kKeyDriverName ||
           std::any_of(kGameDrivers.begin(), kGameDrivers.end(), [&](const GameDriverKind& kind) { return name == kind.name; });
}

ScriptSource::ScriptSource(std::vector<Event> events, DriverMaker make) : events_(std::move(events)), make_(make) {
    const auto last = std::find_if(events_.rbegin(), events_.rend(), reaches_program);
    inputs_end_ = static_cast<std::size_t>(events_.rend() - last);
}

std::optional<std::uint32_t> ScriptSource::next_due() const {
    std::optional<std::uint32_t> due;
    if (next_ < events_.size()) due = events_[next_].at;
    if (!driven_.empty() && (!due || !shell::tick_reached(driven_.front().at, *due))) due = driven_.front().at;
    return due;
}

std::optional<Event> ScriptSource::take(std::uint32_t now) {
    if (next_ < events_.size() && shell::tick_reached(now, events_[next_].at)) {
        const Event& e = events_[next_];
        if (!driven_.empty() && !shell::tick_reached(driven_.front().at, e.at)) return take_driven();
        ++next_;
        if (const auto* const driver = std::get_if<DriverEvent>(&e.what)) change_driver(*driver, now);
        return e;
    }
    if (driven_.empty() || !shell::tick_reached(now, driven_.front().at)) return std::nullopt;
    return take_driven();
}

Event ScriptSource::take_driven() {
    Event e = std::move(driven_.front());
    driven_.pop_front();
    if (const auto* const key = std::get_if<KeyEvent>(&e.what)) {
        const auto held = std::find(driver_keys_.begin(), driver_keys_.end(), key->vk);
        if (key->down && held == driver_keys_.end()) driver_keys_.push_back(key->vk);
        if (!key->down && held != driver_keys_.end()) driver_keys_.erase(held);
    }
    return e;
}

void ScriptSource::change_driver(const DriverEvent& driver, std::uint32_t now) {
    driven_.clear();
    for (const std::uint16_t vk : driver_keys_) driven_.push_back({now + 1, KeyEvent{vk, false}, 0});
    driver_ = driver.name.empty() ? nullptr : make_(driver.name, driver.seed);
}

void ScriptSource::stepped(const StateView& view) {
    if (!driver_) return;
    std::vector<Event> said;
    driver_->step(view, said);
    if (said.empty()) return;
    const std::uint32_t soonest = view.tick + 1;
    for (Event& e : said) {
        if (!shell::tick_reached(e.at, soonest)) e.at = soonest;
        driven_.push_back(std::move(e));
    }
    // Every tick is compared with the view's, so that the order holds across the wrap of the clock.
    std::stable_sort(driven_.begin(), driven_.end(), [&](const Event& a, const Event& b) {
        return to_i32(a.at - view.tick) < to_i32(b.at - view.tick);
    });
}

bool ScriptSource::input_left() const { return next_ < inputs_end_; }

bool ScriptSource::expects_close() const {
    const auto rest = std::find_if_not(events_.begin() + static_cast<std::ptrdiff_t>(next_), events_.end(), is_release);
    if (rest == events_.end()) return false;
    const auto* const end = std::get_if<EndEvent>(&rest->what);
    return end != nullptr && end->closed;
}

}  // namespace is::debug
