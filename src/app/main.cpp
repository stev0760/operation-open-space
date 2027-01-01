// inspace.exe: the port's game program. WinMain follows the start-up order of
// docs/re/shell.md "Start-up" as far as stage 1 of M2 reaches; the message loop is timing.md's
// "Message loop and idle step" with the frame scheduler of ADR 0001.
//
//   inspace.exe [--game <dir>] [--ini <path>]      (src/shell/options.h, ADR 0004)
//   inspace.exe --install <source> [--to <dir>]    (src/install, ADR 0008 decision 1)
//   inspace.exe --ini <path> --script <file> ...   (the debug mode, app/debug_run.h, ADR 0018)
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>

#include <algorithm>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "app/app.h"
#include "app/debug_run.h"
#include "app/game_ini.h"
#include "app/startup.h"
#include "app/store_string.h"
#include "audio/audio.h"
#include "base/calendar.h"
#include "base/clock.h"
#include "base/dialog_door.h"
#include "base/guard.h"
#include "base/input_state.h"
#include "base/make_zeroed.h"
#include "debug/state_log.h"
#include "app/sound.h"
#include "dialogs/audio_options_win32.h"
#include "dialogs/hooks.h"
#include "settings/ini_location.h"
#include "formats/bytes.h"
#include "formats/res16.h"
#include "install/install_win32.h"
#include "intro/gdi_canvas.h"
#include "intro/intro.h"
#include "nav/nav_win32.h"
#include "nav/parts_win32.h"
#include "platform/module_path_win32.h"
#include "platform/system_doors_win32.h"
#include "shell/command_table.h"
#include "shell/options.h"
#include "shell/rng.h"
#include "briefing/hooks.h"
#include "desk/hooks.h"
#include "gfx/gfx_win32.h"
#include "world/flight_hooks.h"  // install_flight_hooks (flight)
#include "world/hooks.h"
#include "world/module_win32.h"
#include "world/rescale.h"
#include "world/state_digest.h"
#include "world/visit.h"  // the state-6 pace inputs
#include "hud/hooks.h"  // install_hud_hooks (the HUD)
#include "hud/module_win32.h"
#include "hud/wave_win32.h"   // release_wave
#include "hall/hooks.h"

