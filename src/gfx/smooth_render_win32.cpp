// smooth_image and smooth_bitmap (smooth_render_win32.h). Win32 only: the host build compiles this
// file empty.
#ifdef _WIN32
#include "gfx/smooth_render_win32.h"

#include <cstring>

#include "gfx/surface_win32.h"

namespace is::gfx {

ImagePtr smooth_image(Gfx& gfx, const SmoothPicture& p) {
    if (!p.ok() || p.bm_w <= 0 || p.bm_h <= 0) return nullptr;
    // seg5:0x2080: the 8-bpp DIB with DIB_PAL_COLORS as a device bitmap [BYTES ISPACE.DLL
    // seg7:0x4d75-0x4d84]: an index image of the indices.
    ImagePtr src = gfx.create_image(p.side, p.side);
    src->flush();
    for (int y = 0; y < p.side; ++y)
        std::memcpy(src->pixels() + static_cast<std::size_t>(src->stride()) * static_cast<std::size_t>(y),
                    p.px.data() + static_cast<std::size_t>(p.side) * static_cast<std::size_t>(y),
                    static_cast<std::size_t>(p.side));
    ImagePtr dst = gfx.create_image(p.bm_w, p.bm_h);  // CreateCompatibleBitmap [BYTES ISPACE.DLL seg7:0x4d98-0x4db8]
    SetStretchBltMode(surface_dc(*dst), COLORONCOLOR);       // [BYTES ISPACE.DLL seg7:0x4e22-0x4e28]
    StretchBlt(surface_dc(*dst), 0, 0, p.dst_w, p.dst_h, surface_dc(*src), 0, 0, p.side, p.side,
               SRCCOPY);  // 0x00CC0020 [BYTES ISPACE.DLL seg7:0x4e2d-0x4e5e]
    dst->flush();
    return dst;
}

ImagePtr smooth_bitmap(Gfx& gfx, int id, const SmoothArgs& a, int dirs) {
    return smooth_image(gfx, smooth_for(gfx, id, a, dirs));
}

}  // namespace is::gfx
#endif
