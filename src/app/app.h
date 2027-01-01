// The Win32 program: the shared state of WinMain, the message loop and the window procedure.
// The fields carry the DGROUP word of INSPACE.EXE they stand for, so a reader can check them
// against docs/re/shell.md, globals.md and timing.md. Win32 W APIs only (ADR 0003): game text
// stays cp1252 and converts at the call through widen().
#pragma once

#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "assets/asset_store.h"
#include "base/calendar.h"
#include "base/closing_door.h"
#include "base/doors.h"
#include "gfx/gfx.h"
#include "platform/handles_win32.h"
#include "platform/system_doors_win32.h"
#include "platform/text_win32.h"
#include "settings/settings.h"
#include "shell/edition.h"
#include "shell/frame_scheduler.h"
#include "shell/game_state.h"
#include "shell/geometry.h"
#include "shell/repaint_flag.h"
#include "shell/rng.h"
#include "shell/window_keys.h"

namespace is::audio {
class SoundSystem;  // audio/audio.h
}  // namespace is::audio
namespace is::debug {
class StateLog;  // debug/state_log.h
}  // namespace is::debug
namespace is::nav {
class NavWindow;   // nav/nav_win32.h
class EnterParts;  // nav/parts_win32.h
}  // namespace is::nav
namespace is::dialogs {
struct Program;  // dialogs/hooks.h
}  // namespace is::dialogs
namespace is::intro {
class Intro;  // intro/intro.h
}  // namespace is::intro
namespace is::briefing {
struct Program;  // briefing/hooks.h
}  // namespace is::briefing
namespace is::desk {
struct Program;  // desk/hooks.h
}  // namespace is::desk
namespace is::hall {
struct Program;  // hall/hooks.h
}  // namespace is::hall
namespace is::world {
struct WorldModule;  // world/module_win32.h
}  // namespace is::world
namespace is::hud {
struct HudModule;  // hud/module_win32.h
}  // namespace is::hud

namespace is::app {

using shell::Tick;

// Private messages of the main window (globals.md "WndProc", shell.md "Private messages").
constexpr UINT kMsgShow = 0x914;        // ShowWindow(SW_SHOWNORMAL), SetActiveWindow
constexpr UINT kMsgPaint = 0x978;       // the paint routine seg2:0x970
constexpr UINT kMsgAbort = 0x991;       // abort to the intro
constexpr UINT kMsgAltKey = 0x99b;      // a key with Alt held
constexpr UINT kMsgCtrlKey = 0x99e;     // a key with Ctrl held
constexpr UINT kMsgShipWatch = 0x9a0;   // create IS_WATCH
constexpr UINT kMsgMenuReload = 0x9a5;  // seg2:0x16a2
constexpr UINT kMsgIconWatch = 0x9aa;   // toggle IS_ICON
constexpr UINT kMsgAllShips = 0x9b4;    // toggle IS_SMART
constexpr UINT kMsgInput9c5 = 0x9c5;    // input path
constexpr UINT kMsgCreated = 0x9cf;     // posted by WM_CREATE
constexpr UINT kMsgStart = 0x9d0;       // posted by the 0x9cf handler
constexpr UINT kMsgDemo = 0x9f0;        // DEMO command line
constexpr UINT kMsgPlay = 0x9fa;        // PLAY command line
constexpr UINT kMsgMusic = 0xa04;       // seg10:0x7480(wParam)
// Joystick messages of the input path (mmsystem.h).
constexpr UINT kMmJoy1Move = 0x3a0, kMmJoy1ButtonDown = 0x3b5, kMmJoy1ButtonUp = 0x3b7;

// The window timer's id and period [BYTES seg6:0xa0f].
constexpr UINT_PTR kTimerId = 1;
constexpr UINT kTimerMs = 1000;

// "Inner Space" (DGROUP:0x82), the class and application name.
inline constexpr const wchar_t* kMainClass = L"Inner Space";

// The system's own doors, held by the app for the whole run (ADR 0018 decision 3).
struct SystemDoors {
    platform::SystemClock clock;
    SystemCalendar calendar;
    platform::SystemInput input;
    platform::SystemDialogs dialogs;
};

// The watch windows that 0x9aa and 0x9b4 toggle (seg2:0x4f0, seg2:0x513; Alt+I and Alt+R in a
// wave, seg11:0x716c and seg11:0x718b). The window's owner fills the slots: exists() stands for
// the handle DGROUP:0x9458 (IS_ICON) or DGROUP:0x95fe (IS_SMART) being non-zero, create() for
// seg7:0x641a or seg13:0x638a, destroy() for seg7:0x63f2 or seg13:0x6362. The handler sets
// IconWnd DGROUP:0x8f72 or SmWnd DGROUP:0x8f74 (App::keys) itself; an empty create or destroy
// slot logs [BYTES seg2:0x4f0 seg2:0x4f7 seg2:0x4fd seg2:0x505 seg2:0x50b seg2:0x513 seg2:0x51a
// seg2:0x520 seg2:0x528 seg2:0x52e].
struct WatchToggle {
    std::function<bool()> exists;
    std::function<void()> create;
    std::function<void()> destroy;
};

// A box or dialog that stood on `owner` has closed (wndproc.cpp).
void modal_closed(const void* owner);

class DebugRun;    // app/debug_run.h
struct IntroPart;  // main.cpp: state 0's host, canvas and logic

struct App {
    App();   // main.cpp, where the parts' types are complete
    ~App();
    // Makes the parts at the end of this struct, in their order. The first statement of wWinMain:
    // every static object exists by then, and no static initialiser may use a part.
    void make_parts();

