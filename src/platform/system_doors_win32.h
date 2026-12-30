// The doors of src/base/ on the system itself: what a player's run uses (ADR 0018 decision 3).
// The bodies are in system_doors_win32.cpp. Win32 only.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>

#include "base/calendar.h"
#include "base/clock.h"
#include "base/dialog_door.h"
#include "base/doors.h"
#include "base/input_state.h"

namespace is::platform {

// The monotonic high-resolution counter, counted from start(). Before start() it counts from 0
// with a frequency of 1, which no caller relies on.
class SystemClock final : public Clock {
public:
    void start();
    std::uint32_t now() const override;
    std::uint32_t since_boot() const override;  // GetTickCount
    void rest(Rest how, std::uint32_t ms) override;

private:
    std::int64_t frequency_ = 0, start_ = 0;
};

class SystemInput final : public InputState {
public:
    bool key_down(std::uint16_t vk) const override;
    bool key_down_in_message(std::uint16_t vk) const override;
    void lift_modifiers() override;
    PointerPosition pointer() const override;
    void move_pointer(int x, int y) override;
    std::optional<JoystickReading> joystick() const override;
};

class SystemDialogs final : public DialogDoor {
public:
    int box(const BoxRequest& r) override;
    int run(ModalDialog& d) override;
    std::optional<std::filesystem::path> pick_file(const PickRequest& r) override;
    void popup(const PopupRequest& r) override;
    bool modal_open() const override { return open_ > 0; }

private:
    int open_ = 0;  // the boxes, dialogs, pickers and menus whose loops are running, nested
};

// Gives the thread the state of every key, by virtual key code, as the message in hand finds it
// (SetKeyboardState): what the accelerators and a dialog's keys read. For a run whose keys come from a
// script.
void set_message_keys(const std::array<bool, 256>& down);

// Asks for the 1 ms timer grain while it lives (ADR 0001 decision 11).
class TimerGrain {
public:
    TimerGrain();
    ~TimerGrain();
    TimerGrain(const TimerGrain&) = delete;
    TimerGrain& operator=(const TimerGrain&) = delete;

private:
    bool on_ = false;
};

}  // namespace is::platform
