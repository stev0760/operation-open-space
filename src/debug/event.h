// What a debug run (ADR 0018 decisions 6 and 7) puts into the program: the events, each stamped with
// the clock tick it is due at, and the answers that wait for a box, a dialog, a file picker or a
// popup menu. A script (script.h) states them, a driver (event_source.h) makes them up as the game
// goes, and a record (record.h) writes down what was delivered. Values only, no Win32. Portable.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "base/input_state.h"

namespace is::debug {

// ---- the input devices

// A key goes down or up. `vk` is a virtual key code below 256.
struct KeyEvent {
    std::uint16_t vk = 0;
    bool down = true;
};

// The pointer stands at a point of the script's screen.
struct PointerEvent {
    int x = 0, y = 0;
};

enum class Button : std::uint8_t { kLeft,
                                   kRight };
enum class Press : std::uint8_t { kDown,
                                  kUp,
                                  kDouble };  // the second press of a double click

// A mouse button, at a point of the script's screen; the pointer moves there too.
struct ButtonEvent {
    Button button = Button::kLeft;
    Press press = Press::kDown;
    int x = 0, y = 0;
};

// What the first joystick reads from now on; nothing: there is none.
struct JoystickEvent {
    std::optional<JoystickReading> reading;
};

// ---- what the window procedure gets without a device

// The message of a key held with Alt or with Ctrl that the program's command table posts
// (shell/command_table.h kMsgAltKey, kMsgCtrlKey), without the accelerator that leads to it.
struct KeyMessageEvent {
    std::uint16_t vk = 0;
    bool alt = false;  // else Ctrl
};

// A command of the main window's menus and accelerators (WM_COMMAND).
struct CommandEvent {
    std::uint16_t id = 0;
};

// A command of the main window's system menu (WM_SYSCOMMAND).
struct SystemEvent {
    std::uint16_t code = 0;  // SC_* or one of the program's own (shell/command_table.h)
};

// The main window is closed: as the player does, which asks first (SC_CLOSE), or from outside
// (WM_CLOSE).
struct CloseEvent {
    bool ask = true;
};

// The program loses the foreground, or has it back.
struct FocusEvent {
    bool here = true;
};

// ---- the controls of a window

// One act on a control of a dialog or of the Navigation window.
struct ControlAct {
    enum class Kind : std::uint8_t {
        kPress,   // a push button: WM_COMMAND with the control's id
        kRow,     // a list or combo box: row `number`, then the notice of the new choice
        kAny,     // the same, counted round the list: a list without rows stays as it is
        kText,    // a list or combo box: the first row that starts with `text`, then the notice
        kDouble,  // a list box: the notice of a double click
        kCheck,   // a check box or radio button: `number` 0 or 1, then its WM_COMMAND
        kWrite,   // an edit control: `text` replaces what it holds
        kSlide,   // a scroll bar: the thumb at `number`
    };
    Kind kind = Kind::kPress;
    int id = 0;
    int number = 0;
    std::string text;  // UTF-8
};

// An act on the Navigation window, which is open and takes input beside the main window's.
struct NavigationEvent {
    ControlAct act;
};

// ---- the run itself

// Asks for a wave of the directory tree's root (the INI's Drive), without the Navigation window.
struct StartEvent {};

// The values of the program that a check compares and a driver reads (event_source.h StateView).
enum class ValueName : std::uint8_t {
    kState,       // the screen state (shell/game_state.h StateId)
    kWave,        // the number of the wave
    kFrames,      // the frames the program ran
    kSeconds,     // the seconds of the running wave
    kScore,       // the score
    kCredit,      // the player's credit, in hundredths of an icon
    kShips,       // the ships of the wave that are alive
    kIcons,       // the icons the wave has left
    kPlaying,     // 1, or 0 while the game is paused
    kNavigation,  // 1 while the Navigation window is open
    kEdition,     // the edition: -1 registered, 0 Limited, 1 the trial, 2 the 35-day form (shell/edition.h)
    kTrialDay,    // the day the edition check left (shell/edition.h Edition::day)
    // Of the game's own state, as event_source.cpp reads it:
    kKind,       // of the wave (world/world.h World::kind): 6 a race, 7 a duel
    kRace,       // 0 outside a race, 1 before its gun, 2 while it runs, 3 when it is over
    kLaps,       // that the player has finished
    kFlag,       // the one the player flies to, from 0
    kPlace,      // the player's, as the race display has counted it last
    kOpponents,  // the other ships of the wave that are alive and have not left it
};
enum class Compare : std::uint8_t { kEqual,
                                    kBelow,
                                    kAbove };

// The value must compare so, or the run ends.
struct CheckEvent {
    ValueName value = ValueName::kState;
    Compare compare = Compare::kEqual;
    std::int64_t number = 0;
};

// A line of the program's log.
struct NoteEvent {
    std::string text;  // printable ASCII
};

// A driver (event_source.h) takes over beside the script, or stops.
struct DriverEvent {
    std::string name;  // empty: stop
    std::uint32_t seed = 0;
};

// The run ends well here: with the game alive, or with its window closed when `closed` is set.
struct EndEvent {
    bool closed = false;
};

using What = std::variant<KeyEvent, PointerEvent, ButtonEvent, JoystickEvent, KeyMessageEvent, CommandEvent,
                          SystemEvent, CloseEvent, FocusEvent, NavigationEvent, StartEvent, CheckEvent, NoteEvent,
                          DriverEvent, EndEvent>;

struct Event {
    std::uint32_t at = 0;  // the clock tick it is due at
    What what;
    int line = 0;  // the line of the script it came from, 0 without one
};

// ---- the answers

enum class Asked : std::uint8_t {
    kBox,     // DialogDoor::box, by BoxRequest::name
    kDialog,  // DialogDoor::run, by ModalDialog::dialog_id
    kPick,    // DialogDoor::pick_file, by PickRequest::name
    kPopup,   // DialogDoor::popup, by PopupRequest::name
};

// The answer to one of them, which the program asks for in the middle of an event or of a pass: it is
// not delivered but found when the question comes, from the tick `from` on.
struct Answer {
    std::uint32_t from = 0;
    Asked asked = Asked::kBox;
    std::string name;       // of a box, a picker or a popup menu
    int dialog = 0;         // the template's number
    bool standing = false;  // answers every question of that name that has no answer of its own
    std::uint32_t takes = 0;  // the clock's milliseconds that pass before the answer, an hour at most
    // By `asked`:
    int button = 0;                   // ID*
    std::vector<ControlAct> acts;     // in order, until the dialog has ended
    std::optional<std::string> file;  // the picked file, UTF-8; nothing: cancelled
    std::uint16_t command = 0;        // the chosen item of the popup menu; 0: none
    int line = 0;
};

}  // namespace is::debug
