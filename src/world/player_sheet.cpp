// A ship's sprite sheet (src/world/player_sheet.h): seg14:0x11a8, seg10:0x6ee6 and the sheet
// measures of ISPACE.DLL seg6:0x11c. 16-bit arithmetic as the original's (ADR 0013 decision 7).
#include "world/player_sheet.h"

#include "world/pilot.h"
#include "world/record_checks.h"
#include "world/rock_images.h"

#include <algorithm>

#include "world/damage.h"
#include "world/design_words.h"
#include "world/missile.h"
#include "world/rescale.h"
#include "world/roster.h"
#include "world/shots.h"
#include "world/world.h"

#include "gfx/ship_flame.h"
#include "gfx/ship_quick.h"
#include "gfx/ship_sheet.h"
#include "gfx/wing_cut.h"

namespace is::world {

namespace {

// The port's copies of the ships' sheets and their last requests (sheet_copy, sheet_request)
// [DESIGN].
struct ShipSheets {
    std::array<SheetPixels, kShipCount> px{};
    std::array<bool, kShipCount> has{};
    std::array<SheetRequest, kShipCount> req{};
    std::array<bool, kShipCount> has_req{};
    // The placement's last build of each slot (last_build; M5 s3 ENTRY) [DESIGN].
    std::array<SheetBuild, kShipCount> last{};
    std::array<bool, kShipCount> has_last{};
};
ShipSheets& ship_sheets() {
    static ShipSheets s;
    return s;
}

// DGROUP:0x95a6 inside the placement's seg14:0x3eda / seg14:0x4074 bracket: the MASTER.SHP block's
// handle, non-zero [BYTES seg9:0x6883 seg9:0x6890 seg14:0x3fa1] (globals.md DGROUP:0x95a6). The
// port holds no handle; any non-zero word stands for it [DESIGN].
constexpr std::int16_t kShpBlockLoaded = 1;

// seg10:0x6ee6 hands ordinal 2 a gap word w2 of 100 or more less 100, and remembers in [bp-0x14]
// that it then skips its seg10:0x6308 (sheet_rescales) [BYTES seg10:0x6f12-0x6f1c]: the hazard
// image builder's 100 renders with gap 0 (hazard_images.h S4); the ships' and weapons' 99 (0x63)
// reaches the renderer as it is (M5 s6 IMAGES).
constexpr int kGapWordNoRescale = 100;
int renderer_gap_word(int gap_word) {
    return gap_word >= kGapWordNoRescale ? gap_word - kGapWordNoRescale : gap_word;
}

}  // namespace

gfx::SheetArgs sheet_args(const SheetRequest& req) {
    gfx::SheetArgs a;
    a.gap = renderer_gap_word(req.gap_word);
    a.four = req.w5;
    a.scale = req.scale;
    a.scheme_a = req.colour_a;
    a.scheme_b = req.colour_b;
    a.mode = req.mode;
    return a;
}

bool sheet_pixels_from(const gfx::ShipSheet& sh, SheetPixels& px) {
    if (!sh.ok()) return false;
    px.w = sh.width;
    px.h = sh.height;
    px.source_height = sh.cell;
    px.index.resize(sh.px.size());
    for (std::size_t k = 0; k < sh.px.size(); ++k)
        px.index[k] = sh.px[k] < 0 ? std::uint8_t{0} : static_cast<std::uint8_t>(sh.px[k] & 0xff);
    return true;
}

std::int16_t sheet_gap(int gap_word, int side) {
    if (gap_word != kSheetGapAuto) return static_cast<std::int16_t>(gap_word);
    return static_cast<std::int16_t>((side & 1) != 0 ? 5 : 6);
}

SheetGeometry sheet_geometry(int src_w, int src_h, int gap_word, int mode, int scale) {
    SheetGeometry g;
    g.size = src_h;
    g.gap = sheet_gap(gap_word, src_h);
    g.frames = src_h > 0 ? src_w / src_h : 0;
    g.rows = (mode == 1 && g.frames > 1) ? 2 : g.frames;
    g.scale = scale;
    g.extra = mode == 1 ? ((g.size + g.gap) << scale) : 0;
    g.w = ((16 * g.size + 17 * g.gap) << scale) + g.extra;
    g.h = ((g.size + g.gap) * g.frames + g.gap) << scale;
    return g;
}

Point16 sheet_cell(int column, int row, std::int16_t size, std::int16_t gap) {
    const std::int16_t step = add16(size, gap);
    return Point16{add16(mul16(static_cast<std::int16_t>(column), step), gap),
                   add16(mul16(static_cast<std::int16_t>(row), step), gap)};
}

std::uint8_t sheet_mode(std::uint8_t has_flame, std::uint8_t has_shield) {
    std::uint8_t m = has_flame == 0 ? 2 : 0;  // [BYTES seg14:0x1245 seg14:0x124c seg14:0x1252]
    if (has_shield != 0) m = 1;               // [BYTES seg14:0x125a seg14:0x1261]
    return m;
}

std::int16_t sheet_sel(int quick, int state, std::uint32_t frames, int ship, int player) {
    // [BYTES seg14:0x1265-0x1297]
    if (state == 1 && frames != 0) {
        if ((quick == 1 && ship != player) || quick == 2) return 1;
        return 0;
    }
    return quick == 2 ? 1 : 0;
}

std::int16_t sheet_scale_flag(int size_level, int w6, int sel) {
    // [BYTES seg10:0x6f21-0x6f41]
    if (w6 > 1) return 1;
    return (size_level >= 2 && w6 != -1 && sel == 0) ? 1 : 0;
}

bool sheet_rescales(int size_level, int gap_word, int sel, int inner_demon) {
    const bool flag = gap_word < 100;  // [bp-0x14] [BYTES seg10:0x6ef4 seg10:0x6f12-0x6f1c]
    if (inner_demon != 0 || !flag) return false;  // [BYTES seg10:0x6fba-0x6fc5]
    return size_level != 2 || sel != 0;       // [BYTES seg10:0x6fc7-0x6fd2]
}

SheetPixels rescaled_sheet_pixels(const SheetPixels& px, int size_level) {
    if (size_level == 1 || px.w <= 0 || px.h <= 0 ||
        px.index.size() < static_cast<std::size_t>(px.w) * px.h)
        return px;
    const int W = size_scaled(lo16(px.w), size_level), H = size_scaled(lo16(px.h), size_level);
    SheetPixels r;
    r.source_height = px.source_height;
    r.w = W > 0 && H > 0 ? W : 1;  // a zero extent makes a 1 x 1 bitmap, as rescale_image's
    r.h = W > 0 && H > 0 ? H : 1;
    r.index.assign(static_cast<std::size_t>(r.w) * r.h, 0);  // PatBlt BLACKNESS
    if (W <= 0 || H <= 0) return r;
    const std::vector<int> mx = gfx::gdi_stretch_map(px.w, W, false), my = gfx::gdi_stretch_map(px.h, H, true);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            r.index[static_cast<std::size_t>(y) * W + x] =
                px.index[static_cast<std::size_t>(my[static_cast<std::size_t>(y)]) * px.w +
                         mx[static_cast<std::size_t>(x)]];
    return r;
}

SheetPixels unrotated_sheet(const std::vector<std::uint8_t>& src, int src_w, int src_h,
                            const SheetRequest& req) {
    SheetPixels px;
    if (src_w <= 0 || src_h <= 0 || src.size() < static_cast<std::size_t>(src_w) * src_h) return px;
    // The gap word ordinal 2 receives (renderer_gap_word, M5 s6 IMAGES).
    const SheetGeometry g = sheet_geometry(src_w, src_h, renderer_gap_word(req.gap_word), req.mode, req.scale);
    px.w = g.w;
    px.h = g.h;
    px.index.assign(static_cast<std::size_t>(g.w) * g.h, 0);
    px.source_height = src_h;
    const int f = 1 << g.scale;
    for (int r = 0; r < g.rows; ++r)
        for (int c = 0; c < 16; ++c) {
            const Point16 o = sheet_cell(c, r, static_cast<std::int16_t>(g.size),
                                         static_cast<std::int16_t>(g.gap));
            for (int y = 0; y < g.size * f; ++y)
                for (int x = 0; x < g.size * f; ++x) {
                    const int dx = (o.x << g.scale) + x, dy = (o.y << g.scale) + y;
                    if (dx < 0 || dy < 0 || dx >= g.w || dy >= g.h) continue;
                    const int sx = r * g.size + x / f, sy = y / f;
                    if (sx >= src_w) continue;
                    px.index[static_cast<std::size_t>(dy) * g.w + dx] =
                        src[static_cast<std::size_t>(sy) * src_w + sx];
                }
        }
    return px;
}

SheetBuild build_ship_sheet(World& w, Blitter& out, ImageSlotTable& images, ShipRecord& ship, int i,
                            const SheetRequest& req, const SheetRenderer& render) {
    SheetBuild b;
    if (req.slot < 0 || req.slot >= kImageSlots) return b;  // [DESIGN] storage bound
    const bool own = ship_ok(i) && req.slot == kShipImageSlotBase + i;  // ship i's own sheet DGROUP:0x3a38[i]
    if (own) {
        ship_sheets().req[static_cast<std::size_t>(i)] = req;  // sheet_request [DESIGN]
        ship_sheets().has_req[static_cast<std::size_t>(i)] = true;
    }
    std::uint16_t& slot = images[static_cast<std::size_t>(req.slot)];
    // The shared sheet of ship +0x50 [BYTES seg14:0x11cf seg14:0x11db seg14:0x11e2 seg14:0x11ed]: not ported
    // [OPEN] (dead in the wave set-up).
    (void)i;
    // Already built [BYTES seg14:0x120e seg14:0x1219 seg14:0x1220].
    if (slot != 0 && ship.wing0 != 0 && ship.wing1 != 0) {
        b.dc = slot;
        ship.wing1 = 1;
        ship.wing0 = 1;
        return b;
    }
    const bool was_empty = slot == 0;  // the slot word before the call [BYTES seg14:0x122e]
    // seg10:0x6ee6: seg10:0x552(slot, 0) when the slot holds a DC [BYTES seg10:0x6ee6].
    if (slot != 0) {
        out.delete_image(slot);
        slot = 0;
    }
    SheetPixels px;
    if (render && render(req, px) && px.w > 0 && px.h > 0) {
        slot = out.create_image_from(px.w, px.h, px.index);  // [BYTES seg10:0x6f7f seg10:0x6f89]
        b.rendered = slot != 0;
        b.bm_height = static_cast<std::int16_t>(px.h);
        if (b.rendered) b.pixels = px;
        // seg10:0x6ee6's seg10:0x6308(slot, -1, -1, -1) [BYTES seg10:0x6fd4-0x6fe1] (M4 s8 SIZE-SITES):
        // the slot's image through the Blitter, the port's pixels through rescaled_sheet_pixels.
        if (b.rendered && req.size_level != 1 && sheet_rescales(req.size_level, req.gap_word, req.sel)) {
            std::int16_t small_rocks_aliased = 0;  // the sheet slots never set it
            rescale_image(out, images, req.slot, kDcNone, -1, req.size_level, small_rocks_aliased);
            b.pixels = rescaled_sheet_pixels(b.pixels, req.size_level);
            b.bm_height = static_cast<std::int16_t>(b.pixels.h);  // GetObject at seg14:0xd59
        }
    }
    b.dc = slot;
    // Ordinal 5 after the render and the gap [BYTES seg10:0x86d7 seg14:0x12d8 seg14:0x12e0].
    b.side = static_cast<std::int16_t>(px.source_height);
    b.gap = sheet_gap(kSheetGapAuto, b.side);
    // The object words +0x22 / +0x24 only for no roster record with the slot empty before, else
    // the roster bytes +0x7a / +0x7b [BYTES seg14:0x12f5 seg14:0x130c seg14:0x131c seg14:0x1322
    // seg14:0x1337 seg14:0x134d].
    b.to_object = ship.roster_index == -1 && was_empty;
    if (b.rendered && own) set_sheet_copy(i, b.pixels);  // the port's copy [DESIGN]
    // The design tail +0x68 ... +0x6e while DGROUP:0x95a6 != 0 [BYTES seg14:0x1380-0x13e0]
    // (s5-weapons-verify.md claim 42), from ordinal 5's side [bp-0xa] [BYTES seg14:0x12dd].
    if (b.rendered && req.shp_loaded) {
        const DesignBody& bd = design_body(w, ship.design_index);
        if (bd.known) {
            DesignWordSet dw = design_words(w, ship.design_index);
            design_barrels(dw, bd.barrel_x, bd.barrel_y, b.side, req.size_level);
            set_design_words(w, ship.design_index, dw);
        }
    }
    // [BYTES seg14:0x13eb seg14:0x13ef]
    ship.wing1 = 1;
    ship.wing0 = 1;
    return b;
}

std::int16_t weapon_sheet_sel(int quick, int state, std::uint32_t frames) {
    if (state == 1 && frames != 0 && (quick == 1 || quick == 2)) return 1;  // [BYTES seg10:0x53b3-0x53d0]
    return quick == 2 ? 1 : 0;                                              // [BYTES seg10:0x53d7-0x53de]
}

bool load_weapon_sheet(Blitter& out, ImageSlotTable& images, Pools& pools, WeaponWords& words, int w, int sel,
                       int size_level, const SheetRenderer& render, const Anim4Renderer& anim4) {
    const WeaponSlotChoice ch = weapon_image_slot(words, images, pools, w);  // [BYTES seg10:0x533a-0x5445]
    if (!ch.load || ch.slot < 0 || ch.slot >= kImageSlots) return false;
    std::uint16_t& slot = images[static_cast<std::size_t>(ch.slot)];
    std::int16_t small_rocks_aliased = 0;  // the weapon slots never set it
    if (words.word(w, ww::kAnim) == 4) {
        // seg10:0x4412(k, 6, W(w)-2, W(w)+0x26) into the empty slot [BYTES seg10:0x5449-0x5461]
        if (!anim4) {
            sheet_todo("the animation-4 weapon sheet of weapon " + std::to_string(w), "seg10:0x4412");
            return false;
        }
        slot = anim4(ch.slot, kPoolMissiles, words.word(w, ww::kGraphic), words.word(w, ww::kFrames));
        // seg10:0x4412's tail seg10:0x6308(k, -1, -1, -1) [BYTES seg10:0x4630-0x463d] (M4 s8 SIZE-SITES).
        if (slot != kDcNone) rescale_image(out, images, ch.slot, kDcNone, -1, size_level, small_rocks_aliased);
        return slot != kDcNone;
    }
    SheetRequest req;
    req.slot = ch.slot;
    req.graphic_id = words.word(w, ww::kGraphic);
    req.file.clear();     // far DGROUP:0x76d, the empty string
    req.w1 = 2;
    req.gap_word = kSheetGapAuto;  // 0x63
    req.recolour_a = words.word(w, ww::kRecolourA);
    req.recolour_b = words.word(w, ww::kRecolourB);
    req.w5 = 1;
    req.scale = sheet_scale_flag(size_level, 0, sel);
    req.colour_a = 12;
    req.colour_b = 12;
    req.mode = 0;
    req.sel = sel;
    req.size_level = size_level;
    if (slot != 0) {  // seg10:0x552(slot, 0) [BYTES seg10:0x6ee6]
        out.delete_image(slot);
        slot = 0;
    }
    SheetPixels px;
    if (render && render(req, px) && px.w > 0 && px.h > 0) {
        slot = out.create_image_from(px.w, px.h, px.index);  // [BYTES seg10:0x6f7f seg10:0x6f89]
        // seg10:0x6ee6's rescale [BYTES seg10:0x6fd4-0x6fe1] (M4 s8 SIZE-SITES).
        if (slot != 0 && sheet_rescales(size_level, req.gap_word, sel))
            rescale_image(out, images, ch.slot, kDcNone, -1, size_level, small_rocks_aliased);
    }
    return slot != 0;
}

int build_weapon_sheets(Blitter& out, ImageSlotTable& images, Pools& pools, WeaponWords& words,
                        const ShipRecord& ship, int sel, int size_level,
                        const SheetRenderer& render, const Anim4Renderer& anim4) {
    int filled = 0;
    // l = 0 ... (int8) byte +0xcb - 1 [BYTES seg14:0x13f3-0x1425]
    const int n = s8(ship.slots);
    for (int l = 0; l < n; ++l) {
        const int w = ship_sb(ship, pw::kWeapon0 + l);
        if (words.word(w, ww::kKind) == 0) continue;  // [BYTES seg14:0x1407]
        if (load_weapon_sheet(out, images, pools, words, w, sel, size_level, render, anim4)) ++filled;  // seg10:0x533a
    }
    return filled;
}

SheetBuild rebuild_ship_sheet(World& w, Blitter& out, ImageSlotTable& images, ShipRecord& ship,
                              ObjectRecord& obj, int i, const SheetRequest& req,
                              const SheetRenderer& render) {
    ship.wing0 = 0;  // [BYTES seg16:0x3621]
    SheetBuild b = build_ship_sheet(w, out, images, ship, i, req, render);  // [BYTES seg16:0x362b]
    const int dcslot = kShipImageSlotBase + i;  // DGROUP:0x3a38[i] [BYTES seg16:0x3636 seg16:0x3645]
    if (dcslot >= 0 && dcslot < kImageSlots)
        obj.src_dc = static_cast<std::int16_t>(images[static_cast<std::size_t>(dcslot)]);
    return b;
}

std::uint8_t sheet_last_row(std::int16_t bm_height, std::int16_t size, std::int16_t gap) {
    const std::int16_t d = add16(size, gap);
    if (d == 0) return 0;
    return static_cast<std::uint8_t>(sub16(idiv16(sub16(bm_height, gap), d), 1));
}

// ---- the thrust flame (M5 s2 FLAME)

const std::array<std::int16_t, 5> kFlameCx = {0, -98, -181, -236, -256};  // [BYTES DGROUP:0x6d6]
const std::array<std::int16_t, 5> kFlameCy = {-256, -236, -181, -98, 0};  // [BYTES DGROUP:0x6e0]

FlameDesign flame_design(std::uint8_t shp_flags, std::uint8_t bod_flags, std::int8_t body_flame_radius) {
    FlameDesign d;
    d.type = (shp_flags & 0x01) != 0 ? 0 : 1;  // [BYTES seg14:0x1ed6-0x1eef]
    if ((shp_flags & 0x20) != 0) d.type = static_cast<std::int16_t>(d.type | 0x20);  // [BYTES seg14:0x1f09]
    d.behind = (bod_flags & 0x08) != 0;  // [BYTES seg14:0x1d55-0x1d69]
    d.radius = body_flame_radius;
    return d;
}

std::int16_t flame_radius_word(std::int8_t body_flame_radius, std::int16_t side) {
    std::int16_t v = sub16(0, static_cast<std::int16_t>(body_flame_radius));  // cbw, neg [BYTES seg14:0x1c7f-0x1c88]
    // side / 2: cwd; sub ax, dx; sar ax, 1, toward zero [BYTES seg14:0xc42-0xc48]
    const std::int16_t s = idiv16(side, 2);
    if (v < 0) v = sub16(sub16(4, v), s);  // [BYTES seg14:0xc58-0xc68]
    return v;
}

namespace {

// cwd; sub dh, dh; add ax, dx; sar ax, 8: a 16-bit value / 256 toward zero [BYTES seg10:0x1803-0x180b].
std::int16_t div256(std::int16_t v) {
    const std::int16_t bias = v < 0 ? 0xff : 0;
    return static_cast<std::int16_t>(add16(v, bias) >> 8);
}

// sar by cl: a 386 masks the count to 5 bits [DESIGN].
std::int16_t sar_cl(std::int16_t v, int cl) { return sar16(v, cl & 0x1f); }

}  // namespace

FlameAnchors flame_anchors(std::int16_t cell_side, std::int16_t flame_radius, int size_level) {
    FlameAnchors a;
    // half = (+0x2a << Size) >> 1 [BYTES seg10:0x16ea-0x16f9]
    const std::int16_t half = sar16(shl16(cell_side, size_level & 0x0f), 1);
    const std::int16_t c2 = idiv16(half, 2);  // [BYTES seg10:0x1822-0x1827]
    const std::int16_t r0 = mul16(add16(flame_radius, 1), 2);  // [BYTES seg10:0x1703-0x170a]
    const int cl = (2 - size_level) & 0xff;  // mov cl, 2; sub cl, [0x9156] [BYTES seg10:0x180e-0x1810]
    for (int k = 0; k < 5; ++k) {
        std::int16_t r = r0;
        if (k == 0 || k == 3 || k == 4) r = sub16(r, 1);  // [BYTES seg10:0x186d-0x187f]
        if (k == 0) r = sub16(r, 1);                       // [BYTES seg10:0x1715]
        std::int16_t wx = 9, wy = 9;                       // [BYTES seg10:0x1718]
        if (k == 1) wx = 7;                                // [BYTES seg10:0x17ba-0x17bf]
        if (k == 3 && cell_side > 0x1d) wy = 10;              // [BYTES seg10:0x17c7-0x17df]
        if (k == 4) wx = size_level >= 2 ? 8 : 6;          // [BYTES seg10:0x17e7-0x17f3]
        const std::int16_t tx = div256(mul16(kFlameCx[static_cast<std::size_t>(k)], r));
        const std::int16_t ty = div256(mul16(kFlameCy[static_cast<std::size_t>(k)], r));
        Point16& d = a.d[static_cast<std::size_t>(k)];
        d.x = add16(sub16(sar_cl(tx, cl), sar_cl(wx, cl)), c2);  // [BYTES seg10:0x1817-0x183a]
        d.y = sub16(sub16(c2, sar_cl(ty, cl)), sar_cl(wy, cl));  // [BYTES seg10:0x183e-0x185a]
    }
    return a;
}

void flame_strip_create(FlameStrip& strip, int f) {
    if (strip.ok() && strip.f == f) return;  // once [BYTES seg10:0x5c8f]
    strip.f = f;
    strip.w = strip.h = 16 * f;  // [BYTES seg10:0x5ca8]
    strip.px.assign(static_cast<std::size_t>(strip.w) * strip.h, 0);  // BLACKNESS [BYTES seg10:0x5cf2]
}

namespace {

// A raster-operation copy of w x h pixels from `src` (sw x sh) into the strip, clipped to both;
// op(dst, src) gives the new destination.
template <typename Src, typename Op>
void strip_rop(FlameStrip& st, int dx, int dy, int w, int h, int sx, int sy, int sw, int sh,
               const Src& src, const Op& op) {
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int tx = dx + x, ty = dy + y, ux = sx + x, uy = sy + y;
            if (tx < 0 || ty < 0 || tx >= st.w || ty >= st.h) continue;
            if (ux < 0 || uy < 0 || ux >= sw || uy >= sh) continue;  // a clipped source [DESIGN]
            std::uint8_t& d = st.px[static_cast<std::size_t>(ty) * st.w + tx];
            d = op(d, src(ux, uy));
        }
}

void strip_black(FlameStrip& st, int x0, int y0, int w, int h) {
    for (int y = y0; y < y0 + h; ++y)
        for (int x = x0; x < x0 + w; ++x)
            if (x >= 0 && y >= 0 && x < st.w && y < st.h) st.px[static_cast<std::size_t>(y) * st.w + x] = 0;
}

// The ordinal-6 mask as the raster operation sees it: white (all index bits) where the pixel is
// black, black (0) elsewhere [DESIGN index 0 is black].
std::uint8_t mask_of(std::uint8_t v) { return v == 0 ? 0xff : 0; }

}  // namespace

