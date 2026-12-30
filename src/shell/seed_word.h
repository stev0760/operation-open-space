// The seed of a run as a person writes it: --seed on the command line and `set seed` in a script
// (ADR 0018). Portable.
#pragma once

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <system_error>

namespace is::shell {

// The word of one to four hex digits, in any case and without a prefix; nothing for another text.
inline std::optional<std::uint16_t> seed_word(std::string_view digits) {
    constexpr std::size_t kMostDigits = 4;
    std::uint16_t seed = 0;
    const char* const begin = digits.data();
    const char* const end = begin + digits.size();
    const auto [stop, error] = std::from_chars(begin, end, seed, 16);
    if (digits.size() > kMostDigits || stop != end || error != std::errc()) return std::nullopt;
    return seed;
}

}  // namespace is::shell
