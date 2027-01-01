// Where a debug run's events come from: the lines of a script, and beside them a driver that decides
// from the game as it goes. The loop (run_loop.h) asks for what is due and tells of each step.
// Portable.
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "debug/event.h"

namespace is::world {
class World;  // world/world.h
}  // namespace is::world
namespace is::nav {
enum class RowKind;  // nav/files.h
}  // namespace is::nav

namespace is::debug {

// A row of the Navigation window's directory list, as the player sees it.
struct NavigationRow {
    int state = 0;        // nav/tree.h kStateNew, kStateVisited, kStateComplete or kStateLocked
    bool more = false;    // it has directories that the list does not show
    nav::RowKind kind{};  // a directory, or one of the built-in levels
};

// What a check compares and a driver may read, taken between two steps of the program. Nothing here
// lets a driver change the game: it plays by events alone.
struct StateView {
    std::uint32_t tick = 0;     // the clock
    std::uint64_t frames = 0;   // the frames the program ran
    int state = 0;              // shell::StateId
    int wave = 0;
    int seconds = 0;            // of the running wave
    std::int64_t score = 0;
    std::int64_t credit = 0;    // the player's, in hundredths of an icon
    int ships = 0;              // alive
    int icons = 0;              // left in the wave
    bool playing = false;       // not paused
    bool navigation = false;    // the Navigation window is open
    bool joystick = false;      // the program reads a joystick (the INI's JoyStick)
    int edition = 0;            // shell/edition.h Edition::edition, as the last check left it
    int trial_day = 0;          // Edition::day
    // The rows that its directory list holds; none while it is closed. The game's own count of them is not
    // theirs: a directory that is folded up leaves it as it was (docs/re/nav.md, DGROUP:0x94b6).
    std::vector<NavigationRow> navigation_list;
    // What a computer ship last asked of the player in Command mode (world/commands.h CommandWords):
    // the order it wants, 0 for none, its object and the time.
    int asked_order = 0, asked_pool = 0, asked_rec = 0;
    std::uint32_t asked_at = 0;
    // The game's own state, for a driver that plays by it; it includes world/world.h itself. Null
    // outside the program.
    const world::World* world = nullptr;
};
std::int64_t value_of(const StateView& view, ValueName name);
// Whether an event reaches the program: a check, a note and the end look at it from outside, and a
// driver may do nothing.
bool reaches_program(const Event& e);
bool holds(const CheckEvent& check, const StateView& view);

// A player without hands. It is asked after each step of the program (a frame, or a pass that ran
// none, as while the Navigation window waits: view.frames tells them apart) and says what it does
// next. It keeps a generator of its own and never draws from the game's.
class Driver {
public:
    virtual ~Driver() = default;
    // Appends its events to `out`, each due after view.tick and in the order of their ticks. An event
    // that is due at once in a player's sense gets view.tick + 1, so that a record of it, which
    // delivers it before the first pass at its tick, replays the same run.
    virtual void step(const StateView& view, std::vector<Event>& out) = 0;
};
// The driver of a name a script may use ("keys", key_driver.h; "strategy", "action", "races" and "duels", game_driver.h);
// null for another name.
std::unique_ptr<Driver> make_driver(std::string_view name, std::uint32_t seed);
bool is_driver(std::string_view name);
using DriverMaker = std::unique_ptr<Driver> (*)(std::string_view name, std::uint32_t seed);

// What the loop asks. An event is due when the clock has reached its tick, compared signed.
class EventSource {
public:
    virtual ~EventSource() = default;
    // The tick of the next event, nothing when there is none.
    virtual std::optional<std::uint32_t> next_due() const = 0;
    // Takes out the next event when it is due at `now`.
    virtual std::optional<Event> take(std::uint32_t now) = 0;
    // The program made a step, and the clock moves next.
    virtual void stepped(const StateView& view) = 0;
    // An event that reaches the program is still to come from the script (a check, a note and the end
    // reach nothing, and a driver promises nothing).
    virtual bool input_left() const = 0;
    // The script expects the window closed at its end, and nothing is left before that end but keys and
    // buttons that go up: a tap may close the window with its key still down.
    virtual bool expects_close() const = 0;
};

// The events of a script, merged by tick with those of the driver its lines start and stop. At one
// tick the script's come first. A driver's line has done its work when take() gives it out.
class ScriptSource final : public EventSource {
public:
    explicit ScriptSource(std::vector<Event> events, DriverMaker make = make_driver);

    std::optional<std::uint32_t> next_due() const override;
    std::optional<Event> take(std::uint32_t now) override;
    void stepped(const StateView& view) override;
    bool input_left() const override;
    bool expects_close() const override;

private:
    // The driver of the line starts, or none with an empty name. What the one before had still to
    // say is dropped, and the keys it left down go up at the tick after `now`.
    void change_driver(const DriverEvent& driver, std::uint32_t now);
    Event take_driven();

    std::vector<Event> events_;  // in the order of their ticks
    std::size_t next_ = 0;
    std::size_t inputs_end_ = 0;  // behind the last of events_ that reaches the program
    DriverMaker make_ = make_driver;
    std::unique_ptr<Driver> driver_;
    std::deque<Event> driven_;  // what the driver has said and is not due yet, in order
    std::vector<std::uint16_t> driver_keys_;  // the keys that the driver's events have left down
};

}  // namespace is::debug