void build_flame_strip(FlameStrip& st, const gfx::FlameHeadings& flame, int i,
                       const SheetPixels& sheet, std::int16_t size, std::int16_t gap,
                       const FlameDesign& design, const FlameAnchors& anchors,
                       std::uint8_t has_flame) {
    if (!st.ok() || i < 0 || i >= 8) return;  // [DESIGN] 8 ships in a 16-row strip
    st.anchors[static_cast<std::size_t>(i)] = anchors;
    const int f = st.f;
    const int r0 = 2 * i * f, r1 = (2 * i + 1) * f;
    const auto copy = [](std::uint8_t, std::uint8_t s) { return s; };
    const auto band = [](std::uint8_t d, std::uint8_t s) { return static_cast<std::uint8_t>(d & s); };
    const auto bor = [](std::uint8_t d, std::uint8_t s) { return static_cast<std::uint8_t>(d | s); };
    if (has_flame != 0) {  // [BYTES seg10:0x5e1e-0x5e30]
        const auto sheet_px = [&sheet](int x, int y) {
            return sheet.index[static_cast<std::size_t>(y) * sheet.w + x];
        };
        // Row 2i: the sheet patches of headings 0 ... 4 [BYTES seg10:0x5e36-0x5eb6].
        for (int k = 0; k < 5; ++k) {
            const Point16 d = anchors.d[static_cast<std::size_t>(k)];
            const int sx = gap + k * (size + gap) + d.x, sy = gap + d.y;
            strip_rop(st, f * k, r0, f, f, sx, sy, sheet.w, sheet.h, sheet_px, copy);
        }
        const int fw = flame.ok() ? flame.width : 0, fh = flame.ok() ? flame.height : 0;
        const auto flame_px = [&flame](int x, int y) { return flame.at(x, y); };
        const auto flame_mask = [&flame](int x, int y) { return mask_of(flame.at(x, y)); };
        const int fy = design.type * f;  // the whole word [BYTES seg10:0x5da7 seg10:0x5feb-0x5fee]
        // A snapshot for the strip's own reads (row 2i, the strip's mask) [DESIGN: the blits
        // read rows the step does not write].
        const FlameStrip before = st;
        const auto strip_px = [&before](int x, int y) { return before.at(x, y); };
        if (!design.behind) {
            // [BYTES seg10:0x5fa2-0x6019]
            strip_rop(st, 0, r1, 5 * f, f, 0, r0, st.w, st.h, strip_px, copy);
            strip_rop(st, 0, r1, 5 * f, f, 0, fy, fw, fh, flame_mask, band);   // 0x8800c6
            strip_rop(st, 0, r1, 5 * f, f, 0, fy, fw, fh, flame_px, bor);      // 0xee0086
        } else {
            // [BYTES seg10:0x5ecc-0x5f9b]
            strip_rop(st, 0, r1, 5 * f, f, 0, fy, fw, fh, flame_px, copy);
            const FlameStrip masked = st;  // the mask of DGROUP:0x3b14 after the copy [BYTES seg10:0x5f43]
            const auto strip_mask = [&masked](int x, int y) { return mask_of(masked.at(x, y)); };
            strip_rop(st, 0, r1, 5 * f, f, 0, 0, st.w, st.h, strip_mask, band);
            strip_rop(st, 0, r1, 5 * f, f, 0, r0, st.w, st.h, strip_px, bor);
        }
        // The trim [BYTES seg10:0x601e-0x6100].
        for (int k = 0; k < 5; ++k) {
            const Point16 d = anchors.d[static_cast<std::size_t>(k)];
            const int x = f * k, y = r1;
            strip_black(st, x, y, f, std::max(0, -d.y));
            strip_black(st, x, y, std::max(0, -d.x), f);
            strip_black(st, x, y + std::max(0, size - d.y), f, std::max(0, d.y - size + f));
            strip_black(st, x + std::min(size - d.x - 1, f), y, std::max(0, d.x - size + f + 1), f);
        }
    }
    // The mirror of rows 2i and 2i + 1 [BYTES seg10:0x6104-0x6263].
    for (int rr = 0; rr < 2; ++rr) {
        const int y0 = (2 * i + rr) * f;
        const auto put = [&](int col, int x, int y, std::uint8_t v) {
            st.px[static_cast<std::size_t>(y0 + y) * st.w + col * f + x] = v;
        };
        for (int k = 0; k < 5; ++k)
            for (int y = 0; y < f; ++y)
                for (int x = 0; x < f; ++x) {
                    const std::uint8_t v = st.at(k * f + x, y0 + y);
                    const int fx = f - 1 - x, fyy = f - 1 - y;
                    if (k == 0) {
                        put(8, x, fyy, v);
                    } else if (k == 4) {
                        put(12, fx, y, v);
                    } else {
                        put(8 - k, x, fyy, v);
                        put(k + 8, fx, fyy, v);
                        put(16 - k, fx, y, v);
                    }
                }
    }
}

