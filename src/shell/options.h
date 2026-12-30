// The port's command line and the choice of the asset directory. Portable.
//
//   inspace.exe [--game <dir>] [--ini <path>]
//   inspace.exe --install <source> [--to <dir>] [--ini <path>]
//
// --game names the asset directory; the directory of the executable wins when it holds the
// game's modules (ADR 0002, decision 1). --ini names INSPACE.INI and wins over ADR 0004's
// other locations (decision 2) [DESIGN]. The original's own command line, DEMO or
// PLAY compared with the whole upper-cased line (shell.md "Start-up" step 20), is not read
// [OPEN] (M3, with the DEMO and PLAY handlers 0x9f0 and 0x9fa and the demo game).
// --install runs the port's install step (ADR 0008 decision 1, src/install) from the install
// set <source> (a directory with INSTALL.INI, or that file) and exits; --to gives the
// directory the components dialog proposes (the original proposes C:\SPACE\) [DESIGN].
//
// The debug mode (ADR 0018 decision 8), in every build and reached from here alone [DESIGN]:
//   inspace.exe [--game <dir>] --ini <path> --script <file> [--state-log <file>] [--record <file>]
//               [--seed <hex>] [--trial-day <n>] [--window [--pace <n>]]
// --script runs the game by a script (src/debug/script.h) on a clock that waits for nothing, with
// nobody at the keyboard and no window; everything it writes lies in the INI's directory, but for the
// files the line names, and none of it in the game's directory. --state-log writes the state log (src/debug/state_log.h) and --seed gives
// every srand of the clock's word that word instead; both work in a player's run too. --record writes
// what was delivered, as a script. --window shows the run's window, --pace at n times the real time.
// --trial-day gives the edition check that day of the trial, 1 the first, for the one the date gives
// (ADR 0008 decision 5); it works in a player's run too, and makes no copy a registered one.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace is::assets {
class GameFiles;
}

namespace is::shell {

struct Options {
    std::optional<std::filesystem::path> game_dir;
    std::optional<std::filesystem::path> ini;
    std::optional<std::filesystem::path> install;  // --install <source>
    std::optional<std::filesystem::path> to;       // --to <dir>, only with --install
    // ---- the debug mode
    std::optional<std::filesystem::path> script;     // --script <file>
    std::optional<std::filesystem::path> state_log;  // --state-log <file>
    std::optional<std::filesystem::path> record;     // --record <file>, only with --script
    std::optional<std::uint16_t> seed;               // --seed <1 to 4 hex digits>
    std::optional<int> trial_day;                    // --trial-day <n>, 1 ... 32767
    bool window = false;                             // --window, only with --script
    std::optional<int> pace;                         // --pace <n>, 1 ... 1000, only with --window; 1 without
};

struct OptionsResult {
    Options options;
    std::string error;  // empty when the line parsed; otherwise a UTF-8 message
    // --script is among the arguments, whether or not the line parsed: nobody is there to click a
    // message box away.
    bool unattended = false;
};

// Parses the arguments after the program name. Each option but --window takes the next argument as
// its value; an option given twice, an unknown argument or a missing value is an error. Every
// option is optional. --to needs --install, --script needs --ini, --record and --window need
// --script, --pace needs --window; --install excludes --game and the debug mode; no two of --ini,
// --script, --state-log and --record name one file.
OptionsResult parse_options(const std::vector<std::filesystem::path>& args);

// Whether the file, which need not exist, lies in the directory or below it.
bool lies_in(const std::filesystem::path& file, const std::filesystem::path& directory);

// The files the installer puts in the game directory, by which ADR 0002 decision 1 recognises
// one: INSPACE.EXE, ISPACE.DLL and IGRAPHIC.DLL.
bool holds_game_modules(const assets::GameFiles& files);

// ADR 0002 decision 1: the executable's directory when it holds the game's modules, else the
// named directory. nullopt when neither does (an unreadable directory counts as not holding
// them); `why` then says what was tried, in UTF-8.
std::optional<std::filesystem::path> choose_asset_dir(
    const std::filesystem::path& exe_dir, const std::optional<std::filesystem::path>& named,
    std::string* why = nullptr);

}  // namespace is::shell
