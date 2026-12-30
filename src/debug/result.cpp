#include "debug/result.h"

#include <utility>

namespace is::debug {

const char* outcome_word(Outcome o) {
    switch (o) {
    case Outcome::kEnded: return "ended";
    case Outcome::kRefused: return "refused";
    case Outcome::kCheckFailed: return "check-failed";
    case Outcome::kStuck: return "stuck";
    case Outcome::kLimit: return "limit";
    case Outcome::kBadScript: return "bad-script";
    case Outcome::kFatal: return "fatal";
    case Outcome::kClosed: return "closed";
    case Outcome::kUnanswered: return "unanswered";
    case Outcome::kBroken: return "broken";
    }
    return "";
}

int exit_code(Outcome o) {
    switch (o) {
    case Outcome::kEnded: return 0;
    case Outcome::kRefused: return 2;
    case Outcome::kCheckFailed: return 10;
    case Outcome::kStuck: return 11;
    case Outcome::kLimit: return 12;
    case Outcome::kBadScript: return 13;
    case Outcome::kFatal: return 14;
    case Outcome::kClosed: return 15;
    case Outcome::kUnanswered: return 16;
    case Outcome::kBroken: return 17;
    }
    return 14;
}

RunResult result_at(Outcome outcome, std::string detail, std::uint32_t start, std::uint32_t tick, std::uint64_t frames) {
    RunResult r;
    r.outcome = outcome;
    r.detail = std::move(detail);
    r.tick = tick;
    r.elapsed = tick - start;
    r.frames = frames;
    return r;
}

std::string result_line(const RunResult& r) {
    std::string line = std::string("debug run: ") + outcome_word(r.outcome) + " after " + std::to_string(r.elapsed) +
                       " ms and " + std::to_string(r.frames) + " frames, at tick " + std::to_string(r.tick);
    if (!r.detail.empty()) line += ": " + r.detail;
    return line;
}

}  // namespace is::debug