void upload_flame_strip(Blitter& out, FlameStrip& strip) {
    if (strip.dc != kDcNone) out.delete_image(strip.dc);
    strip.dc = strip.ok() ? out.create_image_from(strip.w, strip.h, strip.px) : kDcNone;
}

std::vector<FlamePaste> flame_pastes(int f, const FlameAnchors& a, int i, int on,
                                     std::int16_t shield_step, std::int16_t heading, std::int16_t size,
                                     std::int16_t gap, std::uint8_t has_flame) {
    std::vector<FlamePaste> v;
    if (has_flame == 0) return v;                // [BYTES seg11:0xb11d-0xb127]
    const bool all = !(shield_step > 0 && shield_step < 7);  // [BYTES seg11:0xb105-0xb118]
    const int sy = (2 * i + (on != 0 ? 1 : 0)) * f;
    for (int h = 0; h < 16; ++h) {
        if (!all && h != heading) continue;      // [BYTES seg11:0xb2b9-0xb2d5]
        int ox, oy;
        if (h < 5) {
            ox = a.d[static_cast<std::size_t>(h)].x;
            oy = a.d[static_cast<std::size_t>(h)].y;
        } else if (h < 9) {
            ox = a.d[static_cast<std::size_t>(8 - h)].x;
            oy = size - a.d[static_cast<std::size_t>(8 - h)].y - f;
        } else if (h < 12) {
            ox = size - a.d[static_cast<std::size_t>(h - 8)].x - f;
            oy = size - a.d[static_cast<std::size_t>(h - 8)].y - f;
        } else {
            ox = size - a.d[static_cast<std::size_t>(16 - h)].x - f;
            oy = a.d[static_cast<std::size_t>(16 - h)].y;
        }
        const int sx = f * h;
        if (all) {
            const int base = shield_step > 3 ? size + gap : 0;  // [BYTES seg11:0xb1d0-0xb1e2]
            v.push_back({h * (size + gap) + gap + ox, base + gap + oy, sx, sy});
        } else {
            const int x = 16 * size + 17 * gap + ox;  // column 16 [BYTES seg11:0xb1ed-0xb264]
            v.push_back({x, gap + oy, sx, sy});
            v.push_back({x, 2 * gap + size + oy, sx, sy});
        }
    }
    return v;
}