    HINSTANCE instance = nullptr;
    // The doors to the system (ADR 0018): `doors` is what the program asks for the time, the date,
    // a held key or an answer, `system` what a player's run puts there.
    SystemDoors system;
    // Every box and dialog goes through it, to the system's door or the script's.
    ClosingDoor closing_door{system.dialogs, modal_closed};
    Doors doors{&system.clock, &system.calendar, &system.input, &closing_door};
    // The debug mode (ADR 0018), reached from the command line alone: the run of a script, whose doors
    // stand in `doors` then, and the state log. Both are null in a player's run without a switch. They
    // are declared before all that asks the doors, so that they go after it.
    std::unique_ptr<DebugRun> debug_run;
    std::unique_ptr<debug::StateLog> state_log;
    std::uint64_t frames_run = 0;  // the frames of every state since the start
    HWND main = nullptr;            // DGROUP:0x16, set in WM_CREATE
    // The program's menu bar, accelerators, font and class icon, each held by its owner from its
    // acquisition on; the readers in other directories (src/dialogs, src/hud, src/nav) borrow
    // the handle with get() [DESIGN].
    //
    // DGROUP:0x90fa, menu 101 (or 102). While it is attached to the main window (CreateWindowExW,
    // SetMenu) the window holds it too: whoever destroys it has put another into the window or
    // taken it out (SetMenu) first, or DestroyWindow would destroy it a second time. The one end
    // without either is this object's own after an exception left the message loop: the window is
    // still up and no DestroyWindow follows, so the menu is destroyed once.
    platform::UniqueMenu menu;
    HMENU sys_menu = nullptr;       // DGROUP:0x14, set by the first SC_RESTORE: the window's own
                                    // system menu (GetSystemMenu), borrowed, never destroyed here
    platform::UniqueAccelerators accel;  // MainAccel
    // DGROUP:0x90fe, deleted at the teardown's step 9; child controls get it with WM_SETFONT.
    platform::UniqueFont font;
    // GROUP_ICON GAME of INSPACE.EXE: the icon of the window classes, which borrow it (main.cpp
    // register_classes, the HUD's IS_ICON and IS_WATCH), so it is destroyed only after the
    // message loop (the end of run()).
    platform::UniqueIcon icon;

