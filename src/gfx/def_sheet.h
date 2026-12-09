// The defenders' sheet, image slot 0 (DC DGROUP:0x39e8): seg10:0x464a and seg10:0x4672(slot 0,
// gap 3) (docs/re/defenders.md 3.6; work/analysis/m5/s5-defenders.md claims 37-40, CONFIRMED by
// s5-defenders-verify.md). M5 stage 5, track PICTURES.
//
// seg10:0x464a loads IGRAPHIC.DLL BITMAP "DEF" (DGROUP:0x769) into DGROUP:0x928a through
// seg10:0x6d38 and calls seg10:0x4672(0, 3) [BYTES seg10:0x4654-0x4667]. DEF is 65 x 26, 1 bpp,
// colour table [ffffff, 000000]: five 13 x 13 frames (headings 0 ... 4, up to right) in two rows
// (row 1 the damaged picture). seg10:0x4672(slot, gap) [BYTES seg10:0x4672-0x49d3]:
// - GetObject: s = bmWidth / 5, R = bmHeight / s, N = 16 (16-bit `idiv`) [BYTES seg10:0x468c-0x46a8];
// - DEF in a temporary CreateCompatibleDC; when DGROUP:0x39e8[slot] = 0 a CreateCompatibleDC and a
//   CreateCompatibleBitmap of (s + g)·N + g by (s + g)·R + g (259 x 35) [BYTES seg10:0x46ec-0x474b];
// - PatBlt of the whole sheet BLACKNESS, on every call [BYTES seg10:0x474f-0x4778];
// - for each row r < R (source y r·s, sheet y r·(s + g)) and i = 0 ... N/4 [BYTES seg10:0x48cc-0x4989]:
//   BitBlt frame i to heading i [BYTES seg10:0x48e0-0x491e]; i = 0: seg10:0x9962's StretchBlt of
//   frame 0 to heading 8 with the height negated (a vertical flip) [BYTES seg10:0x492b-0x4966];
//   i = 1 ... 3: heading 8 - i the vertical flip, heading 8 + i both extents negated (a turn of
//   180 degrees), heading 16 - i the width negated (a mirror) [BYTES seg10:0x47e6-0x48c6];
//   i = 4: heading 12 the mirror [BYTES seg10:0x479b-0x47e3]; seg10:0x740c between rows;
// - DeleteDC, DeleteObject(DEF), seg10:0x6308(slot, -1, -1, -1), the Size rescale
//   [BYTES seg10:0x498c-0x49c5].
// A flipped copy is placed with its start edge at the cell's far pixel (x + s + g - 1, y + s + g - 1)
// and a negative extent, so it covers x + w + 1 ... x, the cell itself (the rule of Wine's
// get_bounding_rect [REF Wine dlls/gdi32]; the original's coordinates assume it). The port builds
// the pixels here rather than through the host's StretchBlt, so the sheet does not depend on the
// host's mirror rule [DESIGN ADR 0017's approach]; tests/test_gfx_def_sheet.cpp pins it against
// GDI under Wine.
//
// The sheet's pixels are 8-bit indices as the port's index images hold them (gfx/surface.h): the
// DEF bitmap is monochrome, and GDI maps its white bits to the destination's background colour
// DIBINDEX(255) and its black bits to the text colour DIBINDEX(0), the colours of a new DC; the
// BLACKNESS fill is 0. The mover then draws it with MERGECOPY (source AND brush), so the white
// takes the brush's colour (src/hud/defender_draw.h). Portable, no Win32.
#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include "formats/dib.h"

namespace is::gfx {

constexpr int kDefFrames = 5;     // the bitmap's frames per row [BYTES seg10:0x4694]
constexpr int kDefHeadings = 16;  // N [BYTES seg10:0x46a8]
constexpr int kDefGap = 3;        // seg10:0x464a's gap argument [BYTES seg10:0x4662]
constexpr std::uint8_t kDefWhite = 255;  // a white bit on an index image (DIBINDEX(255))
constexpr std::uint8_t kDefBlack = 0;    // BLACKNESS and a black bit (DIBINDEX(0))

// seg10:0x4672's measures for a bitmap of bmp_w x bmp_h and gap g.
struct DefSheetLayout {
    int side = 0;    // s = bmp_w / 5 [BYTES seg10:0x4691-0x469c]
    int rows = 0;    // R = bmp_h / s [BYTES seg10:0x469f-0x46a5]
    int gap = 0;     // g, [bp+8]
    int width = 0;   // (s + g)·N + g [BYTES seg10:0x4706-0x4714]
    int height = 0;  // (s + g)·R + g [BYTES seg10:0x4715-0x471d]
    bool valid() const { return side > 0 && rows > 0 && width > 0 && height > 0; }
};
// 16-bit signed arithmetic as the original's; a side of 0 (a bitmap narrower than 5) would
// divide by zero at seg10:0x46a3 in the original: the layout is then invalid (all zero) [DESIGN].
DefSheetLayout def_sheet_layout(int bmp_w, int bmp_h, int gap = kDefGap);

// One copy seg10:0x4672 makes, in its call order: a BitBlt (`stretch` false, w = h = s) or a
// seg10:0x9962 StretchBlt (`stretch` true) with the destination extents as the original passes
// them (negative for a flip), from source (sx, sy, s, s), SRCCOPY.
struct DefCopy {
    int heading = 0, row = 0;
    int x = 0, y = 0, w = 0, h = 0;
    int sx = 0, sy = 0;
    bool stretch = false;
};
std::vector<DefCopy> def_sheet_copies(const DefSheetLayout& l);

// An index image, top-down, w * h bytes.
struct DefSheetPixels {
    int w = 0, h = 0;
    std::vector<std::uint8_t> px;
    std::uint8_t at(int x, int y) const { return px[static_cast<std::size_t>(y) * w + x]; }
};
// The sheet from a monochrome source: white(x, y) is true where the bitmap's pixel is white.
DefSheetPixels def_sheet_pixels(int bmp_w, int bmp_h, const std::function<bool(int, int)>& white,
                                int gap = kDefGap);
// The sheet from IGRAPHIC.DLL BITMAP DEF as the asset store parses it: a pixel is white when its
// colour is nearer white than black (LoadBitmap's monochrome bitmap, gfx/surface.h
// dib_mono_bits). An empty or too narrow bitmap gives an empty sheet.
DefSheetPixels def_sheet_pixels(const fmt::Dib& def, int gap = kDefGap);

}  // namespace is::gfx