void apply_flame_pastes(SheetPixels& sheet, const FlameStrip& strip,
                        const std::vector<FlamePaste>& pastes) {
    const int f = strip.f;
    for (const FlamePaste& p : pastes)
        for (int y = 0; y < f; ++y)
            for (int x = 0; x < f; ++x) {
                const int tx = p.dx + x, ty = p.dy + y, ux = p.sx + x, uy = p.sy + y;
                if (tx < 0 || ty < 0 || tx >= sheet.w || ty >= sheet.h) continue;
                if (ux < 0 || uy < 0 || ux >= strip.w || uy >= strip.h) continue;
                sheet.index[static_cast<std::size_t>(ty) * sheet.w + tx] = strip.at(ux, uy);
            }
}

void paste_flame(Blitter& out, const ImageSlotTable& images, const FlameStrip& strip, int i,
                 const std::vector<FlamePaste>& pastes) {
    const int slot = kShipImageSlotBase + i;
    if (slot < 0 || slot >= kImageSlots || strip.dc == kDcNone) return;
    const DcId dst = images[static_cast<std::size_t>(slot)];
    if (dst == kDcNone) return;
    for (const FlamePaste& p : pastes)
        out.bit_blt(dst, p.dx, p.dy, strip.f, strip.f, strip.dc, p.sx, p.sy, kSrcCopy);
}

