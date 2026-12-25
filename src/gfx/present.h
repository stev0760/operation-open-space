// The presenter (ADR 0007 decision 3 and Consequences, ADR 0006 decision 2): one isolated step
// from index surface + device palette + window to pixels on screen. It converts the surface
// through a 256-entry lookup into a 32-bit DIB section at the logical size and StretchBlts that
// to the client area by the integer factor with COLORONCOLOR, so every logical pixel is a crisp
// factor x factor block. The lookup fill, here, is portable and host-tested; the blit is
// present_win32.h.
#pragma once

#include <cstdint>
#include <memory>

#include "gfx/palette.h"

namespace is::gfx {

// The 32-bit pixel of a device colour: 0x00RRGGBB, the B, G, R, 0 bytes of a 32-bpp DIB.
inline std::uint32_t bgra(Rgb c) { return c.rgb(); }

// Fills w x h 32-bit pixels (dst_stride in pixels) from w x h index pixels through the palette.
void fill_bgra(const std::uint8_t* src, int src_stride, int w, int h, const DeviceColours& pal,
               std::uint32_t* dst, int dst_stride);

// ---- the renderer's presenter, whose type only the Win32 layer sees complete (present_win32.cpp
// has both builds' definitions)
class Presenter;  // present_win32.h
struct PresenterRelease {
    void operator()(Presenter* p) const noexcept;
};
using PresenterPtr = std::unique_ptr<Presenter, PresenterRelease>;
PresenterPtr make_presenter();  // null on the host
// Presenter::invalidate: the next present converts and draws again.
void invalidate_presenter(Presenter* p);

}  // namespace is::gfx
