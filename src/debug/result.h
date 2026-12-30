// How a debug run ends (ADR 0018 decisions 4 and 8): the outcome, its line in the log and the
// program's exit code. Portable.
#pragma once

#include <cstdint>
#include <string>

namespace is::debug {

enum class Outcome : std::uint8_t {
    kEnded,        // the script ran to its end, with the game as the end line expects it
    kRefused,      // the run could not start: the command line, a file it names, the window
    kCheckFailed,  // a check of the script did not hold
    kStuck,        // nothing was due and no input was left, or the clock stood still
    kLimit,        // the script's limit was reached before its end
    kBadScript,    // the script could not be read
    kFatal,        // an exception left the program or one of its window procedures
    kClosed,       // the program's window closed before the script's end
    kUnanswered,   // a question had no answer that fits
    kBroken,       // an invariant of the World did not hold after a frame (world/invariants.h)
};

// The word of the result line and of the state log's last line.
const char* outcome_word(Outcome o);
// 0 for kEnded and 2 for kRefused, which a run without a script gives too; 10 ... 17 for the others
// in the order above. No other end of the program gives 10 ... 17.
int exit_code(Outcome o);

struct RunResult {
    Outcome outcome = Outcome::kEnded;
    std::string detail;         // what did not hold, the line and the reason, ...; empty for kEnded
    std::uint32_t tick = 0;     // the clock at the end
    std::uint32_t elapsed = 0;  // the clock's milliseconds since the script's start tick
    std::uint64_t frames = 0;   // the frames the program ran
};
// The result of a run that began at the tick `start` and stands at `tick`.
RunResult result_at(Outcome outcome, std::string detail, std::uint32_t start, std::uint32_t tick, std::uint64_t frames);
// "debug run: ended after 61000 ms and 2196 frames, at tick 61000", with ": " and the detail when
// there is one. No line end.
std::string result_line(const RunResult& r);

}  // namespace is::debug