FlameStrip& flame_strip() {
    static FlameStrip s;
    return s;
}

void ship_flame_after_sheet(Blitter& out, const gfx::FlameHeadings& flame, int i,
                            const SheetBuild& build, const ObjectRecord& obj,
                            const ShipRecord& ship, const FlameDesign& design, int size_level) {
    if (!build.rendered || build.pixels.w <= 0 || !flame.ok()) return;
    FlameStrip& st = flame_strip();
    const bool remade = !st.ok() || st.f != flame.f;
    flame_strip_create(st, flame.f);  // seg10:0x5c42 [BYTES seg10:0x5c8f-0x5cf2]
    if (remade && st.dc != kDcNone) {
        out.delete_image(st.dc);
        st.dc = kDcNone;
    }
    // [bp - 0x24] is one more at Size 0 for an odd side [BYTES seg14:0xbb5-0xbc2]; +0x2a is not.
    const std::int16_t side24 =
        (size_level == 0 && (build.side & 1) != 0) ? add16(build.side, 1) : build.side;
    const FlameAnchors a =
        flame_anchors(build.side, flame_radius_word(design.radius, side24), size_level);
    build_flame_strip(st, flame, i, build.pixels, obj.size, obj.gap, design, a, ship.has_flame);
    upload_flame_strip(out, st);
}

