// Where a debug run's events come from: the script, the key driver and the record of both
// (src/debug/event_source.h, key_driver.h, record.h, result.h).
#include "debug/event_source.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "debug/key_driver.h"
#include "debug/keys.h"
#include "debug/record.h"
#include "debug/result.h"
#include "debug/run_loop.h"
#include "debug/script.h"
#include "debug/scripted_input.h"
#include "debug/game_driver.h"
#include "debug_temp_file.h"
#include "doctest.h"
#include "world/world.h"

using namespace is::debug;

namespace {

// ---- equality of the values, member by member

bool same(const ControlAct& a, const ControlAct& b) {
    return a.kind == b.kind && a.id == b.id && a.number == b.number && a.text == b.text;
}
bool same(const KeyEvent& a, const KeyEvent& b) { return a.vk == b.vk && a.down == b.down; }
bool same(const PointerEvent& a, const PointerEvent& b) { return a.x == b.x && a.y == b.y; }
bool same(const ButtonEvent& a, const ButtonEvent& b) {
    return a.button == b.button && a.press == b.press && a.x == b.x && a.y == b.y;
}
bool same(const JoystickEvent& a, const JoystickEvent& b) {
    if (!a.reading || !b.reading) return a.reading.has_value() == b.reading.has_value();
    return a.reading->x == b.reading->x && a.reading->y == b.reading->y && a.reading->buttons == b.reading->buttons;
}
bool same(const KeyMessageEvent& a, const KeyMessageEvent& b) { return a.vk == b.vk && a.alt == b.alt; }
bool same(const CommandEvent& a, const CommandEvent& b) { return a.id == b.id; }
bool same(const SystemEvent& a, const SystemEvent& b) { return a.code == b.code; }
bool same(const CloseEvent& a, const CloseEvent& b) { return a.ask == b.ask; }
bool same(const FocusEvent& a, const FocusEvent& b) { return a.here == b.here; }
bool same(const NavigationEvent& a, const NavigationEvent& b) { return same(a.act, b.act); }
bool same(const StartEvent&, const StartEvent&) { return true; }
bool same(const CheckEvent& a, const CheckEvent& b) {
    return a.value == b.value && a.compare == b.compare && a.number == b.number;
}
bool same(const NoteEvent& a, const NoteEvent& b) { return a.text == b.text; }
bool same(const DriverEvent& a, const DriverEvent& b) { return a.name == b.name && a.seed == b.seed; }
bool same(const EndEvent& a, const EndEvent& b) { return a.closed == b.closed; }
bool same(const What& a, const What& b) {
    return a.index() == b.index() && std::visit(
                                         [&](const auto& x) {
                                             return same(x, std::get<std::decay_t<decltype(x)>>(b));
                                         },
                                         a);
}
bool same(const Answer& a, const Answer& b) {
    return a.asked == b.asked && a.name == b.name && a.dialog == b.dialog && a.standing == b.standing &&
           a.takes == b.takes && a.button == b.button && a.file == b.file && a.command == b.command &&
           std::equal(a.acts.begin(), a.acts.end(), b.acts.begin(), b.acts.end(),
                      [](const ControlAct& x, const ControlAct& y) { return same(x, y); });
}

// ---- made-up values within the bounds of the grammar

class Dice {
public:
    explicit Dice(std::uint32_t seed) : state_(seed) {}
    // A number below `below`.
    std::uint32_t roll(std::uint32_t below) {
        state_ = state_ * 6364136223846793005u + 1442695040888963407u;
        return static_cast<std::uint32_t>(state_ >> 33) % below;
    }
    int from_to(int lo, int hi) { return lo + static_cast<int>(roll(static_cast<std::uint32_t>(hi - lo + 1))); }
    bool coin() { return roll(2) == 1; }
    std::string text(bool ascii) {
        const std::vector<std::string> parts = {"a", " ", "\"", "\\", "#", ";", "~", "\xc3\xa9", "\xe2\x82\xac", "\xf0\x9f\x9a\x80"};
        std::string s;
        for (std::uint32_t left = roll(12); left > 0; --left) s += parts[roll(ascii ? 7 : 10)];
        return s;
    }

private:
    std::uint64_t state_ = 0;
};

ControlAct made_up_act(Dice& dice) {
    ControlAct act;
    act.kind = static_cast<ControlAct::Kind>(dice.roll(8));
    act.id = dice.from_to(1, 0xffff);
    if (act.kind == ControlAct::Kind::kRow || act.kind == ControlAct::Kind::kAny || act.kind == ControlAct::Kind::kSlide)
        act.number = dice.from_to(0, 0xffff);
    if (act.kind == ControlAct::Kind::kCheck) act.number = dice.from_to(0, 1);
    if (act.kind == ControlAct::Kind::kText || act.kind == ControlAct::Kind::kWrite) act.text = dice.text(false);
    return act;
}

// An event of the kind `index` of What.
What made_up_event(std::size_t index, Dice& dice) {
    const auto word = [&] { return static_cast<std::uint16_t>(dice.roll(0x10000)); };
    const auto key = [&] { return static_cast<std::uint16_t>(dice.roll(0x100)); };
    const auto point = [&] { return dice.from_to(-0x8000, 0x7fff); };
    const int a = point();
    const int b = point();
    const bool coin = dice.coin();
    switch (index) {
    case 0: return KeyEvent{key(), coin};
    case 1: return PointerEvent{a, b};
    case 2: return ButtonEvent{coin ? Button::kLeft : Button::kRight, static_cast<Press>(dice.roll(3)), a, b};
    case 3: {
        JoystickEvent stick;
        if (coin) {
            is::JoystickReading reading;
            reading.x = word();
            reading.y = word();
            reading.buttons = dice.roll(0x80000000u) * 2 + 1;
            stick.reading = reading;
        }
        return stick;
    }
    case 4: return KeyMessageEvent{key(), coin};
    case 5: return CommandEvent{word()};
    case 6: {
        const std::vector<std::uint16_t> codes = {0xf020, 0xf030, 0xf120, 0x60, 0xc0};
        return SystemEvent{codes[dice.roll(5)]};
    }
    case 7: return CloseEvent{coin};
    case 8: return FocusEvent{coin};
    case 9: return NavigationEvent{made_up_act(dice)};
    case 10: return StartEvent{};
    case 11:
        return CheckEvent{static_cast<ValueName>(dice.roll(10)), static_cast<Compare>(dice.roll(3)),
                          std::int64_t{a} * 131071};
    case 12: return NoteEvent{dice.text(true)};
    case 13: return coin ? DriverEvent{dice.coin() ? "keys" : "strategy", dice.roll(0x80000000u) * 2} : DriverEvent{};
    default: return EndEvent{coin};
    }
}
constexpr std::size_t kEndIndex = 14;

Answer made_up_answer(Dice& dice) {
    Answer a;
    a.asked = static_cast<Asked>(dice.roll(4));
    a.standing = dice.coin();
    a.takes = dice.coin() ? dice.roll(5000) : 0;
    if (a.asked == Asked::kDialog) a.dialog = dice.from_to(1, 0xffff);
    else a.name = dice.coin() ? "start-up" : "a0";
    switch (a.asked) {
    case Asked::kBox: a.button = dice.from_to(1, 7); break;
    case Asked::kDialog:
        for (int left = dice.from_to(1, 4); left > 0; --left) a.acts.push_back(made_up_act(dice));
        break;
    case Asked::kPick:
        if (dice.coin()) a.file = dice.text(false);
        break;
    case Asked::kPopup: a.command = static_cast<std::uint16_t>(dice.roll(0x10000)); break;
    }
    return a;
}

Script parsed(const std::string& text) {
    ScriptResult r = parse_script(text);
    REQUIRE_MESSAGE(r.script, r.line << ": " << r.reason);
    return std::move(*r.script);
}

std::string contents(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

// ---- the source and the drivers

const std::string kFirst = "open-space script 1\n";

StateView view_at(std::uint32_t tick, int state) {
    StateView v;
    v.tick = tick;
    v.state = state;
    return v;
}

// Everything that is due at `now`, as the lines of a record.
std::string taken(ScriptSource& source, std::uint32_t now) {
    std::string all;
    while (const std::optional<Event> e = source.take(now)) all += (all.empty() ? "" : ", ") + to_line(*e, now);
    return all;
}

// A driver that says the same at its first step, whatever the view, with stamps that no driver should
// give: one before the view's tick, and out of order.
class CarelessDriver final : public Driver {
public:
    void step(const StateView&, std::vector<Event>& out) override {
        if (spoken_) return;
        spoken_ = true;
        out.push_back({5, KeyEvent{'C', true}, 0});
        out.push_back({0xfffffff8u, KeyEvent{'B', true}, 0});
        out.push_back({0xffffff00u, KeyEvent{'A', true}, 0});
    }

private:
    bool spoken_ = false;
};

// What a driver says in one step.
std::string said(Driver& driver, const StateView& view) {
    std::vector<Event> out;
    driver.step(view, out);
    std::string all;
    for (const Event& e : out) all += (all.empty() ? "" : ", ") + to_line(e, e.at);
    return all;
}

}  // namespace

// ---- the values and the checks

TEST_CASE("debug source: a check compares the value it names") {
    StateView v;
    v.state = 1;
    v.wave = 2;
    v.frames = 3;
    v.seconds = 4;
    v.score = -5;
    v.credit = 6;
    v.ships = 7;
    v.icons = 8;
    v.playing = true;
    v.navigation = false;
    v.edition = -1;
    v.trial_day = 14;
    const std::vector<std::int64_t> values = {1, 2, 3, 4, -5, 6, 7, 8, 1, 0, -1, 14};
    for (std::size_t i = 0; i < values.size(); ++i) {
        CAPTURE(i);
        CHECK(value_of(v, static_cast<ValueName>(i)) == values[i]);
    }
    CHECK(holds({ValueName::kScore, Compare::kEqual, -5}, v));
    CHECK_FALSE(holds({ValueName::kScore, Compare::kEqual, 5}, v));
    CHECK(holds({ValueName::kScore, Compare::kBelow, -4}, v));
    CHECK_FALSE(holds({ValueName::kScore, Compare::kBelow, -5}, v));
    CHECK(holds({ValueName::kScore, Compare::kAbove, -6}, v));
    CHECK_FALSE(holds({ValueName::kScore, Compare::kAbove, -5}, v));
}

TEST_CASE("debug source: a check looks into the game's own state") {
    StateView v;
    for (const ValueName name : {ValueName::kKind, ValueName::kRace, ValueName::kLaps, ValueName::kFlag, ValueName::kPlace, ValueName::kOpponents})
        CHECK(value_of(v, name) == 0);  // without a game
    const auto w = std::make_unique<is::world::World>();
    v.world = w.get();
    w->race.started = 1;
    CHECK(value_of(v, ValueName::kRace) == 0);  // the words of an older race
    w->kind = is::world::kRaceWave;
    w->race.started = 0;
    CHECK(value_of(v, ValueName::kKind) == 6);
    CHECK(value_of(v, ValueName::kRace) == 1);
    w->race.started = 1;
    CHECK(value_of(v, ValueName::kRace) == 2);
    w->race.phase = is::world::kRaceOver;
    CHECK(value_of(v, ValueName::kRace) == 3);
    w->race.place = 4;
    w->ship(0).checkpoint = 7;
    w->ship(0).laps = 2;
    CHECK(value_of(v, ValueName::kPlace) == 4);
    CHECK(value_of(v, ValueName::kFlag) == 7);
    CHECK(value_of(v, ValueName::kLaps) == 2);
    w->ship(0).laps = -3;  // the flags of the third lap are behind it, the line is ahead
    CHECK(value_of(v, ValueName::kLaps) == 2);
    w->pools.resize(is::world::kPoolShips, 3);
    w->last_ship = 2;
    w->ship(1).alive = w->ship(2).alive = 1;
    w->pools.rec(is::world::kPoolShips, 2).state = 100;  // it waits at the gate
    CHECK(value_of(v, ValueName::kOpponents) == 2);
    w->pools.rec(is::world::kPoolShips, 2).state = 1;
    CHECK(value_of(v, ValueName::kOpponents) == 1);
    w->player = 8;
    CHECK(value_of(v, ValueName::kFlag) == 0);
}

// ---- the script's events

TEST_CASE("debug source: a script without events has nothing due") {
    ScriptSource source({});
    CHECK_FALSE(source.next_due());
    CHECK_FALSE(source.take(0));
    CHECK_FALSE(source.input_left());
    CHECK_FALSE(source.expects_close());
}

TEST_CASE("debug source: an event is given out once its tick is reached, in order") {
    ScriptSource source(parsed(kFirst + "+10 key down a\n+0 key down b\n+5 focus away\n+5 end closed").events);
    CHECK(source.next_due() == 10u);
    CHECK_FALSE(source.take(9));
    CHECK(taken(source, 10) == "@10 key down a, @10 key down b");
    CHECK(source.next_due() == 15u);
    CHECK_FALSE(source.expects_close());
    // A late clock gets what fell due, the end too.
    CHECK(source.input_left());
    CHECK(taken(source, 15) == "@15 focus away");
    CHECK_FALSE(source.input_left());
    CHECK(source.expects_close());
    CHECK(taken(source, 1000) == "@1000 end closed");
    CHECK_FALSE(source.expects_close());
    CHECK_FALSE(source.next_due());
}

TEST_CASE("debug source: the window may close with a tap's key still down") {
    ScriptSource source(parsed(kFirst + "+0 tap enter\n+0 click left 1 2\n+500 end closed").events);
    CHECK_FALSE(source.expects_close());
    CHECK(taken(source, 0) == "@0 key down enter, @0 button left down 1 2");
    CHECK(source.expects_close());
    CHECK(taken(source, 60) == "@60 key up enter, @60 button left up 1 2");
    CHECK(source.expects_close());
    ScriptSource open(parsed(kFirst + "+0 tap enter\n+500 end").events);
    CHECK(taken(open, 0) == "@0 key down enter");
    CHECK_FALSE(open.expects_close());
    ScriptSource checked(parsed(kFirst + "+0 tap enter\n+500 check state is 1\n+0 end closed").events);
    CHECK(taken(checked, 0) == "@0 key down enter");
    CHECK_FALSE(checked.expects_close());
}

TEST_CASE("debug source: checks, notes, drivers and the end are no input") {
    ScriptSource source(
        parsed(kFirst + "+1 focus away\n+1 note \"x\"\n+1 check state is 0\n+1 driver keys 1\n+1 driver off\n+1 end").events);
    CHECK(source.input_left());
    CHECK(taken(source, 1) == "@1 focus away");
    CHECK_FALSE(source.input_left());
    CHECK_FALSE(source.expects_close());
    CHECK(taken(source, 9) == "@9 note \"x\", @9 check state is 0, @9 driver keys 1, @9 driver off, @9 end");
}

TEST_CASE("debug source: the order holds across the wrap of the clock") {
    ScriptSource source(parsed(kFirst + "set tick 0xfffffffe\n+0 start\n+1 focus away\n+3 focus here\n+0 end").events);
    CHECK(taken(source, 0xfffffffeu) == "@4294967294 start");
    CHECK_FALSE(source.take(0xfffffffeu));
    CHECK(taken(source, 1) == "@1 focus away");
    CHECK(source.next_due() == 2u);
    CHECK(taken(source, 2) == "@2 focus here, @2 end");
}

// ---- the driver beside the script

TEST_CASE("debug source: a driver acts beside the script, whose events come first at one tick") {
    // The driver "keys" waits a second in a wave and then taps Delete: down at 1101, up at 1151.
    ScriptSource source(parsed(kFirst + "+100 driver keys 7\n@1101 focus away\n@1151 focus here\n@1160 end").events);
    source.stepped(view_at(50, 1));  // no driver yet
    CHECK(source.next_due() == 100u);
    CHECK(taken(source, 100) == "@100 driver keys 7");
    CHECK(source.next_due() == 1101u);
    source.stepped(view_at(100, 1));
    CHECK(source.next_due() == 1101u);
    source.stepped(view_at(1100, 1));
    CHECK_FALSE(source.take(1100));
    CHECK(taken(source, 1101) == "@1101 focus away, @1101 key down delete");
    CHECK(source.next_due() == 1151u);
    CHECK(taken(source, 1151) == "@1151 focus here, @1151 key up delete");
    CHECK(taken(source, 1160) == "@1160 end");
}

TEST_CASE("debug source: what is late comes in the order of its ticks") {
    ScriptSource source(parsed(kFirst + "+0 driver keys 7\n@1010 focus away\n@1020 focus here\n+0 end").events);
    CHECK(taken(source, 0) == "@0 driver keys 7");
    source.stepped(view_at(0, 1));
    source.stepped(view_at(1000, 1));
    CHECK(taken(source, 5000) == "@5000 key down delete, @5000 focus away, @5000 focus here, @5000 end, @5000 key up delete");
}

TEST_CASE("debug source: a driver that stops lets its keys go and says nothing more") {
    for (const char* const line : {"driver off", "driver keys 9"}) {
        CAPTURE(line);
        ScriptSource source(parsed(kFirst + "+0 driver keys 7\n@1010 " + line + "\n@9000 end").events);
        CHECK(taken(source, 0) == "@0 driver keys 7");
        source.stepped(view_at(0, 1));
        source.stepped(view_at(1000, 1));
        CHECK(taken(source, 1001) == "@1001 key down delete");
        // Its key up at 1051 is dropped with the driver; the source lets the key go at the next tick.
        CHECK(taken(source, 1012) == std::string("@1012 ") + line);
        CHECK(source.next_due() == 1013u);
        CHECK(taken(source, 1013) == "@1013 key up delete");
        CHECK(source.next_due() == 9000u);
    }
    // A key that the driver itself let go is not let go again.
    ScriptSource source(parsed(kFirst + "+0 driver keys 7\n@1100 driver off\n@9000 end").events);
    CHECK(taken(source, 0) == "@0 driver keys 7");
    source.stepped(view_at(0, 1));
    source.stepped(view_at(1000, 1));
    CHECK(taken(source, 1051) == "@1051 key down delete, @1051 key up delete");
    CHECK(taken(source, 1100) == "@1100 driver off");
    source.stepped(view_at(1100, 1));
    CHECK(source.next_due() == 9000u);
}

TEST_CASE("debug source: a driver's events wait for the next tick and stand in order across the wrap") {
    const auto careless = [](std::string_view, std::uint32_t) -> std::unique_ptr<Driver> {
        return std::make_unique<CarelessDriver>();
    };
    ScriptSource source(parsed(kFirst + "set tick 0xfffffff0\n+0 driver keys 1\n+1000 end").events, careless);
    CHECK(taken(source, 0xfffffff0u) == "@4294967280 driver keys 1");
    source.stepped(view_at(0xfffffff0u, 1));
    CHECK_FALSE(source.take(0xfffffff0u));
    CHECK(source.next_due() == 0xfffffff1u);
    CHECK(taken(source, 0xfffffff1u) == "@4294967281 key down a");
    CHECK(taken(source, 0xfffffff8u) == "@4294967288 key down b");
    CHECK(source.next_due() == 5u);
    CHECK(taken(source, 5) == "@5 key down c");
}

TEST_CASE("debug source: only the known drivers are made") {
    CHECK(is_driver("keys"));
    CHECK(dynamic_cast<KeyDriver*>(make_driver("keys", 1).get()) != nullptr);
    for (const char* const name : {"strategy", "action"}) {
        CHECK(is_driver(name));
        CHECK(dynamic_cast<GameDriver*>(make_driver(name, 1).get()) != nullptr);
    }
    for (const char* const name : {"", "key", "Keys", "strateg"}) {
        CHECK_FALSE(is_driver(name));
        CHECK(make_driver(name, 1) == nullptr);
    }
}

// ---- the key driver

namespace {

// Drives through made-up views: a frame every 27 ms and the states of a session, the clock across its
// wrap. Gives the record of it all, and checks each event on the way.
std::string drive(std::uint32_t seed) {
    struct Stay {
        int state = 0;
        bool navigation = false;
        std::uint32_t ms = 0;
    };
    const std::vector<Stay> session = {{0, false, 20'000}, {2, false, 300}, {2, true, 7'000}, {3, false, 9'000}, {1, false, 200'000}, {2, false, 8'000}, {4, false, 12'000}, {6, false, 7'000}, {7, false, 9'000}, {1, false, 30'000}, {8, false, 6'000}};
    KeyDriver driver(seed);
    ScriptedInput keys;
    std::string record;
    std::uint32_t tick = 0xffff0000u;
    std::vector<Event> pending;
    for (const Stay& stay : session) {
        for (std::uint32_t in = 0; in < stay.ms; in += 27, tick += 27) {
            StateView v = view_at(tick, stay.state);
            v.navigation = stay.navigation;
            v.navigation_list.resize(5);
            std::vector<Event> out;
            driver.step(v, out);
            std::uint32_t before = tick + 1;
            for (const Event& e : out) {
                CHECK(static_cast<std::int32_t>(e.at - before) >= 0);  // after the view's tick, and in order
                before = e.at;
                record += to_line(e, e.at) + "\n";
                if (const auto* const act = std::get_if<NavigationEvent>(&e.what)) {
                    CHECK(stay.navigation);
                    CHECK(act->act.number < 5);
                }
                if (std::holds_alternative<StartEvent>(e.what)) CHECK(stay.state == 0);
                if (const auto* const key = std::get_if<KeyEvent>(&e.what)) keys.set_key(*key);
            }
            // The keys it holds go up with the first step of a new state.
            if (stay.state != 1 && in == 0)
                for (std::uint16_t vk = 0; vk < 256; ++vk) CHECK_FALSE(keys.key_down(vk));
        }
    }
    return record;
}

}  // namespace

TEST_CASE("debug key driver: the same seed gives the same keys, another seed others") {
    const std::string first = drive(7);
    CHECK(first == drive(7));
    CHECK(first != drive(8));
    // Every build plays the same: the hash of the whole record. A change of what the driver does
    // changes the number.
    std::uint32_t hash = 2166136261u;
    for (const char c : first) hash = (hash ^ static_cast<unsigned char>(c)) * 16777619u;
    CHECK(hash == 2579668300u);
    for (const char* const line : {"start\n", "navigate row 101 ", "navigate press 1\n", "key down esc\n", "key down delete\n",
                                   "key down up\n", "key up up\n", "key down space\n", "message ctrl ", "message alt "}) {
        CAPTURE(line);
        CHECK(first.find(line) != std::string::npos);
    }
    for (const char* const left_out : {" f1\n", " f2\n", " f6\n", " f9\n", " f12\n", "message alt s"}) {
        CAPTURE(left_out);
        CHECK(first.find(left_out) == std::string::npos);
    }
}

TEST_CASE("debug key driver: in the Navigation window it chooses a row and then presses the button") {
    KeyDriver driver(1);
    StateView v = view_at(1000, 2);
    CHECK(said(driver, v).empty());
    v = view_at(2000, 2);  // the window opens in the state that is there already
    v.navigation = true;
    v.navigation_list.resize(1);
    CHECK(said(driver, v).empty());
    v.tick = 3499;
    CHECK(said(driver, v).empty());
    v.tick = 3500;
    CHECK(said(driver, v) == "@3501 navigate row 101 0");
    v.tick = 3999;
    CHECK(said(driver, v).empty());
    v.tick = 4000;
    CHECK(said(driver, v) == "@4001 navigate press 1");
    v.tick = 5499;
    CHECK(said(driver, v).empty());
    v.tick = 5500;
    CHECK(said(driver, v) == "@5501 navigate row 101 0");
    // The window has closed: the button of the row is not pressed any more.
    v.tick = 6000;
    v.navigation = false;
    CHECK(said(driver, v).empty());
    // A list without a row has nothing to choose.
    KeyDriver other(1);
    v = view_at(0, 2);
    v.navigation = true;
    CHECK(said(other, v).empty());
    v.tick = 1500;
    CHECK(said(other, v).empty());
    v.navigation_list.resize(9);
    v.tick = 3500;
    CHECK(said(other, v).substr(0, 23) == "@3501 navigate row 101 ");
}

TEST_CASE("debug key driver: between the waves it does the least that leads on") {
    KeyDriver driver(1);
    CHECK(said(driver, view_at(500, 0)).empty());
    CHECK(said(driver, view_at(12'499, 0)).empty());
    CHECK(said(driver, view_at(12'500, 0)) == "@12501 start");
    CHECK(said(driver, view_at(14'499, 0)).empty());
    CHECK(said(driver, view_at(14'500, 0)) == "@14501 start");
    for (const int state : {2, 3, 4, 5, 6, 8, 9}) {
        CAPTURE(state);
        KeyDriver other(1);
        CHECK(said(other, view_at(100, state)).empty());
        CHECK(said(other, view_at(5'099, state)).empty());
        CHECK(said(other, view_at(5'100, state)) == "@5101 key down esc, @5151 key up esc");
        CHECK(said(other, view_at(7'099, state)).empty());
        CHECK_FALSE(said(other, view_at(7'100, state)).empty());
    }
    KeyDriver help(1);
    CHECK(said(help, view_at(0, 7)).empty());
    CHECK(said(help, view_at(60'000, 7)).empty());
}

TEST_CASE("debug key driver: Ctrl+Alt+X comes after two minutes of a wave only, and whole") {
    KeyDriver driver(3);
    std::string early, late;
    for (std::uint32_t tick = 0; tick < 600'000; tick += 27) {
        const std::string act = said(driver, view_at(tick, 1));
        if (act.find("key down x") != std::string::npos) (tick < 120'000 ? early : late) = act;
    }
    CHECK(early.empty());
    for (const char* const part : {"key down ctrl, ", "key down alt, ", "key down x, ", "key up x, ", "key up alt, ", "key up ctrl"})
        CHECK(late.find(part) != std::string::npos);
}

// ---- the record

TEST_CASE("debug record: each event and answer as its line") {
    ButtonEvent button;
    button.button = Button::kRight;
    button.press = Press::kDouble;
    button.x = -1;
    button.y = 20;
    CHECK(to_line({5, KeyEvent{'A', false}, 3}, 7) == "@7 key up a");
    CHECK(to_line({5, button, 0}, 4294967295u) == "@4294967295 button right double -1 20");
    CHECK(to_line({5, JoystickEvent{}, 0}, 7) == "@7 joystick none");
    CHECK(to_line({5, SystemEvent{0xf020}, 0}, 7) == "@7 system minimize");
    CHECK(to_line({5, DriverEvent{}, 0}, 7) == "@7 driver off");
    CHECK(to_line({5, NoteEvent{"a \"b\" \\"}, 0}, 7) == "@7 note \"a \\\"b\\\" \\\\\"");
    CHECK(to_line({5, EndEvent{true}, 0}, 7) == "@7 end closed");

    Answer dialog;
    dialog.asked = Asked::kDialog;
    dialog.dialog = 321;
    dialog.takes = 40;
    dialog.standing = true;
    dialog.acts.resize(2);
    dialog.acts[0].kind = ControlAct::Kind::kCheck;
    dialog.acts[0].id = 8;
    dialog.acts[0].number = 1;
    dialog.acts[1].id = 1;
    CHECK(to_line(dialog, 9) == "@9 answer dialog 321 always after 40 with check 8 on; press 1");
    Answer box;
    box.name = "manual";
    box.button = 6;
    CHECK(to_line(box, 9) == "@9 answer box manual with yes");
}

TEST_CASE("debug record: what no script can say does not replay as something else") {
    const auto refused = [](const std::string& line) { return !parse_script(kFirst + line).script; };
    CHECK(refused(to_line({0, KeyEvent{0x141, true}, 0}, 0)));
    CHECK(refused(to_line({0, SystemEvent{0x1234}, 0}, 0)));
    ControlAct slide;
    slide.kind = ControlAct::Kind::kSlide;
    slide.id = 1;
    slide.number = -1;
    CHECK(refused(to_line({0, NavigationEvent{slide}, 0}, 0)));
    Answer box;
    box.name = "manual";
    box.button = 10;
    CHECK(refused(to_line(box, 0)));
    // A line stays one line.
    const std::string note = to_line({0, NoteEvent{"a\nb"}, 0}, 0);
    CHECK(note == "@0 note \"a?b\"");
}

TEST_CASE("debug record: a written event or answer reads back as itself") {
    Dice dice(20);
    for (int round = 0; round < 300; ++round) {
        std::vector<What> events;
        std::vector<Answer> answers;
        std::string text = kFirst;
        std::uint32_t tick = 0;
        for (std::size_t kind = 0; kind <= kEndIndex; ++kind) {
            tick += dice.roll(1000);
            events.push_back(made_up_event(kind, dice));
            if (kind < kEndIndex) {
                answers.push_back(made_up_answer(dice));
                text += to_line(answers.back(), tick) + "\n";
                answers.back().from = tick;
            }
            text += to_line({0, events.back(), 0}, tick) + "\n";
        }
        CAPTURE(text);
        const Script s = parsed(text);
        REQUIRE(s.events.size() == events.size());
        for (std::size_t i = 0; i < events.size(); ++i) CHECK(same(s.events[i].what, events[i]));
        CHECK(s.events.back().at == tick);
        REQUIRE(s.answers.size() == answers.size());
        for (std::size_t i = 0; i < answers.size(); ++i) {
            CHECK(same(s.answers[i], answers[i]));
            CHECK(s.answers[i].from == answers[i].from);
        }
    }
}

TEST_CASE("debug record: the header is written with every value and reads back as itself") {
    const std::string defaults =
        "open-space script 1\nset tick 0\nset date 2001-01-03 12:30:00\nset screen 1024 768\n"
        "set stuck 60000\nset unanswered least\nset invariants off\n";
    CHECK(to_text(ScriptHeader{}) == defaults);
    const std::string all =
        "open-space script 1\nset tick 4294967295\nset date 2099-12-31 03:04:05\nset screen 640 480\nset limit 0\n"
        "set frames 4294967295\nset stuck 1000\nset seed f\nset trial-day 14\nset tree C \"a \\\"b\\\" \\\\ \xc3\xa9\"\nset unanswered stop\nset invariants on\n";
    CHECK(to_text(parsed(all).header) == all);
}

TEST_CASE("debug record: the file holds the header and what was delivered, a driver's line as a note") {
    const DebugTempFile file;
    ScriptHeader header;
    header.start_tick = 100;
    RecordWriter record;
    CHECK_FALSE(record.is_open());
    CHECK_FALSE(record.open(file.path.parent_path() / "is_no_such_directory" / "record.txt", header));
    REQUIRE(record.open(file.path, header));
    CHECK(record.is_open());
    // Every line is in the file as soon as it is written.
    CHECK(contents(file.path) == to_text(header));
    record.event({110, DriverEvent{"keys", 7}, 4}, 110);
    record.event({110, KeyEvent{0x1b, true}, 0}, 112);
    Answer standing;
    standing.name = "manual";
    standing.button = 1;
    standing.standing = true;
    record.answer(standing, 112);
    CHECK(contents(file.path) ==
          to_text(header) + "@110 note \"driver keys 7\"\n@112 key down esc\n@112 answer box manual with ok\n");
    record.event({120, EndEvent{true}, 0}, 120);
    record.event({120, StartEvent{}, 0}, 121);  // nothing may follow the end
    CHECK_FALSE(record.failed());
    const ScriptResult replay = load_script(file.path);
    REQUIRE(replay.script);
    CHECK(replay.script->events.size() == 3);
    CHECK(replay.script->answers.size() == 1);
}

#ifdef __linux__
TEST_CASE("debug record: a write that fails is known, and nothing more is written") {
    const std::filesystem::path full = "/dev/full";
    if (!std::filesystem::exists(full)) return;
    RecordWriter record;
    CHECK_FALSE(record.open(full, ScriptHeader{}));
    CHECK(record.failed());
    record.event({0, StartEvent{}, 0}, 0);
    CHECK(record.failed());
}
#endif

namespace {

// A program that notices a deadline of the clock at its next pass only, as the game does: when its passes
// come at other ticks, it says so.
class DeadlineProgram final : public LoopHost {
public:
    explicit DeadlineProgram(is::ManualClock& clock) : clock_(clock), next_frame_(clock.now()) {}
    bool drain() override { return false; }
    void timer() override {}
    bool sound() override { return false; }
    std::string deliver(const Event&) override { return {}; }
    std::uint32_t idle() override {
        const std::uint32_t now = clock_.now();
        passes += std::to_string(now) + " ";
        if (static_cast<std::int32_t>(now - next_frame_) >= 0) {
            ++frames_;
            next_frame_ = now + 27;
        }
        return next_frame_ - now;
    }
    bool playing() const override { return true; }
    StateView view() const override {
        StateView v = view_at(clock_.now(), clock_.now() - 0xffffff00u < 40'000 ? 1 : 2);
        v.frames = frames_;
        v.playing = true;
        v.navigation = v.state == 2;
        v.navigation_list.resize(3);
        return v;
    }
    const std::optional<RunResult>& stopped() const override { return stopped_; }
    void moved(std::uint32_t) override {}

    std::string passes;  // the ticks of its passes

private:
    is::ManualClock& clock_;
    std::uint32_t next_frame_ = 0;
    std::uint64_t frames_ = 0;
    std::optional<RunResult> stopped_;
};

}  // namespace

TEST_CASE("debug record: a run with drivers replays from its record, event for event and pass for pass") {
    struct Played {
        std::string record, passes;
    };
    const auto play = [](const std::string& text) {
        const Script script = parsed(text);
        const DebugTempFile file;
        RecordWriter record;
        REQUIRE(record.open(file.path, script.header));
        is::ManualClock clock(script.header.start_tick);
        DeadlineProgram program(clock);
        ScriptSource source(script.events);
        LoopLimits limits;
        limits.start_tick = script.header.start_tick;
        const RunResult end = run_loop(program, clock, source, limits, [&](const Event& e, std::uint32_t now) { record.event(e, now); });
        CHECK(end.outcome == Outcome::kEnded);
        return Played{contents(file.path), program.passes};
    };
    // The drivers start and stop between two frames: the clock stops there, and so does the replay's.
    const Played run = play(kFirst + "set tick 0xffffff00\n+101 driver keys 5\n+20003 driver keys 6\n+30001 driver off\n+100 end\n");
    CHECK(run.record.size() > 4000);
    CHECK(run.record.find("\"driver keys 6\"") != std::string::npos);
    const Played replay = play(run.record);
    CHECK(replay.record == run.record);
    CHECK(replay.passes == run.passes);
    // The notes are what makes it so.
    const std::size_t note = run.record.find("note \"driver keys 6\"");
    const std::size_t from = run.record.rfind('\n', note) + 1;
    const std::string without = run.record.substr(0, from) + run.record.substr(run.record.find('\n', note) + 1);
    CHECK(play(without).passes != run.passes);
}

// ---- hostile scripts

TEST_CASE("debug script: broken scripts are refused with a line and a reason, and never harm") {
    Dice dice(77);
    std::string whole = to_text(ScriptHeader{});
    for (std::size_t kind = 0; kind <= kEndIndex; ++kind) {
        whole += to_line(made_up_answer(dice), 0) + "\n";
        whole += to_line({0, made_up_event(kind, dice), 0}, 0) + "\n";
        if (kind == kEndIndex) break;
    }
    int read = 0, refused = 0;
    for (int round = 0; round < 1'000; ++round) {
        std::string text = whole;
        for (std::uint32_t left = dice.roll(4) + 1; left > 0 && !text.empty(); --left) {
            const std::size_t at = dice.roll(static_cast<std::uint32_t>(text.size()));
            switch (dice.roll(4)) {
            case 0: text[at] = static_cast<char>(dice.roll(256)); break;
            case 1: text.erase(at, dice.roll(30)); break;
            case 2: text.insert(at, text.substr(dice.roll(static_cast<std::uint32_t>(text.size())), dice.roll(30))); break;
            default: text.resize(at + 1); break;
            }
        }
        const ScriptResult r = parse_script(text);
        CHECK(r.script.has_value() == r.reason.empty());
        CHECK((r.line > 0) == (!r.script && !text.empty()));
        ++(r.script ? read : refused);
        if (!r.script) continue;
        // What could be read says the same when it is written and read again.
        const std::uint32_t start = r.script->header.start_tick;
        std::vector<std::pair<std::uint32_t, std::string>> lines;
        for (const Answer& a : r.script->answers) lines.emplace_back(a.from - start, to_line(a, a.from) + "\n");
        for (const Event& e : r.script->events) lines.emplace_back(e.at - start, to_line(e, e.at) + "\n");
        std::stable_sort(lines.begin(), lines.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        std::string written = to_text(r.script->header);
        for (const auto& line : lines) written += line.second;
        const Script again = parsed(written);
        CHECK(to_text(again.header) == to_text(r.script->header));
        CHECK(std::equal(again.events.begin(), again.events.end(), r.script->events.begin(), r.script->events.end(),
                         [](const Event& a, const Event& b) { return a.at == b.at && same(a.what, b.what); }));
        CHECK(std::equal(again.answers.begin(), again.answers.end(), r.script->answers.begin(), r.script->answers.end(),
                         [](const Answer& a, const Answer& b) { return a.from == b.from && same(a, b); }));
    }
    CHECK(read > 10);
    CHECK(refused > 100);
}

// ---- the end of a run

TEST_CASE("debug result: every outcome has its word, its exit code and its line") {
    const std::vector<std::pair<std::string, int>> ends = {
        {"ended", 0}, {"refused", 2}, {"check-failed", 10}, {"stuck", 11}, {"limit", 12}, {"bad-script", 13}, {"fatal", 14}, {"closed", 15}, {"unanswered", 16}, {"broken", 17}};
    for (std::size_t i = 0; i < ends.size(); ++i) {
        const auto o = static_cast<Outcome>(i);
        CHECK(outcome_word(o) == ends[i].first);
        CHECK(exit_code(o) == ends[i].second);
    }
    RunResult r;
    CHECK(result_line(r) == "debug run: ended after 0 ms and 0 frames, at tick 0");
    r.outcome = Outcome::kCheckFailed;
    r.elapsed = 61000;
    r.frames = 2196;
    r.tick = 4294967295u;
    r.detail = "line 4: state is 3, not 1";
    CHECK(result_line(r) ==
          "debug run: check-failed after 61000 ms and 2196 frames, at tick 4294967295: line 4: state is 3, not 1");
}
