// Rules on byte strings. Portable; includes the standard library only.
#pragma once

#include <string>
#include <string_view>

namespace is {

// seg16:0x5f0e(s, tail): whether s ends with tail, case-sensitive; a tail longer than s is
// false, where the original has no length guard and reads before s [BYTES seg16:0x5f0e]
// (verified claim 100) [DESIGN].
constexpr bool ends_with(std::string_view s, std::string_view tail) {
    return tail.size() <= s.size() && s.substr(s.size() - tail.size()) == tail;
}

// seg11:0x3fd4(text, mode) [BYTES seg11:0x3fd4-0x4106]: mode 0 lower-cases A ... Z, mode 1
// upper-cases a ... z; modes 2 and 3 upper-case the first letter and lower-case the rest, a
// letter after a space (mode 2), after " I " (modes 2 and 3: modes 0 and 1 force the flag at the
// head of every iteration) and, in mode 3, the first letter after '.', '!', CR or LF and the
// spaces that follow staying upper; the character after a '(' is left alone in every mode. The
// compares are signed, so bytes from 0x80 stay as they are [BYTES seg11:0x3fef seg11:0x4019
// seg11:0x402b seg11:0x40d4].
std::string case_rule(std::string s, int mode);

}  // namespace is
