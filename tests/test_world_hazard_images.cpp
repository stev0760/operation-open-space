// The hazards' pictures (src/world/hazard_images.h, docs/re/hazards.md 3.10): the layout, the
// angle walk and the paste offsets against the facts of re/tests/test_re_facts_m5s6.py (F3-F8),
// the builder's calls and pixels on synthetic graphics, the cache (a hit, a miss, a hit on a
// freed slot, no free slot), the eviction seg10:0x1dd8 and the key resets, the renderer argument
// fix of player_sheet.cpp (a gap word of 100 reaches ordinal 2 as 0), and the golden: each class's
// sheet built from the game's graphics and compared pixel for pixel with the reference cells of
// work/analysis/m5/s6-img-ref/ and the cells cut from hazards-0002's play area (skips without
// IS_ORIGINAL_DIR or the bulk).
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "assets/asset_store.h"
#include "doctest.h"
#include "formats/dib.h"
#include "gfx/gfx.h"
#include "gfx/palette.h"
#include "gfx/ship_sheet.h"
#include "gfx/surface.h"
#include "png_decode.h"
#include "world/flight.h"
#include "world/hazard_classes.h"
#include "world/hazard_images.h"
#include "world/player_sheet.h"
#include "world/rescale.h"
#include "world/sprite.h"
#include "world/world.h"

using namespace is::world;

namespace {

// ---- a Blitter that records its calls and keeps every image's index pixels

struct Pix {
    int w = 0, h = 0;
    std::vector<std::uint8_t> px;
    std::uint8_t at(int x, int y) const { return px[static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)]; }
};

// RecordingBlitter's calls plus the pixels of the index model (ADR 0007): BLACKNESS is index 0,
// a mask holds 255 where its source is index 0 (the bit 1 GDI maps to the background colour
// DIBINDEX(255)) and 0 elsewhere, SRCAND and SRCPAINT work on the indices.
class PixelBlitter : public RecordingBlitter {
public:
    std::function<bool(int id, int mode, Pix&)> loader;
    std::map<DcId, Pix> pix;

    DcId create_image(int w, int h) override {
        const DcId d = RecordingBlitter::create_image(w, h);
        pix[d] = Pix{w, h, std::vector<std::uint8_t>(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), 0)};
        return d;
    }
    DcId create_image_from(int w, int h, const std::vector<std::uint8_t>& index) override {
        const DcId d = RecordingBlitter::create_image_from(w, h, index);
        pix[d] = Pix{w, h, index};
        return d;
    }
    DcId load_graphic(int id, int mode, int arg) override {
        const DcId d = RecordingBlitter::load_graphic(id, mode, arg);
        Pix p;
        if (loader && loader(id, mode, p)) pix[d] = p;
        return d;
    }
    DcId create_mask(DcId src) override {
        const DcId d = RecordingBlitter::create_mask(src);
        const auto it = pix.find(src);
        if (it == pix.end()) return d;
        Pix m = it->second;
        for (std::uint8_t& v : m.px) v = v == 0 ? 255 : 0;
        pix[d] = m;
        return d;
    }
    void delete_image(DcId id) override {
        RecordingBlitter::delete_image(id);
        pix.erase(id);
    }
    void pat_blt(DcId dst, int x, int y, int w, int h, std::uint32_t rop) override {
        RecordingBlitter::pat_blt(dst, x, y, w, h, rop);
        const auto it = pix.find(dst);
        if (it == pix.end() || (rop != kBlackness && rop != kWhiteness)) return;
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) put(it->second, x + i, y + j, rop == kBlackness ? 0 : 255);
    }
    void bit_blt(DcId dst, int x, int y, int w, int h, DcId src, int sx, int sy, std::uint32_t rop) override {
        RecordingBlitter::bit_blt(dst, x, y, w, h, src, sx, sy, rop);
        const auto d = pix.find(dst);
        const auto s = pix.find(src);
        if (d == pix.end() || s == pix.end()) return;
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) {
                const int u = sx + i, v = sy + j, tx = x + i, ty = y + j;
                if (u < 0 || v < 0 || u >= s->second.w || v >= s->second.h) continue;
                if (tx < 0 || ty < 0 || tx >= d->second.w || ty >= d->second.h) continue;
                const std::uint8_t a = s->second.at(u, v);
                std::uint8_t& t = d->second.px[static_cast<std::size_t>(ty) * static_cast<std::size_t>(d->second.w) +
                                               static_cast<std::size_t>(tx)];
                if (rop == kSrcCopy) t = a;
                else if (rop == kSrcAnd) t = static_cast<std::uint8_t>(t & a);
                else if (rop == kSrcPaint) t = static_cast<std::uint8_t>(t | a);
            }
    }
    bool image_size(DcId id, int& w, int& h) const override {
        const auto it = pix.find(id);
        if (it == pix.end()) return false;
        w = it->second.w;
        h = it->second.h;
        return true;
    }
    bool read_index(DcId id, std::vector<std::uint8_t>& px, int& w, int& h) const override {
        const auto it = pix.find(id);
        if (it == pix.end()) return false;
        px = it->second.px;
        w = it->second.w;
        h = it->second.h;
        return true;
    }
    const Pix* of(DcId id) const {
        const auto it = pix.find(id);
        return it == pix.end() ? nullptr : &it->second;
    }
    std::size_t count(BlitCall::Op op) const {
        return static_cast<std::size_t>(std::count_if(calls.begin(), calls.end(), [op](const BlitCall& c) { return c.op == op; }));
    }

private:
    static void put(Pix& p, int x, int y, std::uint8_t v) {
        if (x < 0 || y < 0 || x >= p.w || y >= p.h) return;
        p.px[static_cast<std::size_t>(y) * static_cast<std::size_t>(p.w) + static_cast<std::size_t>(x)] = v;
    }
};

// Synthetic graphics: a square of side n filled with `v`, the corners black.
Pix ball(int n, std::uint8_t v) {
    Pix p{n, n, std::vector<std::uint8_t>(static_cast<std::size_t>(n) * static_cast<std::size_t>(n), v)};
    p.px[0] = p.px[static_cast<std::size_t>(n - 1)] = 0;
    return p;
}

