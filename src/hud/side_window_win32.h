// The owned windows beside the main one, IS_ICON, IS_WATCH and IS_SMART, on the system the port
// runs on (ADR 0006 decisions 5 and 7): their inside in game pixels at the main window's factor,
// and the outer size that holds it under the frame and the caption this system gives a captioned,
// sizable window. The arithmetic is watch.h's (classic_inside, outer_extent, inside_extent).
// Win32 only.
#pragma once

#ifdef _WIN32
#include <windows.h>

namespace is::hud {

// CreateWindow's style of the three: 0x10CC0000 [BYTES seg7:0x646e-0x6496 seg13:0x6412-0x643a].
constexpr DWORD kSideStyle = WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME;

// The main window's ADR 0006 factor; 1 before the renderer exists.
int side_factor();
// The pixels the frame takes in the width, and the frame and the caption in the height: measured
// on `hwnd` (its window rectangle less its client's) once it has a client, and AdjustWindowRectEx's
// for kSideStyle before that, in WM_GETMINMAXINFO while the window is being made [DESIGN].
SIZE side_nonclient(HWND hwnd);
// The outer size of `hwnd` for an inside of w x h game pixels.
SIZE side_outer(HWND hwnd, int inside_w, int inside_h);
// The inside of `hwnd` in game pixels, at least 1 x 1.
SIZE side_inside(HWND hwnd);
// Sizes `hwnd` to that inside where it stands. The system may keep a captioned window wider
// than asked for; the inside is then wider and the rest of it black [DESIGN].
void side_fit(HWND hwnd, int inside_w, int inside_h);

}  // namespace is::hud
#endif
