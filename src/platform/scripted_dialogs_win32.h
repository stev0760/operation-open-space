// The door to boxes, dialogs, file pickers and popup menus for a debug run: a script answers them, no
// message loop runs and no real time passes (ADR 0018 decision 6). Win32 only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include <filesystem>
#include <functional>
#include <optional>
#include <string>

#include "base/clock.h"
#include "base/dialog_door.h"
#include "debug/answers.h"
#include "debug/event.h"

namespace is::platform {

// One act on a control of `window`, with the messages that the user's hand on the control would send
// to the window. Returns empty, or why it cannot be: the window has no such control, row or position.
// A control that is disabled stands as it is, as under a click. The window may be gone afterwards.
std::string act_on(HWND window, const debug::ControlAct& act);

// Finds each answer in the script's when the question comes. A dialog opens without a loop, the
// answer's acts go to it in their order, and with each the commands it posts to itself; no message of
// another window is handled meanwhile. A question without an answer gets the least one: the box's
// least button (debug/answers.h), the dialog's Cancel, no file, no menu item.
class ScriptedDialogs final : public DialogDoor {
public:
    // What the debug run is told; every function is set.
    struct Host {
        // An answer was found, at the clock's tick of the question: before its own time passes and
        // before its acts, for the record.
        std::function<void(const debug::Answer&)> given;
        // The question `what` ("dialog 244") has no answer.
        std::function<void(const std::string& what)> unanswered;
        // An answer that cannot be given: a button the box does not have, a control the dialog does
        // not have, a dialog that is still open after the last act.
        std::function<void(const std::string& why)> misfit;
        // One line for each question.
        std::function<void(const std::string& line)> log;
    };
    // Both are the debug run's and outlive this door.
    ScriptedDialogs(debug::AnswerBook& book, ManualClock& clock, Host host);

    int box(const BoxRequest& r) override;
    int run(ModalDialog& d) override;
    std::optional<std::filesystem::path> pick_file(const PickRequest& r) override;
    void popup(const PopupRequest& r) override;

private:
    // The answer to a question, its time passed; null without one.
    const debug::Answer* answer_to(debug::Asked asked, const std::string& name, int dialog, const std::string& what);
    // The acts of an answer on the open dialog, or without one its Cancel.
    void answer_dialog(ModalDialog& d, HWND window, const debug::Answer* answer, const std::string& what);
    void log_answer(const std::string& what, const debug::Answer* answer, int result);

    debug::AnswerBook& book_;
    ManualClock& clock_;
    Host host_;
};

}  // namespace is::platform
#endif
