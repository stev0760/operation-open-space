// owner: M4 stage 6, track PAD.
// The launch pictures (src/gfx/launch_ship.h). INSPACE.EXE addresses; 16-bit arithmetic as the
// original's (ADR 0013 decision 7).
#include "gfx/launch_ship.h"

#include <algorithm>
#include <cstdint>

#include "base/arith16.h"
#include "gfx/ship_flame.h"

namespace is::gfx {

int visit_ship_size(const VisitShipArt& v) { return lo16(v.size + half16(v.gap - 6)); }

void jet_frame0(int sz, int detail, int& w, int& h) {
    switch (detail) {  // [BYTES seg15:0x2855-0x28a7]
    case 0: w = lo16(4 * sz), h = div16_or_zero(lo16(16 * sz), 10); break;
    case 1: w = lo16(5 * sz), h = lo16(2 * sz); break;
    case 2: w = lo16(6 * sz), h = div16_or_zero(lo16(24 * sz), 10); break;
    case 3: w = lo16(7 * sz), h = div16_or_zero(lo16(28 * sz), 10); break;
    default: w = 0, h = 0; break;
    }
}

// seg15:0x1a42's table (launch_ship.h) (verified outside state 9, work/analysis/m4/s7-owed-verify.md
// S6-4) [BYTES seg15:0x1a4f-0x1ca1] (review M2).
std::array<JetFrame, 16> jet_table(int sz, int detail) {
    std::array<JetFrame, 16> t{};
    int w0 = 0, h0 = 0;
    jet_frame0(sz, detail, w0, h0);
    if (w0 == 0) return t;
    int c = 0, dc = 0, q = 1;
    switch (detail) {  // [BYTES seg15:0x1ac2-0x1b2f]
    case 0: c = 350, dc = 16, q = 4; break;
    case 1: c = 450, dc = 27, q = 5; break;
    case 2: c = 550, dc = 39, q = 6; break;
    default: c = 650, dc = 50, q = 7; break;
    }
    t[0] = {w0, h0, 0};  // DGROUP:0x3ce8 = 0 [BYTES seg15:0x1aad-0x1abc]
    int total = h0;
    for (int i = 1; i < 10; ++i) {  // [BYTES seg15:0x1bf1-0x1c42]
        const int w = div16_or_zero(lo16(div16_or_zero(w0, q) * div16_or_zero(c, 10)), 10);
        const int h = div16_or_zero(lo16(40 * w), 100);
        t[static_cast<std::size_t>(i)] = {w, h, total};
        total = lo16(total + h);
        c = lo16(c - dc);
    }
    for (int i = 0, m = 10, p = 100; i < 6; ++i, m += 2, p -= 12) {  // [BYTES seg15:0x1c44-0x1ca1]
        const int w = div16_or_zero(lo16(div16_or_zero(w0, q) * m), 10);
        const int h = div16_or_zero(lo16(w * p), 100);
        t[static_cast<std::size_t>(15 - i)] = {w, h, total};
        total = lo16(total + h);
    }
    return t;
}

int jet_table_height(const std::array<JetFrame, 16>& t) {
    int total = 0;
    for (const JetFrame& f : t) total = lo16(total + f.h);
    return total;
}

namespace {

// One index per pixel into a fresh image.
void put(Surface& s, int x, int y, std::uint8_t v) {
    if (x >= 0 && y >= 0 && x < s.width() && y < s.height()) s.pixels()[static_cast<std::size_t>(y) * s.stride() + x] = v;
}

}  // namespace

ImagePtr pad_image(Gfx& g, const PadPicture& p, const std::function<int(int)>& index) {
    if (!p.ok()) return nullptr;
    ImagePtr img = g.create_image(p.w, p.h);
    img->flush();
    std::uint8_t map[256] = {};
    bool known[256] = {};
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) {
            const int v = p.at(x, y);
            if (v == 0) continue;
            if (!known[v]) {
                map[v] = static_cast<std::uint8_t>(index ? index(v) : v);
                known[v] = true;
            }
            put(*img, x, y, map[v]);
        }
    return img;
}

LaunchFlame launch_flame(Gfx& g, const fmt::Dib& flame280, int row) {
    (void)row;  // y != 0 sets ISPACE.DLL DGROUP:0x1ea6 = 1 [BYTES ISPACE.DLL seg6:0x5f0e-0x5f23] [OPEN: its effect]
    LaunchFlame out;
    if (flame280.height <= 0 || flame280.bpp != 4) return out;
    // The load seg5:0x1b8e(hPal, 0x118, DGROUP:0x15f, 0, 4, -1, 0) [BYTES ISPACE.DLL seg6:0x5f2f-0x5f59]
    // (verified claim 69).
    fmt::Dib d = flame280;
    g.palettes().recolour_graphic(g.palette(), kFlameGraphic, d.palette, 0, 4, -1, 0, false);
    // Direction 0 turns nothing (T1 = 0, T2 = -512, offsets 0) [BYTES ISPACE.DLL DGROUP:0xf6
    // DGROUP:0x108], so cell 0 is the graphic's non-zero nibbles in place; the gap fill of rows and
    // columns 1 ... 16 [BYTES ISPACE.DLL seg6:0x638c-0x6411]; no 2 x 2 average for x != 0 [BYTES
    // ISPACE.DLL seg6:0x6413-0x6432]; the bitmap through seg5:0x23a4 [OPEN: read as seg5:0x2080's
    // nearest entries] [DESIGN].
    const int w = std::min(d.width, 18), h = std::min(d.height, 18);
    std::vector<std::uint8_t> nib(18 * 18, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) nib[static_cast<std::size_t>(y) * 18 + x] = d.index_at(x, y);
    for (int y = 1; y < 17; ++y)
        for (int x = 1; x < 17; ++x) {
            std::uint8_t& p = nib[static_cast<std::size_t>(y) * 18 + x];
            const std::uint8_t l = nib[static_cast<std::size_t>(y) * 18 + x - 1], r = nib[static_cast<std::size_t>(y) * 18 + x + 1];
            if (p == 0 && l != 0 && r != 0) p = l;
        }
    out.img = g.create_image(18, 18);
    out.img->flush();
    for (int y = 0; y < 18; ++y)
        for (int x = 0; x < 18; ++x) {
            const std::uint8_t v = nib[static_cast<std::size_t>(y) * 18 + x];
            if (v == 0 || v >= d.palette.size()) continue;
            const std::uint32_t c = d.palette[v] & 0xffffffu;
            put(*out.img, x, y, static_cast<std::uint8_t>(nearest_index(g.palettes().device(), Rgb::of(c))));
        }
    out.mask = g.mask(*out.img);  // seg10:0x6ec6(DGROUP:0x3cc8) [BYTES seg15:0x2bed]
    return out;
}

}  // namespace is::gfx