// The synthetic world of the unit tests: B 610 17 x 17 (index 20), 630/700 22 x 22 (index 21),
// A 620 13 x 13, 640 17 x 17, 850 31 x 31.
bool synthetic_loader(int id, int /*mode*/, Pix& p) {
    switch (id) {
    case 610: p = ball(17, 20); return true;
    case 630:
    case 700: p = ball(22, 21); return true;
    case 620: p = ball(13, 30); return true;
    case 640: p = ball(17, 31); return true;
    case 850: p = ball(31, 32); return true;
    default: return false;
    }
}

// The renderer stand-in: 16 headings of wA x wA, gap 0, heading i's pixels all 40 + i but for a
// black top-left pixel; it records the requests.
struct StripRenderer {
    std::vector<SheetRequest> seen;
    bool operator()(const SheetRequest& req, SheetPixels& px) {
        seen.push_back(req);
        Pix g;
        if (!synthetic_loader(req.graphic_id, 0, g)) return false;
        const int n = g.h;
        px.w = 16 * n;
        px.h = n;
        px.source_height = n;
        px.index.assign(static_cast<std::size_t>(px.w) * static_cast<std::size_t>(px.h), 0);
        for (int i = 0; i < 16; ++i)
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                    if (x + y > 0)
                        px.index[static_cast<std::size_t>(y) * static_cast<std::size_t>(px.w) +
                                 static_cast<std::size_t>(i * n + x)] = static_cast<std::uint8_t>(40 + i);
        return true;
    }
};

// One test's world: a filled class table, the keys, the image table and the blitter.
struct Rig {
    PixelBlitter out;
    ImageSlotTable images{};
    HazardImageKeys keys{};
    HazardClassTable classes{};
    StripRenderer strip;
    SheetRenderer render;
    Rig() {
        out.loader = synthetic_loader;
        fill_hazard_classes(classes);
        render = [this](const SheetRequest& r, SheetPixels& p) { return strip(r, p); };
    }
    HazardImageRequest request(int cls) const {
        const HazardClass& c = hazard_class_row(classes, cls);
        HazardImageRequest r;
        r.graphic_b = c.graphic_b;
        r.graphic_a = c.graphic_a;
        r.image_key = c.image_key;
        r.fan = c.weapon == kFanWeapon;
        r.cls = static_cast<std::int16_t>(cls);
        return r;
    }
    std::int16_t build(int cls, std::int16_t selector = 0, int size_level = 1) {
        HazardImageContext c{out, images, keys, classes, render, selector, size_level};
        return build_hazard_image(c, request(cls));
    }
};

// The guard log's lines, restored at the end of the scope.
struct GuardLog {
    std::vector<std::string> lines;
    GuardLog() {
        set_guard_todo([this](const std::string& what, const char* address) { lines.push_back(what + " " + address); });
    }
    ~GuardLog() { set_guard_todo({}); }
    GuardLog(const GuardLog&) = delete;
    GuardLog& operator=(const GuardLog&) = delete;
};

}  // namespace

// ---- the facts (re/tests/test_re_facts_m5s6.py)

TEST_CASE("hazard images: the layout S7, S9, S10, S17 (F3)") {
    struct Case {
        std::int16_t wa = 0, wb = 0;
        bool fan = false;
        HazardLayout want;
    };
    const Case cases[] = {
        {13, 17, false, {25, 5, 485, 35, 26, 4}},  // the turret (620 over 610)
        {17, 17, false, {33, 5, 613, 43, 34, 4}},  // 640 over 610
        {17, 22, false, {33, 5, 613, 43, 34, 4}},  // 640 over 630 or 700
        {31, 0, true, {31, 5, 581, 41, 32, 4}},    // the FAN, no B
    };
    for (const Case& k : cases) {
        CAPTURE(k.wa);
        CAPTURE(k.wb);
        const HazardLayout l = hazard_layout(k.wa, k.wb, k.fan);
        CHECK(l.side == k.want.side);
        CHECK(l.gap == k.want.gap);
        CHECK(l.width == k.want.width);
        CHECK(l.height == k.want.height);
        CHECK(l.stored_side == k.want.stored_side);
        CHECK(l.stored_gap == k.want.stored_gap);
    }
    // An even side keeps its value and the gap 6; wA > wB with the flag takes wA; 2wA <= wB takes wB.
    const HazardLayout even = hazard_layout(10, 22, false);
    CHECK(even.side == 22);
    CHECK(even.gap == 6);
    CHECK(even.stored_side == 22);
    CHECK(even.stored_gap == 6);
    CHECK(hazard_layout(20, 17, true).side == 20);
    CHECK(hazard_layout(8, 17, false).side == 17);
}

TEST_CASE("hazard images: the scaled sheets of seg10:0x6308 (F4)") {
    const int sheets[3][2] = {{485, 35}, {613, 43}, {581, 41}};
    const int size0[3][2] = {{242, 17}, {306, 21}, {290, 20}};
    const int size2[3][2] = {{970, 70}, {1226, 86}, {1162, 82}};
    for (int k = 0; k < 3; ++k) {
        CHECK(rescaled_extent(sheets[k][0], 0) == size0[k][0]);
        CHECK(rescaled_extent(sheets[k][1], 0) == size0[k][1]);
        CHECK(rescaled_extent(sheets[k][0], 2) == size2[k][0]);
        CHECK(rescaled_extent(sheets[k][1], 2) == size2[k][1]);
    }
}

TEST_CASE("hazard images: the angle walk and cos128 / sin128 of the angles (F5, F6)") {
    const std::int16_t angles[16] = {270, 247, 225, 202, 180, 157, 135, 112, 90, 67, 45, 22, 0, -23, -45, -68};
    const std::int16_t cosines[16] = {0, -51, -92, -119, -128, -119, -92, -49, 0, 51, 92, 119, 128, 119, 92, 49};
    const std::int16_t sines[16] = {-128, -119, -92, -49, 0, 51, 92, 119, 128, 119, 92, 49, 0, -51, -92, -119};
    for (int i = 0; i < 16; ++i) {
        CAPTURE(i);
        CHECK(hazard_heading_angle(i) == angles[i]);
        CHECK(cos128(angles[i]) == cosines[i]);
        CHECK(sin128(angles[i]) == sines[i]);
    }
}

