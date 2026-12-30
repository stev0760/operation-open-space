// What a debug run changes about the program's windows: a desktop of its own, the system's message
// loops kept away, the keys as the script has them, the paints that the program asks for
// (src/platform/own_desktop_win32.h, system_loops_win32.h, system_doors_win32.h,
// asked_paints_win32.h). Each case runs on a thread of its own, since a thread
// that holds a window or a hook cannot leave its desktop. Win32 only.
#ifdef _WIN32
#include <windows.h>

#include <array>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "doctest.h"
#include "platform/asked_paints_win32.h"
#include "platform/own_desktop_win32.h"
#include "platform/system_doors_win32.h"
#include "platform/system_loops_win32.h"

namespace {

struct Seen {
    int paints = 0, erases = 0, commands = 0;
};

LRESULT CALLBACK count_messages(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_NCCREATE)
        SetWindowLongPtrW(h, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(reinterpret_cast<const CREATESTRUCTW*>(l)->lpCreateParams));
    if (auto* const seen = reinterpret_cast<Seen*>(GetWindowLongPtrW(h, GWLP_USERDATA))) {
        if (msg == WM_PAINT) ++seen->paints;
        if (msg == WM_ERASEBKGND) ++seen->erases;
        if (msg == WM_SYSCOMMAND) ++seen->commands;
    }
    return DefWindowProcW(h, msg, w, l);
}

HWND open_window(Seen& seen) {
    WNDCLASSW c{};
    c.lpfnWndProc = count_messages;
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = L"IsDebugWindowTest";
    RegisterClassW(&c);  // refused when an earlier case has registered it
    return CreateWindowExW(0, c.lpszClassName, L"", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 10, 10, 200, 100, nullptr,
                           nullptr, c.hInstance, &seen);
}

std::wstring desktop_name() {
    std::array<wchar_t, 128> name{};
    DWORD needed = 0;
    GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, name.data(),
                              static_cast<DWORD>(name.size() * sizeof(wchar_t)), &needed);
    return std::wstring(name.data());
}

void on_a_thread(const std::function<void()>& body) {
    std::thread thread(body);
    thread.join();
}

}  // namespace

TEST_CASE("debug windows: a window on the program's own desktop is active and is painted") {
    on_a_thread([] {
        const std::wstring before = desktop_name();
        {
            is::platform::OwnDesktop desktop;
            REQUIRE(desktop.enter());
            CHECK(desktop.enter());  // again: nothing happens
            CHECK((desktop_name() == L"OpenSpaceDebug." + std::to_wstring(GetCurrentProcessId())));
            Seen seen;
            const HWND h = open_window(seen);
            REQUIRE(h != nullptr);
            UpdateWindow(h);
            CHECK(seen.paints >= 1);
            CHECK(IsWindowVisible(h));
            SetActiveWindow(h);
            CHECK(GetActiveWindow() == h);
            DestroyWindow(h);
        }
        CHECK((desktop_name() == before));  // the thread is back
    });
}

TEST_CASE("debug windows: a desktop that is not entered changes nothing") {
    on_a_thread([] {
        const std::wstring before = desktop_name();
        {
            const is::platform::OwnDesktop desktop;
        }
        CHECK((desktop_name() == before));
    });
}

TEST_CASE("debug windows: the system's menu, move and size commands run no loop") {
    on_a_thread([] {
        is::platform::OwnDesktop desktop;
        REQUIRE(desktop.enter());
        is::platform::NoSystemLoops no_loops;
        REQUIRE(no_loops.refuse());
        Seen seen;
        const HWND h = open_window(seen);
        REQUIRE(h != nullptr);
        // Each of these would wait here for the user without the hook.
        for (const WPARAM command : {SC_KEYMENU, SC_MOUSEMENU, SC_MOVE, SC_SIZE}) SendMessageW(h, WM_SYSCOMMAND, command, 0);
        SendMessageW(h, WM_SYSCOMMAND, SC_KEYMENU, ' ');
        CHECK(seen.commands == 5);  // the window sees them
        SendMessageW(h, WM_SYSCOMMAND, SC_MINIMIZE, 0);
        CHECK(IsIconic(h));  // the others go on
        SendMessageW(h, WM_SYSCOMMAND, SC_RESTORE, 0);
        CHECK_FALSE(IsIconic(h));
        DestroyWindow(h);
    });
}

