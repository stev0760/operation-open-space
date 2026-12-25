// The state of the input devices, asked for and not sent (ADR 0018 decision 5): held keys, the
// pointer and the joystick. Key and mouse messages do not come this way. Portable.
#pragma once

#include <cstdint>
#include <optional>

namespace is {

struct PointerPosition {
    int x = 0, y = 0;  // screen coordinates, physical pixels
};

struct JoystickReading {
    std::uint32_t x = 0, y = 0;     // 0 ... 65535
    std::uint32_t buttons = 0;      // bit i: button i + 1 is down
};

class InputState {
public:
    virtual ~InputState() = default;
    // The key is down at this moment (GetAsyncKeyState).
    virtual bool key_down(std::uint16_t vk) const = 0;
    // The key was down when the message in hand was sent (GetKeyState).
    virtual bool key_down_in_message(std::uint16_t vk) const = 0;
    // Shift, Ctrl, Alt, Caps Lock and Space count as up in the messages that follow
    // (SetKeyboardState).
    virtual void lift_modifiers() = 0;
    virtual PointerPosition pointer() const = 0;
    virtual void move_pointer(int x, int y) = 0;
    // The first joystick; nothing when there is none or it does not answer.
    virtual std::optional<JoystickReading> joystick() const = 0;
};

}  // namespace is