TEST_CASE("hazard images: A's and B's places in the built cell (F7, F8)") {
    // (X - cell_left, Y - gap) with cell_left = gap + (gap + side)·i.
    const int turret[16][2] = {{6, 0}, {8, 1}, {10, 2}, {11, 4}, {12, 6}, {11, 8}, {10, 10}, {8, 11}, {6, 12}, {4, 11}, {2, 10}, {1, 8}, {0, 6}, {1, 4}, {2, 2}, {4, 1}};
    const int cone[16][2] = {{8, 0}, {11, 1}, {13, 3}, {15, 5}, {16, 8}, {15, 11}, {13, 13}, {11, 15}, {8, 16}, {5, 15}, {3, 13}, {1, 11}, {0, 8}, {1, 5}, {3, 3}, {5, 1}};
    const HazardLayout t = hazard_layout(13, 17, false), s = hazard_layout(17, 17, false);
    for (int i = 0; i < 16; ++i) {
        CAPTURE(i);
        const HazardSheetPoint p = hazard_overlay_at(t, 13, i);
        CHECK(p.x - (t.gap + (t.gap + t.side) * i) == turret[i][0]);
        CHECK(p.y - t.gap == turret[i][1]);
        const HazardSheetPoint q = hazard_overlay_at(s, 17, i);
        CHECK(q.x - (s.gap + (s.gap + s.side) * i) == cone[i][0]);
        CHECK(q.y - s.gap == cone[i][1]);
        // B: (4, 4) under the turret, (8, 8) for 610 and (5, 5) for 630 / 700 under side 33.
        const HazardSheetPoint b = hazard_base_at(t, 17, i);
        CHECK(b.x - (t.gap + (t.gap + t.side) * i) == 4);
        CHECK(b.y - t.gap == 4);
        CHECK(hazard_base_at(s, 17, i).y - s.gap == 8);
        CHECK(hazard_base_at(s, 22, i).y - s.gap == 5);
        // The FAN: its rotations fill the cell (offset 0).
        const HazardLayout f = hazard_layout(31, 0, true);
        CHECK(hazard_fan_at(f, 31, i).x == f.gap + (f.gap + f.side) * i);
        CHECK(hazard_fan_at(f, 31, i).y == f.gap);
    }
}

TEST_CASE("hazard images: the request from a gun record's entry (seg9:0x1c18-0x1c27, seg9:0x1b4a-0x1b62)") {
    HazardClassTable classes{};
    fill_hazard_classes(classes);
    Pool8Entry e;
    e.at(0x20) = 640;
    e.at(0x22) = 610;
    e.at(0x2a) = 4;
    e.at(0x30) = kDoughnutLauncher;
    e.at(0x0a) = 16;
    HazardImageRequest r = hazard_image_request(e, classes);
    CHECK(r.graphic_b == 610);
    CHECK(r.graphic_a == 640);
    CHECK(r.image_key == 4);
    CHECK(r.cls == kDoughnutLauncher);
    CHECK_FALSE(r.fan);
    // The FAN flag is the class byte +3 = 0xff, not the entry's weapon, which a sucking FAN holds
    // as -3.
    e.at(0x20) = 850;
    e.at(0x22) = -1;
    e.at(0x2a) = 3;
    e.at(0x30) = kFan;
    e.at(0x0a) = -3;
    r = hazard_image_request(e, classes);
    CHECK(r.fan);
    CHECK(r.graphic_b == -1);
}

// ---- the builder

TEST_CASE("hazard images: a turret's build, call by call (seg10:0x18b0 S1-S17)") {
    Rig rig;
    const std::int16_t s = rig.build(kGunTurret);
    CHECK(s == 0x1b);  // the last free slot of 0x17 ... 0x1b
    // The keys of slot 0x1b (DGROUP:0x38be): A 620, B 610, key 3.
    CHECK(rig.keys.slot[4].graphic_a == 620);
    CHECK(rig.keys.slot[4].graphic_b == 610);
    CHECK(rig.keys.slot[4].image_key == 3);
    // S17: the stored side 26 and gap 4.
    CHECK(rig.classes[kGunTurret].cell_side == 26);
    CHECK(rig.classes[kGunTurret].cell_gap == 4);
    // S4: ordinal 2 for A into slot 0x1c with w2 = 100, scheme 12, w5 1, scale 0, mode 0, sel 0.
    REQUIRE(rig.strip.seen.size() == 1);
    const SheetRequest& q = rig.strip.seen[0];
    CHECK(q.slot == kSlotHazardStrip);
    CHECK(q.graphic_id == 620);
    CHECK(q.file.empty());
    CHECK(q.w1 == 1);
    CHECK(q.gap_word == 100);
    CHECK(q.recolour_a == 3);
    CHECK(q.recolour_b == 3);
    CHECK(q.w5 == 1);
    CHECK(q.scale == 0);
    CHECK(q.colour_a == 12);
    CHECK(q.colour_b == 12);
    CHECK(q.mode == 0);
    CHECK(q.sel == 0);
    // The slot holds a 485 x 35 sheet; slot 0x1c is free again; B's DC, A's measuring load and the
    // mask are deleted.
    int w = 0, h = 0;
    REQUIRE(rig.out.image_size(rig.images[0x1b], w, h));
    CHECK(w == 485);
    CHECK(h == 35);
    CHECK(rig.images[kSlotHazardStrip] == kDcNone);
    CHECK(rig.out.pix.size() == 1);
    // The calls: the sheet's BLACKNESS, B's 16 SRCCOPY at (9 + 30i, 9), then per heading the mask
    // (SRCAND) and A (SRCPAINT) at F7's offsets.
    const DcId sheet = rig.images[0x1b];
    std::vector<BlitCall> want;
    want.push_back(pat_blt_call(sheet, 0, 0, 485, 35, kBlackness));
    DcId b_dc = kDcNone, strip_dc = kDcNone, mask_dc = kDcNone;
    for (const auto& im : rig.out.images) {
        if (im.graphic == 610 && im.name.empty() && b_dc == kDcNone) b_dc = im.id;
        if (im.name == "mask") mask_dc = im.id, strip_dc = static_cast<DcId>(im.graphic);
    }
    REQUIRE(b_dc != kDcNone);
    REQUIRE(mask_dc != kDcNone);
    for (int i = 0; i < 16; ++i) want.push_back(bit_blt_call(sheet, 9 + 30 * i, 9, 17, 17, b_dc, 0, 0, kSrcCopy));
    const int f7[16][2] = {{6, 0}, {8, 1}, {10, 2}, {11, 4}, {12, 6}, {11, 8}, {10, 10}, {8, 11}, {6, 12}, {4, 11}, {2, 10}, {1, 8}, {0, 6}, {1, 4}, {2, 2}, {4, 1}};
    for (int i = 0; i < 16; ++i) {
        const int x = 5 + 30 * i + f7[i][0], y = 5 + f7[i][1];
        want.push_back(bit_blt_call(sheet, x, y, 13, 13, mask_dc, 13 * i, 0, kSrcAnd));
        want.push_back(bit_blt_call(sheet, x, y, 13, 13, strip_dc, 13 * i, 0, kSrcPaint));
    }
    CHECK(rig.out.calls == want);
}

