// Test helper: made-up games for the drivers that play whole games (src/debug/game_driver.h): a wave's World, a view
// that stands still and one whose ship flies by the keys or the stick that the driver holds, and the lines of what a
// driver says. Portable and header-only.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "debug/event_source.h"
#include "debug/record.h"
#include "doctest.h"
#include "shell/game_state.h"
#include "world/flight.h"
#include "world/world.h"

namespace is::test {

using debug::Driver;
using debug::Event;
using debug::JoystickEvent;
using debug::KeyEvent;
using debug::StateView;

constexpr std::uint32_t kStepMs = 50;

// A wave with two ships, the player's first, two icons and one gate.
inline void furnish(world::World& w) {
    const auto fill = [&](int pool, std::int16_t n) {
        w.pools.resize(pool, n);
        w.pools.set_in_use(pool, n);
    };
    fill(world::kPoolIcons, 2);
    fill(world::kPoolGateCentres, 2);
    fill(world::kPoolShips, 2);
    w.last_ship = 1;
    w.gates = 1;
    w.amb_state = 10;
    w.play_mode = world::PlayMode::kCommand;
    for (int i = 0; i <= w.last_ship; ++i) {
        world::ShipRecord& s = w.ship(i);
        s.alive = 1;
        s.fuel = 1000;
        s.engine_health = s.thruster_health = 100;
    }
}

// Shows a driver the same view again and again, the clock and the wave's seconds moving on, as a game
// that never answers. The joystick's events are told of only where the view has one.
class Standstill {
public:
    Standstill(std::uint32_t seed, StateView view, const char* driver = "strategy")
        : driver_(debug::make_driver(driver, seed)), view_(std::move(view)) {}

    StateView& view() { return view_; }
    // The wave's seconds stand from now on, as in a game that is stuck.
    void freeze() { frozen_ = true; }
    // What the driver says in `ms` of the clock.
    std::vector<Event> pass(std::uint32_t ms) {
        std::vector<Event> all;
        for (const std::uint32_t end = view_.tick + ms; view_.tick != end; view_.tick += kStepMs) {
            std::vector<Event> said;
            driver_->step(view_, said);
            for (const Event& e : said) CHECK(static_cast<std::int32_t>(e.at - view_.tick) > 0);
            for (Event& e : said)
                if (!std::holds_alternative<JoystickEvent>(e.what) || view_.joystick) all.push_back(std::move(e));
            passed_ += kStepMs;
            if (view_.state == shell::kWave && !frozen_ && passed_ % 1000 == 0) ++view_.seconds;
        }
        return all;
    }

private:
    std::unique_ptr<Driver> driver_;
    StateView view_;
    std::uint32_t passed_ = 0;
    bool frozen_ = false;
};

inline std::vector<std::string> lines_of(const std::vector<Event>& events) {
    std::vector<std::string> lines;
    for (const Event& e : events) lines.push_back(to_line(e, e.at));
    return lines;
}

// The events that hold `piece`.
inline std::vector<Event> with(const std::vector<Event>& events, const std::string& piece) {
    std::vector<Event> some;
    for (const Event& e : events)
        if ((to_line(e, e.at) + " ").find(" " + piece + " ") != std::string::npos) some.push_back(e);
    return some;
}
inline std::size_t count(const std::vector<Event>& events, const std::string& piece) { return with(events, piece).size(); }

inline StateView on_screen(int state) {
    StateView v;
    v.tick = 5000;
    v.state = state;
    v.playing = true;
    return v;
}

inline StateView in_wave(const world::World& w) {
    StateView v = on_screen(shell::kWave);
    v.world = &w;
    v.wave = 1;
    v.seconds = 2;
    v.icons = 2;
    return v;
}

// A wave whose one ship turns and moves by the keys that a driver holds down, or by its stick: the
// driver's course is its own work, and the World here is this small one.
class Flight {
public:
    Flight(std::uint32_t seed, world::World& w, bool stick, const char* driver = "action")
        : driver_(debug::make_driver(driver, seed)), w_(w), view_(in_wave(w)) {
        view_.joystick = stick;
        view_.seconds = 1;
    }
    StateView& view() { return view_; }
    const std::vector<Event>& said() const { return said_; }
    // Flies until `there` holds, `ms` at most. Whether it did.
    template <typename There>
    bool flies_until(const There& there, std::uint32_t ms) {
        for (std::uint32_t passed = 0; passed < ms; passed += kFrameMs, view_.tick += kFrameMs) {
            step();
            if (there()) return true;
        }
        return false;
    }
    // Until the ship is within `reach` of the object.
    bool reaches(const world::ObjectRecord& goal, int reach, std::uint32_t ms) {
        const world::ObjectRecord& own = w_.pools.rec(world::kPoolShips, 0);
        return flies_until([&] { return std::abs(own.x - goal.x) < reach && std::abs(own.y - goal.y) < reach; }, ms);
    }
    virtual ~Flight() = default;

protected:
    // What the game makes of the ship's new place, after every frame.
    virtual void rules() {}
    world::World& world() { return w_; }

private:
    static constexpr std::uint32_t kFrameMs = 28;
    static constexpr int kTopSpeed = 60;

    void step() {
        std::vector<Event> now;
        driver_->step(view_, now);
        said_.insert(said_.end(), now.begin(), now.end());
        for (const Event& e : now) {
            if (const auto* const key = std::get_if<KeyEvent>(&e.what)) down_[key->vk & 0xffu] = key->down;
            if (const auto* const joystick = std::get_if<JoystickEvent>(&e.what)) stick_ = joystick->reading;
        }
        world::ObjectRecord& own = w_.pools.rec(world::kPoolShips, 0);
        const auto turned = [&](int by) { own.frame = static_cast<std::int16_t>((own.frame + by) & 15); };
        if (++frames_ % 2 == 0 && down_[world::kVkLeft]) turned(-1);
        if (frames_ % 2 == 0 && down_[world::kVkRight]) turned(1);
        bool thrust = down_[world::kVkUp];
        if (view_.joystick && stick_) {
            // The table DGROUP:0x1018 of docs/re/world.md "Joystick", row by row.
            constexpr std::array<int, 25> kHeadings = {14, 15, 0, 1, 2, 13, -1, -1, -1, 3, 12, -1, -1, -1, 4, 11, -1, -1, -1, 5, 10, 9, 8, 7, 6};
            const int to = kHeadings[stick_->y / 0x3444 * 5 + stick_->x / 0x3444];
            thrust = to == own.frame;
            if (frames_ % 2 == 0 && to >= 0 && !thrust) turned(((to - own.frame) & 15) <= 8 ? 1 : -1);
        }
        const auto moved = [&](std::int16_t& at, std::int16_t& speed, int push) {
            speed = static_cast<std::int16_t>(std::clamp(speed + (thrust ? push / 4 : 0), -kTopSpeed, kTopSpeed));
            at = static_cast<std::int16_t>(at + speed);
            if (w_.kind != world::kRaceWave) at = static_cast<std::int16_t>((at + world::kWorldUnits) % world::kWorldUnits);
        };
        moved(own.x, own.vx, world::heading_dx(own.frame));
        moved(own.y, own.vy, world::heading_dy(own.frame));
        if (frames_ % 36 == 0) ++view_.seconds;
        rules();
    }

    std::unique_ptr<Driver> driver_;
    world::World& w_;
    StateView view_;
    std::vector<Event> said_;
    std::array<bool, 256> down_{};
    std::optional<is::JoystickReading> stick_;
    std::uint32_t frames_ = 0;
};

}  // namespace is::test