    std::unique_ptr<assets::AssetStore> store;
    std::unique_ptr<settings::IniFile> ini;
    std::filesystem::path asset_dir;   // the game directory (ADR 0002)
    std::filesystem::path ini_path;    // the resolved INSPACE.INI (ADR 0004 decision 2)
    std::filesystem::path local_path;  // DGROUP:0x9078, INI LocalPath (ADR 0004 decision 5)
    // The renderer (ADR 0006, ADR 0007): the surface is DGROUP:0x13dc's drawing target, the
    // palette handle DGROUP:0x920e (src/gfx/gfx.h).
    std::unique_ptr<gfx::Gfx> gfx;
    int scale_key = 0;  // [Port] Scale (ADR 0006 decision 3)
    shell::WindowKeys keys;  // Full DGROUP:0x20, Show DGROUP:0x1d20, Menu DGROUP:0x90f6, ...
    shell::GameState game;
    shell::FrameScheduler scheduler;
    shell::PlayArea area;  // DGROUP:0x90ea, 0x10, 0x90ec, 0x8e5a, in logical pixels
    shell::Clip clip;      // DGROUP:0x1d30 and the clip region DGROUP:0x12, logical pixels
    // INSPACE's one generator (DGROUP:0x144c); the World's logic draws from it as well (world/world.h
    // world_rng). ISPACE.DLL's own copy (ISPACE.DLL DGROUP:0xb8c) is a separate Rng where its code is
    // ported [DESIGN].
    shell::Rng rng;

    int screen_cx = 0, screen_cy = 0;  // SM_CXSCREEN, SM_CYSCREEN
    int depth = 0;                     // DGROUP:0x90ee: max(BITSPIXEL, PLANES)
    // DGROUP:0x920c, 0x11aa, 0x922a, 0x922c and 0x9224 with the decoded name: what the last
    // edition check seg10:0x885e left (run_edition_check).
    shell::Edition edition;
    // --trial-day, or the script's `set trial-day`: the day of the trial that the check takes for the
    // date's (ADR 0008 decision 5). Unset in a run without the switch.
    std::optional<int> trial_day;

    std::optional<shell::Rect> shown_rect;  // the main window's, when it had a size other than an icon's last
    bool one_shot = false;       // DGROUP:0x1c: the first WM_TIMER is the one-shot
    bool timer_seen = false;     // DGROUP:0x1e: set by the one-shot
    bool idle_allowed = false;   // DGROUP:0x8f66: set by the 0x9d0 handler
    bool running = false;        // DGROUP:0x8f68: not paused
    bool calibrated = false;     // DGROUP:0x1212: the Calibrate measurement is over
    Tick calibrate_start = 0;    // DGROUP:0x120e
    bool calibrate_started = false;
    bool frame_running = false;  // DGROUP:0x968c
    bool torn_down = false;      // DGROUP:0x49e
    bool focus_own = false;      // DGROUP:0x8e5c: which focus-watch command ran last
    shell::RepaintFlag repaint_flag;  // DGROUP:0x8f64
    bool relayout = false;       // DGROUP:0x1038: the next wave pass runs seg2:0xba4 (relayout_if_due)
    Tick start_tick = 0;         // DGROUP:0x1d3c
    POINT start_cursor{};        // DGROUP:0x1d48

    // The slots behind the functions of the same names (below).
    WatchToggle icon_watch, smart_watch;
    std::function<void()> children_invalidated;

