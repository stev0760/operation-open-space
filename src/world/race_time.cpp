#include "world/race_time.h"

namespace is::world {

namespace {

// seg6:0xef8 in decimal, with a '0' before a single digit.
std::string two_digits(std::uint32_t n) { return (n < 10 ? "0" : "") + std::to_string(n); }

}  // namespace

std::string race_time(RaceTimeForm form, std::uint32_t frames, std::string_view seconds_word) {
    const bool clock = form == RaceTimeForm::kClock;
    if (frames == 0) return clock ? "---:---:---  " : "---.---  ";  // DGROUP:0xaea, DGROUP:0xae0
    std::uint32_t ms = frames * 278u / 10u;
    std::string text;
    if (clock) {
        text = two_digits(ms / 60000u) + ":";
        ms %= 60000u;
    }
    const std::uint32_t seconds = ms / 1000u;
    text += (clock ? two_digits(seconds) + ":" : std::to_string(seconds) + ".") + two_digits(ms % 1000u / 10u);
    if (form == RaceTimeForm::kSecondsWord) text += " " + std::string(seconds_word);
    if (clock) text += "  ";
    return text;
}

}  // namespace is::world
