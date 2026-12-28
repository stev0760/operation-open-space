// The defenders' sheet seg10:0x464a / seg10:0x4672(0, 3) (src/gfx/def_sheet.h), against the
// listing [BYTES seg10:0x4672-0x49d3], against GDI under Win32 (Wine in CTest) and against the
// game's BITMAP DEF (skipped without the original).
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "doctest.h"

#include "assets/asset_store.h"
#include "gfx/def_sheet.h"
#include "gfx/surface.h"
#include "png_decode.h"

using namespace is;
using gfx::DefCopy;
using gfx::DefSheetLayout;
using gfx::DefSheetPixels;
namespace fs = std::filesystem;

namespace {

// A 65 x 26 test bitmap with no symmetry: pixel (x, y) is white when (x·7 + y·13 + x·y) % 5 < 2,
// plus a marker at each frame's top-left pixel.
bool pattern(int x, int y) {
    if (x % 13 == 0 && y % 13 == 0) return true;
    return (x * 7 + y * 13 + x * y) % 5 < 2;
}

// The cell of heading h, row r of a sheet with side s and gap g, as the mover reads it: the
// independent statement of the transforms (defenders.md 3.6): heading i = frame i (i = 0..4),
// 8 - i the vertical flip of frame i (i = 0..3), 8 + i frame i turned 180 degrees (i = 1..3),
// 16 - i frame i mirrored (i = 1..4).
bool expected_white(int h, int r, int cx, int cy, int s, const std::function<bool(int, int)>& w) {
    int f = 0, fx = cx, fy = cy;
    if (h <= 4) {
        f = h;
    } else if (h <= 8) {
        f = 8 - h;
        fy = s - 1 - cy;
    } else if (h <= 11) {
        f = h - 8;
        fx = s - 1 - cx;
        fy = s - 1 - cy;
    } else {
        f = 16 - h;
        fx = s - 1 - cx;
    }
    return w(f * s + fx, r * s + fy);
}

fs::path original_dir() {
    const char* v = std::getenv("IS_ORIGINAL_DIR");
    if (!v || !*v || !fs::is_directory(v)) return {};
    return v;
}

}  // namespace

TEST_CASE("def sheet: seg10:0x4672's measures for DEF 65 x 26 and gap 3") {
    const DefSheetLayout l = gfx::def_sheet_layout(65, 26, 3);
    CHECK(l.side == 13);  // 65 / 5 [BYTES seg10:0x4691-0x469c]
    CHECK(l.rows == 2);   // 26 / 13 [BYTES seg10:0x469f-0x46a5]
    CHECK(l.gap == 3);
    CHECK(l.width == 259);  // (13 + 3)·16 + 3 [BYTES seg10:0x4706-0x4714]
    CHECK(l.height == 35);  // (13 + 3)·2 + 3 [BYTES seg10:0x4715-0x471d]
    CHECK_FALSE(gfx::def_sheet_layout(4, 26, 3).valid());  // a side of 0 [DESIGN]
}

