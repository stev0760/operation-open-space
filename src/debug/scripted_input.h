// The input devices of a debug run (ADR 0018 decision 5): they stand as the delivered events have
// left them, and nothing of the machine's keyboard, mouse or joystick reaches the program. Portable.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "base/input_state.h"
#include "debug/event.h"

namespace is::debug {

class ScriptedInput final : public InputState {
public:
    static constexpr std::size_t kKeys = 256;

    // ---- what the program asks (InputState)
    bool key_down(std::uint16_t vk) const override;
    bool key_down_in_message(std::uint16_t vk) const override;
    void lift_modifiers() override;  // the messages' state only, as SetKeyboardState
    PointerPosition pointer() const override { return pointer_; }
    void move_pointer(int x, int y) override { pointer_ = {x, y}; }
    std::optional<JoystickReading> joystick() const override { return joystick_; }

    // ---- what the debug run sets, before it hands the event to the program
    // Returns whether the key was down before; a code of 256 or more changes nothing.
    bool set_key(const KeyEvent& e);
    void set_joystick(const std::optional<JoystickReading>& reading) { joystick_ = reading; }
    // The state of every key for the messages, which the Win32 side gives to the system before it
    // hands a key message to the accelerators.
    const std::array<bool, kKeys>& message_state() const { return in_message_; }

private:
    std::array<bool, kKeys> held_{};        // GetAsyncKeyState
    std::array<bool, kKeys> in_message_{};  // GetKeyState: held_, but for what lift_modifiers lifted
    PointerPosition pointer_;
    std::optional<JoystickReading> joystick_;
};

}  // namespace is::debug