TEST_CASE("hazard images: A over B in the pixels, the stored cell's black first row and column") {
    Rig rig;
    const std::int16_t s = rig.build(kMissileLauncher);
    const Pix* p = rig.out.of(rig.images[static_cast<std::size_t>(s)]);
    REQUIRE(p);
    CHECK(p->w == 613);
    CHECK(p->h == 43);
    for (int i = 0; i < 16; ++i) {
        CAPTURE(i);
        const int stored_left = 4 + 38 * i;  // the stored cell (size 34, gap 4)
        for (int k = 0; k < 34; ++k) {
            CHECK(p->at(stored_left, 4 + k) == 0);  // its first column
            CHECK(p->at(stored_left + k, 4) == 0);  // its first row
        }
        // A's heading i pixels (40 + i) where its synthetic strip is lit, B (20) beside them.
        const HazardSheetPoint a = hazard_overlay_at(hazard_layout(17, 17, false), 17, i);
        CHECK(p->at(a.x + 5, a.y + 5) == 40 + i);
        CHECK(p->at(a.x, a.y) != 40 + i);  // A's black top-left pixel shows what lay below
    }
    // Heading 4 (A to the right of the centre): B's left part stays visible at (8 + 5 + 1, 8 + 5 + 8).
    CHECK(p->at(5 + 38 * 4 + 8 + 1, 5 + 8 + 8) == 20);
}

TEST_CASE("hazard images: the FAN copies A's rotations alone, centred (S14')") {
    Rig rig;
    const std::int16_t s = rig.build(kFan);
    CHECK(rig.classes[kFan].cell_side == 32);
    CHECK(rig.classes[kFan].cell_gap == 4);
    const Pix* p = rig.out.of(rig.images[static_cast<std::size_t>(s)]);
    REQUIRE(p);
    CHECK(p->w == 581);
    CHECK(p->h == 41);
    CHECK(rig.out.count(BlitCall::kBitBlt) == 16);  // no B, no mask paste
    for (const BlitCall& c : rig.out.calls)
        if (c.op == BlitCall::kBitBlt) CHECK(c.rop == kSrcCopy);
    CHECK(p->at(5 + 36 * 3 + 1, 5 + 1) == 43);
}

TEST_CASE("hazard images: the scheme of the image key and the quick renderer's stand-in (S3, S4)") {
    Rig rig;
    GuardLog log;
    rig.build(kSnowBlower);
    rig.build(kDoughnutLauncher, 1);
    REQUIRE(rig.strip.seen.size() == 2);
    CHECK(rig.strip.seen[0].colour_a == 9);   // key 1
    CHECK(rig.strip.seen[1].colour_a == 15);  // key 4
    CHECK(rig.strip.seen[1].sel == 0);        // selector 1 renders with the full renderer
    CHECK(std::count_if(log.lines.begin(), log.lines.end(), [](const std::string& l) {
              return l.find("ISPACE.DLL seg6:0x78ba") != std::string::npos;
          }) == 1);
}

TEST_CASE("hazard images: the cache: a hit, a miss, a hit on a freed slot, no free slot") {
    Rig rig;
    GuardLog log;
    CHECK(rig.build(kGunTurret) == 0x1b);
    const std::size_t calls = rig.out.calls.size();
    // A hit: the same slot, no call, the class bytes untouched.
    rig.classes[kGunTurret].cell_side = 99;
    CHECK(rig.build(kGunTurret) == 0x1b);
    CHECK(rig.out.calls.size() == calls);
    CHECK(rig.classes[kGunTurret].cell_side == 99);
    rig.classes[kGunTurret].cell_side = 26;
    // A miss takes the next free slot down.
    CHECK(rig.build(kFlameThrower) == 0x1a);
    CHECK(rig.keys.slot[3].graphic_b == 630);
    // A hit on a slot whose DC was freed (seg10:0x522, keys kept): the slot comes back with DC 0 and
    // nothing is built.
    free_image_slot(rig.out, rig.images, 0x1b);
    const std::size_t before = rig.out.calls.size();
    CHECK(rig.build(kGunTurret) == 0x1b);
    CHECK(rig.images[0x1b] == kDcNone);
    CHECK(rig.out.calls.size() == before);
    // The scan keeps the LAST free slot: with 0x17 and 0x1b free a miss takes 0x1b... but 0x1b's
    // keys still name the turret, so a new class takes it only through the free test.
    CHECK(rig.build(kMissileLauncher) == 0x1b);
    CHECK(rig.keys.slot[4].graphic_a == 640);
    CHECK(rig.keys.slot[4].graphic_b == 610);
    CHECK(rig.keys.slot[4].image_key == 2);
    // No free slot: slot 1, no key written, logged once.
    CHECK(rig.build(kSnowBlower) == 0x19);
    CHECK(rig.build(kDoughnutLauncher) == 0x18);
    CHECK(rig.build(kBatteryLauncher) == 0x17);
    const HazardImageKeys keys = rig.keys;
    CHECK(rig.build(kMineLayer) == kSlotHazardNoFree);
    CHECK(rig.build(kGunTurret) == kSlotHazardNoFree);
    for (int k = 0; k < kHazardImageSlots; ++k) {
        CHECK(rig.keys.slot[static_cast<std::size_t>(k)].graphic_a == keys.slot[static_cast<std::size_t>(k)].graphic_a);
        CHECK(rig.keys.slot[static_cast<std::size_t>(k)].graphic_b == keys.slot[static_cast<std::size_t>(k)].graphic_b);
    }
    CHECK(std::count_if(log.lines.begin(), log.lines.end(), [](const std::string& l) {
              return l.find("seg10:0x1911") != std::string::npos;
          }) == 1);
}

