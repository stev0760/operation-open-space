// The size of IS_ICON, IS_WATCH and IS_SMART (side_window_win32.h). Win32 only: the host build
// compiles this file empty.
#ifdef _WIN32
#include "hud/side_window_win32.h"

#include "app/app.h"
#include "gfx/gfx.h"
#include "hud/watch.h"

namespace is::hud {

using app::g;

int side_factor() { return g.gfx && g.gfx->factor() > 1 ? g.gfx->factor() : 1; }

SIZE side_nonclient(HWND hwnd) {
    RECT window{}, client{};
    if (hwnd && GetWindowRect(hwnd, &window) && GetClientRect(hwnd, &client) && client.right > 0 && client.bottom > 0)
        return SIZE{(window.right - window.left) - client.right, (window.bottom - window.top) - client.bottom};
    RECT r{0, 0, 0, 0};
    if (!AdjustWindowRectEx(&r, kSideStyle, FALSE, 0))
        return SIZE{2 * kClassicFrame, GetSystemMetrics(SM_CYCAPTION) + 2 * kClassicFrame};
    return SIZE{r.right - r.left, r.bottom - r.top};
}

SIZE side_outer(HWND hwnd, int inside_w, int inside_h) {
    const SIZE frame = side_nonclient(hwnd);
    const int factor = side_factor();
    return SIZE{outer_extent(inside_w, factor, frame.cx), outer_extent(inside_h, factor, frame.cy)};
}

SIZE side_inside(HWND hwnd) {
    RECT client{};
    if (hwnd) GetClientRect(hwnd, &client);
    const int factor = side_factor();
    return SIZE{inside_extent(client.right, factor), inside_extent(client.bottom, factor)};
}

void side_fit(HWND hwnd, int inside_w, int inside_h) {
    if (!hwnd) return;
    const SIZE outer = side_outer(hwnd, inside_w, inside_h);
    SetWindowPos(hwnd, nullptr, 0, 0, outer.cx, outer.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

}  // namespace is::hud
#endif
