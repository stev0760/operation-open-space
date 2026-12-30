// The state log of a run (--state-log): one line for each frame the program ran, with the clock, the
// screen state and the digest of each part of the World, and a record at each wave's end. It is text,
// one fact per line, so that tools/debug/compare_state_logs.py finds the first difference of two
// runs. Portable.
//
//   open-space state log 1
//   parts random objects ships ...
//   f FRAME TICK STATE HEX HEX ...            a frame: FRAME counts from 1, HEX is one part's digest
//   s TICK FROM TO                            the screen state changed
//   w WAVE TICK FRAME name=value ... HEX ...  a wave ended: world::WaveSummary, then the digests; the
//                                             ambulance's visit and the help window do not end one
//   b NAME TICK FRAME POOL REC                an invariant did not hold after this frame
//                                             (world/invariants.h); -1 -1 when no record broke it
//   e WORD TICK FRAME                         the run ended (result.h outcome_word); a player's run,
//                                             and one that crashed, has no such line
//
// The numbers are decimal, the digests eight lower-case hex digits. A line ends in LF alone. A step
// that gives several lines gives them in this order. The file is flushed at a wave's end and at the
// run's; a crash loses what came after.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

#include "platform/unique_file.h"
#include "world/invariants.h"
#include "world/state_digest.h"

namespace is::debug {

inline constexpr std::string_view kStateLogMagic = "open-space state log 1";

// Where the program stands after a step.
struct LoggedStep {
    std::uint32_t tick = 0;
    std::uint64_t frames = 0;  // that it ran so far
    int state = 0;             // shell::StateId
};

class StateLog {
public:
    // Opens the file and writes the first two lines; false when it cannot.
    bool open(const std::filesystem::path& path);
    // Whether step() would write anything for `s`: a frame ran since the last step, or the state is
    // another. The caller makes the digests only then.
    bool wants(const LoggedStep& s) const { return s.frames != last_.frames || s.state != last_.state; }
    void step(const LoggedStep& s, const world::WorldDigest& d, const world::WaveSummary& w);
    void broken(const world::Breach& b, const LoggedStep& s);
    // Writes the last line and closes the file; a step after it writes nothing.
    void end(std::string_view word, const LoggedStep& s);
    // Closes the file without a last line, for a player's run.
    void close();
    // A write failed: nothing more is written, and the program says so once the file is closed.
    bool failed() const { return failed_; }

private:
    void wave_ended(const LoggedStep& s, const world::WorldDigest& d, const world::WaveSummary& w);
    void write(std::string line);
    void flush();
    platform::UniqueFile file_;
    LoggedStep last_;
    bool in_wave_ = false;  // a wave began and has not ended
    bool failed_ = false;
};

}  // namespace is::debug
