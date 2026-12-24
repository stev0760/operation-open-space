// ASCII letters, by code and without the locale. Portable; includes the standard library only.
#pragma once

namespace is {

// 'a' ... 'z' only: a byte of 0x80 and above is no letter here.
constexpr bool is_ascii_lower(char c) { return c >= 'a' && c <= 'z'; }
// The upper-case letter of 'a' ... 'z'; every other byte as it is.
constexpr char ascii_upper(char c) { return is_ascii_lower(c) ? static_cast<char>(c - 0x20) : c; }

}  // namespace is
