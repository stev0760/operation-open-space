// The clipped line seg12:0x7256(hdc, x0, y0, x1, y1) (work/analysis/m4/s7-tether.md section 7,
// verified claims 55 and 56 and Omission N). The Borland RTL long helpers it computes with,
// seg5:0x8c0, seg5:0x346, seg5:0x314 and seg5:0x110, are shl32, sar32, mul32 and div32_or_zero of
// base/arith16.h [BYTES seg5:0x34a seg5:0x34c seg5:0x116-0x1a7].
// Every rope draw and erase of the GRAPPLING HOOK and HANDCUFFS, LIGHTNING (seg11:0xa4a6,
// seg11:0xa9ea) and the race mover (seg12:0x3e98) draw through it, so it lives on its own
// (M4 s7 TETHER).
//
// clip_line is the routine's arithmetic, pure and exact: it returns the two points the routine
// passes to MoveTo and LineTo, or nothing when it returns without drawing. draw_clipped_line
// adds the two GDI calls on a Blitter. Portable, no Win32.
#pragma once

#include <cstdint>
#include <optional>

#include "world/records.h"
#include "world/sprite.h"

namespace is::world {

// --- seg12:0x7256 -----------------------------------------------------------------------------
// The two points MoveTo and LineTo receive.
struct LineEnds {
    std::int16_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool operator==(const LineEnds& o) const {
        return x0 == o.x0 && y0 == o.y0 && x1 == o.x1 && y1 == o.y1;
    }
};

// seg12:0x7256's clip of (x0, y0)-(x1, y1) to [0, w] x [0, h] (w = DGROUP:0x90ea, h =
// DGROUP:0x90ec), the routine's arithmetic step by step [BYTES seg12:0x7264-0x75a3]:
//  1. all four coordinates inside, inclusive: the line as given;
//  2. x1 = x0 nudges x1 + 1, y1 = y0 nudges y1 + 1 (before the tests of step 3);
//  3. nothing when both y < 0, both y > h, both x < 0 or both x > w;
//  4. m = (sext(y1 - y0) << 7) / sext(x1 - x0) (seg5:0x8c0, seg5:0x110), then x1 = x0 when x1 =
//     x0 + 1, b = y0 - ((m·x0) sar 7) (seg5:0x314, seg5:0x346);
//  5. an end above the top: nothing when m = 0, else the crossing -((b << 7) / m) when 0 < it
//     < w; 6. an end below the bottom: nothing when m = 0, else ((h - b) << 7) / m;
//  7. m' = (sext(x1 - x0) << 7) / sext(y1 - y0), then y1 = y0 when y1 = y0 + 1, b' = x0 -
//     ((m'·y0) sar 7); 8. the left and right edges alike with m', b' and 0 < y < h;
//  9. an end no crossing replaced takes its own (nudged) coordinates.
// A later edge's crossing overwrites an earlier one for the same end (Omission N).
std::optional<LineEnds> clip_line(std::int16_t w, std::int16_t h, std::int16_t x0,
                                  std::int16_t y0, std::int16_t x1, std::int16_t y1);

// seg12:0x7256 in full on the Blitter: the clip, then MoveTo(dc, P0) and LineTo(dc, P1)
// [BYTES seg12:0x75a6-0x75bd]. Draws nothing when clip_line returns nothing.
void draw_clipped_line(Blitter& out, DcId dc, std::int16_t w, std::int16_t h, std::int16_t x0,
                       std::int16_t y0, std::int16_t x1, std::int16_t y1);

}  // namespace is::world
