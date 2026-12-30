// The keys of a script: their names, and the window message a key of the keyboard sends. Portable.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace is::debug {

// The virtual key codes the debug run names itself (Win32's VK_*).
constexpr std::uint16_t kKeyShift = 0x10, kKeyCtrl = 0x11, kKeyAlt = 0x12, kKeyCapsLock = 0x14, kKeySpace = 0x20,
                        kKeyF12 = 0x7b;

// The key of a name, in any case: a ... z, 0 ... 9, f1 ... f12, the words of the table in keys.cpp
// (esc, enter, space, up, plus, ...) and vk00 ... vkff for any code. Nothing for another text.
std::optional<std::uint16_t> key_of(std::string_view name_in_any_case);
// The number in lower-case hex digits, as many as it needs.
std::string hex_digits(std::uint16_t number);
// The name key_of() takes back: the word, else vkNN.
std::string key_name(std::uint16_t vk);

// The message a key sends, with Win16's and Win32's shared numbers.
struct KeyMessage {
    std::uint32_t msg = 0;     // WM_KEYDOWN, WM_KEYUP, WM_SYSKEYDOWN or WM_SYSKEYUP
    std::uint32_t wparam = 0;  // the virtual key
    std::uint32_t lparam = 0;  // repeat count 1, scan code 0, bit 29 with Alt, bit 30 when the key
                               // was down before, bit 31 when it goes up
};
// `ctrl` and `alt` are the keys' states after the event. The SYS messages are those of Alt without
// Ctrl, Alt's own among them, and F10's.
KeyMessage key_message(std::uint16_t vk, bool down, bool was_down, bool ctrl, bool alt);

}  // namespace is::debug
