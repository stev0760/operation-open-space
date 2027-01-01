// The target display's texts and pictures and the next-target choice (docs/re/world.md
// "Target display", "Icon column"):
// - seg3:0x1542's pool-0 label ("Icon N", N the record index) and seg3:0xf4's icon suffix;
// - seg13:0x2206, the next target of Ctrl+T and of seg13:0x24aa's retarget;
// - seg13:0x5a6a and seg13:0x5c22 for pool 0, the icon picture of the target display
//   (seg13:0x58dc) and of the IS_ICON column (seg7:0x64ac), as a plan of GDI calls.
// Portable.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "hud/canvas.h"
#include "hud/glint.h"

namespace is::gfx {
class Surface;
}
namespace is::world {
class World;
}

namespace is::hud {

// ---- seg3:0x1542(caps 0, pool 0, rec, dest, mode 0) and seg3:0xf4's suffix

// String 152 ("Icon ^N") with its last 2 characters cut, then seg6:0xf1a(rec): the decimal
// record index [BYTES seg3:0x1640-0x1659] [ORACLE wave-0001 trace LSTRCAT("Icon ","1")].
std::string icon_label(const std::string& string152, int rec);
// The pool-0 suffix by object byte +0x53: 2 -> string 2208 " (VIRUSED)", 0 -> string 2209
// " (FROZEN)", else none [BYTES seg3:0x27f seg3:0x28d seg3:0x2bd]. Returns the string id or 0.
int icon_suffix_id(int capturable);

// seg3:0xf4's texts for a pool-1 target, the icon fragment [BYTES seg3:0x2cf-0x2ed seg3:0x40b-0x428
// seg3:0x16ab] (work/analysis/m4/s3-fuel-verify.md claim 46): DGROUP:0x9628 = the
// file name of the fragment's icon (DGROUP:0x57b4 + 0x23·DGROUP:0x6038[rec]), DGROUP:0x8718 =
// seg3:0x1542(0, 1, rec, buf, 0) = string 892 "Icon Fragment^N" less its 2-character code, and
// DGROUP:0x960a stays the empty DGROUP:0x13c0.
constexpr int kStringIconFragment = 0x37c;  // 892 [BYTES seg3:0x16ab]
std::string fragment_label(const std::string& string892);
struct FragmentTexts {
    std::string target_title, target_name;
};
// `icon_name` is the icon's file name, `string892` the loaded string.
FragmentTexts fragment_target_texts(const std::string& icon_name, const std::string& string892);

// seg3:0xf4's text for a pool-12 target, an exit gate (seg13:0x371c != 0): seg3:0x3fb-0x409
// sends it to seg3:0x40b, so DGROUP:0x8718 = seg3:0x1542(0, 12, rec, buf, 0) = string 585
// "Exit Gate^N" less its 2-character code, and DGROUP:0x9628 and DGROUP:0x960a keep the empty
// texts of seg3:0x150-0x165 (core.md "Target validity", Names; world.md "Target texts") [BYTES
// seg3:0x3fb seg3:0x3ff seg3:0x409 seg3:0x40b seg3:0x419 seg3:0x428 seg3:0x1747 seg3:0x1772]
// [ORACLE core-0002].
constexpr int kStringExitGate = 0x249;  // 585 [BYTES ENG_LANG.DLL STRING 37] id 585
std::string gate_label(const std::string& string585);

// ---- seg13:0x2206

struct NextTargetHost {
    // The object's screen point (+0x00, +0x02), read directly [BYTES seg13:0x22c0-0x22c4].
    std::function<Point(int pool, int rec)> point;
    // seg8:0x19b0(num, den), Pascal: num = dy, den = dx [BYTES seg13:0x22ef-0x22f4].
    std::function<int(int num, int den)> direction16;
    // seg3:0x0(pool, rec).
    std::function<bool(int pool, int rec)> accept;
    // seg8:0x285a(world position of (pool, rec), world position of the player).
    std::function<int(int pool, int rec)> distance;
    // DGROUP:0x9406 + 2·pool.
    std::function<int(int pool)> in_use;
};

struct NextTargetInputs {
    int heading = 0;    // the player object's +0x28 (0 ... 15) [BYTES seg13:0x223e]
    int ship_pool = 14; // DGROUP:0x9324
    int player = 0;     // DGROUP:0x9646
    // The visible list DGROUP:0x507c (pool bytes) / DGROUP:0x50e0 (record bytes), DGROUP:0x9146
    // entries, sign-extended (cbw) [BYTES seg13:0x2271-0x2283].
    std::vector<std::pair<int, int>> visible;
    // The last contact: DGROUP:0x943e (pool), DGROUP:0x9440 (record), dword DGROUP:0x52d8 (its
    // time) and dword DGROUP:0x1e50 (now) [BYTES seg13:0x2216-0x221f seg13:0x234c-0x2354].
    int contact_pool = 0, contact_rec = 0;
    std::uint32_t contact_time = 0, now = 0;
};

// (pool << 8) | the sign-extended record byte, as the original's ch/al pair: pool 0xff for
// none. When nothing qualifies the original's low byte is an uninitialised local
// ([bp-0xc], seg13:0x23f9); the port returns -1 (0xffff) [DESIGN].
std::int16_t next_target(const NextTargetInputs& in, const NextTargetHost& h);

// ---- seg3:0x0 and seg13:0x371c (core.md "Target validity")
// seg13:0x371c(pool, rec): 0 outside pool 12, 1 for an even pool-12 record, 2 for an odd one
// [BYTES seg13:0x3729-0x373e].
int target_kind(int pool, int rec);
// What seg3:0x0 reads.
struct TargetValidity {
    int ship_pool = 14;  // DGROUP:0x9324
    int player = 0;      // DGROUP:0x9646
    std::function<int(int pool)> allocated;           // DGROUP:0x92ec + 2·pool
    std::function<int(int pool, int rec)> state;      // object word +0x18
    std::function<int(int rec)> held_by_ambulance;    // ship byte +0x147 (DGROUP:0x71d7), a valid target still
    // The defender entry DGROUP:0x52fe + 0x24·rec: words +0x00, +0x06, +0x08.
    std::function<int(int rec)> def_state, def_pool, def_rec;
    // DGROUP:0x3d6c + 0x34·rec = 2 and DGROUP:0x3d5a + 0x34·rec > 0: a gun-class hazard with a
    // weapon (world.h targetable_hazard).
    std::function<bool(int rec)> targetable_hazard;
};
// seg3:0x0(pool, rec) [BYTES seg3:0xe-0xe9].
bool target_valid(const TargetValidity& v, int pool, int rec);

// ---- seg13:0x5a6a / seg13:0x5c22 for pool 0

// The object record fields the cell reads.
struct CellObject {
    int state = 0;    // +0x18
    int extent = 0;   // +0x20
    int size = 32;    // +0x22
    int gap = 6;      // +0x24
    int src_y = 0;    // +0x12
    int race_status = 0;  // +0x51; here the dissolve counter of pools 0 and 4
};
// The pool-0 icon record DGROUP:0x57a8 + 0x23·rec.
struct CellIcon {
    int effect_countdown = 0;  // +0x00 DGROUP:0x57a8
    int flame_frame = 0;       // +0x02 DGROUP:0x57aa
    int shattered = 0;         // +0x19 DGROUP:0x57c1
};

struct CellPlan {
    // flag = 1: PatBlt(x >> s, y >> s, 45 >> s, 45 >> s, BLACKNESS) [BYTES seg13:0x5ab0-0x5ad3].
    bool clear = false;
    int clear_x = 0, clear_y = 0, clear_size = 0;
    // The glint (seg13:0x5460 before, seg13:0x54da after the picture) runs [BYTES
    // seg13:0x5a99-0x5b1d seg13:0x5bfe].
    bool glint = false;
    // seg13:0x5c22's StretchBlt(SRCCOPY) of image slot `slot` (13 is the icon strip DGROUP:0x3a02,
    // slot 14 + rec a captured icon's own image, 5 the logo strip of pool 7) after
    // SetStretchBltMode(COLORONCOLOR).
    bool picture = false;
    int slot = 0;
    int dx = 0, dy = 0, dw = 0, dh = 0;
    int sx = 0, sy = 0, sw = 0, sh = 0;
    // seg13:0x371c != 0: the gate centre's picture instead (seg13:0x5de0-0x5e8f): graphic 500
    // loaded by seg10:0x6c02(500, 0, -1) into a new DC with the game palette DGROUP:0x920e,
    // StretchBlt SRCCOPY from (0, 0) 41 x 41 to ((x + 1) >> s, (y + 1) >> s), (41 >> s) square,
    // then the DC and the bitmap deleted (world.md "Object pictures", Gate centres) [BYTES
    // seg13:0x5de5-0x5df7 seg13:0x5e02 seg13:0x5e05 seg13:0x5e2a seg13:0x5e44-0x5e62
    // seg13:0x5e82 seg13:0x5e8a]. dx, dy, dw, dh, sw and sh
    // hold the call's values.
    bool special = false;
    static constexpr int kGateGraphic = 500;  // 0x1f4 [BYTES seg13:0x5e02]
    static constexpr int kGateSide = 41;      // 0x29 [BYTES seg13:0x5e44 seg13:0x5e52]
    // Pool 0 with +0x18 != 0 and DGROUP:0x57c1 != 0: the four sub-cells of seg13:0x5f49-0x6057
    // (a shattered icon's quarters) [BYTES seg13:0x5f2c-0x5f46] (s2-display-verify.md claim 33).
    // Sub-cell i sits at ((dx_i + X) >> s, (dy_i + Y) >> s), (dx, dy) = (0, 0), (22, 0), (0, 22),
    // (22, 22), side 20 >> s. `draw`: StretchBlt SRCCOPY from fragment bitmap DGROUP:0x4e94[frag]
    // at (gap, gap) size x size of pool-1 record 0 [BYTES seg13:0x5fb9-0x6011]; else PatBlt
    // BLACKNESS [BYTES seg13:0x6034-0x604b].
    bool sub_cells = false;
    struct SubCell {
        int x = 0, y = 0, side = 0;
        bool draw = false;
        int frag = 0;
    };
    SubCell subs[4] = {};
    int frag_sx = 0, frag_size = 0;
    // A pool other than 0, 7 and the ship pool [OPEN: M4/M5].
    bool other_pool = false;
    // The ship pool (case 14 of seg13:0x5dac): `picture` from image slot +0x50 + 0x28
    // (DGROUP:0x39e8 + 2·slot); for a cloaked ship (byte +0xe8 != 0, [bp-0x14] = 1) the cell is
    // then PatBlt with the checkerboard brush DGROUP:0x5eaa and ROP 0x00A000C9 (D AND P)
    // [BYTES seg13:0x5cdd-0x5cfa seg13:0x60f7-0x612c].
    bool ship = false;
    bool cloak = false;
    static constexpr std::uint32_t kCloakRop = 0x00A000C9;  // [BYTES seg13:0x611b]
    // Pools 2 and 9 (seg13:0x5c22 cases 2 and 9, hud/defender_draw.h plan_pool_picture):
    // `picture` from slot 0 (the DEF sheet, MERGECOPY with the brush DGROUP:0x576c[brush]) or slot
    // 0x16 (the virus cells, SRCCOPY) [BYTES seg13:0x5cb0-0x5cda seg13:0x5cfd].
    bool pool_picture = false;
    std::uint32_t rop = 0x00CC0020;  // SRCCOPY
    int brush = -1;
    // Pool 8 (seg13:0x5c22 case 8): `picture` from image slot `slot` = the record's entry word
    // +0x1e (DGROUP:0x3d6e + 0x34·rec), SRCCOPY, for every pool-8 record and every state. Only a
    // gun record's word is ever written (hazard_images.h), so a block or a gate post shows the slot
    // an earlier wave's gun record left at its index, slot 0 in a new process [BYTES
    // seg13:0x5d4e-0x5d59 seg9:0x1cb3 seg10:0x9f33] [DESIGN ADR 0016 decisions 3 and 2].
    bool hazard = false;
};

struct CellInputs {
    int x = 0, y = 0;     // [bp+8], [bp+0xa]
    int pool = 0, rec = 0;
    int flag = 0;         // [bp+0x12]
    // [bp+0x14], the count of the cell's right shifts: INI VScale for the column, INI SScale for All
    // Ships, 0 elsewhere. Any word; a shift takes its low five bits [BYTES seg13:0x5ab0-0x5ad3].
    int scale = 0;
    int kind = 0;         // seg13:0x371c(pool, rec)
    int ship_pool = 14;   // DGROUP:0x9324
    int detail = 3;       // DGROUP:0x9208
    int ship_anim = 0;    // DGROUP:0x131c
    // Pool 7: word +0x10 of pool 7's record 0 (far pointer DGROUP:0x1e14), the source x of a
    // live pool-7 object [BYTES seg13:0x5d2f-0x5d37].
    int pool7_src_x = 0;
    CellObject obj;
    CellMotion motion;  // the glint's
    CellIcon icon;
    // seg13:0x5f49's inputs: pool-1 record 0's +0x22 (size) and +0x24 (gap) (far DGROUP:0x1dfc),
    // and for i = 0 ... 3 the signed byte k = DGROUP:0x57c3 + 0x23·rec + i, pool-1 record k's
    // `state` and its icon word DGROUP:0x6038 + 2k. A k outside pool 1 reads `state` 1 [DESIGN].
    int frag_size = 0, frag_gap = 0;
    struct Fragment {
        int index = -1, state = 1, parent = -1;
    };
    Fragment frags[4] = {};
    // The ship pool: ship word +0x50 (the sprite slot; image slot +0x50 + 0x28), byte +0xe8 (the
    // cloak) and the object word +0x28 (the source cell column when DGROUP:0x131c != 0) [BYTES
    // seg13:0x5c73-0x5c90 seg13:0x5cdd-0x5cf5].
    int ship_slot = 0;
    int cloaked = 0;
    int obj_frame = 0;
    // Pool 2: the entry state DGROUP:0x52fe + 0x24·rec and the colour step DGROUP:0xb6a, the
    // brush index of seg13:0x5cbc-0x5cc6.
    int def_state = 0;
    int colour_offset = 0;
    // Pool 8: the entry word +0x1e (DGROUP:0x3d6e + 0x34·rec), the image slot of seg13:0x5d4e.
    // The source column is the object word +0x28 (`obj_frame`).
    int hazard_slot = 0;
};

// The words beside the World that an object's cell reads.
struct CellView {
    std::int16_t shake = 0;                 // DGROUP:0x238c: the view shakes while not 0
    std::int16_t shake_x = 0, shake_y = 0;  // DGROUP:0x2390, 0x2392
    int ship_anim = 1;                      // DGROUP:0x131c, INI ShipAnim
};
// What seg13:0x5a6a and seg13:0x5c22 read of object (pool, rec), for the target display, the watch
// windows and the icon column alike. The place, the flag and the scale are the caller's. Nothing for a
// record that the pools do not hold [DESIGN].
std::optional<CellInputs> cell_inputs(const world::World& w, const CellView& view, int pool, int rec);

// Gives `lend` the images that the cell of `in` is drawn from, each for the canvas source that stands for it
// (canvas.h kLentImages): the slots of the table DGROUP:0x39e8, which hold their pictures at the World's Size,
// as the record's words count them [BYTES seg13:0x5d5b-0x5d9b seg13:0x60c8-0x60e1]. So the icon strip is slot
// 13 and not world::icon_strip(), which stays at Size 1. A slot without an image is lent as null.
void lend_cell_images(const world::World& w, const CellInputs& in,
                      const std::function<void(Img, const std::shared_ptr<gfx::Surface>&)>& lend);

// Row k of the icon column and of the All Ships window: the place of its cell and the origin of its mark
// [BYTES seg7:0x6525-0x652c seg7:0x6454-0x645f seg13:0x6550-0x6571 seg13:0x64c6-0x64d6].
constexpr int kCellRowPitch = 0x2e;
constexpr Point cell_row_place(int k) { return {0, kCellRowPitch * k + 4}; }
constexpr Point cell_row_mark(int k) { return {2, kCellRowPitch * k + 2}; }

// Icon i's row of the icon column, seg7:0x64ac's call of seg13:0x5a6a(hdc, 0, 46i + 4, 0, i, i + 3, flag,
// scale) with its mark. Nothing for a row without an icon record.
struct IconRow {
    CellInputs in;
    GlintPlace glint;
};
std::optional<IconRow> icon_row(const world::World& w, const CellView& view, int i, int flag, int scale);

// The pool-8 record (seg13:0x5c22 case 8) [BYTES seg13:0x5d4e-0x5d59].
constexpr int kHazardPool = 8;
// seg13:0x5c22's path for a pool-8 record: slot = the entry word +0x1e; the
// source (+0x28·(gap + size) + gap, +0x12, size, size), 16-bit, as for every pool other than
// DGROUP:0x9324 [BYTES seg13:0x5c73-0x5c90 seg13:0x5c58]; seg13:0x371c(8, rec) = 0, and both
// branches of the state test reach the StretchBlt, so a destroyed record is drawn too [BYTES
// seg13:0x5dcf-0x5ddc seg13:0x5f2c-0x5f46 seg13:0x6070-0x6074]; the destination ((43 - a)/2 + x)
// sar s, likewise for y, side a sar s, a = extent +0x20 sar 3 [BYTES seg13:0x5c40-0x5c47
// seg13:0x6096-0x60e1]. The placement stores the unscaled extent, so a = the class's Size-1 side
// at every Size, and the cell is stretched back to it. Fills the picture fields of `c`.
void plan_hazard_picture(const CellInputs& in, CellPlan& c);

// seg13:0x5a6a(hdc, x, y, pool, rec, mark, flag, scale): `glint_counter` is the mark's +0x14
// (DGROUP:0x6e4c + 0x1e·mark, Glint::count), which the call updates. Where the plan has the glint, the
// caller runs glint.h's erase_glint before the picture and move_glint after it.
CellPlan plan_cell(const CellInputs& asked, int& glint_counter);

}  // namespace is::hud
