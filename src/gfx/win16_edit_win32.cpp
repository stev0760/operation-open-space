#include "gfx/win16_edit_win32.h"

#ifdef _WIN32
namespace is::gfx {

namespace {

// What the thread's hook procedures share with the scopes. Windows gives a hook procedure no context
// pointer, so the state is the thread's.
struct EditHook {
    HWND dialog = nullptr;           // the scope's dialog, once created
    bool active = false;             // a scope waits for or holds its dialog
    WNDPROC control_proc = nullptr;  // the own procedure of the control being created
    // The thread's one CBT hook: the outermost scope installs it and a nested scope (the Sell
    // dialog over the Ambulance Options dialog) only swaps the dialog it watches. A second hook
    // would see the same HCBT_CREATEWND through CallNextHookEx and subclass the control twice,
    // so that control_proc became nccreate_proc itself and the control's WM_NCCREATE recursed
    // until the stack overflowed (work/world/m4s4/accept/amb.md D1) (M4 s4 fixer B) [DESIGN].
    HHOOK hook = nullptr;
};
thread_local EditHook t_edit;

// The controls whose WS_BORDER the version-4 dialog manager turns into WS_EX_CLIENTEDGE and the
// Win16 one leaves: the edits, and the list boxes of #194 and #378 (the Ambulance Options and
// Sell dialogs), whose 1-pixel border core-0003's Options pictures show (amb.md D4) (M4 s4
// fixer B) [ORACLE core-0003] [BYTES ENG_LANG.DLL DIALOG 194] [BYTES ENG_LANG.DLL DIALOG 378].
bool is_bordered_control(HWND h) {
    wchar_t name[16] = L"";
    GetClassNameW(h, name, 16);
    return lstrcmpiW(name, L"Edit") == 0 || lstrcmpiW(name, L"ListBox") == 0;
}

// Sees only the control's WM_NCCREATE: the CREATESTRUCT the control reads there and the window's
// styles lose WS_EX_CLIENTEDGE and keep WS_BORDER; then the control's own procedure returns.
LRESULT CALLBACK nccreate_proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    const WNDPROC own = t_edit.control_proc;
    SetWindowLongPtrW(h, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(own));
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
        cs->dwExStyle &= ~static_cast<DWORD>(WS_EX_CLIENTEDGE);
        cs->style |= WS_BORDER;
        SetWindowLongPtrW(h, GWL_EXSTYLE,
                          GetWindowLongPtrW(h, GWL_EXSTYLE) & ~static_cast<LONG_PTR>(WS_EX_CLIENTEDGE));
        SetWindowLongPtrW(h, GWL_STYLE, GetWindowLongPtrW(h, GWL_STYLE) | WS_BORDER);
    }
    return CallWindowProcW(own, h, msg, w, l);
}

LRESULT CALLBACK cbt_proc(int code, WPARAM w, LPARAM l) {
    if (code == HCBT_CREATEWND && t_edit.active) {
        const CREATESTRUCTW* cs = reinterpret_cast<CBT_CREATEWNDW*>(l)->lpcs;
        const HWND h = reinterpret_cast<HWND>(w);
        if (!t_edit.dialog) {
            t_edit.dialog = h;  // the first window the scope sees is the dialog itself
        } else if (cs->hwndParent == t_edit.dialog && (cs->dwExStyle & WS_EX_CLIENTEDGE) &&
                   is_bordered_control(h) &&
                   GetWindowLongPtrW(h, GWLP_WNDPROC) != reinterpret_cast<LONG_PTR>(&nccreate_proc)) {
            // The window exists and has had no message yet [REF Win32 SDK CBTProc].
            t_edit.control_proc = reinterpret_cast<WNDPROC>(
                SetWindowLongPtrW(h, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&nccreate_proc)));
        }
    }
    return CallNextHookEx(nullptr, code, w, l);
}

}  // namespace

Win16EditScope::Win16EditScope() : saved_dialog_(t_edit.dialog), saved_active_(t_edit.active) {
    t_edit.dialog = nullptr;
    t_edit.active = true;
    if (!t_edit.hook) {
        hook_ = SetWindowsHookExW(WH_CBT, cbt_proc, nullptr, GetCurrentThreadId());
        t_edit.hook = hook_;
    }
}

Win16EditScope::~Win16EditScope() {
    if (hook_) {
        UnhookWindowsHookEx(hook_);
        t_edit.hook = nullptr;
    }
    t_edit.dialog = saved_dialog_;
    t_edit.active = saved_active_;
}

}  // namespace is::gfx
#endif