void ship_flame_tail(Blitter& out, const ImageSlotTable& images, int i, int on,
                     const ShipRecord& ship, const ObjectRecord& obj) {
    const FlameStrip& st = flame_strip();
    if (!st.ok() || i < 0 || i >= 8) return;
    const auto p = flame_pastes(st.f, st.anchors[static_cast<std::size_t>(i)], i, on, ship.shield_step,
                                obj.frame, obj.size, obj.gap, ship.has_flame);
    paste_flame(out, images, st, i, p);
    if (SheetPixels* c = sheet_copy(i)) apply_flame_pastes(*c, st, p);  // the copy in step [DESIGN]
}

SpriteLinks& sprite_links() {
    static SpriteLinks l;
    return l;
}

// ---- the port's copy of each ship's sheet, the wing cut and the shield (M4 s5 SHEET)

SheetPixels* sheet_copy(int i) {
    if (!ship_ok(i) || !ship_sheets().has[static_cast<std::size_t>(i)]) return nullptr;
    return &ship_sheets().px[static_cast<std::size_t>(i)];
}

void set_sheet_copy(int i, const SheetPixels& px) {
    if (!ship_ok(i)) return;
    ship_sheets().px[static_cast<std::size_t>(i)] = px;
    ship_sheets().has[static_cast<std::size_t>(i)] = px.w > 0 && px.h > 0;
}

void clear_sheet_copies() { ship_sheets() = ShipSheets{}; }

const SheetBuild* last_build(int i) {
    if (!ship_ok(i) || !ship_sheets().has_last[static_cast<std::size_t>(i)]) return nullptr;
    return &ship_sheets().last[static_cast<std::size_t>(i)];
}

void set_last_build(int i, const SheetBuild& b) {
    if (!ship_ok(i)) return;
    ship_sheets().last[static_cast<std::size_t>(i)] = b;
    ship_sheets().has_last[static_cast<std::size_t>(i)] = true;
}

// ---- the ships' image slots across waves (M5 s3 ENTRY)

ShipSlotSnapshot snapshot_ship_slots(const ImageSlotTable& images) {
    ShipSlotSnapshot sn;
    const ShipSheets& sh = ship_sheets();
    for (int j = 0; j < kShipCount; ++j) {
        const auto u = static_cast<std::size_t>(j);
        sn.dc[u] = images[static_cast<std::size_t>(kShipImageSlotBase + j)];
        sn.px[u] = sh.px[u];
        sn.has[u] = sh.has[u];
        sn.req[u] = sh.req[u];
        sn.has_req[u] = sh.has_req[u];
        sn.last[u] = sh.last[u];
        sn.has_last[u] = sh.has_last[u];
    }
    sn.taken = true;
    return sn;
}

void take_ship_slot(ImageSlotTable& images, const ShipSlotSnapshot& saved, int to, int from) {
    if (!ship_ok(to) || !ship_ok(from)) return;
    const auto t = static_cast<std::size_t>(to), f = static_cast<std::size_t>(from);
    // [BYTES seg14:0x9a0-0x9c7]: DGROUP:0x39e8, 0x3ad0, 0x3974 and 0x3a5c + 2·(0x28 + to), from
    // the words seg14:0x0 saved at its entry ([bp-0xb8], [bp-0xc8], [bp-0xd8], [bp-0xe8]).
    images[static_cast<std::size_t>(kShipImageSlotBase + to)] = saved.dc[f];
    ShipSheets& sh = ship_sheets();
    sh.px[t] = saved.px[f];
    sh.has[t] = saved.has[f];
    sh.req[t] = saved.req[f];
    sh.req[t].slot = kShipImageSlotBase + to;
    sh.has_req[t] = saved.has_req[f];
    sh.last[t] = saved.last[f];
    sh.has_last[t] = saved.has_last[f];
}

void zero_ship_slot(ImageSlotTable& images, int j) {
    if (!ship_ok(j)) return;
    // [BYTES seg14:0x9d1-0x9df]: the four words 0, nothing deleted.
    images[static_cast<std::size_t>(kShipImageSlotBase + j)] = kDcNone;
    ShipSheets& sh = ship_sheets();
    const auto u = static_cast<std::size_t>(j);
    sh.has[u] = false;
    sh.has_req[u] = false;
    sh.has_last[u] = false;
}

void free_ship_slot(Blitter& out, ImageSlotTable& images, int j) {
    if (!ship_ok(j)) return;
    std::uint16_t& dc = images[static_cast<std::size_t>(kShipImageSlotBase + j)];
    // [BYTES seg10:0x1ec4-0x1f27]: nothing when the DC word is 0; else the palette and the old
    // object back, DeleteDC, the DC word 0, DeleteObject of a bitmap word != 0 and that word 0.
    // The port's one id stands for the DC and its bitmap [DESIGN ADR 0013].
    if (dc == kDcNone) return;
    out.delete_image(dc);
    dc = kDcNone;
    ShipSheets& sh = ship_sheets();
    const auto u = static_cast<std::size_t>(j);
    sh.has[u] = false;
    sh.has_req[u] = false;
    sh.has_last[u] = false;
}

ShipSlotCache::Copies* ShipSlotCache::find(std::uint16_t dc) {
    for (Copies& c : by_dc_)
        if (c.dc == dc) return &c;
    return nullptr;
}

std::uint16_t ShipSlotCache::words(const ImageSlotTable& images, int j) {
    if (!ship_ok(j)) return kDcNone;
    const std::uint16_t dc = images[static_cast<std::size_t>(kShipImageSlotBase + j)];
    if (dc == kDcNone) return dc;
    // DGROUP:0x39e8 + 2·(0x28 + j) [BYTES seg14:0x1f9-0x223 seg14:0x9cb]; the copies of slot j go
    // under its DC [DESIGN].
    Copies* c = find(dc);
    if (!c) {
        by_dc_.push_back(Copies{});
        c = &by_dc_.back();
        c->dc = dc;
    }
    const ShipSheets& sh = ship_sheets();
    const auto u = static_cast<std::size_t>(j);
    c->px = sh.px[u];
    c->has = sh.has[u];
    c->req = sh.req[u];
    c->has_req = sh.has_req[u];
    c->last = sh.last[u];
    c->has_last = sh.has_last[u];
    return dc;
}