namespace is::app {

App g;

namespace {

// The DGROUP literals of the start-up messages [BYTES DGROUP:0x4a0 DGROUP:0x4ea].
constexpr const char* kAnotherInstance = "Another version of game already running.";
constexpr const char* kAllTimersUsed = "All timers used. Can't run game.";
constexpr const char* kAppName = "Inner Space";  // DGROUP:0x82

// The program cannot start, and nobody is there to read a box: a debug run ends with the text instead.
// False in a player's run.
bool refuse_debug_run(const std::string& utf8) {
    if (g.debug_run) g.debug_run->stop(debug::Outcome::kRefused, utf8);
    return g.debug_run != nullptr;
}

void fail_box(const std::string& cp1252_text) {
    if (refuse_debug_run(platform::utf8_from_wide(widen(cp1252_text)))) return;
    g.doors.dialogs->box({"start-up", nullptr, widen(cp1252_text), widen(kAppName), MB_ICONEXCLAMATION});
}

void usage_box(const std::string& utf8) {
    log(utf8);
    if (refuse_debug_run(utf8)) return;
    g.doors.dialogs->box({"usage", nullptr,
                          platform::wide_from_utf8(utf8 + "\n\nUsage: inspace.exe [--game <dir>] [--ini <path>]\n"
                                                          "       inspace.exe --install <source> [--to <dir>]\n"
                                                          "       inspace.exe --ini <path> --script <file> (debug mode)"),
                          L"Inner Space", MB_ICONEXCLAMATION});
}

// The process's GDI and USER object counts (GetGuiResources), logged at start-up and at exit so
// that a recorded run on real Windows shows a leak [DESIGN]. Wine's GetGuiResources is a stub
// that returns 0 with ERROR_CALL_NOT_IMPLEMENTED: the line then says the counts are not
// available. Never throws.
void log_gui_objects(const char* when) noexcept {
    try {
        const HANDLE self = GetCurrentProcess();  // a pseudo handle: nothing to close
        SetLastError(ERROR_SUCCESS);
        const DWORD gdi = GetGuiResources(self, GR_GDIOBJECTS);
        const DWORD gdi_error = GetLastError();
        const DWORD user = GetGuiResources(self, GR_USEROBJECTS);
        std::string line = std::string("GUI objects at ") + when + ": GDI " + std::to_string(gdi) +
                           ", USER " + std::to_string(user);
        if (gdi == 0 && gdi_error != ERROR_SUCCESS)
            line += " (not available: GetGuiResources error " + std::to_string(gdi_error) + ")";
        log(line);
    } catch (...) {
        // Ignored: the counts are only a line of the log, and this function never throws.
    }
}

// The class icon from INSPACE.EXE's GROUP_ICON GAME: its 32 x 32 image, else its first.
platform::UniqueIcon load_game_icon() {
    try {
        const assets::IconGroup gi = g.store->group_icon(assets::kMainProgram, "GAME");
        const auto& ico = gi.ico;
        if (ico.size() < 6) return {};
        const unsigned count = ico[4] | (ico[5] << 8);
        std::size_t pick = 0;
        for (unsigned i = 0; i < count; ++i)
            if (ico.size() >= 6 + 16 * (i + 1) && ico[6 + 16 * i] == 32 && ico[7 + 16 * i] == 32) {
                pick = i;
                break;
            }
        const std::size_t e = 6 + 16 * pick;
        if (ico.size() < e + 16) return {};
        const auto rd32 = [&](std::size_t o) {
            return static_cast<std::uint32_t>(ico[o]) | (ico[o + 1] << 8) | (ico[o + 2] << 16) |
                   (static_cast<std::uint32_t>(ico[o + 3]) << 24);
        };
        const std::uint32_t bytes = rd32(e + 8), offset = rd32(e + 12);
        if (offset > ico.size() || bytes > ico.size() - offset) return {};
        return platform::UniqueIcon(CreateIconFromResourceEx(const_cast<BYTE*>(ico.data() + offset),
                                                             bytes, TRUE, 0x00030000, 32, 32,
                                                             LR_DEFAULTCOLOR));
    } catch (const std::exception& x) {
        log_caught(std::string("class icon: ") + x.what());
        return {};
    }
}

// Step 12: the seven window classes, INSPACE.EXE's only RegisterClass calls.
bool register_classes() {
    struct ClassDef {
        const wchar_t* name = nullptr;
        UINT style = 0;
        WNDPROC proc = nullptr;
        bool icon = false;
        bool arrow = false;
        int brush = 0;
        const char* original_proc = nullptr;
    };
    // The procedures of the six other classes come with the windows that use them; until
    // then they are DefWindowProcW.
    const ClassDef defs[] = {
        {kMainClass, 0x300b, main_wndproc, true, true, BLACK_BRUSH, "seg2:0x224"},
        {L"IS_WATCH", 3, DefWindowProcW, true, false, BLACK_BRUSH, "seg13:0x4f4e"},  // TODO M8
        {L"IS_ICON", 3, DefWindowProcW, true, false, BLACK_BRUSH, "seg7:0x6184"},    // TODO M3
        {L"IS_SMART", 3, DefWindowProcW, true, false, BLACK_BRUSH, "seg13:0x613a"},  // TODO M8
        // src/nav registers IS_NAV again with its procedure when it opens the window.
        {L"IS_NAV", 0xb, DefWindowProcW, true, true, LTGRAY_BRUSH, "seg6:0x1f22"},
        {L"IS_HELP", 3, DefWindowProcW, true, true, BLACK_BRUSH, "seg17:0x5782"},    // TODO M8
        {L"IS_INFO", 0xb, DefWindowProcW, false, true, BLACK_BRUSH, "seg11:0x22fa"},  // TODO M3
    };
    for (const ClassDef& d : defs) {
        WNDCLASSW wc{};
        wc.style = d.style;
        wc.lpfnWndProc = d.proc;
        wc.hInstance = g.instance;
        wc.hIcon = d.icon ? g.icon.get() : nullptr;
        // Shared system cursor and stock brush: Windows' own, never released.
        wc.hCursor = d.arrow ? LoadCursorW(nullptr, IDC_ARROW) : nullptr;
        wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(d.brush));
        wc.lpszClassName = d.name;
        if (!RegisterClassW(&wc)) {
            log(std::string("RegisterClass failed for the class of ") + d.original_proc);
            return false;  // no message, as the original [BYTES seg6:0x16f8]
        }
    }
    return true;
}

platform::UniqueMenu load_menu(std::uint16_t id) {
    try {
        const auto t = g.store->menu_template(id);
        return platform::UniqueMenu(LoadMenuIndirectW(reinterpret_cast<const MENUTEMPLATEW*>(t.data())));
    } catch (const std::exception& x) {
        log_caught(std::string("menu ") + std::to_string(id) + ": " + x.what());
        return {};
    }
}

platform::UniqueAccelerators load_accelerators() {
    try {
        std::vector<ACCEL> a;
        for (const fmt::Accel16& e : g.store->accelerators("MAINACCEL"))
            a.push_back(ACCEL{static_cast<BYTE>(e.flags & 0x7f), e.key, e.cmd});
        if (a.empty()) return {};
        return platform::UniqueAccelerators(CreateAcceleratorTableW(a.data(), static_cast<int>(a.size())));
    } catch (const std::exception& x) {
        log_caught(std::string("MainAccel: ") + x.what());
        return {};
    }
}

// Releases the intro's canvas and logic before the renderer goes (install_state_hooks).
void release_intro();

// Releases the renderer after the objects whose end still reads it: the intro's (its images
// belong to the renderer's palette) and the wave's Blitter. A second call does nothing.
void release_renderer() {
    release_intro();
    hud::release_wave();
    g.gfx.reset();
}

}  // namespace

std::uint32_t idle_wait() {
    std::uint32_t wait = kRestForever;
    if (g.idle_allowed) {  // seg2:0x171
        const bool ran_on = idle_step();
        const Tick now = now_tick();
        if (g.game.change_pending()) {
            wait = 0;
        } else {
            wait = g.scheduler.wait(now);
            // A pass that ended early ran no frame, so a due frame stays due: wait
            // for the next pass instead of spinning (state 2 with DGROUP:0x1e74
            // passed, a lasting DGROUP:0x1a) [DESIGN].
            if (!ran_on && wait == 0) wait = shell::kIdlePassMs;
        }
    }
    return wait;
}

void dispatch(MSG& m) {
    // TranslateAccelerator only while the main window is active [BYTES seg2:0x196]; the
    // IsDialogMessage calls for DGROUP:0x9460 and DGROUP:0xd1e come with those windows.
    if (g.accel && g.main && active_window() == g.main &&
        TranslateAcceleratorW(g.main, g.accel.get(), &m))
        return;
    if (HWND nav = g.nav->window(); nav && IsDialogMessageW(nav, &m)) return;  // [BYTES seg2:0x1dc]
    TranslateMessage(&m);
    DispatchMessageW(&m);
}

