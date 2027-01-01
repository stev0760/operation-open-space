// A race's times as text, seg11:0x4928: the race display, the activity text, the debriefing and the help print
// them with it (docs/re/races.md "The race display"). Portable.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace is::world {

// The string that kSecondsWord adds, 12511 "SECONDS" [BYTES seg11:0x4abf] [BYTES ENG_LANG.DLL STRING 782].
constexpr int kStrSeconds = 12511;

// The routine's first argument.
enum class RaceTimeForm : std::uint8_t {
    kClock,        // 0: "00:22:51  ", minutes, seconds and hundredths with two blanks behind
    kSecondsWord,  // 1: "22.51 SECONDS", the seconds not split into minutes
    kSeconds,      // 2: "22.51"
};

// seg11:0x4928(form, frames, buffer) [BYTES seg11:0x4935-0x4af4]: a frame counts 27.8 ms, and the hundredths are
// cut, not rounded. 0 frames is no time and gives dashes. The product wraps in 32 bits, as the original's.
// `seconds_word` is string 12511; only kSecondsWord reads it.
std::string race_time(RaceTimeForm form, std::uint32_t frames, std::string_view seconds_word = {});
// The form that the race display and the debriefing's tables use.
inline std::string race_clock(std::uint32_t frames) { return race_time(RaceTimeForm::kClock, frames); }

}  // namespace is::world
