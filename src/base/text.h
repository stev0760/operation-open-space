// Tests on byte strings. Portable; includes the standard library only.
#pragma once

#include <string_view>

namespace is {

// seg16:0x5f0e(s, tail): whether s ends with tail, case-sensitive; a tail longer than s is
// false, where the original has no length guard and reads before s [BYTES seg16:0x5f0e]
// (verified claim 100) [DESIGN].
constexpr bool ends_with(std::string_view s, std::string_view tail) {
    return tail.size() <= s.size() && s.substr(s.size() - tail.size()) == tail;
}

}  // namespace is