TEST_CASE("hazard images: the zero keys of a new process match a request of zeros (BSS)") {
    // A class of -1 reads the zero row: B 0, A 0, key 0, which slot 0x17's zero keys match, so the
    // builder returns 0x17 with nothing built, as the bytes do.
    Rig rig;
    HazardImageRequest r;
    r.graphic_b = 0;
    r.graphic_a = 0;
    r.image_key = 0;
    r.cls = -1;
    HazardImageContext c{rig.out, rig.images, rig.keys, rig.classes, rig.render, 0, 1};
    CHECK(build_hazard_image(c, r) == 0x17);
    CHECK(rig.out.calls.empty());
}

TEST_CASE("hazard images: the sheet at Size 0 and 2 (S16 seg10:0x6308(s, 1, 1, 1))") {
    for (const int size : {0, 2}) {
        CAPTURE(size);
        Rig rig;
        const std::int16_t s = rig.build(kGunTurret, 0, size);
        int w = 0, h = 0;
        REQUIRE(rig.out.image_size(rig.images[static_cast<std::size_t>(s)], w, h));
        CHECK(w == (size == 0 ? 242 : 970));
        CHECK(h == (size == 0 ? 17 : 70));
        // The class bytes keep the Size-1 values whatever Size is.
        CHECK(rig.classes[kGunTurret].cell_side == 26);
        CHECK(rig.classes[kGunTurret].cell_gap == 4);
    }
}

TEST_CASE("hazard images: the eviction seg10:0x1dd8 keeps the wave's two classes") {
    Rig rig;
    GuardLog log;
    CHECK(rig.build(kGunTurret) == 0x1b);
    CHECK(rig.build(kSnowBlower) == 0x1a);
    CHECK(rig.build(kMissileLauncher) == 0x19);
    const DcId turret = rig.images[0x1b];
    // This wave's classes: the turret and the missile launcher; the snow blower's slot goes.
    evict_hazard_images(rig.out, rig.images, rig.keys, rig.classes, {kGunTurret, kMissileLauncher});
    CHECK(rig.images[0x1b] == turret);
    CHECK(rig.images[0x19] != kDcNone);
    CHECK(rig.images[0x1a] == kDcNone);
    CHECK(rig.keys.slot[3].graphic_a == 0);   // A and B := 0
    CHECK(rig.keys.slot[3].graphic_b == 0);
    CHECK(rig.keys.slot[3].image_key == 1);   // the image key stays
    CHECK(rig.keys.slot[4].graphic_a == 620);
    // A dead slot is not looked at; a class of -1 matches nothing (logged once).
    evict_hazard_images(rig.out, rig.images, rig.keys, rig.classes, {-1, kGunTurret});
    CHECK(rig.images[0x1b] == turret);
    CHECK(rig.images[0x19] == kDcNone);
    CHECK(std::count_if(log.lines.begin(), log.lines.end(), [](const std::string& l) {
              return l.find("seg10:0x1dfb") != std::string::npos;
          }) == 1);
    // The next wave's turret hits its kept slot with no build.
    const std::size_t calls = rig.out.calls.size();
    CHECK(rig.build(kGunTurret) == 0x1b);
    CHECK(rig.out.calls.size() == calls);
}

TEST_CASE("hazard images: the key resets of seg10:0x22e and the rescale") {
    HazardImageKeys keys;
    for (auto& k : keys.slot) k = HazardImageKey{640, 610, 2};
    reset_hazard_keys(keys);
    for (const auto& k : keys.slot) {
        CHECK(k.graphic_a == -1);
        CHECK(k.graphic_b == -1);
        CHECK(k.image_key == 2);
    }
    clear_hazard_keys(keys);
    for (const auto& k : keys.slot) CHECK(k.image_key == -1);
}

TEST_CASE("hazard images: the find scan (seg10:0x18bf-0x1908)") {
    HazardImageKeys keys;
    ImageSlotTable images{};
    HazardImageRequest r;
    r.graphic_b = 610;
    r.graphic_a = 640;
    r.image_key = 2;
    int free_slot = -5;
    CHECK(find_hazard_image(keys, images, r, free_slot) == -1);
    CHECK(free_slot == 0x1b);
    images[0x1b] = 0x123;
    images[0x1a] = 0x124;
    CHECK(find_hazard_image(keys, images, r, free_slot) == -1);
    CHECK(free_slot == 0x19);
    keys.slot[1] = HazardImageKey{640, 610, 2};  // slot 0x18, DC 0
    CHECK(find_hazard_image(keys, images, r, free_slot) == 0x18);
    CHECK(free_slot == 0x18);  // the scan stopped at the hit
}

// ---- H1: seg10:0x6ee6's w2 >= 100

TEST_CASE("player sheet: a gap word of 100 or more reaches ordinal 2 less 100 (seg10:0x6f12-0x6f1c)") {
    SheetRequest req;
    req.gap_word = 100;
    CHECK(sheet_args(req).gap == 0);
    req.gap_word = 150;
    CHECK(sheet_args(req).gap == 50);
    req.gap_word = kSheetGapAuto;  // ships' and weapons' 99 (0x63) unchanged
    CHECK(sheet_args(req).gap == 99);
    CHECK_FALSE(sheet_rescales(0, 100, 0));
    // A one-frame graphic of side 5 with gap word 100: the sheet is 16·5 x 5, cell i at (5i, 0).
    req.gap_word = 100;
    req.mode = 0;
    req.scale = 0;
    std::vector<std::uint8_t> src(25, 7);
    const SheetPixels px = unrotated_sheet(src, 5, 5, req);
    CHECK(px.w == 80);
    CHECK(px.h == 5);
    CHECK(px.index[3 * 80 + 12] == 7);
    // The renderer itself with those arguments: 16h x h.
    is::fmt::Dib d;
    d.width = 4;
    d.height = 4;
    d.bpp = 4;
    d.bottom_up = true;
    d.palette.assign(16, 0x808080);
    d.palette[15] = 0;
    d.bits.assign(static_cast<std::size_t>(d.stride()) * 4, 0x11);
    is::gfx::PaletteArray pal{};
    is::gfx::SheetPalette sp;
    sp.working = &pal;
    sp.ramp = [](int) { return is::gfx::RampRange{20, 29}; };
    const is::gfx::ShipSheet sh = is::gfx::render_ship_sheet(d, d.palette, sheet_args(req), sp);
    CHECK(sh.width == 64);
    CHECK(sh.height == 4);
    CHECK(sh.gap == 0);
}