namespace {

// The message loop of seg2:0x0 (timing.md "Message loop and idle step"); a debug run has its own
// (DebugRun::loop).
int message_loop() {
    MSG m{};
    for (;;) {
        // PeekMessage while running; a modeless Navigation window (DGROUP:0xd1e with
        // DGROUP:0x95bc = 0) and the help dialog DGROUP:0x9460 also belong to the condition
        // [BYTES seg2:0xc9], which the port leaves out [OPEN] (M3 Navigation, M8 help).
        const bool poll = g.running;
        if (poll) {
            if (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {  // seg2:0xfa
                if (m.message == WM_QUIT) return static_cast<int>(m.wParam);
            } else {
                // Empty queue: the idle step, then sleep until the next frame or a message
                // instead of spinning (ADR 0001 decision 1).
                const std::uint32_t wait = idle_wait();
                if (wait != 0) g.doors.clock->rest(Rest::kMessages, wait);
                continue;
            }
        } else {
            const BOOL r = GetMessageW(&m, nullptr, 0, 0);  // seg2:0x184: paused
            if (r == 0) return static_cast<int>(m.wParam);
            if (r < 0) return 1;
        }
        dispatch(m);
    }
}

// The executable's directory when it holds the game, else empty: its INSPACE.INI is the
// game's own, never the port's (ADR 0002 decision 5, ADR 0004 decision 2) [DESIGN].
std::filesystem::path exe_game_dir() {
    return shell::choose_asset_dir(platform::exe_dir(), std::nullopt, nullptr)
        .value_or(std::filesystem::path{});
}

// The install step's Win32 driver with the port's INI location (ADR 0004 decision 2; the new
// game directory is not the executable's, so portable mode follows the usual rule) [DESIGN].
std::optional<std::filesystem::path> run_install_step(const std::filesystem::path& source,
                                                      const std::optional<std::filesystem::path>& to,
                                                      const std::optional<std::filesystem::path>& ini,
                                                      bool open_readme) {
    const settings::IniLocation loc =
        settings::resolve_ini_location(ini, platform::exe_dir(), roaming_app_data(),
                                       exe_game_dir());
    install::Win32Options o;
    o.instance = g.instance;
    o.source = source;
    o.to = to;
    o.ini_path = loc.path;
    o.work_root = loc.path.parent_path() / "INSTALL";
    o.open_readme = open_readme;
    o.doors = g.doors;
    o.log = [](const std::string& s) { log(s); };
    log("install: " + fmt::path_utf8(source) + " -> INI " + fmt::path_utf8(loc.path));
    return install::run_install_win32(o);
}

// [Inner Space] Path of the port's INI when it names a directory that holds the game.
std::optional<std::filesystem::path> ini_named_game(const std::optional<std::filesystem::path>& ini) {
    try {
        const settings::IniLocation loc =
            settings::resolve_ini_location(ini, platform::exe_dir(), roaming_app_data(),
                                           exe_game_dir());
        std::error_code ec;
        if (!std::filesystem::exists(loc.path, ec)) return std::nullopt;
        const settings::IniFile f(loc.path);
        const std::filesystem::path p =
            settings::path_from_ini(f.get_string(settings::kGameSection, "Path", "", 0x6d));
        if (p.empty()) return std::nullopt;
        return shell::choose_asset_dir({}, p, nullptr);
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

// COM on the GUI thread, for as long as the object lives.
struct ComScope {
    HRESULT hr = E_FAIL;
    ~ComScope() {
        if (SUCCEEDED(hr)) CoUninitialize();
    }
};

// The program's arguments, without its own name.
std::vector<std::filesystem::path> command_line() {
    std::vector<std::filesystem::path> args;
    int argc = 0;
    const platform::UniqueLocalMemory<LPWSTR*> argv(CommandLineToArgvW(GetCommandLineW(), &argc));
    for (int i = 1; argv && i < argc; ++i) args.emplace_back(argv.get()[i]);
    return args;
}

// The game's directory into `asset_dir`: the command line's or the executable's own, the one the
// port's INI names, or a new one from the install step. Returns the exit code when the program
// ends without one.
std::optional<int> find_game(const shell::Options& options,
                             std::optional<std::filesystem::path>& asset_dir) {
    std::string why;
    asset_dir = shell::choose_asset_dir(platform::exe_dir(), options.game_dir, &why);
    if (!asset_dir && !options.game_dir) {
        // ADR 0002 decision 1, second place: the directory the port's INI names (Path), which
        // the install step writes [DESIGN].
        asset_dir = ini_named_game(options.ini);
    }
    if (!asset_dir && !options.game_dir && !g.debug_run) {
        // No game: offer the install step, then continue into the game [DESIGN] (ADR 0008).
        std::filesystem::path set;
        if (install::choose_install_set(*g.doors.dialogs, nullptr, &set))
            asset_dir = run_install_step(set, std::nullopt, options.ini, /*open_readme=*/false);
        if (!asset_dir) return 0;
    }
    if (!asset_dir) {
        usage_box("No game directory found (ADR 0002):\n" + why);
        return 2;
    }
    return std::nullopt;
}

// Step 1: the cursor to the bottom centre, only x halved; the position saved
// [BYTES seg2:0x37-0x55].
void home_pointer() {
    g.screen_cx = g.debug_run ? g.debug_run->header().screen_w : GetSystemMetrics(SM_CXSCREEN);
    g.screen_cy = g.debug_run ? g.debug_run->header().screen_h : GetSystemMetrics(SM_CYSCREEN);
    g.doors.input->move_pointer(g.screen_cx / 2, g.screen_cy);
    const PointerPosition cursor = g.doors.input->pointer();
    g.start_cursor = {cursor.x, cursor.y};
}

// Step 5: the timer probe [BYTES seg6:0x138a-0x13b1]. timeGetDevCaps's fine-timer flag
// DGROUP:0x912e only feeds the millisecond gates, which ADR 0001 decision 7 drops.
// False when no timer is left: the program ends.
bool window_timer_available() {
    const UINT_PTR probe = SetTimer(nullptr, 1, 1000, nullptr);
    if (!probe) {
        fail_box(kAllTimersUsed);
        return false;
    }
    // The original kills id 1 of the NULL window and so leaves its probe running; the port
    // kills the id it got [DESIGN].
    KillTimer(nullptr, probe);
    return true;
}

// Step 6: the INI loader seg6:0x6d8 with ADR 0004's location, first-run copy and
// regeneration (src/app/startup.cpp).
// Returns the exit code when it fails.
std::optional<int> load_settings(const std::optional<std::filesystem::path>& ini) {
    try {
        std::string ini_why;
        if (!open_ini(ini, platform::exe_dir(), &ini_why)) {
            usage_box("INSPACE.INI: " + ini_why);
            return 2;
        }
        g.keys = shell::read_window_keys(*g.ini);
        settings::PortSettings port;
        port.load(*g.ini);
        g.scale_key = port.scale;
    } catch (const std::exception& x) {
        usage_box(std::string("INSPACE.INI: ") + x.what());
        return 2;
    }
    return std::nullopt;
}

// Step 7: the language module in place of the DLL loader seg10:0x6656 (ADR 0002).
// Returns the exit code when it fails.
std::optional<int> open_game_files() {
    try {
        g.store = std::make_unique<assets::AssetStore>(g.asset_dir);
        if (!g.keys.language.empty()) g.store->set_language(g.keys.language);
        g.store->language_dll();
        g.gfx = std::make_unique<gfx::Gfx>(g.store.get(), [](const std::string& what) { log_caught_once(what); });
    } catch (const std::exception& x) {
        usage_box(std::string("Game files: ") + x.what());
        return 2;
    }
    log("game directory: " + fmt::path_utf8(g.asset_dir) + ", INI: " + fmt::path_utf8(g.ini_path) +
        ", LocalPath: " + fmt::path_utf8(g.local_path));
    return std::nullopt;
}

// Step 15: the main window [BYTES seg6:0x180e-0x18a5], without WS_VISIBLE.
// False when there is no window: the program ends.
bool open_main_window(HINSTANCE instance) {
    const std::wstring title = lang_string(g.edition.edition == 0 ? 2338 : 2337);  // seg6:0x185c
    DWORD style = 0;
    int x = 0, y = 0, w = 0, h = 0;
    if (g.keys.full) {
        style = shell::kStyleFull;
        x = 0;
        y = 0;
        w = g.screen_cx;
        h = g.screen_cy;
    } else {
        style = shell::kStyleWindowed;
        x = g.keys.show.left;
        y = g.keys.show.top;
        w = g.keys.show.width();
        h = g.keys.show.height();
    }
    install_state_hooks();
    install_dialog_hooks(g);
    install_help_hooks(g);
    install_briefing_hooks(g);
    install_desk_hooks(g);  // src/desk/hooks.cpp
    install_world_hooks(g);   // src/world/hooks.cpp (the wave set-up)
    install_flight_hooks(g);  // src/world/flight_hooks.cpp
    install_hud_hooks(g);     // src/hud/hooks.cpp (after the world and flight hooks)
    install_hall_hooks(g);    // src/hall/hooks.cpp: state 8
    install_play_mode_hooks(g);  // play_mode.cpp: the F12 key, the menu bar of the mode
    // The result is discarded; DGROUP:0x16 comes from WM_CREATE [BYTES seg2:0x390].
    CreateWindowExW(0, kMainClass, title.c_str(), style, x, y, w, h, nullptr,
                    g.keys.menu ? g.menu.get() : nullptr, instance, nullptr);
    if (!g.main) {
        // A creation that failed destroyed the menu it was given along with the window, or never
        // took it, and the program cannot tell which: the owner lets it go to the process's exit,
        // so that it is never destroyed twice [DESIGN].
        if (g.keys.menu) static_cast<void>(g.menu.release());
        return false;
    }
    log_window("after CreateWindow");
    if (g.keys.full && shell::read_on_top(*g.ini))  // seg6:0x18aa-0x18d3
        SetWindowPos(g.main, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
    return true;
}

// The files that a run writes by the debug mode's switches: --state-log, which a player's run takes too,
// and --record. Once the game's directory is known, since neither may stand in it (ADR 0002 decision 5).
// Returns the exit code when one does or does not open.
std::optional<int> open_run_files(const shell::Options& options) {
    const auto fault = [](const char* name, const std::filesystem::path& file, const char* what) {
        usage_box(std::string(name) + what + fmt::path_utf8(file));
        return 2;
    };
    constexpr const char* kInGame = " is not written in the game directory (ADR 0002 decision 5): ";
    constexpr const char* kUnopened = " does not open: ";
    if (options.state_log && shell::lies_in(*options.state_log, g.asset_dir))
        return fault("The state log", *options.state_log, kInGame);
    if (options.record && shell::lies_in(*options.record, g.asset_dir))
        return fault("The record", *options.record, kInGame);
    if (options.state_log) {
        g.state_log = std::make_unique<debug::StateLog>();
        if (!g.state_log->open(*options.state_log)) return fault("The state log", *options.state_log, kUnopened);
    }
    if (g.debug_run && options.record && !g.debug_run->open_record())
        return fault("The record", *options.record, kUnopened);
    return std::nullopt;
}

int run(HINSTANCE instance) {
    g.instance = instance;
    g.system.clock.start();
    const shell::OptionsResult opts = shell::parse_options(command_line());
    // Before COM, which makes a hidden window: a debug run first leaves the user's desktop.
    if (opts.unattended)
        if (const std::optional<int> code = begin_debug_run(opts)) return *code;
    // ShellExecute (the manual, Order's text files) can use COM, so the GUI thread initialises
    // it first, as the ShellExecute documentation asks [REF Win32 SDK ShellExecute] [DESIGN].
    const ComScope com{CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)};
    if (FAILED(com.hr)) log("CoInitializeEx failed; ShellExecute runs without COM");

    // ---- the port's command line, the asset directory and the INI
    // --ini is optional (ADR 0004 decision 2).
    if (!opts.error.empty()) {
        usage_box(opts.error);
        return 2;
    }
    if (opts.options.seed) g.rng.force_seed(*opts.options.seed);  // --seed works in a player's run too
    if (opts.options.trial_day) g.trial_day = opts.options.trial_day;  // and so does --trial-day
    // Step 3: single instance, done before the install step and the INI resolution, so two
    // copies never install at once. Win32 has no hPrevInstance; a named mutex stands in for
    // it (ADR 0010) [DESIGN]. DEMO and PLAY forwarding to the first instance (seg6:0x1c0c,
    // seg6:0x1309) is M3 [OPEN]. The handle is closed on every return of run(); the owner reads
    // no error code, so GetLastError still holds CreateMutexW's. Debug runs go side by side, and beside
    // a player's run: they neither make nor test it.
    const platform::UniqueKernelHandle mutex(
        g.debug_run ? nullptr : CreateMutexW(nullptr, TRUE, L"Local\\InnerSpacePort.SingleInstance"));
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        fail_box(kAnotherInstance);  // seg6:0x1305
        return 0;
    }
    // The install step (ADR 0008 decision 1) [DESIGN]: --install runs it and exits.
    if (opts.options.install) {
        const std::optional<std::filesystem::path> dir = run_install_step(
            *opts.options.install, opts.options.to, opts.options.ini, /*open_readme=*/true);
        return dir ? 0 : 1;
    }
    std::optional<std::filesystem::path> asset_dir;
    if (const std::optional<int> code = find_game(opts.options, asset_dir)) return *code;
    g.asset_dir = *asset_dir;
    if (const std::optional<int> code = open_run_files(opts.options)) return *code;

    home_pointer();  // step 1

    // Step 4: SetMessageQueue has no Win32 counterpart; Win32 queues grow as needed [DESIGN]
    // (win16-translation.md).

    if (!window_timer_available()) return 0;  // step 5
    if (const std::optional<int> code = load_settings(opts.options.ini)) return *code;  // step 6
    if (const std::optional<int> code = open_game_files()) return *code;  // step 7

    // Step 8: the edition check seg10:0x885e(1) [BYTES seg6:0x13e6]. The CD branch that can end
    // start-up with string 2543 is not ported: CDDrive counts as empty (ADR 0008 decision 4).
    run_edition_check(1);

    // Steps 9-10: the low-resource check never fires, since Win32 has no fixed resource heaps
    // and the port counts 100 % free (win16-translation.md, GetFreeSystemResources) [DESIGN];
    // the pools hold the game state of M3 and M4 [OPEN] (M3).

    // Step 11: seg6:0x0 defaults and clamps the windowed rectangle.
    g.keys.show = shell::clamp_show_rect(g.keys.show, g.screen_cx, g.screen_cy);

    // Step 12: the seven classes.
    g.icon = load_game_icon();
    if (!register_classes()) return 0;

    // Step 13: display capabilities [BYTES seg6:0x170b-0x177c].
    if (const platform::UniqueDc dc(CreateDCW(L"DISPLAY", nullptr, nullptr, nullptr)); dc)
        g.depth = std::max(GetDeviceCaps(dc.get(), BITSPIXEL), GetDeviceCaps(dc.get(), PLANES));

    // Step 14: menu 101; attached only when Menu is non-zero [BYTES seg6:0x17f5-0x189a].
    g.menu = load_menu(101);

    if (!open_main_window(instance)) return 0;  // step 15
    if (g.debug_run && !g.debug_run->window_fits()) return 2;

    // Step 17: strings 2900-2902 (DGROUP:0x94e4, DGROUP:0x94fa, DGROUP:0x967a): src/intro
    // loads the strings it draws itself. Step 18: CTL3D is not loaded; Win32 controls draw in
    // 3D already, and dropping CTL3D needs an ADR (win16-translation.md "CTL3D") [OPEN]. Step 20: seg6:0x1c0c's DEMO and PLAY are
    // not ported [OPEN] (M3, with the demo game they start; shell.md "DEMO and PLAY").

    // Step 19: the start time and MainAccel, then the loop [BYTES seg2:0xa5 seg2:0xb9].
    g.start_tick = now_tick();
    g.accel = load_accelerators();
    const int code = g.debug_run ? g.debug_run->loop() : message_loop();
    if (g.state_log && !g.debug_run) {  // a debug run has ended its own
        g.state_log->close();
        if (g.state_log->failed()) log("the state log could not be written to its end");
    }

    g.accel.reset();      // DestroyAcceleratorTable
    g.icon.reset();       // DestroyIcon, after the message loop: the seven classes borrow it
    release_renderer();
    // Ends the mutex's ownership; the owner closes the handle at the end of run().
    if (mutex) ReleaseMutex(mutex.get());
    log("exit " + std::to_string(code));
    return code;
}

}  // namespace

Tick now_tick() { return g.doors.clock->now(); }

std::wstring lang_string(std::uint16_t id) {
    try {
        if (g.store)
            if (auto s = g.store->find_string(id)) return widen(*s);
    } catch (const std::exception& x) {
        log_caught("string " + std::to_string(id) + ": " + x.what());
    }
    return {};
}

void log(const std::string& utf8) {
    const std::string line = "inspace: " + utf8 + "\n";
    std::fputs(line.c_str(), stderr);
    std::fflush(stderr);
    OutputDebugStringW(platform::wide_from_utf8(line).c_str());
}

void log_todo(const std::string& what, const char* address) {
    log("unimplemented: " + what + " (" + address + ")");
}

int logical(int physical) { return shell::logical_length(physical, g.gfx ? g.gfx->factor() : 1); }

POINT logical_point(LPARAM lparam) {
    return {logical(static_cast<short>(LOWORD(lparam))), logical(static_cast<short>(HIWORD(lparam)))};
}

// The original draws on the screen DC during its frames; the port draws on the surface and
// presents it after each frame and state change (ADR 0007 decision 3) [DESIGN].
void present_frame() {
    if (!g.gfx || !g.main) return;
    if (g.debug_run && !g.debug_run->shows()) return;  // nobody looks
    const bool drew = gfx::present(*g.gfx, g.main, false);
    static base::LogOnce logged;  // one diagnostic line for the headless checks [DESIGN]
    if (logged.first()) {
        log("presenting: logical " + std::to_string(g.gfx->logical_width()) + "x" +
            std::to_string(g.gfx->logical_height()) + ", factor " +
            std::to_string(g.gfx->factor()) + (drew ? ", converted" : ", unchanged"));
    }
}

void present_until(Tick due) {
    present_frame();
    hold_until(*g.doors.clock, due, Rest::kSleep, 1);
}

bool ctrl_held() { return g.doors.input->key_down_in_message(VK_CONTROL); }

namespace {

// The state log's line of the step the program made; without a log, nothing.
void log_state() {
    if (!g.state_log) return;
    const debug::LoggedStep s{now_tick(), g.frames_run, g.game.state()};
    if (!g.state_log->wants(s)) return;
    const world::World& w = world::current();
    g.state_log->step(s, world::digest(w, world::flight_words()), world::summary(w));
}

}  // namespace

// GameFrame seg2:0x1c08: a pending state change runs the state-change step instead of a
// pass [BYTES seg2:0x1c64]; otherwise one pass, and the state's frame when it is due.
bool idle_step() {
    const Tick now = now_tick();
    if (g.game.change_pending()) {
        g.game.change_step(now);
        present_frame();
        log_state();
        return true;
    }
    g.frame_running = true;  // DGROUP:0x968c
    // The help window's dialog pass seg17:0x60d8 replaces the tick while DGROUP:0x9460 is set
    // [OPEN] (M8, the Online Help window).
    // State 6's pace inputs (timing.md): the gate and the slow phase of the visit (world/visit.h).
    const world::VisitState& vs = world::visit_state(world::current());
    g.scheduler.set_pace(shell::pace_for_state(g.game.state(), {world::visit_pace_gate(vs), world::visit_pace_slow(vs)}),
                         now);
    const bool ran_on = g.game.pass(now);
    if (ran_on && g.scheduler.due(now)) {
        g.game.frame();
        ++g.frames_run;
        g.scheduler.ran(now);
        present_frame();
    }
    g.frame_running = false;
    log_state();
    return ran_on;
}

// The parts of the rate-settings reader seg6:0xb3e the shell has: FrameRateSet, then Border
// and Menu. The other timing and game keys come with the wave (M3).
namespace {
void read_rate_settings(Tick now) {
    g.scheduler.set_rate(shell::read_frame_rate(*g.ini), now);  // seg6:0xb7d
    // INI `Quick` into DGROUP:0x931e (world/rescale.h load_quick) [BYTES seg6:0xc60 seg6:0xc65].
    world::load_quick(world::current(), g.ini->get_int(settings::kGameSection, "Quick", 0));
    const shell::BorderMenu b = shell::read_border_menu(*g.ini);  // seg6:0xd20 seg6:0xd36
    if (b.border == g.keys.border && b.menu == g.keys.menu) return;  // seg6:0xd3e-0xd4c
    g.keys.border = b.border;  // seg6:0xd51
    g.keys.menu = b.menu;      // seg6:0xd57
    // SetWindowWord(GWW_ID) sets a top-level window's menu in Win16 [BYTES seg6:0xd72].
    SetMenu(g.main, g.keys.menu ? g.menu.get() : nullptr);
    DrawMenuBar(g.main);                  // seg6:0xd7b
    g.start_cursor.y = 0x244;             // seg6:0xd80: DGROUP:0x1d4a = 0x244
    g.relayout = true;                    // seg6:0xd86: DGROUP:0x1038 = 1
    // seg6:0xd98 posts WM_PAINT; Win32 asks for it through the update region [DESIGN].
    ask_paint(g.main);
}

// ---- state 0: the intro (src/intro)

// The intro's view of the program (intro::Host).
class IntroHost final : public intro::Host {
public:
    Tick now() override { return now_tick(); }
    intro::Area area() override { return {g.area.w, g.area.h, g.area.play_h}; }
    // The sound wrappers seg10:0x744c and seg10:0x754a and the music selector seg10:0x7480
    // (src/app/sound.h). The intro plays modes 0 and 4 only, so the host
    // keeps the wrapper's last p DGROUP:0x3b98 itself for the mode-4 sounds at it: (-6000,
    // -6000) after mode 0, (x, y) after mode 4 [DESIGN] [BYTES seg10:0x786f seg10:0x7b22]; the
    // wrapper stores it only on a successful play [OPEN seg10:0x786f: whether a refused play
    // leaves the previous p].
    void sound(int id) override {
        is::sound::play(id);
        last_p_ = {-6000, -6000};
    }
    void sound_at(int id, int x, int y, int mode) override {
        is::sound::play_at(id, x, y, mode);
        last_p_ = mode == 4 ? POINT{x, y} : POINT{-6000, -6000};
    }
    void sound_here(int id) override { sound_at(id, last_p_.x, last_p_.y, 4); }
    // seg10:0x73e2: ordinal 7 command 0 once (DGROUP:0x9228) with the INI's sound keys.
    void sound_start() override {
        if (sound_started_ || !g.store || !g.ini) return;
        sound_started_ = true;
        dialogs::load_live_settings(g.dialogs->options, *g.ini);
        // The port's [Port] Music and SoundFont pick the music backend (ADR 0011 decision 3).
        audio::Settings s = g.dialogs->options.live;
        settings::PortSettings port;
        port.load(*g.ini);
        s.port_music = port.music;
        // cp1252 as every INI path; a narrow std::filesystem::path would throw on a non-UTF-8
        // byte under MinGW.
        s.port_soundfont = settings::path_from_ini(port.soundfont);
        const bool ok = g.sound->start(s, *g.store, g.main, *g.doors.clock, *g.doors.dialogs);
        log(std::string("sound start: ISPACE ordinal 7 command 0 ") + (ok ? "ok" : "failed"));
        // The INI reader replaces a SoundSystem of -1 with the capability level and writes it
        // back [BYTES ISPACE.DLL seg9:0x2540 seg9:0x254d seg9:0x2569]: 3 with a waveOut device,
        // 0 without [ORACLE sound-0002].
        if (s.sound_system == -1) {
            const int level = g.sound->capability();
            g.dialogs->options.live.sound_system = level;
            g.ini->set(settings::kGameSection, "SoundSystem", std::to_string(level));
            save_ini();
        }
    }
    void music(int code) override { is::sound::music(code, 1); }
    void set_mix_channels(int n) {  // seg6:0xc9c, from seg10:0x7f18
        mix_channels_ = n;
        g.sound->set_inspace_mix_channels(n);  // DGROUP:0x920a for seg10:0x7b48
    }
    void todo(const std::string& what, const char* address) override { log_todo(what, address); }
    void show_window() override { ShowWindow(g.main, SW_SHOW); }
    // Calibrate (ADR 0001 decision 9): the port does not count passes, but keeps the 1000 ms
    // window from the state-0 entry [BYTES seg15:0x58fb seg15:0x5f68], after which seg15:0x6009
    // sets DGROUP:0x1212 and seg6:0xa6c reads the rate settings and writes Calibrate back
    // [BYTES seg6:0xae7 seg6:0xb31].
    void calibrate_start(Tick now) override {
        if (g.calibrated) return;
        g.calibrate_started = true;
        g.calibrate_start = now;
    }
    bool calibrating() override { return g.calibrate_started && !g.calibrated; }
    bool calibrated() override { return g.calibrated; }
    bool calibrate_step(Tick now) override;
    int calibrate_value() override { return shell::kCalibrate; }
    int mix_channels() override { return mix_channels_; }
    // The credits' and the desk exit's busy waits: the surface is shown, then the time passes
    // without messages, as the original's loops on GetCurrentTime [BYTES seg15:0x7f24
    // seg15:0x7fcd seg15:0x12aa]. Rest::kShow (MsgWaitForMultipleObjectsEx with an empty wake
    // mask) removes no message but lets the display driver show the surface (Wine flushes window
    // surfaces there; a Sleep loop leaves the old picture on screen, start-0001) [DESIGN].
    void present_wait(Tick ms) override {
        if (g.gfx && g.main) gfx::present(*g.gfx, g.main, true);
        GdiFlush();
        hold_since(*g.doors.clock, now_tick(), ms, Rest::kShow);
    }
    void demo_start() override { g.game.request(shell::kIntro); }
    // seg10:0x885e(0) from the state-0 entry and title step 0: the program's check
    // (src/app/startup.cpp), which keeps the flags in g.edition.
    shell::Edition edition_check() override { return run_edition_check(0); }
    intro::LocalDay local_day() override {
        const std::tm t = g.doors.calendar->local_now();
        return {t.tm_year, t.tm_yday};
    }
    std::string lang(int id) override { return store_string(id); }
    std::string exe_string(int id) override { return app::exe_string(id); }
    std::vector<std::uint8_t> lang_resource(int type, int id) override {
        try {
            if (g.store) {
                const fmt::NeModule& m = g.store->language_dll();
                if (const fmt::NeResource* r = m.find(static_cast<std::uint16_t>(type),
                                                      static_cast<std::uint16_t>(id)))
                    return std::vector<std::uint8_t>(m.data(*r), m.data(*r) + m.size(*r));
            }
        } catch (const std::exception& x) {
            log_caught("resource " + std::to_string(type) + " " + std::to_string(id) + ": " + x.what());
        }
        return {};
    }

private:
    POINT last_p_{-6000, -6000};  // DGROUP:0x3b98 as far as the intro moves it
    bool sound_started_ = false;  // DGROUP:0x9228
    int mix_channels_ = 1;  // DGROUP:0x920a before seg6:0xb3e reads MixChannels (default 1)
};

bool IntroHost::calibrate_step(Tick now) {
    // seg15:0x5f68: the count goes on while now <= DGROUP:0x120e + 1000.
    if (g.calibrated || now - g.calibrate_start <= 1000) return false;
    g.calibrated = true;  // DGROUP:0x1212, and DGROUP:0x120e = 0
    try {
        read_rate_settings(now);
        // seg6:0xc9c reads MixChannels (default 1 in INSPACE) into DGROUP:0x920a.
        set_mix_channels(g.ini->get_int(settings::kGameSection, "MixChannels", 1));
        g.ini->set_int(settings::kGameSection, "Calibrate", shell::kCalibrate);
        g.ini->save();
    } catch (const std::exception& x) {
        log_caught(std::string("INSPACE.INI: ") + x.what());
    }
    log("Calibrate done: FrameRateSet " + std::to_string(g.scheduler.rate()) + " at " +
        std::to_string(now) + " ms");
    return true;
}

// One line per intro phase and step, per credits entry and line, and per text page, with the
// tick and the frame count, for the headless checks [DESIGN].
struct IntroTrace {
    int phase = -1, step = -1, entry = -1, line = -1, page = -1;
    unsigned long frames = 0;
    void operator()(const intro::Intro& in) {
        ++frames;
        const bool credits = in.phase() == 3, pages = in.phase() == 4;
        if (in.phase() == phase && in.step() == step &&
            (!credits || (in.credit_entry() == entry && in.credit_line() == line)) &&
            (!pages || in.page() == page))
            return;
        phase = in.phase();
        step = in.step();
        entry = in.credit_entry();
        line = in.credit_line();
        page = in.page();
        std::string extra;
        if (credits)
            extra = " entry " + std::to_string(entry) + " line " + std::to_string(line);
        else if (pages)
            extra = " page " + std::to_string(page);
        char buf[160] = {};
        std::snprintf(buf, sizeof buf, "intro: phase %d step %d%s at %lu ms, frame %lu", phase,
                      step, extra.c_str(), static_cast<unsigned long>(now_tick()), frames);
        log(buf);
    }
};

}  // namespace

// State 0's objects: install_state_hooks makes the first three, release_intro ends them.
struct IntroPart {
    std::unique_ptr<IntroHost> host;
    std::unique_ptr<intro::GdiCanvas> canvas;
    std::unique_ptr<intro::Intro> intro;
    IntroTrace trace;
};

App::App() = default;
App::~App() = default;

void App::make_parts() {
    sound = std::make_unique<audio::SoundSystem>();
    nav = std::make_unique<nav::NavWindow>();
    nav_parts = std::make_unique<nav::EnterParts>(*nav);
    dialogs = base::make_zeroed<dialogs::Program>();
    intro = base::make_zeroed<IntroPart>();
    world_module = std::make_unique<world::WorldModule>();
    hud_module = std::make_unique<hud::HudModule>();
    briefing = base::make_zeroed<briefing::Program>();
    desk = base::make_zeroed<desk::Program>();
    hall = base::make_zeroed<hall::Program>();
}

namespace {

void release_intro() {
    g.intro->intro.reset();
    g.intro->canvas.reset();
    g.intro->host.reset();
}

}  // namespace

intro::Intro* running_intro() { return g.intro->intro.get(); }

void install_state_hooks() {
    auto& h = g.game.hooks();
    g.intro->host = std::make_unique<IntroHost>();
    // seg6:0xb3e after the Options dialog (seg10:0x7f18 in src/dialogs).
    dialogs::set_rate_settings_reader([] {
        try {
            read_rate_settings(now_tick());
            // seg6:0xc9c: MixChannels (default 1 in INSPACE) into DGROUP:0x920a.
            if (g.intro->host && g.ini)
                g.intro->host->set_mix_channels(g.ini->get_int(settings::kGameSection, "MixChannels", 1));
        } catch (const std::exception& x) {
            log_caught(std::string("INSPACE.INI: ") + x.what());
        }
    });
    g.intro->canvas = std::make_unique<intro::GdiCanvas>(*g.gfx, log_caught);
    g.intro->intro = std::make_unique<intro::Intro>(*g.intro->canvas, *g.intro->host, g.rng);
    // State 0: the intro of src/intro (shell.md "Intro and title screen"). The entry seg15:0x5786
    // stores GetCurrentTime in DGROUP:0x1e50; the tick's frame passes redraw 0; the repaint
    // seg11:0xafe case 0 ends with the frame's redraw.
    h.enter[shell::kIntro] = [](shell::GameState&) {
        g.intro->intro->enter(now_tick());
        g.intro->trace(*g.intro->intro);
    };
    h.frame[shell::kIntro] = [](shell::GameState& s) {
        g.intro->intro->frame(s.now(), false);
        g.intro->trace(*g.intro->intro);
    };
    h.repaint[shell::kIntro] = [](shell::GameState& s) { g.intro->intro->repaint(s.now()); };
    h.enter[shell::kWave] = [](shell::GameState&) {
        log_todo("state-1 set-up", "seg10:0x0");  // M3
    };
    h.play_area = [](shell::GameState&) {
        // seg2:0x1ac8: the play area from the client rectangle and the clip rectangle without
        // the border inset. Logical pixels: the client and the screen divided by the scale
        // factor (ADR 0006).
        RECT rc{};
        GetClientRect(g.main, &rc);
        g.gfx->set_client_size(rc.right, rc.bottom, g.scale_key);
        g.area = shell::play_area_from_client(logical(rc.right), logical(rc.bottom),
                                              logical(g.screen_cx), logical(g.screen_cy));
        g.clip.play = {0, 0, g.area.w, g.area.play_h};  // seg2:0x1b5d
        // The states outside the wave show no part of the world: the relayout of the wave's entry takes its view.
        g.clip.view = shell::whole_view(g.area);
        g.sound->set_area(g.area.w, g.area.play_h);  // DGROUP:0x90ea, 0x90ec
        // srand(GetCurrentTime()) [BYTES seg2:0x1b6b]: the low word of the port's tick, which
        // counts from start-up (ADR 0001 decision 5) [DESIGN].
        g.rng.srand(static_cast<std::uint16_t>(now_tick() & 0xffff));
    };
    h.route_input = [](shell::GameState& s, const shell::Input& in) {
        if (s.state() == shell::kIntro) {
            // seg11:0x7902 acts on WM_KEYUP only [BYTES seg11:0x7918].
            if (in.msg == shell::kWmKeyUp) g.intro->intro->key_up(in.wparam, s.now());
            return;
        }
        if (in.msg != shell::kWmKeyUp && in.msg != kMsgAltKey && in.msg != kMsgCtrlKey) return;
        char buf[96] = {};
        std::snprintf(buf, sizeof buf, "input msg 0x%x key 0x%x in state %d", in.msg, in.wparam,
                      s.state());
        log_todo(buf, "seg11:0x6aa8");
    };
    // The default until install_dialog_hooks (src/dialogs/hooks.cpp) puts in src/nav's window.
    h.open_navigation = [](shell::GameState&) { log_todo("Navigation window", "seg6:0x1c72"); };
    // seg6:0x626c at the end of state 5: seg6:0x7266 (the particle blocks, not ported), seg6:0x717a
    // (the score list) and the table DGROUP:0x94d8; it writes no file [BYTES seg6:0x626c-0x62b4]
    // (s3-save.md claim 46). The saved game's part binds briefing::high_score_links().free.
    h.save_scores = [](shell::GameState&) {
        if (briefing::high_score_links().free)
            briefing::high_score_links().free();
        else
            log_todo("score list free", "seg6:0x626c");
    };
}

}  // namespace is::app

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    is::app::g.make_parts();  // before anything else: release_renderer reads them on every way out
    // Timer resolution (ADR 0001 decision 11) [DESIGN]: the scheduler's waits would otherwise
    // round up to the 15.6 ms tick on Windows 10 and 11. Wine wakes to the millisecond.
    const is::platform::TimerGrain grain;
    is::app::log_gui_objects("start-up");
    int code = 1;
    try {
        code = is::app::run(instance);
    } catch (const std::exception& x) {
        is::app::log(std::string("fatal: ") + x.what());
        if (is::app::g.debug_run) is::app::g.debug_run->stop(is::debug::Outcome::kFatal, x.what());
    }
    // For the early returns and the exceptions, which leave run() before its own call. main_wndproc
    // then finds no renderer and answers the messages of the parts' end with Windows' defaults.
    is::app::release_renderer();
    if (is::app::g.debug_run) code = is::app::g.debug_run->end_outside_loop();
    // After run(): every owner of run() has let go; App's parts still hold what they hold to its end.
    is::app::log_gui_objects("exit");
    return code;
}
