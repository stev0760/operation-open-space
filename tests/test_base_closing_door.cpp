// The door that tells of every box and dialog that has closed (src/base/closing_door.h).
#include "base/closing_door.h"

#include <string>
#include <vector>

#include "doctest.h"
#include "door_fakes.h"

namespace {

// A window's handle stands for the window.
int main_window = 0, other_window = 0;

struct OwnedDialog final : is::ModalDialog {
    const void* stands_on = &main_window;
    int dialog_id() const override { return 244; }
    const void* owner_window() const override { return stands_on; }
    int run_modal() override { return 0; }
    void* open_modeless() override { return nullptr; }
    bool ended() const override { return true; }
    int result() const override { return 0; }
};

struct Rig {
    doortest::FakeDialogDoor inner;
    std::vector<const void*> closed;
    is::ClosingDoor door{inner, [this](const void* owner) { closed.push_back(owner); }};
};

is::BoxRequest box_on(void* owner) {
    is::BoxRequest r;
    r.name = "box";
    r.owner = owner;
    return r;
}

}  // namespace

TEST_CASE("closing door: a dialog tells of its end once, with its owner and whatever its result") {
    Rig r;
    r.inner.results = {0, 1, 0x251};
    OwnedDialog d;
    CHECK(r.door.run(d) == 0);  // cancelled
    CHECK(r.closed == std::vector<const void*>{&main_window});
    CHECK(r.door.run(d) == 1);
    d.stands_on = &other_window;
    CHECK(r.door.run(d) == 0x251);
    CHECK(r.closed == std::vector<const void*>{&main_window, &main_window, &other_window});
    CHECK(r.inner.dialogs == std::vector<int>{244, 244, 244});
}

TEST_CASE("closing door: a box tells of its end, with the answer No as with Yes") {
    Rig r;
    r.inner.answer = 7;  // IDNO
    CHECK(r.door.box(box_on(&main_window)) == 7);
    r.inner.answer = 6;  // IDYES
    CHECK(r.door.box(box_on(nullptr)) == 6);
    CHECK(r.closed == std::vector<const void*>{&main_window, nullptr});
}

TEST_CASE("closing door: what did not open, a picker and a popup menu tell of nothing") {
    Rig r;
    OwnedDialog d;
    CHECK(r.door.run(d) == -1);  // the door behind has no result: it could not open
    r.inner.answer = 0;
    CHECK(r.door.box(box_on(&main_window)) == 0);
    is::PickRequest pick;
    pick.owner = &main_window;
    CHECK_FALSE(r.door.pick_file(pick));
    is::PopupRequest popup;
    popup.owner = &main_window;
    r.door.popup(popup);
    CHECK(r.inner.picks.size() == 1);
    CHECK(r.inner.popups.size() == 1);
    CHECK_FALSE(r.door.modal_open());
    CHECK(r.closed.empty());
}

namespace {

// A dialog's procedure opens a box on the dialog through the same door.
struct AskingDoor final : is::DialogDoor {
    is::DialogDoor* front = nullptr;
    int box(const is::BoxRequest&) override { return 1; }
    int run(is::ModalDialog&) override { return front->box(box_on(&other_window)); }
    std::optional<std::filesystem::path> pick_file(const is::PickRequest&) override { return std::nullopt; }
    void popup(const is::PopupRequest&) override {}
    bool modal_open() const override { return true; }
};

}  // namespace

TEST_CASE("closing door: a box on a dialog closes before the dialog, each with its own owner") {
    Rig r;
    AskingDoor asking;
    asking.front = &r.door;
    r.door.lead_to(asking);  // another door behind it, as a debug run has
    OwnedDialog d;
    CHECK(r.door.run(d) == 1);
    CHECK(r.closed == std::vector<const void*>{&other_window, &main_window});
    CHECK(r.inner.dialogs.empty());
    CHECK(r.door.modal_open());
}
