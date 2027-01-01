// The main window procedure seg2:0x224 (docs/re/globals.md "WndProc") and the handlers it
// calls: WM_CREATE seg6:0x18e0, WM_DESTROY and the teardown seg6:0x19bc, WM_SIZE seg2:0xa74,
// WM_MOVE seg2:0x11c0, WM_TIMER seg2:0x11f8, WM_SYSCOMMAND seg2:0xd78, WM_COMMAND seg2:0x13b2
// and the double click seg2:0x1046 (shell.md "Start-up", "Exit", "Window geometry").
// WM_QUERYNEWPALETTE and WM_PALETTECHANGED go to DefWindowProc: the port has no hardware palette
// and emulates the first message's effect at every activation instead (ADR 0007 decision 5,
// palette_message below). Drawing goes to the surface of src/gfx and WM_PAINT presents it.
#include <windows.h>
#include <mmsystem.h>

#include <cstdio>
#include <cwchar>
#include <exception>
#include <string>

#include "app/app.h"
#include "app/debug_run.h"
#include "audio/audio.h"
#include "app/sound.h"
#include "base/dialog_door.h"
#include "base/guard.h"
#include "base/input_state.h"
#include "dialogs/hooks.h"
#include "formats/bytes.h"
#include "gfx/gfx_win32.h"
#include "help/help_win32.h"
#include "hud/program_win32.h"  // the HUD scrollbar (the HUD)
#include "hud/watch.h"          // the Ship Watch window
#include "intro/intro.h"
#include "nav/nav_win32.h"
#include "shell/command_table.h"
#include "shell/input_gate.h"
#include "shell/repaint_flag.h"
#include "shell/rng.h"
#include "world/flight_hooks.h"  // the wave's key latch (flight)
#include "world/hooks.h"
#include "world/visit.h"  // the visit's click

