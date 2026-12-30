#include "debug/keys.h"

#include <array>
#include <charconv>
#include <cstddef>
#include <system_error>

#include "base/ascii.h"
#include "base/text.h"

namespace is::debug {

namespace {

struct KeyWord {
    std::string_view word;
    std::uint16_t vk = 0;
};

constexpr std::uint16_t kKeyF10 = 0x79;

// The keys with a word of their own, by Win32's virtual key codes. The letters and the digits are
// their own words.
// clang-format off
constexpr std::array<KeyWord, 47> kKeyTable = {{
    {"esc", 0x1b}, {"enter", 0x0d}, {"space", kKeySpace}, {"tab", 0x09}, {"backspace", 0x08},
    {"delete", 0x2e}, {"insert", 0x2d}, {"home", 0x24}, {"end", 0x23}, {"pageup", 0x21}, {"pagedown", 0x22},
    {"up", 0x26}, {"down", 0x28}, {"left", 0x25}, {"right", 0x27},
    {"shift", kKeyShift}, {"ctrl", kKeyCtrl}, {"alt", kKeyAlt}, {"capslock", kKeyCapsLock}, {"pause", 0x13},
    {"plus", 0x6b}, {"minus", 0x6d}, {"multiply", 0x6a}, {"divide", 0x6f}, {"decimal", 0x6e},
    {"num0", 0x60}, {"num1", 0x61}, {"num2", 0x62}, {"num3", 0x63}, {"num4", 0x64},
    {"num5", 0x65}, {"num6", 0x66}, {"num7", 0x67}, {"num8", 0x68}, {"num9", 0x69},
    {"f1", 0x70}, {"f2", 0x71}, {"f3", 0x72}, {"f4", 0x73}, {"f5", 0x74}, {"f6", 0x75},
    {"f7", 0x76}, {"f8", 0x77}, {"f9", 0x78}, {"f10", kKeyF10}, {"f11", 0x7a}, {"f12", 0x7b},
}};
// clang-format on

// The prefix of a key named by its code.
constexpr std::string_view kCodePrefix = "vk";

// 'A' ... 'Z' and '0' ... '9', whose codes are the characters themselves.
bool is_letter_or_digit(std::uint16_t vk) { return (vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'); }

}  // namespace

std::optional<std::uint16_t> key_of(std::string_view name_in_any_case) {
    const std::string name = case_rule(std::string(name_in_any_case), 0);  // lower case
    if (name.size() == 1) {
        const auto vk = static_cast<std::uint16_t>(static_cast<unsigned char>(ascii_upper(name.front())));
        return is_letter_or_digit(vk) ? std::optional<std::uint16_t>(vk) : std::nullopt;
    }
    for (const KeyWord& key : kKeyTable)
        if (key.word == name) return key.vk;
    if (name.size() != kCodePrefix.size() + 2 || name.compare(0, kCodePrefix.size(), kCodePrefix) != 0)
        return std::nullopt;
    std::uint16_t vk = 0;
    const char* const end = name.data() + name.size();
    const auto [stop, error] = std::from_chars(name.data() + kCodePrefix.size(), end, vk, 16);
    return error == std::errc() && stop == end ? std::optional<std::uint16_t>(vk) : std::nullopt;
}

std::string hex_digits(std::uint16_t number) {
    std::array<char, 4> digits{};
    const auto [stop, error] = std::to_chars(digits.data(), digits.data() + digits.size(), number, 16);
    return std::string(digits.data(), error == std::errc() ? stop : digits.data());
}

std::string key_name(std::uint16_t vk) {
    if (vk >= 'A' && vk <= 'Z') return std::string(1, static_cast<char>(vk - 'A' + 'a'));
    if (is_letter_or_digit(vk)) return std::string(1, static_cast<char>(vk));
    for (const KeyWord& key : kKeyTable)
        if (key.vk == vk) return std::string(key.word);
    const std::string code = hex_digits(vk);
    return std::string(kCodePrefix) + (code.size() < 2 ? "0" : "") + code;
}

KeyMessage key_message(std::uint16_t vk, bool down, bool was_down, bool ctrl, bool alt) {
    constexpr std::uint32_t kKeyDown = 0x100, kKeyUp = 0x101, kSysKeyDown = 0x104, kSysKeyUp = 0x105;
    constexpr std::uint32_t kRepeatOne = 1, kWithAlt = 1u << 29, kWasDown = 1u << 30, kGoesUp = 1u << 31;
    const bool sys = vk == kKeyF10 || ((alt || vk == kKeyAlt) && !ctrl);
    KeyMessage m;
    m.wparam = vk;
    m.lparam = kRepeatOne | (alt ? kWithAlt : 0u);
    if (down) {
        m.msg = sys ? kSysKeyDown : kKeyDown;
        m.lparam |= was_down ? kWasDown : 0u;
    } else {
        m.msg = sys ? kSysKeyUp : kKeyUp;
        m.lparam |= kWasDown | kGoesUp;
    }
    return m;
}

}  // namespace is::debug
