// seg10:0x464a / seg10:0x4672(0, 3), the defenders' sheet: see def_sheet.h. M5 stage 5, track
// PICTURES.
#include "gfx/def_sheet.h"

#include "gfx/guard.h"

namespace is::gfx {

namespace {

std::int16_t lo16(int v) { return static_cast<std::int16_t>(v); }

}  // namespace

DefSheetLayout def_sheet_layout(int bmp_w, int bmp_h, int gap) {
    DefSheetLayout l;
    // GetObject's bmWidth / 5 and bmHeight / s, `cwd; idiv` [BYTES seg10:0x4691-0x46a5]
    const std::int16_t s = lo16(lo16(bmp_w) / kDefFrames);
    if (s == 0) {
        // A DEF bitmap narrower than 5 px: seg10:0x46a3's `idiv` by s = 0 faults in the original;
        // the port builds no sheet and logs once [DESIGN ADR 0016 decision 4].
        static bool once = false;
        guard_todo(once, "the DEF sheet's row count divides by a cell side of 0 (bitmap narrower than 5 px)",
                   "seg10:0x46a3");
        return l;
    }
    const std::int16_t r = lo16(lo16(bmp_h) / s);
    const std::int16_t g = lo16(gap);
    l.side = s;
    l.rows = r;
    l.gap = g;
    // CreateCompatibleBitmap((s + g)·N + g, (s + g)·R + g) and the PatBlt's extents, 16-bit `imul`
    // [BYTES seg10:0x4702-0x471d seg10:0x475c-0x4773]
    l.width = lo16(lo16((s + g) * kDefHeadings) + g);
    l.height = lo16(lo16((s + g) * r) + g);
    return l;
}

std::vector<DefCopy> def_sheet_copies(const DefSheetLayout& l) {
    std::vector<DefCopy> out;
    if (!l.valid()) return out;
    const int s = l.side, g = l.gap, p = s + g;  // p: the cell pitch
    const int n = kDefHeadings;
    for (int r = 0; r < l.rows; ++r) {     // [BYTES seg10:0x497c-0x4989]
        const int sy = r * s;              // [bp-0x10] [BYTES seg10:0x4970-0x4973]
        const int dy = r * p;              // [bp-0x12] [BYTES seg10:0x4976-0x4979]
        for (int i = 0; i <= n / 4; ++i) {  // i < N/4 + 1 [BYTES seg10:0x48cc-0x48dc]
            // BitBlt(DC, p·i + g, dy + g, s, s, tmp, s·i, sy, SRCCOPY) [BYTES seg10:0x48e0-0x491e]
            out.push_back(DefCopy{i, r, p * i + g, dy + g, s, s, s * i, sy, false});
            if (i == 0) {
                // seg10:0x9962(0, DC, (N/2)·p + g, dy + s + g - 1, s, -s, tmp, 0, sy, s, s, SRCCOPY)
                // [BYTES seg10:0x492b-0x4966]
                out.push_back(DefCopy{n / 2, r, (n / 2) * p + g, dy + s + g - 1, s, -s, 0, sy, true});
            } else if (i == n / 4) {
                // seg10:0x9962(0, DC, (3N/4)·p + s + g - 1, dy + g, -s, s, tmp, s·i, sy, s, s, SRCCOPY)
                // [BYTES seg10:0x479b-0x47e3]
                out.push_back(DefCopy{3 * n / 4, r, (3 * n / 4) * p + s + g - 1, dy + g, -s, s, s * i, sy, true});
            } else {
                // heading N/2 - i: the height negated [BYTES seg10:0x47e6-0x484c]
                out.push_back(DefCopy{n / 2 - i, r, (n / 2 - i) * p + g, dy + s + g - 1, s, -s, s * i, sy, true});
                // heading N/2 + i: both negated [BYTES seg10:0x484f-0x4886]
                out.push_back(
                    DefCopy{n / 2 + i, r, (n / 2 + i) * p + s + g - 1, dy + s + g - 1, -s, -s, s * i, sy, true});
                // heading N - i: the width negated [BYTES seg10:0x4889-0x48c6]
                out.push_back(DefCopy{n - i, r, (n - i) * p + s + g - 1, dy + g, -s, s, s * i, sy, true});
            }
        }
    }
    return out;
}

DefSheetPixels def_sheet_pixels(int bmp_w, int bmp_h, const std::function<bool(int, int)>& white, int gap) {
    DefSheetPixels out;
    const DefSheetLayout l = def_sheet_layout(bmp_w, bmp_h, gap);
    if (!l.valid() || !white) return out;
    out.w = l.width;
    out.h = l.height;
    out.px.assign(static_cast<std::size_t>(out.w) * out.h, kDefBlack);  // PatBlt BLACKNESS
    const int s = l.side;
    for (const DefCopy& c : def_sheet_copies(l)) {
        // A negative extent covers x + w + 1 ... x with the source's first column at x (Wine's
        // get_bounding_rect and its mirrored stretch) [REF Wine dlls/gdi32 bitblt.c].
        for (int j = 0; j < s; ++j) {
            const int dyy = c.h > 0 ? c.y + j : c.y - j;
            for (int k = 0; k < s; ++k) {
                const int dxx = c.w > 0 ? c.x + k : c.x - k;
                const int sxx = c.sx + k, syy = c.sy + j;
                if (dxx < 0 || dyy < 0 || dxx >= out.w || dyy >= out.h) continue;
                if (sxx < 0 || syy < 0 || sxx >= bmp_w || syy >= bmp_h) continue;
                out.px[static_cast<std::size_t>(dyy) * out.w + dxx] = white(sxx, syy) ? kDefWhite : kDefBlack;
            }
        }
    }
    return out;
}

DefSheetPixels def_sheet_pixels(const fmt::Dib& def, int gap) {
    if (def.width <= 0 || def.height <= 0) return {};
    // LoadBitmap's monochrome bitmap: 1 where the colour is nearer white (gfx/surface.cpp
    // dib_mono_bits, ties to black).
    const auto white = [&def](int x, int y) {
        const std::uint32_t c = def.rgb_at(x, y);
        const long r = (c >> 16) & 0xff, g = (c >> 8) & 0xff, b = c & 0xff;
        const long to_black = r * r + g * g + b * b;
        const long to_white = (255 - r) * (255 - r) + (255 - g) * (255 - g) + (255 - b) * (255 - b);
        return to_white < to_black;
    };
    return def_sheet_pixels(def.width, def.height, white, gap);
}

}  // namespace is::gfx