TEST_CASE("def sheet: the 32 copies in the original's order and places") {
    const std::vector<DefCopy> c = gfx::def_sheet_copies(gfx::def_sheet_layout(65, 26, 3));
    REQUIRE(c.size() == 32);
    // Row 0, i = 0: the BitBlt of frame 0, then heading 8 (vertical flip) [BYTES seg10:0x48e0
    // seg10:0x492b-0x4966].
    CHECK(c[0].heading == 0);
    CHECK(c[0].x == 3);
    CHECK(c[0].y == 3);
    CHECK(c[0].w == 13);
    CHECK(c[0].h == 13);
    CHECK_FALSE(c[0].stretch);
    CHECK(c[1].heading == 8);
    CHECK(c[1].x == 8 * 16 + 3);    // 131
    CHECK(c[1].y == 13 + 3 - 1);    // 15
    CHECK(c[1].w == 13);
    CHECK(c[1].h == -13);
    CHECK(c[1].sx == 0);
    CHECK(c[1].stretch);
    // i = 1: BitBlt heading 1, then 7 (flip), 9 (turn), 15 (mirror) [BYTES seg10:0x47e6-0x48c6].
    CHECK(c[2].heading == 1);
    CHECK(c[2].x == 19);
    CHECK(c[2].sx == 13);
    CHECK(c[3].heading == 7);
    CHECK(c[3].x == 7 * 16 + 3);
    CHECK(c[3].y == 15);
    CHECK(c[3].h == -13);
    CHECK(c[4].heading == 9);
    CHECK(c[4].x == 9 * 16 + 15);  // 159
    CHECK(c[4].y == 15);
    CHECK(c[4].w == -13);
    CHECK(c[4].h == -13);
    CHECK(c[5].heading == 15);
    CHECK(c[5].x == 15 * 16 + 15);  // 255
    CHECK(c[5].y == 3);
    CHECK(c[5].w == -13);
    CHECK(c[5].h == 13);
    // i = 4: BitBlt heading 4, then heading 12 mirrored [BYTES seg10:0x479b-0x47e3].
    CHECK(c[14].heading == 4);
    CHECK(c[14].sx == 52);
    CHECK(c[15].heading == 12);
    CHECK(c[15].x == 12 * 16 + 15);  // 207
    CHECK(c[15].y == 3);
    CHECK(c[15].w == -13);
    CHECK(c[15].sx == 52);
    // Row 1 starts at source y 13 and sheet y 16 [BYTES seg10:0x4970-0x4979].
    CHECK(c[16].heading == 0);
    CHECK(c[16].row == 1);
    CHECK(c[16].y == 19);
    CHECK(c[16].sy == 13);
    CHECK(c[17].y == 16 + 15);
    // Every heading once per row.
    for (int r = 0; r < 2; ++r) {
        int seen[16] = {};
        for (const DefCopy& k : c)
            if (k.row == r) ++seen[k.heading];
        for (int h = 0; h < 16; ++h) CHECK(seen[h] == 1);
    }
}

TEST_CASE("def sheet: each heading's cell is its frame flipped, turned or mirrored") {
    const DefSheetPixels p = gfx::def_sheet_pixels(65, 26, pattern, 3);
    REQUIRE(p.w == 259);
    REQUIRE(p.h == 35);
    int white = 0;
    for (int r = 0; r < 2; ++r)
        for (int h = 0; h < 16; ++h)
            for (int cy = 0; cy < 13; ++cy)
                for (int cx = 0; cx < 13; ++cx) {
                    const bool e = expected_white(h, r, cx, cy, 13, pattern);
                    const std::uint8_t v = p.at(h * 16 + 3 + cx, r * 16 + 3 + cy);
                    INFO("heading ", h, " row ", r, " cell (", cx, ", ", cy, ")");
                    CHECK(v == (e ? gfx::kDefWhite : gfx::kDefBlack));
                    white += e ? 1 : 0;
                }
    CHECK(white > 0);
    // The gutters stay black: column 0 ... 2, the 3 columns between cells, row 0 ... 2 and 16 ... 18.
    for (int y = 0; y < 35; ++y)
        for (int x = 0; x < 259; ++x) {
            const bool in_cell = x >= 3 && (x - 3) % 16 < 13 && y >= 3 && (y - 3) % 16 < 13;
            if (!in_cell) CHECK(p.at(x, y) == gfx::kDefBlack);
        }
}