// ---- the golden: the game's graphics against the oracle's cells

namespace {

std::filesystem::path original_dir() {
    const char* v = std::getenv("IS_ORIGINAL_DIR");
    if (!v || !*v || !std::filesystem::is_directory(v)) return {};
    return std::filesystem::path(v);
}

// work/ beside IS_ORIGINAL_DIR (work/extracted/game).
std::filesystem::path work_dir() {
    std::filesystem::path base = original_dir();
    if (base.empty()) return {};
    if (!base.has_filename()) base = base.parent_path();
    return base.parent_path().parent_path();
}

// One class's sheet built from the game's graphics on the wave palette, with where each pixel of
// the sheet came from (0 the black ground, 1 B, 2 A).
struct GoldenSheet {
    int w = 0, h = 0;
    int side = 0, gap = 0;  // the stored cell
    std::vector<std::uint32_t> rgb;
    std::vector<std::uint8_t> from;
    is::gfx::DeviceColours device{};
};

class Golden {
public:
    explicit Golden(const std::filesystem::path& dir) : store_(dir), gfx_(&store_) {
        gfx_.set_client_size(1024, 768, 0);
        gfx_.palette_create();
        gfx_.palette_scheme(8, 0);  // the wave palette, kind 0, seg10:0x6e76(8, 0) [BYTES seg10:0x37]
        fill_hazard_classes(classes_);
        out_.loader = [this](int id, int mode, Pix& p) { return load(id, mode, p); };
        render_ = [this](const SheetRequest& r, SheetPixels& px) {
            const is::fmt::Dib dib = store_.sprite(static_cast<std::uint16_t>(r.graphic_id));
            const is::gfx::ShipSheet sh =
                is::gfx::ship_sheet_for(dib, r.graphic_id, gfx_.palettes(), gfx_.palette(), sheet_args(r));
            const bool ok = sheet_pixels_from(sh, px);
            if (ok) last_strip_ = px;
            return ok;
        };
    }

    GoldenSheet build(int cls, int size_level) {
        HazardImageContext c{out_, images_, keys_, classes_, render_, 0, size_level};
        const HazardClass& row = hazard_class_row(classes_, cls);
        HazardImageRequest r;
        r.graphic_b = row.graphic_b;
        r.graphic_a = row.graphic_a;
        r.image_key = row.image_key;
        r.fan = row.weapon == kFanWeapon;
        r.cls = static_cast<std::int16_t>(cls);
        const std::int16_t s = build_hazard_image(c, r);
        gfx_.palette_animate();
        GoldenSheet g;
        const Pix* p = out_.of(images_[static_cast<std::size_t>(s)]);
        if (!p) return g;
        g.w = p->w;
        g.h = p->h;
        g.side = sprite_side(row.cell_side, size_level);
        g.gap = sprite_side(row.cell_gap, size_level);
        g.device = gfx_.palettes().device();
        g.rgb.resize(p->px.size());
        for (std::size_t k = 0; k < p->px.size(); ++k) g.rgb[k] = g.device[p->px[k]].rgb();
        g.from = sources(row, r.fan, size_level, *p);
        // Each class gets a fresh slot: the rescale's free and key reset.
        free_image_slot(out_, images_, s);
        clear_hazard_keys(keys_);
        return g;
    }

private:
    bool load(int id, int mode, Pix& p) {
        try {
            const is::gfx::ImagePtr im = gfx_.load_graphic(id, mode, -1);
            if (!im || im->empty()) return false;
            p.w = im->width();
            p.h = im->height();
            p.px.resize(static_cast<std::size_t>(p.w) * static_cast<std::size_t>(p.h));
            for (int y = 0; y < p.h; ++y)
                for (int x = 0; x < p.w; ++x)
                    p.px[static_cast<std::size_t>(y) * static_cast<std::size_t>(p.w) + static_cast<std::size_t>(x)] = im->at(x, y);
            if (mode == 3) last_base_ = p;
            return true;
        } catch (const std::exception&) {
            return false;
        }
    }
    // The source of each pixel of the sheet, from the geometry and the two pictures at Size 1; at
    // another Size the Size-1 map goes through the same COLORONCOLOR pixel choice as the sheet
    // (rescale.h stretch_index), so each scaled pixel keeps its source's class.
    std::vector<std::uint8_t> sources(const HazardClass& row, bool fan, int size_level, const Pix& sheet) const {
        const std::int16_t wa = static_cast<std::int16_t>(last_strip_.h);
        const std::int16_t wb = row.graphic_b == -1 ? std::int16_t{0} : static_cast<std::int16_t>(last_base_.h);
        const HazardLayout l = hazard_layout(wa, wb, fan);
        const int w1 = l.width, h1 = l.height;
        std::vector<std::uint8_t> from(static_cast<std::size_t>(w1) * static_cast<std::size_t>(h1), 0);
        auto mark = [&](int x, int y, std::uint8_t v) {
            if (x >= 0 && y >= 0 && x < w1 && y < h1)
                from[static_cast<std::size_t>(y) * static_cast<std::size_t>(w1) + static_cast<std::size_t>(x)] = v;
        };
        for (int i = 0; i < 16; ++i) {
            if (row.graphic_b != -1) {
                const HazardSheetPoint b = hazard_base_at(l, wb, i);
                for (int y = 0; y < wb; ++y)
                    for (int x = 0; x < wb; ++x)
                        if (last_base_.at(x, y) != 0) mark(b.x + x, b.y + y, 1);
            }
            const HazardSheetPoint a = fan ? hazard_fan_at(l, wa, i) : hazard_overlay_at(l, wa, i);
            for (int y = 0; y < wa; ++y)
                for (int x = 0; x < wa; ++x)
                    if (last_strip_.index[static_cast<std::size_t>(y) * static_cast<std::size_t>(last_strip_.w) +
                                          static_cast<std::size_t>(i * wa + x)] != 0)
                        mark(a.x + x, a.y + y, 2);
        }
        if (size_level == 1) return from;
        return stretch_index(from, w1, h1, sheet.w, sheet.h, kColorOnColor);
    }