TEST_CASE("debug windows: no menu opens, neither the system's over a caption nor one of a window's own") {
    on_a_thread([] {
        is::platform::OwnDesktop desktop;
        REQUIRE(desktop.enter());
        is::platform::NoSystemLoops no_loops;
        REQUIRE(no_loops.refuse());
        Seen seen;
        const HWND h = open_window(seen);
        REQUIRE(h != nullptr);
        // A point of the caption, above the client: DefWindowProc opens the system menu for a right button
        // that goes up there.
        POINT caption{40, 0};
        ClientToScreen(h, &caption);
        RECT frame{};
        GetWindowRect(h, &frame);
        caption.y = (frame.top + caption.y) / 2;
        SendMessageW(h, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(h), MAKELPARAM(caption.x, caption.y));
        ScreenToClient(h, &caption);
        SendMessageW(h, WM_RBUTTONUP, 0, MAKELPARAM(caption.x, caption.y));
        const HMENU menu = CreatePopupMenu();
        AppendMenuW(menu, MF_STRING, 7, L"item");
        CHECK(TrackPopupMenu(menu, TPM_RETURNCMD, 20, 20, 0, h, nullptr) == 0);
        DestroyMenu(menu);
        CHECK(IsWindow(h));
        DestroyWindow(h);
    });
}

namespace {

// Three windows that paint as the game's do: by AskedPaints alone.
struct Painter {
    is::platform::AskedPaints* paints = nullptr;
    std::string name;
    std::vector<std::string>* done = nullptr;
    bool asks_again = false;
    bool begins = true;
    bool follows = false;
};

LRESULT CALLBACK paint_when_asked(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_NCCREATE)
        SetWindowLongPtrW(h, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(reinterpret_cast<const CREATESTRUCTW*>(l)->lpCreateParams));
    auto* const p = reinterpret_cast<Painter*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (p != nullptr && p->follows) p->paints->follow(h, msg, w, l);
    if (p == nullptr || msg != WM_PAINT) return DefWindowProcW(h, msg, w, l);
    if (!p->paints->painting(h)) {
        p->done->push_back(p->name + " shown");
    } else if (!p->begins) {
        p->done->push_back(p->name + " not begun");
    } else {
        p->paints->ask(h);  // before the paint begins: a part of it
        p->done->push_back(p->name + (p->paints->erases(h) ? " erased" : ""));
        p->paints->begin(h);
        if (p->asks_again) p->paints->ask(h);
        p->asks_again = false;
    }
    ValidateRect(h, nullptr);
    return 0;
}

HWND open_painter(Painter& p, int x, HWND owner) {
    WNDCLASSW c{};
    c.lpfnWndProc = paint_when_asked;
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = L"IsAskedPaintTest";
    RegisterClassW(&c);  // refused when an earlier case has registered it
    return CreateWindowExW(0, c.lpszClassName, L"", WS_POPUP | WS_VISIBLE, x, 0, 50, 50, owner, nullptr, c.hInstance, &p);
}

}  // namespace

