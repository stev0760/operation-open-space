// The text helpers of the readers and writers that follow a Python reference (re/isre).
// Portable.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace is::fmt {

// Python's str.isspace over cp1252 text: the C0 separators 0x1C-0x1F and NBSP count.
inline bool py_space(char c) {
    const auto u = static_cast<std::uint8_t>(c);
    return (u >= 0x09 && u <= 0x0D) || (u >= 0x1C && u <= 0x20) || u == 0xA0;
}

// Python's str.strip over cp1252 text.
inline std::string py_strip(const std::string& s) {
    std::size_t a = 0, z = s.size();
    while (a < z && py_space(s[a])) ++a;
    while (z > a && py_space(s[z - 1])) --z;
    return s.substr(a, z - a);
}

}  // namespace is::fmt