void ShipSlotCache::set_words(ImageSlotTable& images, int k, std::uint16_t dc) {
    if (!ship_ok(k)) return;
    if (dc == kDcNone) {
        zero_ship_slot(images, k);  // [BYTES seg14:0x9d1-0x9df]
        return;
    }
    // [BYTES seg14:0x9a0-0x9c7]: the four words of the old slot into slot k.
    images[static_cast<std::size_t>(kShipImageSlotBase + k)] = dc;
    ShipSheets& sh = ship_sheets();
    const auto u = static_cast<std::size_t>(k);
    if (const Copies* c = find(dc)) {
        sh.px[u] = c->px;
        sh.has[u] = c->has;
        sh.req[u] = c->req;
        sh.req[u].slot = kShipImageSlotBase + k;
        sh.has_req[u] = c->has_req;
        sh.last[u] = c->last;
        sh.has_last[u] = c->has_last;
    } else {
        sh.has[u] = false;
        sh.has_req[u] = false;
        sh.has_last[u] = false;
    }
}

void ShipSlotCache::free(Blitter& out, ImageSlotTable& images, int j) {
    if (!ship_ok(j)) return;
    const std::uint16_t dc = images[static_cast<std::size_t>(kShipImageSlotBase + j)];
    free_ship_slot(out, images, j);  // seg10:0x1eb6 [BYTES seg10:0x1eb6-0x1f2e]
    if (dc == kDcNone) return;
    for (std::size_t n = 0; n < by_dc_.size(); ++n)
        if (by_dc_[n].dc == dc) {
            by_dc_.erase(by_dc_.begin() + static_cast<std::ptrdiff_t>(n));
            break;
        }
}

void ShipSlotCache::clear() { by_dc_.clear(); }

ShipSlotCache& ship_slot_cache() {
    static ShipSlotCache c;
    return c;
}

const SheetRequest* sheet_request(int i) {
    if (!ship_ok(i) || !ship_sheets().has_req[static_cast<std::size_t>(i)]) return nullptr;
    return &ship_sheets().req[static_cast<std::size_t>(i)];
}

void upload_sheet_rect(Blitter& out, DcId dc, const SheetPixels& px, int x, int y, int w, int h) {
    if (dc == kDcNone || px.w <= 0 || px.h <= 0 || w <= 0 || h <= 0) return;
    const DcId tmp = out.create_image_from(px.w, px.h, px.index);
    if (tmp == kDcNone) return;
    out.bit_blt(dc, x, y, w, h, tmp, x, y, kSrcCopy);
    out.delete_image(tmp);
}

std::vector<std::uint8_t> wing_cut_ship(Blitter* out, const ImageSlotTable* images, int i, bool cut, int s, int D,
                                        int g, int f, bool flag) {
    std::vector<std::uint8_t> cell;
    SheetPixels* c = sheet_copy(i);
    if (!c) {
        sheet_todo("the wing cut on a ship without a sheet copy", "ISPACE.DLL seg5:0x11a4");
        return cell;
    }
    // The flag's copy first [BYTES ISPACE.DLL seg5:0x11f6-0x1276], then the cut of row 0
    // [BYTES ISPACE.DLL seg5:0x1494-0x1521 seg5:0x16dc-0x1780] (s5-sheet-verify.md claims 15-19).
    if (flag) cell = gfx::wing_debris_cell(c->index, c->w, c->h, s, g, D, f, cut);
    gfx::wing_cut_sheet(c->index, c->w, c->h, s, g, D, cut);
    if (out && images) {
        const int slot = kShipImageSlotBase + i;  // DGROUP:0x3a38[i] [BYTES seg8:0x30cb-0x30d0 seg8:0x3470-0x3475]
        const DcId dc = slot < kImageSlots ? (*images)[static_cast<std::size_t>(slot)] : kDcNone;
        upload_sheet_rect(*out, dc, *c, 0, g, 16 * (s + g), s);
    }
    return cell;
}

void shield_render(Blitter& out, const ImageSlotTable& images, World& w, int i, const QuickRenderer& render) {
    if (!ship_ok(i) || i >= w.pools.records(w.roles.ships)) return;  // [DESIGN] bounds
    const SheetRequest* rq = sheet_request(i);
    if (!rq || !render) {
        sheet_todo("the shield's quick cells without a sheet request or renderer", "seg10:0x7328");
        return;
    }
    // The 11 words of seg11:0x4be4-0x4c37 (s5-sheet-verify.md claims 22, 23).
    QuickRequest q;
    q.graphic_id = rq->graphic_id;  // design +0x36
    q.file = rq->file;              // design +0x84
    q.colour_a = rq->colour_a;      // design byte +0x18
    q.colour_b = rq->colour_b;      // design byte +0x1a
    q.heading = w.ship_object(i).frame;  // object +0x28 [BYTES seg11:0x4c04]
    q.gap_word = kSheetGapAuto;     // 0x63 [BYTES seg11:0x4be4]
    q.size_level = w.size;          // byte DGROUP:0x9156 [BYTES seg10:0x7360]
    gfx::QuickCells cells;
    if (!render(q, cells) || !cells.ok()) return;
    // Ordinal 17 sets ISPACE.DLL DGROUP:0x15a = 1, so its seg5:0x26a2 also copies the graphic's
    // colour table into scheme row 12 of DGROUP:0x117c / 0x1cdc; no ramp the port allocates
    // reads row 12, and the copy is not ported [BYTES ISPACE.DLL seg6:0x55e8 seg5:0x2810-0x288a]
    // (s5-sheet.md 4; review L15) [OPEN].
    sheet_todo("ordinal 17's colour-table copy into scheme row 12 (ISPACE.DLL DGROUP:0x15a)",
               "ISPACE.DLL seg5:0x2810");
    const int slot = kShipImageSlotBase + i;  // DGROUP:0x3a38[i] [BYTES seg11:0x4bed]
    const DcId dc = images[static_cast<std::size_t>(slot)];
    SheetPixels* copy = sheet_copy(i);
    for (int it = 0; it < 2; ++it) {
        const gfx::QuickBlit b = gfx::quick_blit(cells.h, cells.gap, it, q.size_level);
        if (dc != kDcNone) {
            const DcId tmp = out.create_image_from(cells.side, cells.side, cells.buf[static_cast<std::size_t>(it)]);
            if (tmp != kDcNone) {
                if (b.stretch)
                    out.stretch_blt(dc, b.x, b.y, b.w, b.h, tmp, b.sx, b.sy, b.sw, b.sh, kSrcCopy);  // [BYTES ISPACE.DLL seg6:0x5d38]
                else
                    out.bit_blt(dc, b.x, b.y, b.w, b.h, tmp, b.sx, b.sy, kSrcCopy);  // [BYTES ISPACE.DLL seg6:0x5ce6]
                out.delete_image(tmp);
            }
        }
        if (copy && b.w > 0 && b.h > 0) {  // a stretch as GDI's (gfx::gdi_stretch_map) (M4 s8 SIZE-SITES)
            const std::vector<int> mx = b.stretch ? gfx::gdi_stretch_map(b.sw, b.w, false) : std::vector<int>{};
            const std::vector<int> my = b.stretch ? gfx::gdi_stretch_map(b.sh, b.h, true) : std::vector<int>{};
            for (int y = 0; y < b.h; ++y)
                for (int x = 0; x < b.w; ++x) {
                    const int tx = b.x + x, ty = b.y + y;
                    if (tx < 0 || ty < 0 || tx >= copy->w || ty >= copy->h) continue;
                    const int ux = b.stretch ? mx[static_cast<std::size_t>(x)] : x;
                    const int uy = b.stretch ? my[static_cast<std::size_t>(y)] : y;
                    copy->index[static_cast<std::size_t>(ty) * copy->w + tx] = cells.at(it, b.sx + ux, b.sy + uy);
                }
        }
    }
}