namespace is::app {

namespace {

using shell::Rect;

Rect window_rect(HWND hwnd) {
    RECT r{};
    GetWindowRect(hwnd, &r);
    return {r.left, r.top, r.right, r.bottom};
}

void set_caption(std::uint16_t id) {
    const std::wstring s = lang_string(id);
    SetWindowTextW(g.main, s.c_str());
}

}  // namespace

int message_box_ids(HWND owner, int id1, int id2) {
    std::wstring text = lang_string(static_cast<std::uint16_t>(id1));  // seg9:0x955c
    if (id2 != -1) text += lang_string(static_cast<std::uint16_t>(id2));  // seg9:0x9580
    log("seg16:0x68d6: MessageBox " + std::to_string(id1) + " " + std::to_string(id2));
    // DGROUP:0x9690 is the program's name, "Inner Space" (the caption the oracle shows) [ORACLE
    // core-0001].
    return g.doors.dialogs->box({"string-box", owner, text, L"Inner Space", MB_ICONEXCLAMATION | MB_OK});
}

namespace {

// seg2:0x9c4: pause [BYTES seg2:0x9d1-0x9f9]. DGROUP:0x592 (the frames-per-second hold of the
// adaptive thresholds) has no port equivalent (ADR 0001 decision 7).
void pause_game() {
    g.running = false;  // DGROUP:0x8f68 = 0
    set_caption(2044);  // "Inner Space - PAUSED.."
}

// seg2:0xa06: resume [BYTES seg2:0xa1a-0xa66].
void resume_game() {
    g.doors.input->lift_modifiers();
    // The wave's key latch stands for GetAsyncKeyState: a key released while a dialog had the
    // keyboard (the Alt of Alt+S or Alt+X) is released in the latch too
    // [DESIGN ADR 0013 decision 6].
    world::release_unheld_keys();
    set_caption(2337);  // "Inner Space"
    g.running = true;   // DGROUP:0x8f68 = 1
}

// seg2:0xfc4: to full screen [BYTES seg2:0xfd1-0x1039].
void go_full_screen() {
    g.keys.full = 1;
    const LONG style = GetWindowLongW(g.main, GWL_STYLE);
    SetWindowLongW(g.main, GWL_STYLE, static_cast<LONG>(static_cast<DWORD>(style) & shell::kFullScreenMask));
    // Win32 caches the frame of a window; SWP_FRAMECHANGED applies the new style before the
    // move [DESIGN].
    SetWindowPos(g.main, nullptr, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    MoveWindow(g.main, 0, 0, g.screen_cx, g.screen_cy, TRUE);
    if (shell::read_on_top(*g.ini))  // seg6:0x1290 reads OnTop afresh [BYTES seg2:0x101d]
        SetWindowPos(g.main, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
}

void add_windowed_bits() {
    const LONG style = GetWindowLongW(g.main, GWL_STYLE);
    SetWindowLongW(g.main, GWL_STYLE,
                   static_cast<LONG>(static_cast<DWORD>(style) | shell::kWindowedBits));
    SetWindowPos(g.main, nullptr, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

// The paint routine seg2:0x970 [BYTES seg2:0x97a-0x9b7]: when DGROUP:0x8f64 says so
// (shell/repaint_flag.h), seg11:0xafe, the HUD layout (M3) and the state's repaint. A state that does
// not draw yet (no repaint hook) shows a black play area, PatBlt BLACKNESS on the surface [DESIGN];
// then the surface is presented. False when the paint is left out.
bool paint_routine() {
    const int s = g.game.state();
    const intro::Intro* const in = running_intro();
    if (!g.repaint_flag.paint(s, in ? in->phase() : 0)) return false;
    // seg11:0xafe (seg2:0x9b0). TODO M3: it also lays out the HUD children (shell::hud_layout).
    // Its first act in every state is srand(GetCurrentTime()) [BYTES seg11:0xb22-0xb28]: states 1
    // and 7 reach it in the HUD's repaint (src/hud/hud.cpp Hud::repaint, state 1's repaint hook),
    // the others here. A normal next wave draws from this seed: the Navigation window's close
    // repaints the main window in state 2, whose posted 0x978 reseeds before the debriefing
    // deadline DGROUP:0x1e70 runs the briefing entry (rng.md "Seeds") [BYTES seg2:0x7ca-0x7dc
    // seg2:0x7a5 seg2:0x9b0 seg7:0x38f] [ORACLE hazards-0002]. The low word of the port's tick
    // (ADR 0001 decision 5) [DESIGN].
    if (s != shell::kWave && s != shell::kHelp)
        g.rng.srand(static_cast<std::uint16_t>(now_tick() & 0xffff));
    if (s >= 0 && s < shell::kStateCount && !g.game.hooks().repaint[s] && !g.gfx->surface().empty())
        PatBlt(gfx::surface_dc(*g.gfx), 0, 0, g.area.w, g.area.h, BLACKNESS);
    g.game.repaint();
    gfx::present(*g.gfx, g.main, true);
    return true;
}

void write_back_ini();

// seg6:0x19bc: the teardown, once [BYTES seg6:0x19c9-0x1a5a].
void teardown() {
    if (g.torn_down) return;  // DGROUP:0x49e
    g.torn_down = true;
    g.nav->close();  // 1: the Navigation window and its keys (seg6:0x2ebc)
    g.game.teardown();  // 2: the current state (seg2:0x1d58)
    // 3: seg10:0x22e(1) -> seg10:0x136, whose first act is the music wrapper seg10:0x7480(-1, 1)
    // (the MCI_PAUSE the oracle shows at game end), then ISPACE ordinal 7 command 1 [BYTES
    // seg6:0x19e4 seg10:0x252 seg10:0x148 seg10:0x22e].
    g.sound->music(-1, 1);
    log("music seg10:0x7480(-1, 1) at exit (seg10:0x148)");
    g.sound->shutdown();
    // 4: the clip region (the port keeps a rectangle).
    if (g.main) SetMenu(g.main, nullptr);  // 5: out of the window, then DestroyMenu
    g.menu.reset();
    // 6: GDI and memory release (seg10:0x330): the images are released by their owners and the
    // surface with the renderer at the end of WinMain.
    write_back_ini();  // 7
    KillTimer(g.main, kTimerId);  // 8
    g.font.reset();               // 9: the font DGROUP:0x90fe deleted
    g.nav->attach(g.main, nullptr);  // the Navigation window's borrowed copy of the font goes too
    g.gfx->palette_delete();  // 10: seg10:0x6e26, ordinal 4 command 2 [BYTES seg6:0x1a53]
    // 11: the DLLs (none).
}

// Step 7 of the teardown: the INI write-back seg6:0x33e, bracketed by the wait cursor [BYTES
// seg6:0x34b seg6:0x6a7].
void write_back_ini() {
    SetCursor(LoadCursorW(nullptr, IDC_WAIT));  // shared system cursors, never destroyed
    try {
        // The watch windows' rectangles and dirty flags DGROUP:0x8fea / 0x8ff0.
        const hud::WatchKeys wk = hud::take_watch_keys();
        g.keys.watch_dirty = wk.watch_dirty;
        g.keys.watch_left = wk.watch_left;
        g.keys.watch_top = wk.watch_top;
        g.keys.watch_right = wk.watch_right;
        g.keys.sm_dirty = wk.sm_dirty;
        g.keys.sm_left = wk.sm_left;
        g.keys.sm_top = wk.sm_top;
        shell::write_window_keys(*g.ini, g.keys);
        g.ini->save();
        log("INI written back");
    } catch (const std::exception& x) {
        log_caught(std::string("INI write-back: ") + x.what());
    }
    SetCursor(LoadCursorW(nullptr, IDC_ARROW));
}

// True while a box, dialog, picker or menu of the port runs its own message loop: the routine
// that opened it is on the stack below, and so may be the objects the teardown would destroy
// (the music backend inside its Midi Mapper question, a dialog's state).
bool modal_loop_running() { return g.doors.dialogs != nullptr && g.doors.dialogs->modal_open(); }

// WM_CLOSE. The original has no case for it: DefWindowProc destroys the window and the teardown
// runs [BYTES seg2:0x297 seg2:0x29f seg2:0x2a4 seg2:0x2b5 seg2:0x2bc seg2:0x445] (docs/re/shell.md).
// While a modal loop of the port runs, a close sent from outside is refused instead: the teardown
// would end objects whose calls are still running below that loop. The window closes when asked
// again after the box is answered [DESIGN ADR 0016 decision 4]. True when the close is refused.
bool close_refused() {
    if (!modal_loop_running()) return false;
    base::guard_todo_site("a close of the main window while a modal box is open is refused", "seg2:0x297");
    return true;
}

// WM_ENDSESSION with wParam != 0 [BYTES seg2:0x823]: the session ends with the process. Under a
// modal loop only the INI is written back: the rest of the teardown would end objects still in use
// below the loop [DESIGN ADR 0016 decision 4].
void end_session() {
    if (!modal_loop_running()) {
        teardown();
        return;
    }
    if (!g.torn_down) write_back_ini();
}

// seg2:0xd78 SC_CLOSE: the exit sequence of shell.md "Exit" (src/dialogs/hooks.cpp).
void exit_sequence() { dialogs::exit_sequence(); }

// seg2:0xd78: WM_SYSCOMMAND. Returns true when DefWindowProc also runs.
bool sys_command(WPARAM wparam) {
    const shell::SysEntry e = shell::sys_command(static_cast<std::uint32_t>(wparam));
    switch (e.action) {
    case shell::SysAction::kToggleMenu: {  // seg2:0xf4d
        HMENU sys = GetSystemMenu(g.main, FALSE);  // the window's own, borrowed
        g.keys.menu = g.keys.menu ? 0 : 1;
        SetMenu(g.main, g.keys.menu ? g.menu.get() : nullptr);
        CheckMenuItem(sys, shell::kScMainMenus, g.keys.menu ? MF_CHECKED : MF_UNCHECKED);
        DrawMenuBar(g.main);
        break;
    }
    case shell::SysAction::kGameOptions:  // seg2:0xfa7
        PostMessageW(g.main, WM_COMMAND, shell::kScGameOptions, 0);
        break;
    case shell::SysAction::kPause: pause_game(); break;  // seg2:0xe70
    case shell::SysAction::kFullScreen:                   // seg2:0xe7a
        if (g.timer_seen) go_full_screen();
        break;
    case shell::SysAction::kRestore: {  // seg2:0xe87
        g.running = true;               // DGROUP:0x8f68 = 1 [BYTES seg2:0xea6]
        MoveWindow(g.main, g.keys.show.left, g.keys.show.top, g.keys.show.width(),
                   g.keys.show.height(), TRUE);
        if (!g.sys_menu) {  // the first time: "&Main Menus" [BYTES seg2:0xeaf-0xf10]
            g.sys_menu = GetSystemMenu(g.main, FALSE);
            AppendMenuW(g.sys_menu, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(g.sys_menu, MF_STRING, shell::kScMainMenus, lang_string(2184).c_str());
            if (g.keys.menu) CheckMenuItem(g.sys_menu, shell::kScMainMenus, MF_CHECKED);
            DrawMenuBar(g.main);
        }
        if (g.keys.full) go_full_screen();       // seg2:0xf1d
        if (g.idle_allowed) set_caption(2337);   // seg2:0xf20-0xf45
        break;
    }
    case shell::SysAction::kClose: exit_sequence(); break;
    case shell::SysAction::kDefault: break;
    }
    return e.def_window_proc;
}

// seg2:0x13b2: WM_COMMAND.
void command(WORD id) {
    const shell::Action a = shell::command_action(id);
    switch (a.kind) {
    case shell::ActionKind::kNone: return;
    case shell::ActionKind::kPost:
        PostMessageW(g.main, a.msg, a.wparam, 0);
        return;
    case shell::ActionKind::kCall: break;
    }
    char what[80] = {};
    switch (a.call) {
    case shell::Call::kOptions: dialogs::options_command(); return;  // seg10:0x7f18
    case shell::Call::kSave: {
        const int arg = shell::save_argument(g.game.state());
        if (arg < 0) return;
        dialogs::save_step(arg);  // seg10:0x8568(arg), src/dialogs/hooks.cpp
        return;
    }
    case shell::Call::kHelpTopic:
        std::snprintf(what, sizeof what, "Online Help topic %d", a.arg);
        log_todo(what, "seg2:0x88e");
        return;
    case shell::Call::kF1:
        // DGROUP:0xa7c, the targeting display, comes with the HUD (M3); without it F1 calls
        // seg2:0x190a(0, 0).
        help::open_manual(0);
        return;
    case shell::Call::kHelpFile:
        help::open_manual(static_cast<std::uint32_t>(a.arg));  // seg2:0x190a(arg, 0)
        return;
    case shell::Call::kBossKey:  // seg2:0x1486
        if (g.keys.full) add_windowed_bits();
        PostMessageW(g.main, WM_SYSCOMMAND, SC_MINIMIZE, 0);  // seg2:0x14b5
        return;
    }
}

// seg2:0x1046: the double click toggles the mode once DGROUP:0x1e is set.
void double_click(LPARAM lparam) {
    // TODO M3: the three HUD hotspots come first [BYTES seg2:0x1046-0x114f], tested with the
    // position in logical pixels (ADR 0006 Consequences).
    const POINT at = logical_point(lparam);
    (void)at;
    if (!g.timer_seen) return;  // seg2:0x1152
    if (g.keys.full) {
        add_windowed_bits();  // seg2:0x1177
        SetWindowPos(g.main, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
        PostMessageW(g.main, WM_SYSCOMMAND, SC_RESTORE, 0);  // seg2:0x11a7
        g.keys.full = 0;                                       // seg2:0x11ac
    } else {
        go_full_screen();  // seg2:0x11b5
    }
}

// seg2:0x11f8: WM_TIMER.
void timer() {
    if (g.one_shot) {  // seg2:0x1205-0x1241
        g.one_shot = false;
        g.keys.show_dirty = false;
        // DGROUP:0x8f6e has no writer, so 0x8e2 is never posted here [BYTES seg2:0x1214].
        PostMessageW(g.main, kMsgShow, 0, 0);
        g.timer_seen = true;
        log_window("at the first WM_TIMER");
        return;
    }
    // The cursor nudge (DGROUP:0x1d44) is left to the window ADR (ADR 0001 decision 10).
    if (!g.idle_allowed) return;  // seg2:0x12b6
    // Win16's GetActiveWindow is system-wide; Win32's foreground window is its counterpart
    // [DESIGN].
    HWND active = foreground_window();
    DWORD pid = 0;
    if (active) GetWindowThreadProcessId(active, &pid);
    const bool own_task = active && pid == GetCurrentProcessId();
    if (!own_task) {
        if (g.focus_own) {  // seg2:0x12e7: seg10:0x8686, ISPACE ordinal 7 command 3
            g.focus_own = false;
            g.sound->focus(false);  // ISPACE 7:3
            log("focus lost: ISPACE 7:3 (seg10:0x8686)");
        }
    } else if (!g.focus_own && !IsIconic(g.main)) {  // seg2:0x1302: 7:4
        g.focus_own = true;
        g.sound->focus(true);  // ISPACE 7:4
        log("focus back: ISPACE 7:4 (seg10:0x86a8)");
    }
    // DGROUP:0x934c and the Navigation window DGROUP:0xd1e also count as the game's own.
    if (active != g.main && active != g.nav->window()) {
        if (g.running) pause_game();  // seg2:0x1327
    } else if (!g.running && !IsIconic(g.main)) {
        resume_game();  // seg2:0x1341
    }
}

// The input path of globals.md "Input path".
void input(UINT msg, WPARAM wparam, LPARAM lparam) {
    // The wave's key latch sees every key-down and key-up, Alt's included, before any gate:
    // GetAsyncKeyState reads the keyboard, not the game's input path [DESIGN ADR 0013 decision 6]
    // (src/world/flight_hooks.cpp).
    if (msg == WM_KEYDOWN || msg == WM_KEYUP || msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP)
        world::feed_key(msg, wparam, lparam);
    // The latch only; DefWindowProc follows. seg2's WndProc has no case for WM_SYSKEYDOWN,
    // WM_SYSKEYUP, WM_CHAR or WM_SYSCHAR: they reach DefWindowProc [BYTES seg2:0x2d4 seg2:0x38a
    // seg2:0x445]. Alt+I, Alt+R and Alt+plus/minus come through the message loop instead:
    // TranslateAccelerator with MainAccel while the main window is active (main.cpp) turns them
    // into WM_COMMAND 491, 471, 401 and 411 [BYTES seg2:0x191 seg2:0x1a5 ENG_LANG.DLL ACCELERATOR
    // MAINACCEL], whose handler seg2:0x13b2 posts 0x99b with 'I', 'R', VK_ADD or VK_SUBTRACT
    // (src/shell/command_table.cpp) [BYTES seg2:0x646 seg2:0x13c5 seg2:0x13fb seg2:0x13da
    // seg2:0x13e5]; 0x99b then takes WM_KEYDOWN's path below into seg11:0x6aa8 and seg11:0x6b64
    // [BYTES seg2:0x345 seg2:0x70e].
    if (msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP) return;
    // DEMO mode (DGROUP:0x90f8 and DGROUP:0x8e5e) quits on input after 4000 ms, before the gate; the
    // port has no DEMO command line [OPEN] (M3, shell.md "DEMO and PLAY").
    if (!shell::input_passes({g.calibrated, g.running, dialogs::session().input_held_until, g.game.now()})) return;
    const shell::Input in{msg, static_cast<std::uint32_t>(wparam), static_cast<std::int32_t>(lparam)};
    if (!g.frame_running) {  // seg2:0x783-0x79d: store it and call GameFrame
        g.game.post_input(in);
        idle_step();
    }
    // During a frame the router runs at once [BYTES seg2:0x77b]; the port's frames do not
    // dispatch messages, so this cannot happen yet.
}

// WM_RBUTTONDOWN seg2:0x134c: POPUPMENU's popup at the click.
void popup_menu(LPARAM lparam) {
    try {
        const auto t = g.store->menu_template("POPUPMENU");
        const platform::UniqueMenu m(LoadMenuIndirectW(reinterpret_cast<const MENUTEMPLATEW*>(t.data())));
        if (!m) return;
        POINT p{static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam))};
        ClientToScreen(g.main, &p);
        // The submenu is the menu's own (GetSubMenu lends it): destroyed with the menu.
        g.doors.dialogs->popup({"popup-menu", g.main, GetSubMenu(m.get(), 0), p.x, p.y});
    } catch (const std::exception& x) {
        log_caught(std::string("POPUPMENU: ") + x.what());
    }
}

// WM_CREATE seg6:0x18e0. Returns false when the window timer failed.
bool create(HWND hwnd) {
    g.main = hwnd;  // DGROUP:0x16 [BYTES seg2:0x390]
    // The surface at the client's logical size, black.
    RECT rc{};
    GetClientRect(hwnd, &rc);
    g.gfx->set_client_size(rc.right, rc.bottom, g.scale_key);
    g.gfx->blacken();
    // seg6:0x190c: the palette (seg10:0x6e00) and scheme -1000, all white, in mode 2
    // (seg10:0x6e76) [BYTES seg6:0x18eb seg6:0x18fa seg6:0x1925 seg6:0x1941].
    g.gfx->palette_create();
    g.gfx->palette_scheme(-1000, 2);
    g.font.reset(CreateFontW(14, 0, 0, 0, 0, 0, 0, 0, ANSI_CHARSET, 0, 0, PROOF_QUALITY,
                             VARIABLE_PITCH | FF_SWISS, L"Arial"));  // seg6:0x1934
    // LoadBitmap "ALPHABET" belongs to the palette manager's command 0 (src/gfx/gfx.cpp).
    // seg6:0x2ca's class icon is main.cpp's load_game_icon; its INI Aux, QuickIntro and Rate
    // reads are left to their readers (the briefing and dialog hooks read QuickIntro) [OPEN]
    // (M3).
    // A debug run's loop sends the timer's messages itself, at ticks of its clock.
    if (!g.debug_run && !SetTimer(hwnd, kTimerId, kTimerMs, nullptr)) {  // seg6:0x9f8 [BYTES seg6:0xa0f]
        // Caption DGROUP:0x9690 "Inner Space", flags 0x30 [BYTES seg6:0xa29-0xa2f].
        g.doors.dialogs->box({"no-timer", hwnd, lang_string(2116), widen("Inner Space"), MB_ICONEXCLAMATION});
        PostMessageW(hwnd, WM_DESTROY, 0, 0);
        return false;
    }
    g.game.set(shell::kIntro);  // seg6:0x18f0
    g.torn_down = false;        // DGROUP:0x49e = 0
    PostMessageW(hwnd, kMsgCreated, 0, 0);  // seg6:0x1900
    return true;
}

// seg2:0x4f0 and seg2:0x513: a window that exists is destroyed and its INI key cleared, else the
// key is set and the window created (the creator applies its own conditions, world.md "Icon
// column") [BYTES seg2:0x4f0 seg2:0x4f7 seg2:0x4fd seg2:0x505 seg2:0x50b seg2:0x513 seg2:0x51a
// seg2:0x520 seg2:0x528 seg2:0x52e].
void toggle_watch(WatchToggle& w, int& key, const char* what, const char* create_at,
                  const char* destroy_at) {
    if (w.exists && w.exists()) {
        key = 0;
        if (w.destroy)
            w.destroy();
        else
            log_todo(std::string(what) + " destroy", destroy_at);
    } else {
        key = 1;
        if (w.create)
            w.create();
        else
            log_todo(std::string(what) + " create", create_at);
    }
}

}  // namespace

HWND active_window() { return g.debug_run ? g.debug_run->active_window() : GetActiveWindow(); }
HWND foreground_window() { return g.debug_run ? g.debug_run->foreground_window() : GetForegroundWindow(); }

void ask_paint(HWND window) {
    InvalidateRect(window, nullptr, FALSE);
    if (g.debug_run) g.debug_run->paints().ask(window);
}

namespace {

class MainPaintAfterClose final : public shell::PaintAfterClose {
public:
    void post_repaint() override { PostMessageW(g.main, kMsgPaint, 0, 0); }
    bool repaint() override { return paint_routine(); }
    void present() override { gfx::present(*g.gfx, g.main, true); }
    void validate() override {
        ValidateRect(g.main, nullptr);
        if (g.debug_run) g.debug_run->paints().begin(g.main);
    }
};

}  // namespace

// The port has no palette and gets no WM_QUERYNEWPALETTE (ADR 0007 decision 5), so it does the paint's work
// itself (shell/repaint_flag.h paint_after_close); it does not erase the client first [DESIGN ADR 0013
// decision 3]. In a wave the repaint seeds rand() there and then.
void modal_closed(const void* owner) {
    if (g.main == nullptr) return;
    shell::WindowAtClose w;
    w.owner = owner == g.main;
    w.running = g.timer_seen && !g.torn_down;
    w.shown = IsWindowVisible(g.main) && !IsIconic(g.main);
    w.state = g.game.state();
    MainPaintAfterClose paint;
    shell::paint_after_close(w, paint);
}

void child_moved() {
    if (g.debug_run) g.debug_run->paints().ask(g.main);
}

void paint_follows(HWND window, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (g.debug_run) g.debug_run->paints().follow(window, msg, wparam, lparam);
}

bool begins_paint(HWND window) {
    if (!g.debug_run) return true;
    if (!g.debug_run->paints().painting(window)) return false;
    g.debug_run->paints().begin(window);
    return true;
}

void caught_exception(const std::string& what) {
    if (g.debug_run) g.debug_run->stop(debug::Outcome::kFatal, what);
}

void log_caught(const std::string& what) {
    log(what);
    caught_exception(what);
}

void log_caught_once(const std::string& what) {
    static base::LogOncePerText once;
    if (once.first(what)) log(what);
    caught_exception(what);
}

WatchToggle& icon_watch() { return g.icon_watch; }
WatchToggle& smart_watch() { return g.smart_watch; }
std::function<void()>& children_invalidated() { return g.children_invalidated; }

// A diagnostic line for the headless checks: class, styles, rectangles, caption and the
// topmost flag of the main window [DESIGN].
void log_window(const char* when) {
    wchar_t cls[64] = L"";
    GetClassNameW(g.main, cls, 64);
    wchar_t title[128] = L"";
    GetWindowTextW(g.main, title, 128);
    const Rect r = window_rect(g.main);
    RECT c{};
    GetClientRect(g.main, &c);
    const auto style = static_cast<unsigned long>(GetWindowLongW(g.main, GWL_STYLE));
    const auto ex = static_cast<unsigned long>(GetWindowLongW(g.main, GWL_EXSTYLE));
    const std::u16string cls16(cls, cls + wcslen(cls)), title16(title, title + wcslen(title));
    char buf[512] = {};
    std::snprintf(buf, sizeof buf,
                  "window %s: class \"%s\" title \"%s\" style 0x%08lx exstyle 0x%08lx "
                  "rect %d,%d,%d,%d client %ldx%ld menu %s state %d scale %d logical %dx%d",
                  when, fmt::utf8_from_utf16(cls16).c_str(), fmt::utf8_from_utf16(title16).c_str(),
                  style, ex, r.left, r.top, r.right, r.bottom, c.right, c.bottom,
                  GetMenu(g.main) ? "yes" : "no", g.game.state(), g.gfx ? g.gfx->factor() : 0,
                  g.gfx ? g.gfx->logical_width() : 0, g.gfx ? g.gfx->logical_height() : 0);
    log(buf);
}

namespace {

// WM_SIZE seg2:0xa74.
void window_sized(HWND hwnd, LPARAM lparam) {
    if (IsIconic(hwnd)) return;
    if (g.debug_run) g.debug_run->client_sized(LOWORD(lparam), HIWORD(lparam));
    const Rect r = window_rect(hwnd);
    g.shown_rect = r;
    if (shell::needs_full_screen_move(g.keys.full != 0, r, g.screen_cx, g.screen_cy)) {
        MoveWindow(hwnd, 0, 0, g.screen_cx, g.screen_cy, TRUE);  // seg2:0xaf5
    } else {
        // Logical pixels (ADR 0006): the surface follows the client size, and the play
        // area is the client and the screen divided by the factor.
        g.gfx->set_client_size(LOWORD(lparam), HIWORD(lparam), g.scale_key);
        g.area = shell::play_area_from_size(
            static_cast<std::uint16_t>(logical(LOWORD(lparam))),
            static_cast<std::uint16_t>(logical(HIWORD(lparam))), logical(g.screen_cx),
            logical(g.screen_cy));
    }
    g.area.hud_top = g.area.h - 85;  // seg2:0xb51, on both paths
    // seg2:0xca4 by the mode of the moment: a virus's and a shift's travel move the clip rectangle
    // too [BYTES seg2:0xd1b-0xd22].
    use_play_area(g.area, shell::clip_rect(g.area, g.keys.border != 0, world::computer_flies(world::current().play_mode),
                                           wave_view(g.area)));
    if (g.timer_seen) g.repaint_flag.set();  // seg2:0xb61
    if (!g.keys.full) {                    // seg2:0xb67-0xb7c
        g.keys.show_dirty = true;
        g.keys.show = window_rect(hwnd);
    }
}

void erase_client(const RECT& part);

// WM_PAINT seg2:0x7ac, then DefWindowProc's BeginPaint and EndPaint.
void paint_window(HWND hwnd) {
    const bool asked = g.debug_run && g.debug_run->paints().painting(hwnd);
    RECT rc{};
    GetClientRect(hwnd, &rc);
    // Under Wine, whose SetWindowPos of the scrollbar in the repaint erases what waits for it, a player's
    // run has the erase before the repaint draws too.
    if (asked && g.debug_run->paints().erases(hwnd)) erase_client(rc);
    if (g.timer_seen && (asked || !g.debug_run)) {
        if (shell::paints_at_once(g.game.state()))
            paint_routine();
        else
            PostMessageW(hwnd, kMsgPaint, 0, 0);
    }
    // The port presents the surface into the update region itself [DESIGN]. EndPaint comes
    // with the end of this function.
    const platform::PaintDc paint(hwnd);
    if (asked) g.debug_run->paints().begin(hwnd);
    if (!gfx::present_dc(*g.gfx, paint.get(), rc.right, rc.bottom, true))
        FillRect(paint.get(), &rc, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
}

// WM_ERASEBKGND with the DC of its wParam: the presented surface covers the client area [DESIGN].
// seg2:0x224 leaves WM_ERASEBKGND to DefWindowProc, which fills the client with the class brush
// BLACK_BRUSH, clipped to the update region that the wParam DC's clip box bounds [REF Win32 SDK
// WM_ERASEBKGND]. The erase is kept on the surface, over the logical cover of that box [DESIGN]:
// in state 0, which draws only what changes, before the repaint seg11:0xafe that 0x978 runs; in
// states 1 and 7 after it, as seg2:0x7ac runs seg2:0x970 before DefWindowProc's BeginPaint
// [BYTES seg2:0x7c4 seg2:0x7c7 seg6:0x14a8] (ADR 0013 decisions 1 and 3); the IS_INFO children
// paint again after it (children_invalidated). Other states black the play area in the paint
// routine until they draw. In a debug run the erase comes with the paints that the program asks for
// (paint_window), and a WM_ERASEBKGND of the system's own erases nothing.
void erase_background(HDC dc) {
    RECT clip{};
    if (!g.debug_run && GetClipBox(dc, &clip) != ERROR) erase_client(clip);
}

// The erase of a part of the client.
void erase_client(const RECT& part) {
    const int erase_state = g.game.state();
    const bool wave_states = erase_state == shell::kWave || erase_state == shell::kHelp;
    if ((erase_state != shell::kIntro && !wave_states) || g.gfx->surface().empty()) return;
    const Rect r = shell::logical_cover(Rect{part.left, part.top, part.right, part.bottom}, g.gfx->factor(),
                                        g.gfx->logical_width(), g.gfx->logical_height());
    if (r.width() <= 0 || r.height() <= 0) return;
    PatBlt(gfx::surface_dc(*g.gfx), r.left, r.top, r.width(), r.height(), BLACKNESS);
    if (wave_states && children_invalidated()) children_invalidated()();
}

// WM_GETMINMAXINFO seg2:0x3eb.
void limit_track_size(HWND hwnd, MINMAXINFO& mm) {
    if (g.game.resizable()) {
        mm.ptMinTrackSize = {shell::kMinTrackWidth, shell::kMinTrackHeight};
    } else {
        // The size is the last one shown, not the window's rectangle: while Windows restores a minimised window it
        // asks with the icon's rectangle still in place [DESIGN ADR 0016].
        const Rect r = g.shown_rect.value_or(window_rect(hwnd));
        mm.ptMinTrackSize = mm.ptMaxTrackSize = {r.width(), r.height()};
    }
}

LRESULT CALLBACK handle(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    paint_follows(hwnd, msg, wparam, lparam);
    switch (msg) {
    case WM_CREATE:
        if (!create(hwnd)) PostQuitMessage(0);  // seg6:0x19b0
        g.one_shot = true;                      // seg2:0x398: DGROUP:0x1c = 1
        return 0;
    case WM_DESTROY:  // seg2:0x833
        teardown();
        PostQuitMessage(0);
        g.main = nullptr;
        return 0;
    case WM_CLOSE:
        if (close_refused()) return 0;
        break;
    case WM_ENDSESSION:  // seg2:0x823
        if (wparam) end_session();
        break;
    case WM_MOVE:  // seg2:0x11c0
        if (!IsIconic(hwnd)) {
            if (!g.keys.full) g.keys.show = window_rect(hwnd);
            g.keys.show_dirty = true;  // DGROUP:0x8f6a = 1 [BYTES seg2:0x11ea]
        }
        return 0;
    case WM_SIZE:  // seg2:0xa74, then DefWindowProc
        window_sized(hwnd, lparam);
        break;
    case WM_ACTIVATE:  // DefWindowProc only [DESIGN]
        // A 256-colour Windows sent WM_QUERYNEWPALETTE to the window being activated, and the
        // original's handler seg2:0x5cb then erased and repainted the client. The port's display
        // has no palette and the NT model sends the message only on palette displays, so the
        // port runs nothing here and ignores the system's palette messages; the real machine
        // keeps the status display across the wave start's reactivation (ADR 0007 decision 5,
        // ADR 0013 decision 3) [ORACLE win98-0001] [REF ReactOS win32ss/user/ntuser/focus.c].
        DefWindowProcW(hwnd, msg, wparam, lparam);
        return 0;
    case WM_SETFOCUS:  // seg2:0x7fa
        // The system may activate the window of a debug run whose script has it in the background.
        if (g.debug_run && g.debug_run->focus_away()) return 0;
        if (!IsIconic(hwnd) && !g.running) resume_game();
        return 0;
    case WM_PAINT:  // seg2:0x7ac
        paint_window(hwnd);
        return 0;
    case WM_ERASEBKGND:  // the presented surface covers the client area [DESIGN]
        erase_background(reinterpret_cast<HDC>(wparam));
        return 1;
    case WM_DPICHANGED:  // per-monitor DPI awareness v2 (ADR 0006 decision 4)
        if (!g.keys.full) {
            const auto* r = reinterpret_cast<const RECT*>(lparam);
            SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    case WM_GETMINMAXINFO:  // seg2:0x3eb
        limit_track_size(hwnd, *reinterpret_cast<MINMAXINFO*>(lparam));
        return 0;
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYDOWN:  // the wave's key latch only (input), then DefWindowProc
    case WM_SYSKEYUP:
        input(msg, wparam, lparam);
        break;
    case kMsgAltKey:
    case kMsgCtrlKey:
    case kMsgInput9c5:
    case kMmJoy1Move:
    case kMmJoy1ButtonDown:
    case kMmJoy1ButtonUp:
        input(msg, wparam, lparam);
        return 0;
    case WM_COMMAND:  // seg2:0x646: only once DGROUP:0x1212 is set
        if (g.calibrated) command(LOWORD(wparam));
        return 0;
    case WM_SYSCOMMAND:  // seg2:0x63b
        if (sys_command(wparam)) break;
        return 0;
    case WM_TIMER:  // seg2:0x814
        timer();
        return 0;
    case WM_VSCROLL:  // seg2:0x6a7: seg11:0x7798(code, pos), the HUD scrollbar
        hud::vscroll(LOWORD(wparam), HIWORD(wparam));
        return 0;
    case WM_LBUTTONDOWN: {  // seg16:0x638a, the ambulance screen's monitor (world/visit.h)
        const POINT p = logical_point(lparam);
        if (auto& f = is::world::visit_links(is::world::current()).click) f(p.x, p.y);
        return 0;
    }
    case WM_LBUTTONDBLCLK:  // seg2:0x65e
        if (g.calibrated && g.game.resizable()) double_click(lparam);
        return 0;
    case WM_RBUTTONDOWN:  // seg2:0x68e
        if (g.calibrated) popup_menu(lparam);
        return 0;
    case kMsgShow:  // seg2:0x7df
        ShowWindow(hwnd, SW_SHOWNORMAL);
        SetActiveWindow(hwnd);
        return 0;
    case kMsgPaint:  // seg2:0x7a6
        paint_routine();
        return 0;
    case kMsgCreated:  // seg2:0x458: DC, palette, seg10:0x6e26, seg10:0x6e00, seg10:0x6e76(8, 2)
        // The DC is the surface's; no palette is selected or realised (ADR 0007 decision 5).
        g.gfx->palette_delete();      // seg2:0x458
        g.gfx->palette_create();      // seg2:0x469
        g.gfx->palette_scheme(8, 2);  // seg2:0x484
        PostMessageW(hwnd, kMsgStart, 0, 0);  // seg2:0x4b6
        return 0;
    case kMsgStart:            // seg2:0x4be
        g.idle_allowed = true;  // DGROUP:0x8f66 = 1
        g.game.start(now_tick());  // seg6:0x1b3c
        return 0;
    case kMsgAbort:  // seg2:0x536 (src/dialogs/hooks.cpp)
        dialogs::abort_sequence();
        return 0;
    case kMsgShipWatch:  // seg2:0x4e1 -> seg13:0x5878
        hud::watch_create();
        log(std::string("0x9a0: seg13:0x5878, the watch window ") + (hud::watch_exists() ? "exists" : "not made"));
        return 0;
    case kMsgMenuReload: reload_menu(); return 0;  // seg2:0x4e9 (play_mode.cpp)
    case kMsgIconWatch:  // seg2:0x358 -> seg2:0x4f0
        toggle_watch(icon_watch(), g.keys.icon_wnd, "IS_ICON", "seg7:0x641a", "seg7:0x63f2");
        return 0;
    case kMsgAllShips:  // seg2:0x35f -> seg2:0x513
        toggle_watch(smart_watch(), g.keys.sm_wnd, "IS_SMART", "seg13:0x638a", "seg13:0x6362");
        return 0;
    case kMsgDemo:
    case kMsgPlay:
        log_todo("DEMO and PLAY", "seg2:0x86a");
        return 0;  // [OPEN] (M3)
    // seg2:0x4cf pushes only wParam; seg10:0x7480 reads a stale stack word as the flag
    // (sound.md "Wait or notify"); the port passes 1 [OPEN seg2:0x4cc].
    case kMsgMusic: is::sound::music(static_cast<int>(static_cast<short>(wparam)), 1); return 0;
    case MM_MCINOTIFY:  // the MCI sequencer's notifications (ADR 0011 decision 3)
        // Logged for the oracle comparison (sound-0001 lists every MM_MCINOTIFY).
        log("MM_MCINOTIFY wParam " + std::to_string(static_cast<unsigned>(wparam)));
        g.sound->mci_notify(static_cast<unsigned>(wparam), static_cast<unsigned long>(lparam));
        return 0;
    default: break;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

// Logs an exception caught in a window procedure; never throws.
void log_exception(UINT msg, const char* what) noexcept {
    try {
        char buf[64] = {};
        std::snprintf(buf, sizeof buf, "window message 0x%x: ", msg);
        log_caught(buf + std::string(what));
    } catch (...) {
        // Ignored: the log line itself could not be made, and nothing may leave a window procedure.
    }
}

}  // namespace

LRESULT guarded_proc(WNDPROC work, HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    try {
        return work(hwnd, msg, wparam, lparam);
    } catch (const std::exception& x) {
        log_exception(msg, x.what());
    } catch (...) {
        log_exception(msg, "unknown exception");
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

LRESULT CALLBACK main_wndproc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    // The renderer is made before the window and goes at the program's end. An exception that
    // leaves the message loop leaves this window up without it, and the end of the HUD's child
    // windows then sends messages here (WM_ERASEBKGND): Windows' defaults answer them [DESIGN].
    if (!g.gfx) return DefWindowProcW(hwnd, msg, wparam, lparam);
    return guarded_proc(handle, hwnd, msg, wparam, lparam);
}

}  // namespace is::app
