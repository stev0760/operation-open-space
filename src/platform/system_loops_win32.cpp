#ifdef _WIN32
#include "platform/system_loops_win32.h"

#include "platform/text_win32.h"

namespace is::platform {

namespace {

// The class of a menu's window [REF Win32 SDK "About Window Classes", system classes].
constexpr const char* kMenuClass = "#32768";

// WH_CBT: a result other than 0 for HCBT_SYSCOMMAND keeps DefWindowProc from the command, and one for
// HCBT_CREATEWND the window from being made, a menu's with it [REF Win32 SDK CBTProc].
LRESULT CALLBACK refuse_loops(int code, WPARAM w, LPARAM l) {
    if (code == HCBT_SYSCOMMAND) {
        const WPARAM command = w & 0xfff0;
        if (command == SC_KEYMENU || command == SC_MOUSEMENU || command == SC_MOVE || command == SC_SIZE) return 1;
    }
    if (code == HCBT_CREATEWND && window_class_name(reinterpret_cast<HWND>(w)) == kMenuClass) return 1;
    return CallNextHookEx(nullptr, code, w, l);
}

}  // namespace

bool NoSystemLoops::refuse() {
    if (!hook_) hook_.reset(SetWindowsHookExW(WH_CBT, refuse_loops, nullptr, GetCurrentThreadId()));
    return static_cast<bool>(hook_);
}

}  // namespace is::platform
#endif
