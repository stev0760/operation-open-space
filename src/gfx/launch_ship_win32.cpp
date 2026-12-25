// The launch pictures on GDI (launch_ship_win32.h). INSPACE.EXE addresses; 16-bit arithmetic as the
// original's (ADR 0013 decision 7). Win32 only: the host build compiles this file empty.
#ifdef _WIN32
#include "gfx/launch_ship_win32.h"

#include <cstdint>
#include <string>

#include "base/arith16.h"
#include "gfx/smooth_render_win32.h"
#include "gfx/surface_win32.h"

namespace is::gfx {

namespace {

constexpr DWORD kShadowRop = 0x00A803A9;  // DPSoa [BYTES seg15:0x4456-0x4459]

// The flame pair of seg15:0x2a08 step 5 and seg15:0x20ca step 6 at DGROUP:0x90f0 != 0:
// seg10:0x9962(0, Q, fx k, fy k, 9k, 9k, FM, 0, sy, 18, 18, SRCAND), then of F SRCPAINT [BYTES
// seg15:0x2e35-0x2e98]; below 8 bpp the 36 x 36 BitBlt pair from (0, 2 sy) [BYTES
// seg15:0x2dd9-0x2e2e] (verified claims 27, 28).
void flame_pair(HDC q, const LaunchFlame& f, int fx, int fy, int sy) {
    if (!f.img || !f.mask) return;
    constexpr int k = kLaunchK;
    if (kBitsPixel >= 8) {
        SetStretchBltMode(q, COLORONCOLOR);
        StretchBlt(q, fx * k, fy * k, 9 * k, 9 * k, surface_dc(*f.mask), 0, sy, 18, 18, SRCAND);
        StretchBlt(q, fx * k, fy * k, 9 * k, 9 * k, surface_dc(*f.img), 0, sy, 18, 18, SRCPAINT);
    } else {
        BitBlt(q, fx * k, fy * k, 36, 36, surface_dc(*f.mask), 0, 2 * sy, SRCAND);
        BitBlt(q, fx * k, fy * k, 36, 36, surface_dc(*f.img), 0, 2 * sy, SRCPAINT);
    }
}

// The body image DGROUP:0x92b0 of seg10:0x73a6(id, name, -2, -2, 2, 0, 1, a, b) [BYTES
// seg15:0x2b75-0x2b97 seg15:0x2137-0x216d] (smooth_render.h; verified claim 32, CORRECTED: the
// bytes pushed as AX after `mov al`).
ImagePtr body_image(Gfx& g, const fmt::Dib& body, int id, int a, int b, const LaunchTodo& todo) {
    if (body.height <= 0) {
        if (todo) todo("launch ship: no body graphic " + std::to_string(id), "seg15:0x2b8f");
        return nullptr;
    }
    const SmoothPicture pic = smooth_for(body, id, g.palettes(), g.palette(), smooth_args(a & 0xff, b & 0xff));
    ImagePtr img = smooth_image(g, pic);
    if (!img && todo) todo("launch ship: ordinal 12 returned no bitmap for graphic " + std::to_string(id), "seg6:0xc4");
    return img;
}

}  // namespace

platform::UniqueBrush make_checker_brush() {
    std::uint8_t bits[16] = {};
    for (int i = 0; i < 8; ++i) bits[2 * i] = (i % 2 == 0) ? 0xaa : 0x55;  // DGROUP:0x6b6 [BYTES DGROUP:0x6b6]
    // The bitmap goes once the brush is made: the brush keeps its own copy of the pattern
    // [REF Win32 SDK CreatePatternBrush].
    const platform::UniqueBitmap bm(CreateBitmap(8, 8, 1, 1, bits));
    if (!bm) return {};
    return platform::UniqueBrush(CreatePatternBrush(bm.get()));
}

void shadow_blit(HDC dst, int x, int y, int w, int h, HDC mask, int sx, int sy, int sw, int sh) {
    if (!dst || !mask) return;
    const platform::UniqueBrush br = make_checker_brush();  // DGROUP:0x5eaa at DGROUP:0x90ee >= 8
    const platform::SelectGuard selected(dst, br.get());   // the brush deselected, then deleted
    if (kBitsPixel <= 8) {  // the blit runs at depth <= 8 only (ruling R2)
        if (sw < 0) {
            BitBlt(dst, x, y, w, h, mask, sx, sy, kShadowRop);
        } else {
            SetStretchBltMode(dst, COLORONCOLOR);
            StretchBlt(dst, x, y, w, h, mask, sx, sy, sw, sh, kShadowRop);
        }
    }
}

LaunchShip build_pad_ship(Gfx& g, const LaunchShipArt& art, const LaunchTodo& todo) {
    LaunchShip out;
    constexpr int k = kLaunchK;
    // Step 4: DGROUP:0x92b0 [BYTES seg15:0x2b75-0x2b97].
    out.body = body_image(g, art.body, art.id, art.a, art.b, todo);
    if (!out.body) return out;
    // Step 5: s and w8 [BYTES seg15:0x2b9a-0x2bb9] (verified claim 20).
    out.s = div16_or_zero(out.body->height(), k);
    const int s = out.s, ks = lo16(k * s);
    const int w8 = half16(s - art.band);
    // Step 6: DGROUP:0x92b2 [BYTES seg15:0x2bbc-0x2bcd].
    out.square = g.create_image(ks, ks);
    // Step 7: the flame, row = SHP +0x09 bit 0 clear [BYTES seg15:0x2ae2-0x2af0 seg15:0x2bd0-0x2bf9].
    const int row = (art.ship_flags & 1) == 0 ? 1 : 0;
    if (todo) todo("ordinal 18 with x = 1 (seg10:0x7032(1, 1, row)): direction 0's 18 x 18 cell, its colours mapped to the nearest entries (ORD18-x1)",
                   "ISPACE.DLL seg6:0x641c");
    const LaunchFlame flame = launch_flame(g, art.flame, row);
    // The common part [BYTES seg15:0x2c88-0x302c]: DGROUP:0x92b4 deleted (out.flameless null).
    ImagePtr mask = g.mask(*out.body);  // seg10:0x6ec6(DGROUP:0x92b0), before the cuts [BYTES seg15:0x2cbe]
    HDC q = surface_dc(*out.square), b = surface_dc(*out.body);
    BitBlt(q, 0, 0, ks, ks, b, 0, 0, SRCCOPY);  // [BYTES seg15:0x2d66-0x2d81]
    const bool flame_on = (art.body_flags & 0x01) == 0;  // [BYTES seg15:0x2ac7-0x2ad5]
    const bool behind = (art.body_flags & 0x08) != 0;    // [BYTES seg15:0x2b49-0x2b57]
    const bool wings = (art.body_flags & 0x04) != 0;     // [BYTES seg15:0x2a86-0x2aa5]
    if (flame_on) {  // [BYTES seg15:0x2d8c-0x2e98] (verified claims 27-29)
        const int fx = half16(s - 9);
        const int sy = (k == 4 && row != 0) ? 0x12 : 0;
        if (behind) PatBlt(q, 0, 0, ks, ks, BLACKNESS);
        flame_pair(q, flame, fx, art.fy, sy);
    }
    if (behind) {  // reached with the flame off too [BYTES seg15:0x2d8c seg15:0x2e9b-0x2eda]
        BitBlt(q, 0, 0, ks, ks, surface_dc(*mask), 0, 0, SRCAND);
        BitBlt(q, 0, 0, ks, ks, b, 0, 0, SRCPAINT);
    }
    // Step 7 of the common part: the cuts (verified claim 30, CORRECTED: each needs the wings flag)
    // [BYTES seg15:0x2edf-0x2f8c].
    if (art.keep && wings) {
        if (!art.left_wing) {
            PatBlt(q, 0, 0, k * w8, ks, BLACKNESS);
            PatBlt(b, 0, 0, k * w8, ks, BLACKNESS);
        }
        if (!art.right_wing) {
            PatBlt(q, k * (s - w8), 0, k * w8, ks, BLACKNESS);
            PatBlt(b, k * (s - w8), 0, k * w8, ks, BLACKNESS);
        }
    }
    GdiFlush();
    return out;
}

LaunchShip build_visit_ship(Gfx& g, const VisitShipArt& v, const LaunchTodo& todo) {
    LaunchShip out;
    constexpr int k = kLaunchK;
    const int sz = visit_ship_size(v), ks = lo16(k * sz);
    out.s = sz;
    // Step 2 [BYTES seg15:0x2137-0x216d] (verified claim 32, CORRECTED).
    out.body = body_image(g, v.body, v.id, v.a, v.b, todo);
    if (!out.body || ks <= 0) return out;
    // Step 3: two colour squares [BYTES seg15:0x2170-0x2191].
    out.square = g.create_image(ks, ks);
    out.flameless = g.create_image(ks, ks);
    // Step 4: the body mask and the flame of row DGROUP:0x9716 + d != 0 [BYTES seg15:0x2194-0x2260].
    ImagePtr mask = g.mask(*out.body);
    const int frow = v.flame_row != 0 ? 1 : 0;
    if (todo) todo("ordinal 18 with x = 1 (seg10:0x7032(1, 1, row)): direction 0's 18 x 18 cell, its colours mapped to the nearest entries (ORD18-x1)",
                   "ISPACE.DLL seg6:0x641c");
    const LaunchFlame flame = launch_flame(g, v.flame, frow);
    HDC q = surface_dc(*out.square), q2 = surface_dc(*out.flameless), b = surface_dc(*out.body);
    // w8 = half(sz) - trunc8(sext(BOD +0x1a) / 2), the `idiv cl` byte divide [BYTES seg15:0x22d1-0x2310].
    const int w8 = half16(sz) - static_cast<std::int8_t>(static_cast<std::int8_t>(v.band) / 2);
    const auto cuts = [&](HDC d) {  // [BYTES seg15:0x2310-0x237a seg15:0x26d5-0x27aa]
        if (v.ability != 3) return;
        if (!v.left_wing) PatBlt(d, 0, 0, k * w8, ks, BLACKNESS);
        if (!v.right_wing) PatBlt(d, k * (sz - w8), 0, k * w8, ks, BLACKNESS);
    };
    const auto dead = [&] {  // seg15:0x28b2(Q, Q2, k, sz) when DGROUP:0x9e5b = 0 (verified claim 36)
        if (v.dead && todo) todo("seg15:0x28b2, the dead ship's squares", "seg15:0x28b2");
    };
    if (v.behind == 0) {  // step 5 [BYTES seg15:0x2273-0x23b3] (verified claim 33)
        BitBlt(q, 0, 0, ks, ks, b, 0, 0, SRCCOPY);
        cuts(q);
        BitBlt(q2, 0, 0, ks, ks, q, 0, 0, SRCCOPY);  // DGROUP:0x92b4: the flameless, cut ship
        dead();
    }
    if (v.flame_on) {  // step 6 [BYTES seg15:0x23b9-0x25cd] (verified claim 35)
        const int fx = half16(sz) - 4;
        const int sy = (k == 4 && frow != 0) ? 0x12 : 0;
        if (v.behind != 0) PatBlt(q, 0, 0, ks, ks, BLACKNESS);
        flame_pair(q, flame, fx, v.fy, sy);
    }
    if (v.behind != 0) {  // step 7 [BYTES seg15:0x25d0-0x27c3]
        BitBlt(q, 0, 0, ks, ks, surface_dc(*mask), 0, 0, SRCAND);
        BitBlt(q, 0, 0, ks, ks, b, 0, 0, SRCPAINT);
        BitBlt(q2, 0, 0, ks, ks, b, 0, 0, SRCCOPY);
        cuts(q);
        cuts(q2);
        dead();
    }
    GdiFlush();
    return out;
}

int rebuild_pad_ship(Gfx& g, const Surface& body, Surface& square, const VisitShipArt& v, const LaunchTodo& todo) {
    constexpr int k = kLaunchK;
    const int s = div16_or_zero(body.height(), k), ks = lo16(k * s);  // [BYTES seg15:0x2c31-0x2c48]
    const int frow = v.flame_row != 0 ? 1 : 0;                 // seg15:0x20ca's DGROUP:0x3cc8 row
    const LaunchFlame flame = launch_flame(g, v.flame, frow);
    // seg10:0x6ec6(DGROUP:0x92b0) and the DCs [BYTES seg15:0x2cbe-0x2d64].
    ImagePtr mask = g.mask(body);
    HDC q = surface_dc(square), b = surface_dc(body);
    BitBlt(q, 0, 0, ks, ks, b, 0, 0, SRCCOPY);  // [BYTES seg15:0x2d66-0x2d81]
    if (v.flame_on) {  // [bp-0x3e] = sext ship byte +0xe4 [BYTES seg15:0x2c5e-0x2c63 seg15:0x2d86-0x2d8c]
        const int fx = half16(s - 9);                                // [BYTES seg15:0x2d8f-0x2d9a]
        const int sy = (k == 4 && v.flame_row != 0) ? 0x12 : 0;     // [BYTES seg15:0x2da3-0x2dbb]
        if (v.behind != 0) PatBlt(q, 0, 0, ks, ks, BLACKNESS);      // [BYTES seg15:0x2dbb-0x2dd4]
        flame_pair(q, flame, fx, v.fy, sy);
    }
    if (v.behind != 0) {  // reached with the flame off too [BYTES seg15:0x2d8c seg15:0x2e9b-0x2eda]
        BitBlt(q, 0, 0, ks, ks, surface_dc(*mask), 0, 0, SRCAND);
        BitBlt(q, 0, 0, ks, ks, b, 0, 0, SRCPAINT);
    }
    if (v.ability == 3 && (!v.left_wing || !v.right_wing) && todo)
        todo("seg15:0x2a08 branch B's wing cut reads the unwritten w8 (ADR 0016 decision 1): skipped",
             "seg15:0x2edf");
    GdiFlush();
    return s;
}

void strip_rebuild(Gfx& g, Surface& strip, int pw, int pc, int s4, const Surface* pad, const Surface* body) {
    HDC d = surface_dc(strip);
    SetStretchBltMode(d, COLORONCOLOR);                 // the strip DC's set-up [BYTES seg15:0x4cec-0x4db1]
    PatBlt(d, 0, 0, pw, s4 + 0x3e, BLACKNESS);          // [BYTES seg15:0x4de1-0x4e1f] (verified claim 56)
    if (pad) BitBlt(d, 0, s4 + 0x3e - pc - 0x34, pw, pc + 0x34, surface_dc(*pad), 0, 0, SRCCOPY);
    if (!body || body->height() <= 0) return;
    const int bmh = body->height();
    ImagePtr mask = g.mask(*body);  // [BYTES seg15:0x4e24-0x4f67] (verified claim 57)
    const int x = half16(pw) - half16(s4);
    shadow_blit(d, x, 9, s4, s4, surface_dc(*mask), 0, 0, bmh, bmh);
    SetStretchBltMode(d, COLORONCOLOR);
    StretchBlt(d, x, 5, s4, s4, surface_dc(*mask), 0, 0, bmh, bmh, SRCAND);
    StretchBlt(d, x, 5, s4, s4, surface_dc(*body), 0, 0, bmh, bmh, SRCPAINT);
}

}  // namespace is::gfx
#endif
