// The door to what stops the program and waits for the user: a message box, a dialog, a file
// picker, a popup menu (ADR 0018 decision 6). A window handle passes as void*. Portable.
#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace is {

struct BoxRequest {
    const char* name = "";  // which box it is, for a script and its log: one name per call site
    void* owner = nullptr;
    std::wstring text;
    std::wstring caption;
    unsigned flags = 0;     // MB_*
};

struct PickRequest {
    const char* name = "";
    void* owner = nullptr;
    std::wstring title;
    std::wstring filter;    // pairs of a label and patterns, each ended by a NUL
    std::wstring file;      // the name the picker starts with
};

struct PopupRequest {
    const char* name = "";
    void* owner = nullptr;  // gets the choice as WM_COMMAND
    void* menu = nullptr;   // HMENU of the popup, borrowed
    int x = 0, y = 0;       // screen coordinates
};

// A dialog that is one object: its controls, its procedure and its result.
class ModalDialog {
public:
    virtual ~ModalDialog() = default;
    // The template's number.
    virtual int dialog_id() const = 0;
    // The window that it stands on, which the system makes active again when it closes; null for none.
    virtual const void* owner_window() const = 0;
    // Opens it with the system's own message loop and returns its result. Only a DialogDoor calls it.
    virtual int run_modal() = 0;
    // Opens it without a loop and returns its window, null on failure: a script then sends the
    // commands of its controls until ended().
    virtual void* open_modeless() = 0;
    virtual bool ended() const = 0;
    virtual int result() const = 0;
};

class DialogDoor {
public:
    virtual ~DialogDoor() = default;
    virtual int box(const BoxRequest& r) = 0;  // the button, ID*
    virtual int run(ModalDialog& d) = 0;       // the dialog's result, -1 when it cannot open
    virtual std::optional<std::filesystem::path> pick_file(const PickRequest& r) = 0;
    virtual void popup(const PopupRequest& r) = 0;
    // True while one of the calls above runs a message loop of its own: the program's windows
    // still get messages then, with the caller of the box on the stack below. A door that
    // answers from a script runs no loop and says false.
    virtual bool modal_open() const { return false; }
};

// Opens `d` through `door`; -1 without a door, as for a dialog that cannot open.
inline int run_through(DialogDoor* door, ModalDialog& d) { return door != nullptr ? door->run(d) : -1; }

}  // namespace is