TEST_CASE("debug windows: a window paints when it is asked, wherever the display ends") {
    on_a_thread([] {
        is::platform::OwnDesktop desktop;
        REQUIRE(desktop.enter());
        is::platform::AskedPaints paints;
        std::vector<std::string> done;
        Painter base{&paints, "base", &done}, beside{&paints, "beside", &done}, beyond{&paints, "beyond", &done};
        const HWND b = open_painter(base, 0, nullptr), n = open_painter(beside, 10, b);
        // Far beyond any display: the system sends it no WM_PAINT.
        const HWND f = open_painter(beyond, 30'000, b);
        REQUIRE((b != nullptr && n != nullptr && f != nullptr));
        for (const HWND h : {b, n, f}) UpdateWindow(h);
        for (const std::string& what : done) CHECK(what.find("shown") != std::string::npos);
        done.clear();
        CHECK_FALSE(paints.deliver(b));  // nothing was asked

        const auto deliver_all = [&] {
            done.clear();
            for (int i = 0; i < 20 && paints.deliver(b); ++i) {
            }
            return done;
        };
        using Done = std::vector<std::string>;
        // The base last, those over it from the last asked on; two asks are one paint.
        paints.ask(b);
        paints.ask(n);
        paints.ask(f, true);
        paints.ask(b, true);
        paints.ask(b);
        paints.ask(nullptr);
        CHECK(deliver_all() == Done{"beyond erased", "beside", "base erased"});
        CHECK(deliver_all().empty());

        // What is asked for while a window paints is another paint.
        beside.asks_again = true;
        paints.ask(n);
        CHECK(deliver_all() == Done{"beside", "beside"});
        // A window that never begins its paint is asked once.
        beside.begins = false;
        paints.ask(n);
        CHECK(deliver_all() == Done{"beside not begun"});
        beside.begins = true;

        // Hidden, minimized or gone: no paint, then or later.
        ShowWindow(n, SW_HIDE);
        paints.ask(n);
        paints.ask(b);
        CHECK(deliver_all() == Done{"base"});
        ShowWindow(n, SW_SHOWNA);
        ShowWindow(b, SW_MINIMIZE);
        paints.ask(b);
        CHECK(deliver_all().empty());
        ShowWindow(b, SW_RESTORE);
        paints.ask(f);
        DestroyWindow(f);
        CHECK(deliver_all().empty());
        DestroyWindow(b);
    });
}

TEST_CASE("debug windows: a window that is shown or sized is asked to paint, and no other message does it") {
    on_a_thread([] {
        is::platform::OwnDesktop desktop;
        REQUIRE(desktop.enter());
        is::platform::AskedPaints paints;
        std::vector<std::string> done;
        Painter base{&paints, "base", &done};
        base.follows = true;
        const HWND b = open_painter(base, 0, nullptr);
        REQUIRE(b != nullptr);
        const auto painted = [&] {
            done.clear();
            for (int i = 0; i < 20 && paints.deliver(b); ++i) {
            }
            return done;
        };
        using Done = std::vector<std::string>;
        CHECK(painted() == Done{"base erased"});  // it came
        // Moved, uncovered, activated, or of its size once more: nothing.
        SetWindowPos(b, nullptr, 20, 20, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        SendMessageW(b, WM_SIZE, SIZE_MAXIMIZED, MAKELPARAM(50, 50));
        SetActiveWindow(b);
        InvalidateRect(b, nullptr, TRUE);
        CHECK(painted().empty());
        SetWindowPos(b, nullptr, 0, 0, 60, 40, SWP_NOMOVE | SWP_NOZORDER);
        CHECK(painted() == Done{"base erased"});
        // Back from the icon it has its size again.
        ShowWindow(b, SW_MINIMIZE);
        CHECK(painted().empty());
        ShowWindow(b, SW_RESTORE);
        CHECK(painted() == Done{"base erased"});
        ShowWindow(b, SW_HIDE);
        CHECK(painted().empty());
        ShowWindow(b, SW_SHOW);
        CHECK(painted() == Done{"base erased"});
        DestroyWindow(b);
        CHECK_FALSE(paints.deliver(nullptr));
    });
}

TEST_CASE("debug windows: the messages' keys are the script's") {
    on_a_thread([] {
        const is::platform::SystemInput input;
        std::array<bool, 256> down{};
        down[VK_CONTROL] = down['X'] = true;
        is::platform::set_message_keys(down);
        CHECK(input.key_down_in_message(VK_CONTROL));
        CHECK(input.key_down_in_message('X'));
        CHECK_FALSE(input.key_down_in_message(VK_MENU));
        is::platform::set_message_keys({});
        CHECK_FALSE(input.key_down_in_message(VK_CONTROL));
        CHECK_FALSE(input.key_down_in_message('X'));
    });
}
#endif
