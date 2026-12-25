// Ordinal 12's picture (smooth_render.h) as a bitmap: an index image. Win32 only.
#pragma once

#ifdef _WIN32
#include "gfx/smooth_render.h"

namespace is::gfx {

// The bitmap seg7:0x12d8 returns, on the port's index images: seg5:0x2080 makes the picture a
// side x side image, CreateCompatibleBitmap(bm_w, bm_h) is Gfx::create_image, then
// SetStretchBltMode(COLORONCOLOR) and StretchBlt(dst, 0, 0, dst_w, dst_h, src, 0, 0, side, side,
// SRCCOPY) [BYTES ISPACE.DLL seg7:0x4d75-0x4e5e]. The palette selections of both DCs are not
// needed on index images (ADR 0007 decision 2) [DESIGN]. Null for an empty picture or a
// bitmap size that is not positive [DESIGN: CreateCompatibleBitmap fails there].
ImagePtr smooth_image(Gfx& gfx, const SmoothPicture& p);

// The whole call as INSPACE makes it: smooth_image(gfx, smooth_for(gfx, id, a)), the bitmap that
// seg15:0x757c keeps in DGROUP:0x95be (the title) and seg15:0x2a08 and seg15:0x20ca keep in
// DGROUP:0x92b0 (the pad ship) [BYTES seg15:0x7567-0x7591 seg15:0x2b75-0x2b97
// seg15:0x2137-0x216d] (verified claims 2-4). The pad ship's call is
//   smooth_bitmap(gfx, BOD +0x21, smooth_args(int8(SHP +0x07), int8(SHP +0x08)))
// (the bytes sign-extended, `cbw`), a 2H x 2H device bitmap of frame 0 of the body strip; null
// when seg6:0xc4 returns 0 (a scheme byte 0xff) or the palette handle is unknown.
ImagePtr smooth_bitmap(Gfx& gfx, int id, const SmoothArgs& a, int dirs = 0);

}  // namespace is::gfx
#endif
