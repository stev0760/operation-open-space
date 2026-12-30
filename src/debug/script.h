// A debug run's script (ADR 0018 decisions 6 and 8): a text of lines that says everything the run
// needs beside the game's own files, the INI and the saved games. docs/debug-mode.md has the grammar.
// The reader takes any bytes: it bounds the file, each line and each number, and names the line and
// the reason of what it refuses. Portable.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "debug/event.h"

namespace is::debug {

// The first line of every script.
inline constexpr std::string_view kScriptMagic = "open-space script 1";

// The bounds of a script.
constexpr std::size_t kMaxScriptBytes = std::size_t{32} * 1024 * 1024;
constexpr std::size_t kMaxLineBytes = 1000;
constexpr std::size_t kMaxTextBytes = 260;     // a quoted text
constexpr std::size_t kMaxEvents = 1'000'000;  // the events, the answers and their acts together
constexpr std::uint32_t kMaxScriptMs = 0x7fffffff;  // from the start tick to the last line's
// How long the clock may pass before an answer. The time passes inside one call of the program, in which
// the run looks at no limit.
constexpr std::uint32_t kMostAnswerMs = 3'600'000;
// A script without an end line ends this long after the check for a hang (ScriptHeader::stuck_ms) would
// have ended it: a script that a crash cut off must not call a game that stands still a good end.
constexpr std::uint32_t kTailMs = 60'000;

// A date and a time of day, as the player's clock on the wall shows it.
struct WallTime {
    int year = 2001, month = 1, day = 3;  // month 1 ... 12
    int hour = 12, minute = 30, second = 0;
};

// The directory tree the waves are built from: a directory of the machine that the program sees as
// the root of a drive, so that nothing depends on where it lies.
struct DriveTree {
    char letter = 'T';  // C ... Z
    std::string directory;  // UTF-8, as written; a relative one starts at the script's directory
};

enum class Unanswered : std::uint8_t {
    kLeast,  // the least button, the dialog's Cancel, no file, no menu item; a line in the log
    kStop,   // the run ends
};

struct ScriptHeader {
    std::uint32_t start_tick = 0;
    WallTime date;
    int screen_w = 1024, screen_h = 768;
    std::optional<std::uint32_t> limit_ms;      // clock time from the start tick
    std::optional<std::uint64_t> limit_frames;  // frames the program ran
    std::uint32_t stuck_ms = 60'000;            // run_loop.h LoopLimits
    std::optional<std::uint16_t> seed;          // every srand of the clock's word takes this one
    std::optional<int> trial_day;               // the edition check takes this day of the trial (--trial-day)
    std::optional<DriveTree> tree;
    Unanswered unanswered = Unanswered::kLeast;
    bool invariants = false;  // the World's invariants are checked after every frame
};

struct Script {
    ScriptHeader header;
    std::vector<Event> events;    // in the order of their ticks; the last one is an EndEvent
    std::vector<Answer> answers;  // in the order of the lines
};

struct ScriptResult {
    std::optional<Script> script;  // empty when it could not be read
    int line = 0;                  // the line of the fault, 0 when it is the whole file's
    std::string reason;
};
ScriptResult parse_script(std::string_view text);
// The file at `path`, parsed. A file that does not open or is too long is a fault of line 0.
ScriptResult load_script(const std::filesystem::path& path);

}  // namespace is::debug
