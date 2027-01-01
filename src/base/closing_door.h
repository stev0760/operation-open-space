// A door in front of another that tells of every box and dialog that has closed (ADR 0018 decision 6).
// Windows gives the window that owned it the activation back, and the main window's palette message then
// has it painted [BYTES seg2:0x5cb-0x607]: the program does its part here, in a player's run and in a debug
// run alike. Portable.
#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <utility>

#include "base/dialog_door.h"

namespace is {

class ClosingDoor final : public DialogDoor {
public:
    // Called after the answer, before the caller has it, with the owner of what has closed.
    using Closed = std::function<void(const void* owner)>;

    // `inner` is borrowed: nothing calls this door after `inner` has gone, unless lead_to has put another in its place.
    ClosingDoor(DialogDoor& inner, Closed closed) : inner_(&inner), closed_(std::move(closed)) {}
    // Puts another door behind this one: a debug run's.
    void lead_to(DialogDoor& inner) { inner_ = &inner; }

    // A box or a dialog that could not open (0, -1) has taken nothing from its owner.
    int box(const BoxRequest& r) override {
        const int button = inner_->box(r);
        if (button != 0) closed_(r.owner);
        return button;
    }
    int run(ModalDialog& d) override {
        const int result = inner_->run(d);
        if (result != -1) closed_(d.owner_window());
        return result;
    }
    // The picker is the port's own and has no counterpart in the game. A popup menu changes no activation, so
    // its end paints nothing.
    std::optional<std::filesystem::path> pick_file(const PickRequest& r) override { return inner_->pick_file(r); }
    void popup(const PopupRequest& r) override { inner_->popup(r); }
    bool modal_open() const override { return inner_->modal_open(); }

private:
    DialogDoor* inner_ = nullptr;  // never null: the constructor takes a reference
    Closed closed_;
};

}  // namespace is
