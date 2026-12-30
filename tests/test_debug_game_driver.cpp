// The drivers "strategy" and "action" over made-up views and Worlds (src/debug/game_driver.h, strategy_wave.h,
// action_wave.h, wave_asides.h, strategy_navigation.h): the way out of every screen, the orders and the flight
// in a wave, what comes beside, the choice in Navigation.
#include "debug/game_driver.h"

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

#include "debug/keys.h"
#include "debug/record.h"
#include "debug/wave_asides.h"
#include "doctest.h"
#include "nav/files.h"
#include "nav/tree.h"
#include "shell/game_state.h"
#include "world/flight.h"
#include "world/world.h"

using namespace is::debug;
namespace nav = is::nav;
namespace shell = is::shell;
namespace world = is::world;

namespace {

constexpr std::uint32_t kStepMs = 50;
constexpr int kDefendersPool = 2;

// A wave with two ships, the player's first, two icons and one gate.
void furnish(world::World& w) {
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
        : driver_(make_driver(driver, seed)), view_(std::move(view)) {}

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

std::vector<std::string> lines_of(const std::vector<Event>& events) {
    std::vector<std::string> lines;
    for (const Event& e : events) lines.push_back(to_line(e, e.at));
    return lines;
}

// The events that hold `piece`.
std::vector<Event> with(const std::vector<Event>& events, const std::string& piece) {
    std::vector<Event> some;
    for (const Event& e : events)
        if ((to_line(e, e.at) + " ").find(" " + piece + " ") != std::string::npos) some.push_back(e);
    return some;
}
std::size_t count(const std::vector<Event>& events, const std::string& piece) { return with(events, piece).size(); }

StateView on_screen(int state) {
    StateView v;
    v.tick = 5000;
    v.state = state;
    v.playing = true;
    return v;
}

StateView in_wave(const world::World& w) {
    StateView v = on_screen(shell::kWave);
    v.world = &w;
    v.wave = 1;
    v.seconds = 2;
    v.icons = 2;
    return v;
}

}  // namespace

// ---- the screens

TEST_CASE("strategy driver: every screen has an end, and the note names it") {
    struct Case {
        int state = 0;
        std::uint32_t patience_ms = 0;
        bool takes_escape = false;
    };
    const std::vector<Case> cases = {{shell::kIntro, 120'000, true}, {shell::kDebriefing, 90'000, true}, {shell::kBriefing, 240'000, true}, {shell::kGameOver, 90'000, true}, {shell::kHighScores, 90'000, true}, {shell::kAmbulance, 180'000, true}, {shell::kHelp, 60'000, false}, {shell::kJustice, 180'000, false}, {shell::kEnding, 180'000, false}};
    for (const Case& c : cases) {
        for (std::uint32_t seed = 1; seed <= 8; ++seed) {
            CAPTURE(c.state);
            CAPTURE(seed);
            Standstill game(seed, on_screen(c.state));
            const std::vector<Event> before = game.pass(c.patience_ms);
            CHECK(count(before, "check") == 0);
            CHECK((count(before, "key down esc") > 0) == c.takes_escape);
            CHECK(count(before, "key down esc") == count(before, "key up esc"));
            const std::vector<std::string> end = lines_of(game.pass(6000));
            REQUIRE(end.size() == 2);
            const std::string at = "@" + std::to_string(5000 + c.patience_ms + 1);
            CHECK(end[0] == at + " note \"driver: no way out of state " + std::to_string(c.state) + " after " +
                                std::to_string(c.patience_ms / 1000) + " s\"");
            CHECK(end[1] == at + " check state is -1");
            CHECK(game.pass(60'000).empty());
        }
    }
}

TEST_CASE("strategy driver: the intro gets an Esc after three seconds and every five from eight on") {
    Standstill game(3, on_screen(shell::kIntro));
    const std::vector<Event> said = game.pass(19'000);
    std::vector<std::uint32_t> at;
    for (const Event& e : with(said, "key down esc")) at.push_back(e.at - 5000);
    CHECK(at == std::vector<std::uint32_t>{3001, 8001, 13'001, 18'001});
}

TEST_CASE("strategy driver: a debriefing in Action mode gets its Esc soon, in Command mode late") {
    const auto w = std::make_unique<world::World>();
    for (const bool command : {true, false}) {
        CAPTURE(command);
        w->play_mode = command ? world::PlayMode::kCommand : world::PlayMode::kAction;
        StateView v = on_screen(shell::kDebriefing);
        v.world = w.get();
        Standstill game(1, v);
        CHECK(count(game.pass(29'000), "key down esc") == (command ? 0 : 1));
        CHECK(count(game.pass(2000), "key down esc") == 1);
    }
}

// ---- Navigation

namespace {

NavigationRow row(int state, bool more = false, nav::RowKind kind = nav::RowKind::kDirectory) {
    NavigationRow r;
    r.state = state;
    r.more = more;
    r.kind = kind;
    return r;
}

StateView navigation(std::vector<NavigationRow> rows) {
    StateView v = on_screen(shell::kDebriefing);
    v.navigation = true;
    v.navigation_list = std::move(rows);
    return v;
}

}  // namespace

TEST_CASE("strategy driver: Navigation takes an open directory and Enter") {
    for (std::uint32_t seed = 1; seed <= 8; ++seed) {
        CAPTURE(seed);
        Standstill game(seed, navigation({row(nav::kStateComplete), row(nav::kStateLocked, false, nav::RowKind::kRace),
                                          row(nav::kStateNew), row(nav::kStateLocked, false, nav::RowKind::kDuel)}));
        CHECK(game.pass(1000).empty());
        const std::vector<Event> said = game.pass(2600);
        REQUIRE(said.size() >= 2);
        CHECK(to_line(said[0], 0) == "@0 navigate row 101 2");
        CHECK(to_line(said[1], 0) == "@0 navigate press 1");
        CHECK(said[1].at == said[0].at + 300);
    }
}

TEST_CASE("strategy driver: a row that Enter refuses is left out, and nothing left is no way out") {
    Standstill game(2, navigation({row(nav::kStateNew), row(nav::kStateVisited), row(nav::kStateComplete)}));
    const std::vector<Event> said = game.pass(20'000);
    CHECK(count(said, "navigate row 101 0") == 1);
    CHECK(count(said, "navigate row 101 1") == 1);
    CHECK(count(said, "navigate row 101 2") == 0);
    CHECK(count(said, "check state is -1") == 1);
}

TEST_CASE("strategy driver: directories that hold others are unfolded when nothing else is open") {
    Standstill game(5, navigation({row(nav::kStateComplete), row(nav::kStateComplete, true)}));
    const std::vector<Event> said = game.pass(4000);
    REQUIRE(said.size() >= 2);
    CHECK(to_line(said[0], 0) == "@0 navigate row 101 1");
    CHECK(to_line(said[1], 0) == "@0 navigate double 101");
}

TEST_CASE("strategy driver: a race is taken where no directory is left") {
    Standstill game(5, navigation({row(nav::kStateComplete), row(nav::kStateNew, false, nav::RowKind::kRace)}));
    CHECK(count(game.pass(4000), "navigate row 101 1") >= 1);
}

// ---- the wave

TEST_CASE("strategy driver: a wave begins with its plan, and Action mode with F12") {
    const auto w = std::make_unique<world::World>();
    furnish(*w);
    w->play_mode = world::PlayMode::kAction;
    Standstill game(1, in_wave(*w));
    const std::vector<Event> said = game.pass(500);
    REQUIRE(said.size() == 3);
    CHECK(to_line(said[0], 0).find("@0 note \"strategy: wave 1: capture ") == 0);
    CHECK(to_line(said[1], 0) == "@0 key down f12");
    CHECK(to_line(said[2], 0) == "@0 key up f12");
}

TEST_CASE("strategy driver: an order runs until its object is done or its patience is over") {
    // A seed whose plan holds captures alone would do; every C must find the last one ended or old.
    const auto w = std::make_unique<world::World>();
    furnish(*w);
    std::size_t captures = 0;
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        CAPTURE(seed);
        Standstill game(seed, in_wave(*w));
        w->ship(0).order = 9;  // the capture goes on for ever
        std::uint32_t last = 0;
        for (const Event& e : with(game.pass(100'000), "key down c")) {
            if (last != 0) CHECK(e.at - last >= 10'000);
            last = e.at;
            ++captures;
        }
    }
    CHECK(captures >= 10);
}

TEST_CASE("strategy driver: a wave that never ends is left by one way after the other") {
    const auto w = std::make_unique<world::World>();
    furnish(*w);
    StateView v = in_wave(*w);
    v.seconds = 1000;  // past every plan's limit
    // Without the plans that end in another way from the start.
    std::size_t by_the_gate = 0;
    for (std::uint32_t seed = 1; seed <= 12; ++seed) {
        CAPTURE(seed);
        Standstill game(seed, v);
        const std::vector<Event> said = game.pass(210'000);
        CHECK(count(said, "check state is -1") == 1);
        CHECK(count(said, "key down esc") == 3);
        CHECK(count(said, "message ctrl x") == 1);
        if (count(said, "key down e") == 0) continue;
        ++by_the_gate;
        CHECK(count(said, "key down e") == 6);
        CHECK(count(said, "key down f12") == 2);
    }
    CHECK(by_the_gate >= 8);
}

TEST_CASE("game drivers: a wave whose mode F12 does not change is left all the same") {
    const auto w = std::make_unique<world::World>();
    furnish(*w);
    w->play_mode = world::PlayMode::kAction;
    StateView v = in_wave(*w);
    v.seconds = 1000;  // past every plan's limit
    const char* driver = "strategy";
    SUBCASE("strategy") {}
    SUBCASE("action") { driver = "action"; }
    for (std::uint32_t seed = 1; seed <= 12; ++seed) {
        CAPTURE(seed);
        Standstill game(seed, v, driver);
        const std::vector<Event> said = game.pass(220'000);
        CHECK(count(said, "key down f12") <= 12);  // ten for the mode and two for a new pilot
        CHECK(count(said, "key down esc") == 3);
        CHECK(count(said, "check state is -1") == 1);
    }
}

TEST_CASE("strategy driver: a wave that stands still is given up after a minute") {
    const auto w = std::make_unique<world::World>();
    furnish(*w);
    Standstill game(1, in_wave(*w));
    game.pass(10'000);
    game.freeze();
    CHECK(count(game.pass(58'000), "check state is -1") == 0);
    CHECK(count(game.pass(4000), "check state is -1") == 1);
}

TEST_CASE("strategy driver: the Esc that drops a game waits for the wave's third second") {
    // An empty wave: nothing to do, so the last one of a game is left as soon as it has begun.
    world::World w;
    furnish(w);
    w.last_ship = 0;
    for (int i = 0; i < 2; ++i) w.pools.rec(world::kPoolIcons, i).state = 1;
    int dropped = 0;
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        CAPTURE(seed);
        Standstill game(seed, on_screen(shell::kIntro));
        game.pass(1000);
        for (int wave = 1; wave <= 40; ++wave) {
            game.view().state = shell::kWave;
            game.view().world = &w;
            game.view().seconds = 0;
            bool out = false;
            for (int step = 0; step < 120 && !out; ++step) {
                const int now = game.view().seconds;
                out = count(game.pass(kStepMs), "key down esc") != 0;
                if (out) CHECK(now > 2);
            }
            if (out) ++dropped;
            game.view().state = out ? shell::kIntro : shell::kDebriefing;
            game.pass(1000);
        }
    }
    CHECK(dropped > 20);
}

TEST_CASE("strategy driver: a race is flown by hand and left by Esc") {
    const auto w = std::make_unique<world::World>();
    furnish(*w);
    w->kind = world::kRaceWave;
    w->play_mode = world::PlayMode::kAction;
    Standstill game(4, in_wave(*w));
    const std::vector<Event> flight = game.pass(20'000);
    CHECK(count(flight, "key down up") > 5);
    CHECK(count(flight, "key down f12") == 0);
    CHECK(count(flight, "key down esc") == 0);
    game.view().seconds = 1000;
    CHECK(count(game.pass(1000), "key down esc") == 1);
}

TEST_CASE("strategy driver: low fuel sends for the tank, a wreck for the ambulance when it can pay") {
    const auto w = std::make_unique<world::World>();
    furnish(*w);
    world::ShipRecord& own = w->ship(0);
    SUBCASE("a tank is there") {
        own.fuel = 100;
        w->pools.resize(world::kPool4, 1);
        w->pools.set_in_use(world::kPool4, 1);
        CHECK(count(Standstill(1, in_wave(*w)).pass(40'000), "key down g") >= 1);
    }
    SUBCASE("no engine, and money") {
        own.engine_health = 10;
        own.credit.set(1000);
        const std::vector<Event> said = Standstill(1, in_wave(*w)).pass(40'000);
        CHECK(count(said, "key down h") >= 1);
        CHECK(count(said, "key down s") == 0);
    }
    SUBCASE("no engine and no money") {
        own.engine_health = 10;
        CHECK(count(Standstill(1, in_wave(*w)).pass(40'000), "key down s") >= 1);
    }
}

TEST_CASE("strategy driver: a request of another ship is granted now and then") {
    const auto w = std::make_unique<world::World>();
    furnish(*w);
    w->pools.resize(kDefendersPool, 1);
    std::size_t granted = 0;
    for (std::uint32_t seed = 1; seed <= 16; ++seed) {
        CAPTURE(seed);
        Standstill game(seed, in_wave(*w));
        game.pass(2000);
        game.view().asked_order = 1;  // help
        game.view().asked_pool = world::kPoolShips;
        game.view().asked_rec = 1;
        game.view().asked_at = game.view().tick;
        w->ship(0).target_pool = world::kPoolShips;
        w->ship(0).target_rec = 1;
        const std::vector<Event> said = game.pass(14'000);
        CHECK(count(said, "key down d") == count(said, "request for order 1 is"));
        granted += std::min<std::size_t>(1, count(said, "key down d"));
    }
    CHECK(granted >= 4);
    CHECK(granted <= 14);
}

TEST_CASE("game drivers: the same seed says the same, and another something else") {
    const auto w = std::make_unique<world::World>();
    furnish(*w);
    const char* driver = "strategy";
    SUBCASE("strategy") {}
    SUBCASE("action") { driver = "action"; }
    const auto play = [&](std::uint32_t seed) {
        Standstill game(seed, in_wave(*w), driver);
        return lines_of(game.pass(60'000));
    };
    CHECK(play(7) == play(7));
    CHECK(play(7) != play(8));
}

TEST_CASE("game drivers: no World is read past its records") {
    // The debug mode of the standard library and the sanitizers see a wrong index.
    const auto w = std::make_unique<world::World>();
    SUBCASE("as it is made") {}
    SUBCASE("eight ships of which the pool holds none") { w->last_ship = 7; }
    SUBCASE("a player outside the ships") { w->player = 8; }
    SUBCASE("a player before the ships") { w->player = -1; }
    SUBCASE("a mark on nothing") {
        furnish(*w);
        w->ship(0).target_pool = 77;
        w->ship(0).target_rec = -5;
    }
    SUBCASE("a race that has no flag") {
        furnish(*w);
        w->kind = world::kRaceWave;
        w->ship(0).checkpoint = 200;
    }
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        Standstill game(seed, in_wave(*w), seed <= 10 ? "strategy" : "action");
        game.view().icons = -3;
        game.view().asked_order = 4;
        game.view().asked_pool = -1;
        game.view().asked_at = 1;
        std::size_t ends = count(game.pass(100'000), "check state is -1");
        game.view().seconds = 1000;
        ends += count(game.pass(300'000), "check state is -1");
        CHECK(ends == 1);
    }
}

// ---- the wave by the ship's own controls

namespace {

// A wave whose one ship turns and moves by the keys that a driver holds down, or by its stick: the
// driver's course is its own work, and the World here is this small one.
class Flight {
public:
    Flight(std::uint32_t seed, world::World& w, bool stick) : driver_(make_driver("action", seed)), w_(w), view_(in_wave(w)) {
        view_.joystick = stick;
        view_.seconds = 1;
    }
    StateView& view() { return view_; }
    const std::vector<Event>& said() const { return said_; }
    // Flies until the ship is within `reach` of the object, `ms` at most. Whether it came there.
    bool reaches(const world::ObjectRecord& goal, int reach, std::uint32_t ms) {
        for (std::uint32_t passed = 0; passed < ms; passed += kFrameMs, view_.tick += kFrameMs) {
            step();
            const world::ObjectRecord& own = w_.pools.rec(world::kPoolShips, 0);
            if (std::abs(own.x - goal.x) < reach && std::abs(own.y - goal.y) < reach) return true;
        }
        return false;
    }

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
            at = static_cast<std::int16_t>((at + speed + world::kWorldUnits) % world::kWorldUnits);
        };
        moved(own.x, own.vx, world::heading_dx(own.frame));
        moved(own.y, own.vy, world::heading_dy(own.frame));
        if (frames_ % 36 == 0) ++view_.seconds;
    }

    std::unique_ptr<Driver> driver_;
    world::World& w_;
    StateView view_;
    std::vector<Event> said_;
    std::array<bool, 256> down_{};
    std::optional<is::JoystickReading> stick_;
    std::uint32_t frames_ = 0;
};

// One ship, the player's, and one icon at a place.
void furnish_for_flight(world::World& w, int x, int y) {
    furnish(w);
    w.pools.resize(world::kPoolShips, 1);
    w.pools.set_in_use(world::kPoolShips, 1);
    w.last_ship = 0;
    w.play_mode = world::PlayMode::kAction;
    world::ObjectRecord& own = w.pools.rec(world::kPoolShips, 0);
    own.x = own.y = 12'000;
    w.pools.rec(world::kPoolIcons, 0).x = static_cast<std::int16_t>(x);
    w.pools.rec(world::kPoolIcons, 0).y = static_cast<std::int16_t>(y);
    w.pools.rec(world::kPoolIcons, 1).state = 1;
}

}  // namespace

TEST_CASE("action driver: the ship flies to its aim by the keys and by the stick") {
    struct Place {
        int x = 0, y = 0;
    };
    const std::vector<Place> places = {{16'000, 9000}, {12'000, 20'000}, {4000, 11'900}, {900, 25'000}};
    for (const bool stick : {false, true}) {
        for (const Place& place : places) {
            CAPTURE(stick);
            CAPTURE(place.x);
            const auto w = std::make_unique<world::World>();
            furnish_for_flight(*w, place.x, place.y);
            Flight flight(3, *w, stick);
            CHECK(flight.reaches(w->pools.rec(world::kPoolIcons, 0), 400, 30'000));
            CHECK((count(flight.said(), "key down up") > 0) != stick);
            CHECK((count(flight.said(), "key down left") + count(flight.said(), "key down right") > 0) != stick);
        }
    }
}

TEST_CASE("action driver: when its time is over it flies out by the nearest gate") {
    for (std::uint32_t seed = 1; seed <= 4; ++seed) {
        CAPTURE(seed);
        const auto w = std::make_unique<world::World>();
        furnish_for_flight(*w, 12'000, 15'000);
        w->pools.rec(world::kPoolIcons, 0).state = 1;  // nothing to do until then
        w->gates = 2;
        w->pools.resize(world::kPoolGateCentres, 4);
        w->pools.set_in_use(world::kPoolGateCentres, 4);
        w->pools.rec(world::kPoolGateCentres, 0).x = 1000;
        world::ObjectRecord& near = w->pools.rec(world::kPoolGateCentres, 2);
        near.x = 17'000;
        near.y = 13'000;
        Flight flight(seed, *w, false);
        while (count(flight.said(), "\"action: to the gate\"") == 0 && flight.view().seconds < 200)
            flight.reaches(near, 1, 1000);
        CHECK(flight.reaches(near, 400, 30'000));
        CHECK(count(flight.said(), "key down f12") == 0);
    }
}

TEST_CASE("action driver: a gate that does not take the ship is left for Command mode") {
    const auto w = std::make_unique<world::World>();
    furnish_for_flight(*w, 12'000, 15'000);
    Standstill game(2, in_wave(*w), "action");
    while (count(game.pass(1000), "\"action: to the gate\"") == 0) REQUIRE(game.view().seconds < 200);
    CHECK(count(game.pass(43'000), "f12") == 0);
    const std::vector<Event> after = game.pass(3000);
    CHECK(count(after, "key down f12") >= 1);
    w->play_mode = world::PlayMode::kCommand;
    CHECK(count(game.pass(25'000), "key down e") >= 1);
}

TEST_CASE("action driver: it shoots at a ship ahead, by the key and by the stick's button") {
    for (const bool stick : {false, true}) {
        CAPTURE(stick);
        const auto w = std::make_unique<world::World>();
        furnish(*w);
        w->play_mode = world::PlayMode::kAction;
        w->pools.set_in_use(world::kPoolIcons, 0);
        w->pools.rec(world::kPoolShips, 1).y = 25'000;  // over the edge of the world, straight ahead
        StateView v = in_wave(*w);
        v.joystick = stick;
        Standstill game(5, v, "action");
        const std::vector<Event> said = game.pass(20'000);
        if (stick) CHECK(count(said, "joystick 33450 6690 1") >= 1);
        else CHECK(count(said, "key down space") >= 1);
        CHECK(count(said, "key down enter") + count(said, "key down z") >= 2);
        CHECK(count(said, "key down tab") + count(said, "key down capslock") >= 1);
    }
}

TEST_CASE("action driver: what it holds goes up when the wave's screen has gone") {
    const auto w = std::make_unique<world::World>();
    furnish_for_flight(*w, 12'000, 1000);
    std::size_t held = 0;
    for (std::uint32_t seed = 1; seed <= 10; ++seed) {
        CAPTURE(seed);
        Standstill game(seed, in_wave(*w), "action");
        std::vector<Event> said = game.pass(5000);
        held += count(said, "key down up") - count(said, "key up up");
        game.view().state = shell::kDebriefing;
        const std::vector<Event> rest = game.pass(1000);
        said.insert(said.end(), rest.begin(), rest.end());
        for (const char* const key : {"up", "down", "left", "right", "space", "ctrl"})
            CHECK(count(said, std::string("key down ") + key) == count(said, std::string("key up ") + key));
    }
    CHECK(held >= 5);
}

// ---- beside the plan

TEST_CASE("game drivers: what they do beside the plan neither leaves the game nor stays") {
    DriverRandom random(1);
    WaveAsides asides;
    asides.begin(0);
    StateView v = on_screen(shell::kWave);
    std::vector<Event> all;
    for (int i = 0; i < 4000; ++i) {
        std::vector<Event> said;
        DriverHand hand(v.tick, said);
        const std::uint32_t wait = asides.act(v, hand, random);
        for (const Event& e : said) CHECK(e.at - v.tick <= wait);
        v.tick += wait;
        all.insert(all.end(), said.begin(), said.end());
    }
    for (const char* const never : {"close", "key down esc", "command 103", "command 106", "command 176", "command 224", "message ctrl x"}) {
        CAPTURE(never);
        CHECK(count(all, never) == 0);
    }
    CHECK(count(all, "system minimize") + count(all, "command 412") == count(all, "system restore"));
    CHECK(count(all, "system menus") % 2 == 0);
    CHECK(count(all, "button left double") % 2 == 0);
    CHECK(count(all, "focus away") == count(all, "focus here"));
    CHECK(count(all, "command 401") == count(all, "command 411"));
    for (const char* const some : {"system restore", "system menus", "button left double", "button right down", "focus away",
                                   "command 192", "command 401", "command 107", "message ctrl a", "message alt h", "key down w"}) {
        CAPTURE(some);
        CHECK(count(all, some) >= 3);
    }
}

TEST_CASE("game drivers: a visit to a screen gets something beside now and then") {
    const auto w = std::make_unique<world::World>();
    w->W = 1024;
    w->H = 683;
    std::size_t title_keys = 0, clicks = 0, saves = 0, windows = 0;
    constexpr std::uint32_t kSeeds = 200;
    for (std::uint32_t seed = 1; seed <= kSeeds; ++seed) {
        const auto visit = [&](int state) {
            StateView v = on_screen(state);
            v.world = w.get();
            return Standstill(seed, v).pass(12'000);
        };
        const std::vector<Event> intro = visit(shell::kIntro), ambulance = visit(shell::kAmbulance);
        std::size_t keys = 0;
        for (const char* const key : {"s", "d", "c", "r", "space"}) keys += count(intro, std::string("key down ") + key);
        CHECK(keys <= 1);
        title_keys += keys;
        CHECK(count(intro, "key down esc") >= 1);
        if (count(ambulance, "button left down") > 1) ++clicks;
        saves += count(visit(shell::kDebriefing), "command 422");
        windows += count(visit(shell::kGameOver), "system restore");
    }
    CHECK(title_keys > kSeeds / 12);
    CHECK(title_keys < kSeeds / 3);
    CHECK(clicks > kSeeds / 12);
    CHECK(saves > kSeeds / 12);
    CHECK(windows >= 1);
}