    is::assets::AssetStore store_;
    is::gfx::Gfx gfx_;
    PixelBlitter out_;
    ImageSlotTable images_{};
    HazardImageKeys keys_{};
    HazardClassTable classes_{};
    SheetRenderer render_;
    SheetPixels last_strip_;
    Pix last_base_;
};

// The stored cell of heading i, top-down RGB, side x side.
struct Cell {
    int side = 0;
    std::vector<std::uint32_t> rgb;
    std::vector<std::uint8_t> from;
};
Cell stored_cell(const GoldenSheet& g, int i) {
    Cell c;
    c.side = g.side;
    const int x0 = i * (g.side + g.gap) + g.gap, y0 = g.gap;
    for (int y = 0; y < g.side; ++y)
        for (int x = 0; x < g.side; ++x) {
            const int sx = x0 + x, sy = y0 + y;
            const bool in = sx < g.w && sy < g.h;
            const std::size_t k = in ? static_cast<std::size_t>(sy) * static_cast<std::size_t>(g.w) + static_cast<std::size_t>(sx) : 0;
            c.rgb.push_back(in ? g.rgb[k] : 0);
            c.from.push_back(in && !g.from.empty() ? g.from[k] : 0);
        }
    return c;
}

// How an oracle picture differs from the port's cell at an offset.
struct Diff {
    int heading = -1, dx = 0, dy = 0;
    int differ = 0;      // pixels whose colour differs
    int shape = 0;       // of them, black against non-black
    int base = 0;        // of the colour differences, B's pixels
    int base_nearest = 0;  // of those, the port's colour is the 256-colour palette's nearest to the oracle's
    int overlay = 0;     // of the colour differences, A's pixels
    int total = 0;       // the oracle picture's pixels
};

Diff compare_at(const Cell& c, const pngtest::Image& o, int dx, int dy, const is::gfx::DeviceColours& device) {
    Diff d;
    d.dx = dx;
    d.dy = dy;
    d.total = o.w * o.h;
    for (int y = 0; y < o.h; ++y)
        for (int x = 0; x < o.w; ++x) {
            const int cx = x + dx, cy = y + dy;
            const bool in = cx >= 0 && cy >= 0 && cx < c.side && cy < c.side;
            const std::size_t k = in ? static_cast<std::size_t>(cy) * static_cast<std::size_t>(c.side) + static_cast<std::size_t>(cx) : 0;
            const std::uint32_t p = in ? c.rgb[k] : 0, q = o.at(x, y);
            if (p == q) continue;
            ++d.differ;
            if (p == 0 || q == 0) {
                ++d.shape;
                continue;
            }
            const std::uint8_t f = in ? c.from[k] : 0;
            if (f == 1) {
                ++d.base;
                const is::gfx::Rgb want = is::gfx::Rgb::of(q);
                if (device[static_cast<std::size_t>(is::gfx::nearest_index(device, want))].rgb() == p) ++d.base_nearest;
            } else if (f == 2) {
                ++d.overlay;
            }
        }
    return d;
}

// The best heading and offset for an oracle picture of at most the cell's size: the fewest
// differing pixels.
Diff best_match(const GoldenSheet& g, const pngtest::Image& o, bool same_size) {
    Diff best;
    best.differ = 1 << 30;
    for (int i = 0; i < 16; ++i) {
        const Cell c = stored_cell(g, i);
        // A play-area cut holds the lit region with a black margin of one pixel, which can lie
        // outside the cell where the picture reaches the cell's edge (headings 4 and 8): the
        // offsets run a little past the cell, outside it black.
        const int lo = same_size ? 0 : -2;
        const int mx = same_size ? 0 : c.side - o.w + 2, my = same_size ? 0 : c.side - o.h + 2;
        for (int dy = lo; dy <= my; ++dy)
            for (int dx = lo; dx <= mx; ++dx) {
                Diff d = compare_at(c, o, dx, dy, g.device);
                d.heading = i;
                if (d.differ < best.differ) best = d;
            }
    }
    return best;
}

std::string describe(const Diff& d) {
    std::ostringstream s;
    s << "heading " << d.heading << " at (" << d.dx << ", " << d.dy << "): " << d.differ << " of " << d.total
      << " pixels differ (" << d.shape << " black against lit, " << d.base << " in B, " << d.base_nearest
      << " of them the palette's nearest colour, " << d.overlay << " in A)";
    return s.str();
}

// A play-area cut is the lit region with a one-pixel black margin, so a whole cell's cut is at
// most side + 1 pixels (the stored cell's first row and column are black). A smaller cut is part of
// a cell, clipped by the play area's edge (c08's record 12 at frame 3 stood at x 938 of the
// clip's 956) or with another object over it; a larger one holds another object too, or a
// destroyed record's break-up.
bool whole_cut(const pngtest::Image& o, int side) {
    return o.w >= side / 2 && o.h >= side / 2 && o.w <= side + 1 && o.h <= side + 1;
}

// The verdict of a whole cell: the lit pixels agree, A's pixels agree, and every other difference
// is a pixel of B whose colour the 256-colour model of ADR 0007 replaced by the palette's nearest
// (the oracle's 24-bpp display shows B's own colours, the port's 8-bit one the nearest entry).
void check_cell(const Diff& d) {
    CHECK(d.shape == 0);
    CHECK(d.overlay == 0);
    CHECK(d.base == d.base_nearest);
    CHECK(d.differ == d.base);
}

// The tally of one class's comparisons.
struct Tally {
    int cells = 0, pixels = 0, differ = 0, headings_seen = 0;
    std::array<bool, 16> seen{};
    void add(const Diff& d) {
        ++cells;
        pixels += d.total;
        differ += d.differ;
        if (d.heading >= 0 && d.heading < 16 && !seen[static_cast<std::size_t>(d.heading)]) {
            seen[static_cast<std::size_t>(d.heading)] = true;
            ++headings_seen;
        }
    }
};

struct RefSet {
    int cls = 0;
    const char* prefix = nullptr;  // s6-img-ref file prefix
    const char* runs[3] = {};  // hazards-0002 runs with cells of the class at Size 1
};

}  // namespace

