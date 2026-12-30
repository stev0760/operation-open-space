#include "debug/scripted_input.h"

#include "debug/keys.h"

namespace is::debug {

bool ScriptedInput::key_down(std::uint16_t vk) const { return vk < kKeys && held_[vk]; }

bool ScriptedInput::key_down_in_message(std::uint16_t vk) const { return vk < kKeys && in_message_[vk]; }

void ScriptedInput::lift_modifiers() {
    for (const std::uint16_t vk : {kKeyShift, kKeyCtrl, kKeyAlt, kKeyCapsLock, kKeySpace}) in_message_[vk] = false;
}

bool ScriptedInput::set_key(const KeyEvent& e) {
    if (e.vk >= kKeys) return false;
    const bool was_down = held_[e.vk];
    held_[e.vk] = e.down;
    in_message_[e.vk] = e.down;
    return was_down;
}

}  // namespace is::debug
