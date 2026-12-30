// The game-start session of INSPACE.EXE around ISPACE ordinal 10 (docs/re/shell.md "Game-start
// dialogs", "From ESC to the wave" and "Exit"): the wrapper seg10:0x82a2 and its result tail,
// the Save & Exit step seg10:0x8568, the SC_CLOSE exit sequence of seg2:0xd78, and the DGROUP
// words they keep until M3 gives the game state a home. src/dialogs/hooks.cpp installs it into
// the program (install_dialog_hooks). Win32 only.
#pragma once

#ifdef _WIN32
#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

#include "app/todo_once.h"
#include "dialogs/audio_options_win32.h"
#include "dialogs/save_game.h"
#include "intro/intro.h"

namespace is::dialogs {

// The INSPACE.EXE words the game-start flow writes [DESIGN: kept here until M3].
struct Session {
    int wave = 0;            // DGROUP:0x91f8: the wave of a restored game, 0 for a new one
    int restored = 0;        // DGROUP:0x92e4: seg6:0x930a restored a game
    std::uint32_t game_id = 0;     // DGROUP:0x939a: seg10:0x804c(1), time()
    std::uint32_t game_date = 0;   // DGROUP:0x939e: seg10:0x804c(0), the packed local date
    int drive = 0;           // DGROUP:0x94ac: INI Drive - 'C'
    std::string pilot;       // DGROUP:0x380c: INI ThePlayer after command 1
    int demo_restore = 0;    // DGROUP:0x9516
    int player = 1;          // DGROUP:0x95bc outside state 0 (the intro keeps it in state 0)
    int size = 1;            // DGROUP:0x9156: INI Size as the program applied it
    int order_count = 0;     // DGROUP:0x921e: Order dialogs this run
    std::uint32_t key_hold = 0;  // DGROUP:0x3b94: keys are dropped until then
    bool keep_once = false;  // the kept ESC passes the hold once
    bool table_loaded = false;
    // DGROUP:0x3824, the 8 x 8 word table of ISPACE.DLL #5600 135 (seg10:0x38e0).
    std::array<std::array<std::int16_t, 8>, 8> table{};
};
Session& session();

// What src/dialogs keeps for the program's whole run. App holds one Program (app.h), made by
// App::make_parts() and alive to the program's end. No constructor written by hand
// (base/make_zeroed.h).
struct Program {
    Session session;             // session() gives it with the World's Size
    save::SaveGlobals save;      // the words a saved game holds that no other part keeps
    OptionsSession options;      // the Options and Audio Options dialogs'
    int ship_availability = -1;  // ISPACE.DLL DGROUP:0x1ac; -1: not computed yet
    std::function<void()> rate_settings;     // set_rate_settings_reader
    std::unique_ptr<intro::GameStart> flow;  // the intro's side of the game start, made by
                                             // install_dialog_hooks
    // Two objects: a text that both files log appears once for each.
    app::TodoOncePerText flow_todos;  // hooks.cpp's
    app::TodoOncePerText save_todos;  // save_game_win32.cpp's
};

// The session's drive DGROUP:0x94ac from the INI's Drive, as every accepted dialog sets it: the drive
// that the Navigation window opens on.
void take_drive_from_ini();

// seg10:0x82a2(cmd): ordinal 10 with its arguments and result tail; returns the result.
int dialog(int cmd);
// seg10:0x8568(arg): the Save Game step of Save & Exit, Save.. and the abort dialog.
int save_step(int arg);
// INI ShipPath resolved as ADR 0004 decision 4: the key's directory when it holds MASTER.SHP,
// else the asset directory's SHIPS\ (a key written for another machine or prefix), else the
// asset directory itself (a flat distribution) [DESIGN].
std::filesystem::path ship_dir();
// seg10:0xa96c on the program's INI and main window: the Command-mode prompt of the F12 key
// (dialogs_win32.h).
bool confirm_command_mode();
// seg2:0xd78's SC_CLOSE: the exit sequence of shell.md "Exit".
void exit_sequence();
// The private message 0x991, abort to the intro (shell.md "Exit", **Abort to the intro**).
void abort_sequence();

// seg10:0x7f18, the menu commands 0x68 and 0xc0: sound 0x6e, music (-2, 1), ordinal 10 command 0,
// seg6:0xb3e, seg10:0x7f88, DGROUP:0x1e50 = now and DGROUP:0x3b94 = now + 500, music (-3, 1)
// [BYTES seg10:0x7f22 seg10:0x7f2b seg10:0x7f34 seg10:0x7f4e seg10:0x7f52 seg10:0x7f7e].
void options_command();
// The program's seg6:0xb3e (the rate settings and INSPACE's MixChannels), installed by
// src/app/main.cpp.
void set_rate_settings_reader(std::function<void()> reader);

}  // namespace is::dialogs
#endif
