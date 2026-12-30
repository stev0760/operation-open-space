#ifdef _WIN32
#include "platform/asked_paints_win32.h"

#include <algorithm>

namespace is::platform {

void AskedPaints::ask(HWND window, bool erased) {
    if (window == nullptr) return;
    const auto found = std::find_if(asked_.begin(), asked_.end(), [=](const Asked& a) { return a.window == window; });
    if (found == asked_.end()) asked_.push_back({window, erased});
    else found->erased = found->erased || erased;
}

void AskedPaints::follow(HWND window, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == WM_SHOWWINDOW && wparam != 0) ask(window, true);
    if (msg != WM_SIZE && msg != WM_DESTROY) return;
    const auto last = std::find_if(sized_.begin(), sized_.end(), [=](const Sized& s) { return s.window == window; });
    if (msg == WM_DESTROY) {
        if (last != sized_.end()) sized_.erase(last);
    } else if (last == sized_.end()) {
        sized_.push_back({window, lparam});
        ask(window, true);
    } else if (last->client != lparam) {
        last->client = lparam;
        ask(window, true);
    }
}

bool AskedPaints::erases(HWND window) const {
    return std::any_of(asked_.begin(), asked_.end(), [=](const Asked& a) { return a.window == window && a.erased; });
}

void AskedPaints::begin(HWND window) {
    begun_ = true;
    asked_.erase(std::remove_if(asked_.begin(), asked_.end(), [=](const Asked& a) { return a.window == window; }),
                 asked_.end());
}

bool AskedPaints::deliver(HWND base) {
    while (!asked_.empty()) {
        const auto over = std::find_if(asked_.rbegin(), asked_.rend(), [=](const Asked& a) { return a.window != base; });
        const HWND window = over == asked_.rend() ? base : over->window;
        if (!IsWindow(window) || !IsWindowVisible(window) || IsIconic(window)) {
            begin(window);
            continue;
        }
        painting_ = window;
        begun_ = false;
        SendMessageW(window, WM_PAINT, 0, 0);
        if (!begun_) begin(window);  // else a procedure that never begins would be asked for ever
        painting_ = nullptr;
        return true;
    }
    return false;
}

}  // namespace is::platform
#endif
