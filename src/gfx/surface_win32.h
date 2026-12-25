// The GDI side of a Surface: its memory DC and its bitmap. Win32 only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include "gfx/surface.h"
#include "platform/handles_win32.h"

namespace is::gfx {

// The memory DC with the bitmap selected; its text colour is DIBINDEX(0) and background
// colour DIBINDEX(255), the black and white the original's DCs started with. The bitmap
// stays selected for the surface's life: draw through this DC, not another one. Null for an
// empty surface.
inline HDC surface_dc(const Surface& s) { return s.image() ? s.image()->dc() : nullptr; }
inline HBITMAP surface_bitmap(const Surface& s) { return s.image() ? s.image()->bitmap() : nullptr; }

}  // namespace is::gfx
#endif