TEST_CASE("def sheet golden: the game's BITMAP DEF at Size 1") {
    const fs::path dir = original_dir();
    if (dir.empty()) {
        MESSAGE("skipped: IS_ORIGINAL_DIR not available");
        return;
    }
    assets::AssetStore store(dir);
    fmt::Dib def;
    try {
        def = store.bitmap("DEF", assets::kGraphicsDll);
    } catch (const std::exception& x) {
        INFO("BITMAP DEF: ", x.what());
        REQUIRE(false);
    }
    REQUIRE(def.width == 65);
    REQUIRE(def.height == 26);
    REQUIRE(def.bpp == 1);
    CHECK(gfx::is_black_and_white(def));
    const DefSheetPixels p = gfx::def_sheet_pixels(def, gfx::kDefGap);
    REQUIRE(p.w == 259);
    REQUIRE(p.h == 35);
    // DEF's colour table is [ffffff, 000000]: index 0 is white.
    const auto white = [&def](int x, int y) { return (def.rgb_at(x, y) & 0xffffff) == 0xffffff; };
    int whites = 0;
    for (int r = 0; r < 2; ++r)
        for (int h = 0; h < 16; ++h)
            for (int cy = 0; cy < 13; ++cy)
                for (int cx = 0; cx < 13; ++cx) {
                    const bool e = expected_white(h, r, cx, cy, 13, white);
                    whites += e ? 1 : 0;
                    CHECK(p.at(h * 16 + 3 + cx, r * 16 + 3 + cy) == (e ? gfx::kDefWhite : gfx::kDefBlack));
                }
    // Frame 0 (heading 0, the defender pointing up) as the bitmap holds it, rows 0 and 12, and
    // the white count of the whole sheet (16 headings of 5 frames' pixels).
    std::string top, bottom;
    for (int cx = 0; cx < 13; ++cx) {
        top += p.at(3 + cx, 3) ? '#' : '.';
        bottom += p.at(3 + cx, 15) ? '#' : '.';
    }
    CHECK(top == "......#......");
    CHECK(bottom == "#....#.#....#");
    // Heading 8 is heading 0 upside down: its top row is frame 0's bottom row.
    std::string h8;
    for (int cx = 0; cx < 13; ++cx) h8 += p.at(8 * 16 + 3 + cx, 3) ? '#' : '.';
    CHECK(h8 == bottom);
    CHECK(whites > 0);
}

// ---- the oracle: defenders on screen in ships-0006 against the sheet's cells

namespace {

// work/oracle/<run> beside IS_ORIGINAL_DIR (work/extracted/game).
fs::path oracle_dir(const char* run) {
    fs::path base = original_dir();
    if (base.empty()) return {};
    if (!base.has_filename()) base = base.parent_path();
    const fs::path d = base.parent_path().parent_path() / "oracle" / run;
    return fs::is_directory(d) ? d : fs::path();
}

}  // namespace