    // The program's parts, made by make_parts() and alive to the program's end; from then on none
    // is empty, reset or replaced. Declared last, so that they go before the clock, the store and
    // the renderer they refer to, in the reverse of this order.
    std::unique_ptr<audio::SoundSystem> sound;  // the effects and the music
    std::unique_ptr<nav::NavWindow> nav;        // the Navigation window
    std::unique_ptr<nav::EnterParts> nav_parts;  // its boxes, Enter and the demo pilot: refers to *nav
    std::unique_ptr<dialogs::Program> dialogs;  // the game start's session, what the dialogs keep
    std::unique_ptr<IntroPart> intro;
    std::unique_ptr<world::WorldModule> world_module;  // the World and the wave set-up's hooks
    std::unique_ptr<hud::HudModule> hud_module;        // the HUD, the wave's drawing side, the visit
    std::unique_ptr<briefing::Program> briefing;       // states 2, 3 and 5: refers to the World
    std::unique_ptr<desk::Program> desk;               // the desk scene of state 0
    std::unique_ptr<hall::Program> hall;               // state 8: refers to the World
};

extern App g;

// The 32-bit millisecond tick (ADR 0001 decision 5), from the monotonic high-resolution clock,
// counted from start-up. The original's GetCurrentTime counts from boot and its deadlines
// compare unsigned (seg7:0x3f5), so a deadline armed shortly before the 32-bit wrap fires at
// once. Counting from start-up keeps the compares faithful and moves that wrap to 49.7 days of
// process uptime [DESIGN]. It reads g.doors.clock.
Tick now_tick();

// cp1252 game text to UTF-16 at the Win32 call (ADR 0003).
using platform::widen;
// An ENG_LANG string as UTF-16; empty when the store has none.
std::wstring lang_string(std::uint16_t id);

// The port's log (UTF-8, ADR 0003 decision 5): standard error and OutputDebugString.
void log(const std::string& utf8);
// "unimplemented: <what> (<address>)": an action the shell reaches that a later stage ports.
void log_todo(const std::string& what, const char* address);

// A diagnostic line with the main window's class, styles, rectangles and caption [DESIGN].
void log_window(const char* when);

LRESULT CALLBACK main_wndproc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
// Does the work of a window procedure. No exception may unwind through user32's frames: this catches
// everything, logs it, ends a debug run by it and leaves the message to DefWindowProc [DESIGN].
LRESULT guarded_proc(WNDPROC work, HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

// The client size and the screen size in logical pixels: physical / the scale factor
// (ADR 0006 decision 2).
int logical(int physical);
// A mouse position from lParam in logical pixels, for the HUD hotspot tests (ADR 0006
// Consequences).
POINT logical_point(LPARAM lparam);
// Converts and shows the surface when it or the palette changed (the frame path).
void present_frame();
// The same, then the sleep until `due`: the time of a wait of the original passes with the surface
// shown and no message dispatched [DESIGN].
void present_until(Tick due);
// Ctrl was down when the message in hand was sent.
bool ctrl_held();

// The idle step seg2:0x1c08 (timing.md "Message loop and idle step"). Returns false when it
// ran a pass that ended early (pass() false: suspended, a deadline, routed input), so that the
// message loop does not spin on a frame the pass keeps from running.
bool idle_step();
// The idle step of an empty queue; returns how long the loop then rests, 0 for not at all.
std::uint32_t idle_wait();
// Hands a message on as the loop does: to the accelerators, to the Navigation window's dialog keys, to
// its window.
void dispatch(MSG& m);
// GetActiveWindow, and GetForegroundWindow, which stands for Win16's GetActiveWindow [DESIGN]; a debug
// run's come from its script (wndproc.cpp).
HWND active_window();
HWND foreground_window();

// ---- WM_PAINT, whose work is part of the game: it seeds and draws from the generator. A player's
// windows paint when the system says so. A debug run's paint when the program does, through these, so
// that the run does not hang on what a display uncovers (platform/asked_paints_win32.h).
//
// The window paints its whole client again (InvalidateRect without an erase).
void ask_paint(HWND window);
// A child of the main window has come, moved or gone, and the main window paints under it: the system
// sees to it in a player's run.
void child_moved();
// Every procedure of a window that paints calls it first, with each message: a window that is shown or
// takes another size paints its whole client, as the system has it.
void paint_follows(HWND window, UINT msg, WPARAM wparam, LPARAM lparam);
// Whether the WM_PAINT in hand is to do its work, which begins now; else it shows the picture again.
bool begins_paint(HWND window);
// An exception that was caught and logged is the end of a debug run, which would else go on without a
// part of the program and end well. A player's run goes on.
void caught_exception(const std::string& what);
// The same with its line of the log: for a catch behind which the program goes on.
void log_caught(const std::string& what);
// The same for a place that every frame or every message can reach: the line is written once for each text.
void log_caught_once(const std::string& what);

// What the play mode turns (play_mode.cpp).
// seg2:0x16a2: the menu bar of the mode, MENU 102 with the Strategy popup while DGROUP:0x9134 is not
// 0, else MENU 101, attached while INI Menu is set [BYTES seg2:0x16a2-0x170c].
void reload_menu();
// The part of `area` that shows the world in the wave, by the World's view shift DGROUP:0x9150 (world/view.h
// view_span, view_margin), as the clip rectangle wants it (shell::clip_rect) [DESIGN ADR 0006 decision 6].
shell::Box wave_view(const shell::PlayArea& area);
// The play area DGROUP:0x90ea, 0x10, 0x90ec, 0x8e5a and the clip rectangle DGROUP:0x1d30, 0x12 in
// force, with the copies the sound and the World keep of them.
void use_play_area(const shell::PlayArea& area, const shell::Clip& clip);
// seg2:0xba4: the screen of the wave laid out again for the client's size, INI Border and the play
// mode; the black rectangles; and WM_PAINT for the rest [BYTES seg2:0xba4-0xca3].
void relayout();
// seg7:0x793: the wave pass's call of it while DGROUP:0x1038 is set, before the shift step
// seg7:0x7d5 [BYTES seg7:0x793-0x79a].
void relayout_if_due();
// relayout after a change of the Size, where the view has another size now (src/world/frame_host_win32.cpp
// change_size); false: it has not [DESIGN ADR 0006 decision 6].
bool relayout_if_view_changed();
// The state hooks of shell::GameState: state 0 is the intro of src/intro.
void install_state_hooks();
// The program's intro, IntroPart::intro (main.cpp): made by install_state_hooks, null before it and
// once the program's end has released it.
intro::Intro* running_intro();

// The hook points of the parts that live outside src/app. main.cpp calls them right after
// install_state_hooks(), before the main window exists; each installs its own GameState hooks,
// handlers and windows. Their owners: src/dialogs/hooks.cpp, src/help/hooks.cpp and
// src/briefing/hooks.cpp.
void install_dialog_hooks(App& app);
void install_help_hooks(App& app);
void install_briefing_hooks(App& app);
void install_desk_hooks(App& app);  // src/desk/hooks.cpp: the desk scene of phase 6
void install_hall_hooks(App& app);  // src/hall/hooks.cpp: state 8, the Hall of Justice
void install_play_mode_hooks(App& app);  // play_mode.cpp: the F12 key and the menu bar of the mode

// ---- access from outside src/app

// The flags of the last edition check (DGROUP:0x920c and its companions).
const shell::Edition& edition();
// seg10:0x885e(arg): runs the edition check again with the asset directory's INSPACE.EXE
// records, the registration values and the local date, keeps and returns the result. Callers:
// start-up (arg 1), the state-0 entry and title step 0 (through the intro host), and 'R' after
// the Order dialog returns non-zero (arg 0).
const shell::Edition& run_edition_check(int arg);
// The volume label of a drive as the Win16 find-first gives it (shell/shared_rules.h
// label_as_find_first), with that find-first's line in the log; nothing for a drive without one and for
// the tree of a debug run [BYTES seg15:0x656b-0x6628].
std::optional<std::string> drive_label(char letter);
// PostMessage to the main window (the private kMsg* messages of WndProc). False when there is
// no main window or the post fails.
bool post(UINT msg, WPARAM wparam = 0, LPARAM lparam = 0);
// A state request: DGROUP:0x968e = state, DGROUP:0x13de = 1 (shell::GameState::request).
void request_state(int state);
// seg16:0x68d6(hwnd, id1, id2): string id1, then string id2 appended unless id2 = -1, in
// MessageBox(hwnd, text, DGROUP:0x9690 "Inner Space", 0x30 = MB_ICONEXCLAMATION) [BYTES
// seg16:0x68e4-0x691b]. The wave's death path passes (DGROUP:0x16, 2328, 2329), the main
// window [BYTES seg7:0x6c8-0x6d2]. While the box is up, WM_TIMER's focus test finds the box
// active and pauses: the caption reads "Inner Space - PAUSED.." (string 2044), and the first
// timer after OK resumes [BYTES seg2:0x1327 seg2:0x1341] [ORACLE core-0001]. Returns the
// MessageBox result.
int message_box_ids(HWND owner, int id1, int id2);

// The slots of App that the windows' owners fill (WatchToggle above).
WatchToggle& icon_watch();   // IS_ICON, the icon column (world.md "Icon column")
WatchToggle& smart_watch();  // IS_SMART, the All Ships watch (shell.md "Watch windows")
// The surface-drawn child windows' WM_PAINT after the main window's emulated palette message
// erased the client (ADR 0007 decision 5): the HUD fills it to mark its IS_INFO panels due.
std::function<void()>& children_invalidated();

}  // namespace is::app