// ---- the program's sheet side (M4 s5 SHEET)

namespace {

ImageSlotTable* program_images() { return sprite_links().images ? sprite_links().images() : nullptr; }

}  // namespace

void sheet_todo(const std::string& what, const char* address) {
    if (sprite_links().todo) sprite_links().todo(what, address);
}

bool sheet_dc_program(int i) { return sheet_dc_word_program(i) != 0; }

std::int16_t sheet_dc_word_program(int i) {
    const ImageSlotTable* im = program_images();
    const int slot = kShipImageSlotBase + i;
    if (!im || !ship_ok(i) || slot >= kImageSlots) return 0;
    return static_cast<std::int16_t>((*im)[static_cast<std::size_t>(slot)]);  // DGROUP:0x3a38 + 2i
}

void build_sheet_program(World& w, int i) {
    Blitter* out = wave_blitter();
    ImageSlotTable* im = program_images();
    const SheetRequest* rq = sheet_request(i);
    if (!out || !im || !rq || !sprite_links().render || !ship_ok(i) || i >= w.pools.records(w.roles.ships)) {
        // The wave set-up's seg16:0x3784(i, 1) reaches it before the placement's first build
        // (src/hud/wave_win32.cpp build_player_sheet stands for seg14:0x0's build) [DESIGN].
        sheet_todo("seg16:0x3468(i, 3)'s seg14:0x11a8 before the first build or without the drawing side",
                   "seg14:0x11a8");
        return;
    }
    SheetRequest req = *rq;
    req.shp_loaded = false;  // DGROUP:0x95a6 = 0 in the visit [ORACLE core-0006]
    ShipRecord& S = w.ship(i);
    const SheetBuild b = build_ship_sheet(w, *out, *im, S, i, req, sprite_links().render);
    if (b.rendered) {
        // [BYTES seg14:0x12f5-0x134d]
        if (b.to_object) {
            ObjectRecord& o = w.ship_object(i);
            o.size = b.side;
            o.gap = b.gap;
        } else if (S.roster_index >= 0 && static_cast<std::size_t>(S.roster_index) < w.roster.size()) {
            RosterRecord& r = w.roster[static_cast<std::size_t>(S.roster_index)];
            r.size = static_cast<std::uint8_t>(b.side);
            r.gap = static_cast<std::uint8_t>(b.gap);
        }
    }
    // seg10:0x533a for the ship's weapons [BYTES seg14:0x13f3-0x1425]; the visit's screen state
    // is not 1, so `sel` is INI `Quick` = 2 only (weapon_sheet_sel) and the kept request's `sel`
    // stands for it [DESIGN].
    build_weapon_sheets(*out, *im, w.pools, missile_state(w).words, S, req.sel, req.size_level,
                        sprite_links().render, sprite_links().anim4);
}

void shield_render_program(World& w, int i) {
    Blitter* out = wave_blitter();
    ImageSlotTable* im = program_images();
    if (!out || !im) {
        sheet_todo("the shield's quick cells without the drawing side", "seg10:0x7328");
        return;
    }
    shield_render(*out, *im, w, i, sprite_links().quick);
}

void recut_lost_wings(World& w, int i) {
    if (w.restored == 0) return;  // DGROUP:0x92e4 [BYTES seg14:0xc84-0xc89]
    if (!ship_ok(i) || i >= w.pools.records(w.roles.ships)) return;  // [DESIGN] bounds
    ShipRecord& S = w.ship(i);
    if (S.has_flame == 0) return;  // byte +0xe4 [BYTES seg14:0xc90-0xc95]
    const int n = S.design_index;
    if (n < 0 || n >= kShipCount || w.design_ratings[static_cast<std::size_t>(n)].special != 3) return;  // design +0x28 [BYTES seg14:0xc97-0xca2]
    for (int side = 0; side < 2; ++side) {
        if (ship_sb(S, side == 0 ? pw::kWing0 : pw::kWing1) != 0) continue;  // [BYTES seg14:0xca4 seg14:0xcbd]
        // seg8:0x2cd8(i, side) with DGROUP:0x92e4 != 0 [BYTES seg14:0xcb0 seg14:0xcc9]: its head
        // (damage.h wing_tear_head) inside the placement's seg14:0x3eda / seg14:0x4074 bracket,
        // where DGROUP:0x95a6 != 0, so the design recompute does not run [BYTES seg9:0x6883
        // seg9:0x6890 seg8:0x2d23-0x2d27] (M4 s5 fixer, review L13).
        const int cut = wing_tear_head(w, S, side, w.clock, kShpBlockLoaded, w.size);
        const ObjectRecord& o = w.ship_object(i);
        wing_cut_ship(wave_blitter(), program_images(), i, cut != 0, o.size, design_words(w, n).wing_band, o.gap, o.frame,
                      false);  // ordinal 15, flag 0 [BYTES seg8:0x343d-0x3482]
    }
}

void placement_tail(World& w, int i, std::int16_t raw_side, ShotState& shots) {
    if (!ship_ok(i)) return;  // [DESIGN] bounds
    ShipRecord& s = w.ship(i);
    const int dn = s.design_index >= 0 && s.design_index < kShipCount ? s.design_index : 0;
    DesignWordSet dw = design_words(w, dn);
    const RosterRecord* rr = roster_at(w, s.roster_index);
    dw.cell_side = rr ? static_cast<std::int16_t>(static_cast<std::int8_t>(rr->size)) : raw_side;  // cbw [BYTES seg14:0xd8a seg14:0xba9]
    dw.front_muzzle_radius = design_half_side(dw.cell_side, w.size);  // [BYTES seg14:0xc50]
    dw.rear_muzzle_radius = dw.front_muzzle_radius;                            // [BYTES seg14:0xc54]
    set_design_words(w, dn, dw);
    if (w.restored != 0 && rr && s.has_flame != 0) {
        s.wing0 = rr->wing0;
        s.wing1 = rr->wing1;
    }
    recut_lost_wings(w, i);
    fill_muzzles(shots, dn, design_words_from_world(w, dn));
}

}  // namespace is::world