TEST_CASE("def sheet golden: defenders in the oracle's frames are the sheet's cells in a brush colour") {
    const fs::path dir = original_dir();
    const fs::path od = oracle_dir("ships-0006");
    if (dir.empty() || od.empty()) {
        MESSAGE("skipped: IS_ORIGINAL_DIR or work/oracle/ships-0006 not available");
        return;
    }
    assets::AssetStore store(dir);
    const DefSheetPixels p = gfx::def_sheet_pixels(store.bitmap("DEF", assets::kGraphicsDll), gfx::kDefGap);
    REQUIRE(p.w == 259);
    // (frame, heading, the 13 x 13 cell's top-left on screen, the colour): the drawn 14 x 14 cell
    // starts one pixel up and left, at the sheet's black border (defenders.md 3.6). The colours are
    // DGROUP:0x576c's brushes (state + DGROUP:0xb6a): 0xffffff brush 4, 0xe0e0e0 brush 3 (state 0),
    // RGB(64, 255, 64) brush 8 (state 5), RGB(196, 0, 0) brush 16 and RGB(223, 32, 0) brush 17
    // (state 15) [ORACLE ships-0006].
    struct Seen {
        const char* file = nullptr;
        int heading = 0, x = 0, y = 0;
        std::uint32_t rgb = 0;
    };
    // clang-format off
    const Seen seen[] = {
        {"e1/b-c0008.png", 0, 348, 537, 0xffffff}, {"e1/b-c0010.png", 3, 504, 559, 0xc0c0c0},
        {"d2/g-c0009.png", 12, 466, 334, 0x40ff40}, {"d2/g-c0009.png", 10, 536, 645, 0xe0e0e0},
        {"f3/g-c0037.png", 12, 515, 204, 0xdf2000}, {"f3/g-c0039.png", 9, 220, 233, 0xc40000},
        {"f3/g-c0011.png", 7, 474, 389, 0x40ff40},  {"f3/g-c0018.png", 15, 637, 275, 0xa0dfa0},
        {"h1/h-c0031.png", 13, 193, 79, 0xc40000},  {"g1/g-c0031.png", 11, 197, 214, 0xa0a0a0},
        {"i1/i-c0006.png", 6, 77, 330, 0xe0e0e0},   {"d2/g-c0007.png", 14, 135, 130, 0x60e060},
    };
    // clang-format on
    int checked = 0;
    for (const Seen& s : seen) {
        const fs::path f = od / s.file;
        if (!fs::exists(f)) continue;
        const pngtest::Image im = pngtest::read(f.string());
        REQUIRE(im.w >= 1024);
        int white = 0, match = 0;
        for (int cy = 0; cy < 13; ++cy)
            for (int cx = 0; cx < 13; ++cx) {
                const bool on = p.at(s.heading * 16 + 3 + cx, 3 + cy) == gfx::kDefWhite;
                const bool lit = im.at(s.x + cx, s.y + cy) == s.rgb;
                white += on ? 1 : 0;
                match += on == lit ? 1 : 0;
            }
        INFO(s.file, " heading ", s.heading);
        CHECK(white > 40);
        CHECK(match == 169);
        ++checked;
    }
    CHECK(checked > 0);
}

#ifdef _WIN32
#include "gfx/surface_win32.h"
#include <windows.h>

// The original's calls drawn again through GDI: DEF as a monochrome bitmap in its own DC, the
// sheet an index image, PatBlt BLACKNESS, BitBlt and StretchBlt with the listing's extents. Under
// Wine the result is the port's pixels bit for bit [DESIGN ADR 0017's approach].
TEST_CASE("def sheet win32: GDI's BitBlt and negative-extent StretchBlt give the port's pixels") {
    const int w = 65, h = 26;
    std::vector<std::uint8_t> bits(static_cast<std::size_t>(gfx::mono_stride(w)) * h, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (pattern(x, y))
                bits[static_cast<std::size_t>(y) * gfx::mono_stride(w) + (x >> 3)] |=
                    static_cast<std::uint8_t>(0x80 >> (x & 7));
    gfx::Surface src = gfx::Surface::mono(w, h, bits);
    const DefSheetLayout l = gfx::def_sheet_layout(w, h, 3);
    gfx::Surface dst = gfx::Surface::index8(l.width, l.height);
    REQUIRE(is::gfx::surface_dc(src));
    REQUIRE(is::gfx::surface_dc(dst));
    PatBlt(is::gfx::surface_dc(dst), 0, 0, l.width, l.height, BLACKNESS);  // [BYTES seg10:0x4778]
    SetStretchBltMode(is::gfx::surface_dc(dst), COLORONCOLOR);
    for (const DefCopy& c : gfx::def_sheet_copies(l)) {
        if (c.stretch)
            StretchBlt(is::gfx::surface_dc(dst), c.x, c.y, c.w, c.h, is::gfx::surface_dc(src), c.sx, c.sy, l.side, l.side, SRCCOPY);
        else
            BitBlt(is::gfx::surface_dc(dst), c.x, c.y, c.w, c.h, is::gfx::surface_dc(src), c.sx, c.sy, SRCCOPY);
    }
    dst.flush();
    const DefSheetPixels p = gfx::def_sheet_pixels(w, h, pattern, 3);
    int differ = 0;
    for (int y = 0; y < l.height; ++y)
        for (int x = 0; x < l.width; ++x)
            if (dst.at(x, y) != p.at(x, y)) ++differ;
    CHECK(differ == 0);
}
#endif
