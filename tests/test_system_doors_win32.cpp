// The doors on the system itself (src/platform/system_doors_win32.h): the clock and the
// dialogs, and the installer's offer, which start-up makes through them. Win32 only.
#ifdef _WIN32
#include "platform/system_doors_win32.h"

#include <cstdint>
#include <filesystem>
#include <string>

#include "doctest.h"
#include "door_fakes.h"
#include "install/install_win32.h"

using is::Rest;
using is::platform::SystemClock;

namespace {

struct CountingDialog final : is::ModalDialog {
    int opened = 0;
    int dialog_id() const override { return 5; }
    const void* owner_window() const override { return nullptr; }
    int run_modal() override {
        ++opened;
        return 42;
    }
    void* open_modeless() override { return nullptr; }
    bool ended() const override { return false; }
    int result() const override { return 0; }
};

}  // namespace

TEST_CASE("system doors: the clock counts from start() and never goes back") {
    SystemClock c;
    c.start();
    std::uint32_t last = c.now();
    CHECK(last < 1000);
    bool forward = true;
    for (int i = 0; i < 10000; ++i) {
        const std::uint32_t t = c.now();
        forward = forward && t >= last;
        last = t;
    }
    CHECK(forward);
}

TEST_CASE("system doors: a rest lets the time pass") {
    const is::platform::TimerGrain grain;
    SystemClock c;
    c.start();
    std::uint32_t t = c.now();
    c.rest(Rest::kSleep, 20);
    CHECK(c.now() - t >= 10);  // Sleep may end a grain of the timer early, never at once
    t = c.now();
    is::hold_since(c, t, 20, Rest::kShow);
    CHECK(c.now() - t >= 20);
    t = c.now();
    is::hold_until(c, t + 20, Rest::kSleep, 1);
    CHECK(c.now() - t >= 20);
    const std::uint32_t boot = c.since_boot();
    is::hold_since(c, c.now(), 40, Rest::kSleep, 1);
    CHECK(c.since_boot() - boot >= 20);  // GetTickCount moves in steps of up to 16 ms
}

TEST_CASE("system doors: a dialog runs once with its own loop and gives its result") {
    is::platform::SystemDialogs dialogs;
    CountingDialog d;
    CHECK(dialogs.run(d) == 42);
    CHECK(d.opened == 1);
    CHECK(is::run_through(&dialogs, d) == 42);
    CHECK(d.opened == 2);
    CHECK(is::run_through(nullptr, d) == -1);
    CHECK(d.opened == 2);
}

namespace {

// A dialog that asks its door, from inside its own loop, whether a loop is running, and opens a
// second dialog through the same door when it has one.
struct AskingDialog final : is::ModalDialog {
    const is::DialogDoor* door = nullptr;
    is::DialogDoor* nest_through = nullptr;
    AskingDialog* inner = nullptr;
    bool open_inside = false;
    bool open_after_inner = false;
    int dialog_id() const override { return 6; }
    const void* owner_window() const override { return nullptr; }
    int run_modal() override {
        open_inside = door->modal_open();
        if (nest_through != nullptr && inner != nullptr) {
            (void)nest_through->run(*inner);
            open_after_inner = door->modal_open();
        }
        return 1;
    }
    void* open_modeless() override { return nullptr; }
    bool ended() const override { return false; }
    int result() const override { return 0; }
};

}  // namespace

// The main window refuses a close while this says true (src/app/wndproc.cpp close_refused).
TEST_CASE("system doors: the door says a loop is running from inside a dialog, nested too, and not after") {
    is::platform::SystemDialogs dialogs;
    CHECK_FALSE(dialogs.modal_open());
    AskingDialog inner;
    inner.door = &dialogs;
    AskingDialog outer;
    outer.door = &dialogs;
    outer.nest_through = &dialogs;
    outer.inner = &inner;
    CHECK(dialogs.run(outer) == 1);
    CHECK(outer.open_inside);
    CHECK(inner.open_inside);
    CHECK(outer.open_after_inner);  // the inner dialog's end leaves the outer loop counted
    CHECK_FALSE(dialogs.modal_open());
    // A door that answers from a script runs no loop.
    doortest::FakeDialogDoor script;
    CHECK_FALSE(script.modal_open());
}

TEST_CASE("system doors: the installer's offer and its file picker") {
    doortest::FakeDialogDoor door;
    std::filesystem::path ini = L"unchanged";
    door.answer = IDNO;
    CHECK_FALSE(is::install::choose_install_set(door, nullptr, &ini));
    REQUIRE(door.boxes.size() == 1);
    CHECK(door.boxes[0].name == std::string("install-offer"));
    CHECK((door.boxes[0].caption == L"Inner Space"));
    CHECK(door.boxes[0].flags == (MB_YESNO | MB_ICONQUESTION));
    CHECK(door.picks.empty());

    door.answer = IDYES;  // and the picker cancelled
    CHECK_FALSE(is::install::choose_install_set(door, nullptr, &ini));
    REQUIRE(door.picks.size() == 1);
    CHECK(door.picks[0].name == std::string("install-set"));
    CHECK((door.picks[0].file == L"INSTALL.INI"));
    // A label and its patterns, each with its NUL: c_str() ends the list with one more.
    const wchar_t filter[] = L"Install set (INSTALL.INI, *.zip)\0INSTALL.INI;*.zip\0";
    CHECK((door.picks[0].filter == std::wstring(filter, sizeof filter / sizeof filter[0] - 1)));
    CHECK((ini == std::filesystem::path(L"unchanged")));

    door.file = L"C:\\SET\\INSTALL.INI";
    CHECK(is::install::choose_install_set(door, nullptr, &ini));
    CHECK((ini == *door.file));
}
#endif
