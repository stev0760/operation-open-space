// seg10:0x18b0, its cache and its eviction (hazard_images.h). M5 stage 6, track IMAGES.
// 16-bit arithmetic as the original's (ADR 0013 decision 7).
#include "world/hazard_images.h"

#include <string>

#include "world/flight.h"
#include "world/hazard_blocks.h"
#include "world/player_sheet.h"
#include "world/rescale.h"
#include "world/sprite.h"
#include "world/world.h"

namespace is::world {

namespace {

// No base graphic: class word +0x10 = -1, the FAN's [BYTES seg10:0x193e seg10:0x1b86].
constexpr std::int16_t kNoGraphic = -1;
// seg10:0x6c02's modes: B is loaded in mode 3, A in mode 0 only to be measured [BYTES
// seg10:0x1941-0x1945 seg10:0x1a51-0x1a55].
constexpr int kLoadModeBase = 3;
constexpr int kLoadModeMeasure = 0;
constexpr int kLoadArg = -1;

// S4's arguments of seg10:0x6ee6(0x1c, A, "", 1, 100, key, key, 1, -1, scheme, scheme, 0, sel)
// [BYTES seg10:0x19e9-0x1a08]: w2 = 100 is >= 100, so seg10:0x6ee6 hands gap 0 to ordinal 2 and
// skips its own seg10:0x6308; w6 = -1 makes the scale flag 0 at every Size (sheet_scale_flag)
// [BYTES seg10:0x6f12-0x6f41].
constexpr int kStripW1 = 1;
constexpr int kStripGapWord = 100;
constexpr int kStripW5 = 1;
constexpr int kStripW6 = -1;
constexpr int kStripMode = 0;
// The colour schemes of S3 [BYTES seg10:0x19cd-0x19e5]: image key 1 -> 9 (the blue ramp),
// 4 -> 15, every other key 12 (A's own colours, classed by ISPACE.DLL seg5:0x66ea).
constexpr std::int16_t kKeyBlue = 1, kKeyFifteen = 4;
constexpr int kSchemeBlue = 9, kSchemeFifteen = 15, kSchemeKeep = 12;
// seg10:0x6308(s, 1, 1, 1): mode 1, so Size 1 returns at once [BYTES seg10:0x1d94-0x1d9d].
constexpr int kRescaleModeBuild = 1;
// The angle walk of S14 [BYTES seg10:0x1c34 seg10:0x1c41 seg10:0x1c47].
constexpr std::int16_t kFirstAngle = 0x10e;  // 270
constexpr std::int16_t kAngleStep = 0x16;    // 22

bool g_once_no_free = false;      // the log-once flag of the no-free-slot return
bool g_once_quick = false;        // ... of the quick renderer's stand-in
bool g_once_unmeasured = false;   // ... of a graphic the Blitter cannot measure
bool g_once_class_store = false;  // ... of S17 for a class outside the table
bool g_once_evict_class = false;  // ... of the eviction's class outside the table

// The key of slot kSlotHazardFirst + k; k < kHazardImageSlots on every path (the loops run over
// k, and a slot from find_hazard_image lies in 0x17 ... 0x1b).
HazardImageKey& key_at(HazardImageKeys& keys, int k) { return keys.slot[static_cast<std::size_t>(k)]; }

DcId& slot_dc(ImageSlotTable& images, int s) { return images[static_cast<std::size_t>(s)]; }

int scheme_of(std::int16_t image_key) {
    if (image_key == kKeyBlue) return kSchemeBlue;
    if (image_key == kKeyFifteen) return kSchemeFifteen;
    return kSchemeKeep;
}

// ISPACE ordinal 5 after a load: the height of the bitmap seg10:0x6c02 just made [BYTES
// seg10:0x1978 seg10:0x1a70]. A load that failed has no height in the port: 0, logged once
// [DESIGN].
std::int16_t graphic_height(const Blitter& out, DcId dc) {
    int w = 0, h = 0;
    if (dc == kDcNone || !out.image_size(dc, w, h)) {
        guard_todo(g_once_unmeasured, "a hazard graphic the port could not load or measure: height 0",
                   "seg10:0x86ca");
        return 0;
    }
    return lo16(h);
}

// A Blitter image the builder holds while it runs (B, A's measuring load, the mask). release()
// deletes it at the step where the original does; an image still held when the owner goes is
// deleted then, so no path out of the builder leaks one.
class HeldImage {
public:
    HeldImage(Blitter& out, DcId dc) : out_(&out), dc_(dc) {}
    ~HeldImage() { release(); }
    HeldImage(const HeldImage&) = delete;
    HeldImage& operator=(const HeldImage&) = delete;
    DcId get() const { return dc_; }
    void release() {
        if (dc_ != kDcNone) out_->delete_image(dc_);
        dc_ = kDcNone;
    }

private:
    Blitter* out_;
    DcId dc_ = kDcNone;
};

// S1 [BYTES seg10:0x193e-0x1987]: B loaded in mode 3 into its own DC, its height wB; no B: wB 0
// and no DC. GetObject's BITMAP is never read.
struct BaseGraphic {
    HeldImage image;
    std::int16_t height = 0;
};
DcId load_base_image(Blitter& out, std::int16_t graphic_b) {
    return graphic_b == kNoGraphic ? kDcNone : out.load_graphic(graphic_b, kLoadModeBase, kLoadArg);
}

// S3 and S4 [BYTES seg10:0x1997-0x1a0f]: seg10:0x6ee6 frees slot 0x1c when it holds a DC
// (seg10:0x552(0x1c, 0)) and puts ordinal 2's rendering of A into it: 16 headings of wA x wA side
// by side, gap 0 (N = 4 filled to 16 by quarter turns), cell i at (i·wA, 0).
void render_strip(HazardImageContext& c, const HazardImageRequest& r) {
    SheetRequest req;
    req.slot = kSlotHazardStrip;
    req.graphic_id = r.graphic_a;
    req.file.clear();  // far DGROUP:0x700, whose first byte is 0
    req.w1 = kStripW1;
    req.gap_word = kStripGapWord;
    req.recolour_a = r.image_key;  // w3, w4: not read on ordinal 2's plain path
    req.recolour_b = r.image_key;
    req.w5 = kStripW5;
    req.scale = sheet_scale_flag(c.size_level, kStripW6, c.selector);
    req.colour_a = scheme_of(r.image_key);
    req.colour_b = req.colour_a;
    req.mode = kStripMode;
    req.size_level = c.size_level;
    // Selector 1 takes ISPACE.DLL seg6:0x78ba, the quick sheet (ordinal 17 with heading -1), which
    // the port has not ported: the full renderer stands in for it [DESIGN] [OPEN ISPACE.DLL
    // seg6:0x78ba].
    req.sel = 0;
    if (c.selector != 0)
        guard_todo(g_once_quick, "a hazard's headings by the quick renderer: the full renderer stands in",
                   "ISPACE.DLL seg6:0x78ba");
    free_image_slot(c.out, c.images, kSlotHazardStrip);  // [BYTES seg10:0x6efe-0x6f0f]
    SheetPixels px;
    if (c.render && c.render(req, px) && px.w > 0 && px.h > 0)
        slot_dc(c.images, kSlotHazardStrip) = c.out.create_image_from(px.w, px.h, px.index);  // [BYTES seg10:0x6f7f seg10:0x6f89]
}

// S10 and S11 [BYTES seg10:0x1add-0x1b81]: the sheet's DC and bitmap in slot s, blacked. The
// palette selects of seg10:0x1b22-0x1b56 are the DC word's: with no game palette the original
// leaves DGROUP:0x3a5c + 2s as the previous occupant left it, which the port holds as no palette
// [DESIGN ADR 0016 decision 1].
void make_sheet(Blitter& out, ImageSlotTable& images, int s, const HazardLayout& l) {
    DcId& dc = slot_dc(images, s);
    dc = out.create_image(l.width, l.height);
    out.pat_blt(dc, 0, 0, l.width, l.height, kBlackness);
}

// S12 [BYTES seg10:0x1b86-0x1c13]: B into every cell, SRCCOPY, then B's DC and bitmap deleted.
// The palette restore at seg10:0x1bea tests the local [bp-0x26], which only the palette branch
// writes: the port has no palette to restore [DESIGN ADR 0016 decision 1].
void paste_base(Blitter& out, DcId sheet, const HazardLayout& l, BaseGraphic& b) {
    for (int i = 0; i < kHazardHeadings; ++i) {
        const HazardSheetPoint p = hazard_base_at(l, b.height, i);
        out.bit_blt(sheet, p.x, p.y, b.height, b.height, b.image.get(), 0, 0, kSrcCopy);
    }
    b.image.release();
}

// S14 and S14' [BYTES seg10:0x1c2f-0x1d6c]: heading i of the strip into cell i. Without the FAN
// flag through A's mask (SRCAND) and then A's colours (SRCPAINT), so A's black shows B; with it a
// plain copy centred in the cell.
void paste_headings(Blitter& out, DcId sheet, DcId strip, DcId mask, const HazardLayout& l, std::int16_t wa,
                    bool fan) {
    for (int i = 0; i < kHazardHeadings; ++i) {
        const std::int16_t sx = mul16(static_cast<std::int16_t>(i), wa);
        if (fan) {
            const HazardSheetPoint p = hazard_fan_at(l, wa, i);
            out.bit_blt(sheet, p.x, p.y, wa, wa, strip, sx, 0, kSrcCopy);
            continue;
        }
        const HazardSheetPoint p = hazard_overlay_at(l, wa, i);
        out.bit_blt(sheet, p.x, p.y, wa, wa, mask, sx, 0, kSrcAnd);
        out.bit_blt(sheet, p.x, p.y, wa, wa, strip, sx, 0, kSrcPaint);
    }
}

// S17 [BYTES seg10:0x1da5-0x1dcc]: class bytes +8 and +9, the stored side and gap. A class outside
// the table would store into the DGROUP bytes beside it, which the port does not hold: the write
// is dropped [DESIGN ADR 0016 decision 3].
void store_cell_bytes(HazardClassTable& classes, std::int16_t cls, const HazardLayout& l) {
    if (cls < 0 || cls >= kHazardClassRows) {
        guard_todo(g_once_class_store, "the hazard image's class bytes for a class outside DGROUP:0x4d90",
                   "seg10:0x1dc1");
        return;
    }
    HazardClass& row = classes[static_cast<std::size_t>(cls)];
    row.cell_side = static_cast<std::int8_t>(l.stored_side & 0xff);  // the low byte [BYTES seg10:0x1dba]
    row.cell_gap = static_cast<std::int8_t>(l.stored_gap & 0xff);
}

// seg10:0x1dd8's keep test for one live slot [BYTES seg10:0x1dee-0x1e27].
bool kept_by_wave(const HazardImageKey& key, const HazardClassTable& classes,
                  const std::array<std::int16_t, 2>& wave_classes) {
    bool keep = false;
    for (const std::int16_t q : wave_classes) {
        if (q < 0 || q >= kHazardClassRows) {
            // Row q lies outside DGROUP:0x4d90 (row -1 is DGROUP:0x4d7c): no match [DESIGN ADR 0016
            // decision 2].
            guard_todo(g_once_evict_class, "the image eviction's class outside DGROUP:0x4d90", "seg10:0x1dfb");
            continue;
        }
        const HazardClass& row = classes[static_cast<std::size_t>(q)];
        if (key.graphic_b == row.graphic_b && key.graphic_a == row.graphic_a &&
            key.image_key == std::int16_t{row.image_key})  // `cbw` [BYTES seg10:0x1e10]
            keep = true;
    }
    return keep;
}

}  // namespace

// ---- the geometry

HazardLayout hazard_layout(std::int16_t wa, std::int16_t wb, bool fan) {
    HazardLayout l;
    const std::int16_t twice = add16(wa, wa);  // [BYTES seg10:0x1a80-0x1a83]
    if (twice > wb && !fan)
        l.side = sub16(twice, 1);  // [BYTES seg10:0x1a90]
    else if (wa > wb && fan)
        l.side = wa;  // [BYTES seg10:0x1ad3]
    else
        l.side = wb;  // [BYTES seg10:0x1ac5]
    l.gap = (l.side & 1) != 0 ? 5 : 6;  // [BYTES seg10:0x1aba-0x1ad8]
    l.width = add16(shl16(l.side, 4), mul16(l.gap, 0x11));  // [BYTES seg10:0x1af3-0x1afd]
    l.height = add16(add16(l.gap, l.gap), l.side);           // [BYTES seg10:0x1b00-0x1b05]
    if ((l.side & 1) != 0) {  // [BYTES seg10:0x1da5-0x1db5]
        l.stored_side = add16(l.side, 1);
        l.stored_gap = 4;
    } else {
        l.stored_side = l.side;
        l.stored_gap = 6;
    }
    return l;
}

std::int16_t hazard_heading_angle(int i) {
    std::int16_t a = kFirstAngle;
    for (int k = 1; k <= i && k < kHazardHeadings; ++k)
        a = sub16(a, add16(imod16(static_cast<std::int16_t>(k), 2), kAngleStep));
    return a;
}

HazardSheetPoint hazard_overlay_at(const HazardLayout& l, std::int16_t wa, int i) {
    const std::int16_t a = hazard_heading_angle(i);
    const std::int16_t half = idiv16(wa, 2);  // [BYTES seg10:0x1c18-0x1c23]
    // `imul` keeps AX; `cwd; and dx, 0x7f; add ax, dx; sar ax, 7` divides by 128 toward zero
    // [BYTES seg10:0x1c5f-0x1c8b].
    const std::int16_t c = cos128(a);
    const std::int16_t ox = add16(idiv16(mul16(c, half), 128), half);
    const std::int16_t sn = sin128(a);
    const std::int16_t oy = sub16(half, idiv16(mul16(sn, half), 128));
    const std::int16_t centre = idiv16(l.side, 2);  // side/2 toward zero [BYTES seg10:0x1c97-0x1c9d]
    const std::int16_t column =
        add16(mul16(add16(l.gap, l.side), static_cast<std::int16_t>(i)), centre);  // [BYTES seg10:0x1ca1-0x1caa]
    HazardSheetPoint p;
    p.x = add16(sub16(column, ox), l.gap);  // [BYTES seg10:0x1cae-0x1cb1]
    p.y = add16(sub16(centre, oy), l.gap);  // [BYTES seg10:0x1cb7-0x1cba]
    return p;
}

HazardSheetPoint hazard_base_at(const HazardLayout& l, std::int16_t wb, int i) {
    const std::int16_t o = idiv16(sub16(l.side, wb), 2);  // [BYTES seg10:0x1b9d-0x1ba6]
    HazardSheetPoint p;
    p.x = add16(add16(o, mul16(add16(l.gap, l.side), static_cast<std::int16_t>(i))), l.gap);
    p.y = add16(o, l.gap);  // [BYTES seg10:0x1bb3-0x1bbb]
    return p;
}

HazardSheetPoint hazard_fan_at(const HazardLayout& l, std::int16_t wa, int i) {
    const std::int16_t o = idiv16(sub16(l.side, wa), 2);  // [BYTES seg10:0x1d28-0x1d31]
    HazardSheetPoint p;
    p.x = add16(add16(mul16(add16(l.gap, l.side), static_cast<std::int16_t>(i)), o), l.gap);
    p.y = add16(o, l.gap);  // [BYTES seg10:0x1d44]
    return p;
}

// ---- the builder

HazardImageRequest hazard_image_request(const Pool8Entry& e, const HazardClassTable& classes) {
    HazardImageRequest r;
    // The entry words seg10:0x18b0's callers push [BYTES seg9:0x1a7c seg9:0x1a84 seg9:0x1a8d seg9:0x1bc8].
    const HazardEntryView v(e);
    r.graphic_b = v.graphic_b();
    r.graphic_a = v.graphic_a();
    r.image_key = v.image_key();
    r.cls = v.class_id();
    r.fan = hazard_class_row(classes, r.cls).weapon == kFanWeapon;  // byte DGROUP:0x4d93 + 0x14·class
    return r;
}

int find_hazard_image(const HazardImageKeys& keys, const ImageSlotTable& images, const HazardImageRequest& r,
                      int& free_slot) {
    free_slot = 0;  // [bp-0x10] [BYTES seg10:0x18bf]
    for (int k = 0; k < kHazardImageSlots; ++k) {
        const int s = kSlotHazardFirst + k;
        if (images[static_cast<std::size_t>(s)] == kDcNone) free_slot = s;  // the last free slot wins
        const HazardImageKey& key = keys.slot[static_cast<std::size_t>(k)];
        // The keys alone decide: a slot whose DC is 0 is still a hit [BYTES seg10:0x18e6-0x1908].
        if (key.graphic_b == r.graphic_b && key.graphic_a == r.graphic_a && key.image_key == r.image_key) return s;
    }
    return -1;
}

std::int16_t build_hazard_image(HazardImageContext& c, const HazardImageRequest& r) {
    int s = 0;
    const int hit = find_hazard_image(c.keys, c.images, r, s);
    if (hit >= 0) return static_cast<std::int16_t>(hit);
    if (s == 0 || s >= kSlotHazardEnd) {  // [BYTES seg10:0x190b-0x191b]
        guard_todo(g_once_no_free, "a hazard picture with all five slots live: slot 1, nothing built",
                   "seg10:0x1911");
        return kSlotHazardNoFree;
    }
    HazardImageKey& key = key_at(c.keys, s - kSlotHazardFirst);  // [BYTES seg10:0x191d-0x193a]
    key.graphic_b = r.graphic_b;
    key.graphic_a = r.graphic_a;
    key.image_key = r.image_key;
    BaseGraphic base{HeldImage(c.out, load_base_image(c.out, r.graphic_b))};  // S1
    base.height = r.graphic_b == kNoGraphic ? std::int16_t{0} : graphic_height(c.out, base.image.get());
    render_strip(c, r);  // S3, S4
    const DcId strip = slot_dc(c.images, kSlotHazardStrip);
    // S5 [BYTES seg10:0x1a12-0x1a4e]: ordinal 6, 1 where the strip is black, in a DC of its own.
    HeldImage mask(c.out, strip != kDcNone ? c.out.create_mask(strip) : kDcNone);
    // S6 [BYTES seg10:0x1a51-0x1a7f]: A is loaded again only for ordinal 5, then deleted.
    HeldImage measured(c.out, c.out.load_graphic(r.graphic_a, kLoadModeMeasure, kLoadArg));
    const std::int16_t wa = graphic_height(c.out, measured.get());
    measured.release();
    // S7-S9: the second scan of seg10:0x1a94-0x1ab2 finds the same free slot, since the render
    // touched only slot 0x1c, so the port keeps the first scan's.
    const HazardLayout l = hazard_layout(wa, base.height, r.fan);
    make_sheet(c.out, c.images, s, l);  // S10, S11
    const DcId sheet = slot_dc(c.images, s);
    if (r.graphic_b != kNoGraphic) paste_base(c.out, sheet, l, base);  // S12
    paste_headings(c.out, sheet, strip, mask.get(), l, wa, r.fan);      // S14, S14'
    free_image_slot(c.out, c.images, kSlotHazardStrip);                 // S15 [BYTES seg10:0x1d6e-0x1d76]
    mask.release();                                                     // [BYTES seg10:0x1d79-0x1d8f]
    // The small-rock gap flag DGROUP:0x740: seg10:0x6308 sets it only for slots 6 and 7, never
    // for a hazard slot, so the builder's copy is discarded.
    std::int16_t small_rock_gap = 0;
    rescale_image(c.out, c.images, s, kDcNone, kRescaleModeBuild, c.size_level, small_rock_gap);  // S16
    store_cell_bytes(c.classes, r.cls, l);                                                // S17
    return static_cast<std::int16_t>(s);
}

// ---- the cache's life

void evict_hazard_images(Blitter& out, ImageSlotTable& images, HazardImageKeys& keys,
                         const HazardClassTable& classes, const std::array<std::int16_t, 2>& wave_classes) {
    for (int k = 0; k < kHazardImageSlots; ++k) {
        const int s = kSlotHazardFirst + k;
        if (slot_dc(images, s) == kDcNone) continue;  // [BYTES seg10:0x1e97-0x1ea1]
        HazardImageKey& key = key_at(keys, k);
        if (kept_by_wave(key, classes, wave_classes)) continue;
        // SelectPalette when the saved palette is not 0, SelectObject, DeleteDC, DeleteObject: the
        // port's DC word stands for all four [BYTES seg10:0x1e2f-0x1e88] [DESIGN ADR 0013].
        free_image_slot(out, images, s);
        key.graphic_b = 0;  // [BYTES seg10:0x1e67-0x1e75]
        key.graphic_a = 0;
    }
}

void reset_hazard_keys(HazardImageKeys& keys) {
    for (HazardImageKey& key : keys.slot) {  // k = 0 ... 4 of the loop's six [BYTES seg10:0x2ae-0x2c9]
        key.graphic_b = -1;
        key.graphic_a = -1;
    }
}

void clear_hazard_keys(HazardImageKeys& keys) {
    for (HazardImageKey& key : keys.slot) {  // [BYTES seg10:0x9e58-0x9e67]
        key.graphic_b = -1;
        key.graphic_a = -1;
        key.image_key = -1;
    }
}

}  // namespace is::world