TEST_CASE("hazard images: golden: the classes' sheets against the oracle's cells (Size 1)") {
    const auto dir = original_dir();
    if (dir.empty()) {
        MESSAGE("skipped: IS_ORIGINAL_DIR not available");
        return;
    }
    const auto work = work_dir();
    const auto refs = work / "analysis" / "m5" / "s6-img-ref";
    const auto cells = work / "oracle" / "hazards-0002";
    Golden golden(dir);
    // The built sheets: the layouts of the eight classes from the game's graphics.
    const RefSet sets[] = {
        {kGunTurret, "turret_", {"c08", nullptr, nullptr}},
        {kMissileLauncher, "missilelauncher_", {"t7", nullptr, nullptr}},
        {kFlameThrower, "flamethrower_", {"c02", "c05", "c08"}},
        {kSnowBlower, "snowblower_", {"c05", nullptr, nullptr}},
        {kDoughnutLauncher, "doughnut", {"c07", nullptr, nullptr}},
        {kMineLayer, "-", {nullptr, nullptr, nullptr}},
        {kFan, "-", {nullptr, nullptr, nullptr}},
        {kBatteryLauncher, "-", {nullptr, nullptr, nullptr}},
    };
    for (const RefSet& set : sets) {
        CAPTURE(set.cls);
        const GoldenSheet g = golden.build(set.cls, 1);
        REQUIRE(g.w > 0);
        Tally tally;
        const int want_w = set.cls == kGunTurret ? 485 : set.cls == kFan ? 581
                                                                         : 613;
        CHECK(g.w == want_w);
        CHECK(g.side == (set.cls == kGunTurret ? 26 : set.cls == kFan ? 32
                                                                      : 34));
        // The reference crops of the briefing pages (1x cells of the 2x picture).
        if (std::filesystem::is_directory(refs)) {
            for (const auto& e : std::filesystem::directory_iterator(refs)) {
                const std::string name = e.path().filename().string();
                if (name.rfind(set.prefix, 0) != 0) continue;
                const pngtest::Image o = pngtest::read(e.path().string());
                REQUIRE(o.w == g.side);
                const Diff d = best_match(g, o, true);
                MESSAGE(name << ": " << describe(d));
                check_cell(d);
                tally.add(d);
            }
        }
        // The play-area cells of hazards-0002.
        for (const char* run : set.runs) {
            if (!run) continue;
            const auto cd = cells / run / "cells";
            if (!std::filesystem::is_directory(cd)) continue;
            const std::string tag = "c" + std::to_string(set.cls) + "_";
            std::vector<std::filesystem::path> files;
            for (const auto& e : std::filesystem::directory_iterator(cd))
                if (e.path().filename().string().rfind(tag, 0) == 0) files.push_back(e.path());
            std::sort(files.begin(), files.end());
            for (const auto& f : files) {
                const pngtest::Image o = pngtest::read(f.string());
                if (!whole_cut(o, g.side)) {
                    MESSAGE(run << "/" << f.filename().string() << ": " << o.w << " x " << o.h << ", not a whole cell");
                    continue;
                }
                const Diff d = best_match(g, o, false);
                MESSAGE(run << "/" << f.filename().string() << ": " << describe(d));
                check_cell(d);
                tally.add(d);
            }
        }
        MESSAGE("class " << set.cls << ": " << tally.cells << " cells, " << tally.headings_seen << " headings, "
                         << tally.differ << " of " << tally.pixels << " pixels differ, all of them B's nearest colours");
    }
}

TEST_CASE("hazard images: golden: the turret and the flame thrower at Size 0 against y0's cells") {
    const auto dir = original_dir();
    if (dir.empty()) {
        MESSAGE("skipped: IS_ORIGINAL_DIR not available");
        return;
    }
    const auto cd = work_dir() / "oracle" / "hazards-0002" / "y0" / "cells";
    if (!std::filesystem::is_directory(cd)) {
        MESSAGE("skipped: work/oracle/hazards-0002/y0/cells not found");
        return;
    }
    Golden golden(dir);
    for (const int cls : {kGunTurret, kFlameThrower}) {
        CAPTURE(cls);
        const GoldenSheet g = golden.build(cls, 0);
        CHECK(g.w == (cls == kGunTurret ? 242 : 306));
        CHECK(g.h == (cls == kGunTurret ? 17 : 21));
        CHECK(g.side == (cls == kGunTurret ? 13 : 17));
        CHECK(g.gap == 2);
        const std::string tag = "c" + std::to_string(cls) + "_";
        std::vector<std::filesystem::path> files;
        for (const auto& e : std::filesystem::directory_iterator(cd))
            if (e.path().filename().string().rfind(tag, 0) == 0) files.push_back(e.path());
        std::sort(files.begin(), files.end());
        Tally tally;
        for (const auto& f : files) {
            const pngtest::Image o = pngtest::read(f.string());
            if (!whole_cut(o, g.side)) {
                MESSAGE("y0/" << f.filename().string() << ": " << o.w << " x " << o.h << ", not a whole cell");
                continue;
            }
            const Diff d = best_match(g, o, false);
            MESSAGE("y0/" << f.filename().string() << ": " << describe(d));
            check_cell(d);
            tally.add(d);
        }
        MESSAGE("class " << cls << " at Size 0: " << tally.cells << " cells, " << tally.headings_seen << " headings, "
                         << tally.differ << " of " << tally.pixels << " pixels differ");
        // y0's cuts hold 14 distinct turret pictures and 11 whole flame-thrower ones (pairs of frame
        // words share a picture hash: the cut lags the frame word by a pass), each a different
        // heading of the port's sheet.
        CHECK(tally.headings_seen == (cls == kGunTurret ? 14 : 11));
    }
}
