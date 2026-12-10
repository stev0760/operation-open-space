// The hazards' pictures (docs/re/hazards.md 3.10): the image builder seg10:0x18b0, its cache of
// five slots 0x17 ... 0x1b of the image table DGROUP:0x39e8, the eviction seg10:0x1dd8 and the
// key resets of seg10:0x22e and the rescale. A gun-class hazard's picture is a 16-heading sheet
// in which the turning graphic A (class word +0x0e) is pasted over the base graphic B (class word
// +0x10): B copied into every cell, then A's heading i, rendered by ISPACE.DLL ordinal 2 into the
// scratch slot 0x1c, pasted with its mask (SRCAND) and its colours (SRCPAINT) half a graphic out
// of the cell centre toward heading i. The FAN copies A's 16 rotations alone. The sheet is built
// at the Size-1 geometry whatever `Size` is, then scaled by seg10:0x6308 (S16).
//
// Sources: work/analysis/m5/s6-images.md as corrected by s6-images-verify.md (claims 1-46, the
// Omissions), work/analysis/m5/s6-docs-report.md. M5 stage 6, track IMAGES. Portable, no Win32.
//
// This header is light on purpose: World owns the key table (world.h includes this header), so it
// names the drawing types by declaration only.
#pragma once

#include <array>
#include <cstdint>
#include <functional>

#include "world/hazard_classes.h"
#include "world/records.h"

namespace is::world {

class Blitter;        // world/sprite.h
struct SheetRequest;  // world/player_sheet.h
struct SheetPixels;   // world/player_sheet.h
struct Pool8Entry;    // world/world.h

// ---- the slots

// The five hazard slots of the image table, DGROUP:0x39e8 + 2s for s = 0x17 ... 0x1b
// (DGROUP:0x3a16 ... 0x3a1e) [BYTES seg10:0x18c4 seg10:0x18ce seg10:0x1a94 seg10:0x1aae].
constexpr int kSlotHazardFirst = 0x17;
constexpr int kSlotHazardEnd = 0x1c;  // one past the last
constexpr int kHazardImageSlots = kSlotHazardEnd - kSlotHazardFirst;
// The builder's scratch slot (DC DGROUP:0x3a20, bitmap DGROUP:0x3b08): A's 16 headings from
// ordinal 2. No other code names its words [BYTES seg10:0x1a12-0x1a30 seg10:0x1d05 seg10:0x1d4e].
constexpr int kSlotHazardStrip = 0x1c;
// The answer of a miss with no free slot: slot 1, no key stored, nothing built [BYTES
// seg10:0x190b-0x191b]. The game's flow cannot reach it (at most four slots are live at a build).
constexpr int kSlotHazardNoFree = 1;

// ---- the cache keys

// The key of slot s, the six bytes DGROUP:0x381a + 6s: graphic A (+0), graphic B (+2) and the
// class's image key, class byte +1 sign-extended (+4) [BYTES seg10:0x18ed-0x18ff
// seg10:0x192c-0x193a].
struct HazardImageKey {
    std::int16_t graphic_a = 0;
    std::int16_t graphic_b = 0;
    std::int16_t image_key = 0;
};
static_assert(sizeof(HazardImageKey) == 6, "DGROUP:0x381a + 6s");

// The keys of slots 0x17 ... 0x1b (DGROUP:0x38a4 ... 0x38c1), index s - 0x17. BSS: zero at the
// process start, and no wave load resets them; only seg10:0x22e, the rescale and the eviction
// write them besides the builder, so World holds one table for the whole process.
struct HazardImageKeys {
    std::array<HazardImageKey, kHazardImageSlots> slot{};
};

// ---- the geometry (S7, S9, S10, S17)

// The sheet seg10:0x18b0 builds from A's and B's heights wA and wB (ISPACE ordinal 5) and the
// FAN flag [BYTES seg10:0x1a80-0x1b0b seg10:0x1da5-0x1dc8]:
//  - side: 2wA - 1 when 2wA > wB and no FAN; wA when wA > wB and a FAN; else wB (signed);
//  - gap: 5 for an odd side, 6 for an even one;
//  - the sheet: (side << 4) + 17·gap by 2·gap + side, 16-bit;
//  - the class bytes +8 and +9 it stores: side + 1 and 4 for an odd side, side and 6 for an
//    even one, so the stored cell is the built cell with one black column on its left and one
//    black row above it.
struct HazardLayout {
    std::int16_t side = 0;
    std::int16_t gap = 0;
    std::int16_t width = 0, height = 0;
    std::int16_t stored_side = 0, stored_gap = 0;
};
HazardLayout hazard_layout(std::int16_t wa, std::int16_t wb, bool fan);

// A point inside the sheet, in pixels.
struct HazardSheetPoint {
    std::int16_t x = 0, y = 0;
};
constexpr int kHazardHeadings = 16;
// The angle a_i of heading i: 270, then a_{i+1} = a_i - (((i + 1) % 2) + 22), so 270, 247, 225,
// ..., 0 (i = 12), ..., -68 (i = 15) [BYTES seg10:0x1c34 seg10:0x1c3b-0x1c4a].
std::int16_t hazard_heading_angle(int i);
// Where seg10:0x18b0 pastes A's heading i (S14, the FAN flag 0): the cell's left column
// lo16((gap + side)·i) + gap, plus side/2 - ox; the row side/2 - oy + gap; with half = wA/2,
// ox = trunc(lo16(cos128(a_i)·half) / 128) + half and oy = half - trunc(lo16(sin128(a_i)·half) /
// 128), every halving toward zero [BYTES seg10:0x1c18-0x1c23 seg10:0x1c56-0x1cfe]. A's centre
// lies half·(-cos a, sin a)/128 from the cell centre: up at heading 0, right at 4, down at 8,
// left at 12, clockwise.
HazardSheetPoint hazard_overlay_at(const HazardLayout& l, std::int16_t wa, int i);
// Where B goes in cell i (S12): ((side - wB)/2 + lo16((gap + side)·i) + gap, (side - wB)/2 + gap)
// [BYTES seg10:0x1b9d-0x1bc2].
HazardSheetPoint hazard_base_at(const HazardLayout& l, std::int16_t wb, int i);
// Where the FAN's heading i goes (S14'): ((side - wA)/2 + lo16((gap + side)·i) + gap,
// (side - wA)/2 + gap) [BYTES seg10:0x1d28-0x1d47].
HazardSheetPoint hazard_fan_at(const HazardLayout& l, std::int16_t wa, int i);

// ---- the builder seg10:0x18b0

// seg10:0x18b0(B, A, key, fan, class), far cdecl, in declaration order: B = [bp+6] (entry +0x22,
// -1 none), A = [bp+8] (entry +0x20), key = [bp+0xa] (entry +0x2a), fan = [bp+0xc] (class byte +3
// = 0xff), class = [bp+0xe] (entry +0x30). The placement pushes them at seg9:0x1c18-0x1c27, the
// rescale at seg10:0x9ea5-0x9eb4.
struct HazardImageRequest {
    std::int16_t graphic_b = -1;
    std::int16_t graphic_a = 0;
    std::int16_t image_key = 0;
    bool fan = false;
    std::int16_t cls = 0;
};
// The request a gun record's entry makes: its words +0x22, +0x20, +0x2a and +0x30, and the FAN
// flag from its class row's weapon byte +3, not from the entry's weapon, which a FAN's spin
// direction rewrites to -3 [BYTES seg9:0x1b4a-0x1b62 seg9:0x1c18-0x1c27 seg10:0x9e89-0x9eb4]. A
// class outside the table reads the zero row (hazard_class_row), so no FAN.
HazardImageRequest hazard_image_request(const Pool8Entry& e, const HazardClassTable& classes);

// What the builder draws with: the program's Blitter and image table, the World's keys and class
// table, the ship-sheet renderer of ordinal 2 (player_sheet.h SheetRenderer), the renderer selector
// of S3 and DGROUP:0x9156 for S16.
struct HazardImageContext {
    Blitter& out;
    ImageSlotTable& images;
    HazardImageKeys& keys;
    HazardClassTable& classes;
    // player_sheet.h SheetRenderer: ordinal 2 on the game palette. Held by value, so a plain
    // function converts into it safely.
    std::function<bool(const SheetRequest&, SheetPixels&)> render;
    // [bp-0x3e]: 1 when INI `Quick` = 2, or `Quick` = 1 in state 1 with a frame counter above 0;
    // player_sheet.h weapon_sheet_sel computes the same test [BYTES seg10:0x1997-0x19c8].
    std::int16_t selector = 0;
    int size_level = 1;  // DGROUP:0x9156
};

// The cache test [BYTES seg10:0x18bf-0x1908]: the slot whose three keys equal the request's,
// whether or not its DC is live, scanning 0x17 ... 0x1b; -1 when none. `free_slot` is the last
// slot of the scan with DC 0, 0 for none (the first scan's [bp-0x10]).
int find_hazard_image(const HazardImageKeys& keys, const ImageSlotTable& images, const HazardImageRequest& r,
                      int& free_slot);

// seg10:0x18b0 [BYTES seg10:0x18b0-0x1dd7]: the slot of the request's picture.
//  - A hit returns the slot at once, nothing else written, also for a slot whose DC is 0 (freed
//    by seg10:0x522 or seg10:0xa856 with its keys kept): such a hazard then draws nothing.
//  - A miss with no free slot returns slot 1 (kSlotHazardNoFree) and logs once.
//  - A miss stores the keys in the last free slot s and builds: S1 B loaded (mode 3), S4 A's
//    headings rendered into slot 0x1c, S5 their mask, S6 A measured, S7-S10 the sheet made and
//    blacked, S12 B in every cell, S14 or S14' A pasted, S15 the scratch freed, S16
//    seg10:0x6308(s, 1, 1, 1) at `size_level`, S17 the class bytes +8 and +9 stored; returns s.
// No rand(), no sound, no Size word before S16.
std::int16_t build_hazard_image(HazardImageContext& c, const HazardImageRequest& r);

// ---- the cache's life

// seg10:0x1dd8() [BYTES seg10:0x1dd8-0x1eb5], called after every placement's hazard loop: every
// live slot 0x17 ... 0x1b whose key matches neither of the wave's two gun classes
// `wave_classes` (DGROUP:0x4ed4, 0x4ed6; class words +0x10, +0x0e and sext(byte +1)) is freed and
// its A and B keys become 0; its image key and its saved palette stay. A class outside the table
// matches no slot [DESIGN ADR 0016 decision 2]. No rand().
void evict_hazard_images(Blitter& out, ImageSlotTable& images, HazardImageKeys& keys,
                         const HazardClassTable& classes, const std::array<std::int16_t, 2>& wave_classes);

// seg10:0x22e's key loop [BYTES seg10:0x2ae-0x2c9]: the A and B keys of the five slots become
// 0xffff, the image keys stay. Its sixth pass writes slot 0x1c's key words DGROUP:0x38c2 and
// 0x38c4, which nothing reads: dropped [DESIGN ADR 0016 decision 3]. The caller runs it where
// the original calls seg10:0x22e: the game-over entry seg9:0xd6c, the state teardown seg10:0x1fe
// when the state being left is 1, and the exit.
void reset_hazard_keys(HazardImageKeys& keys);

// The rescale's pool-8 block [BYTES seg10:0x9e46-0x9e72]: after seg10:0x552(k, 1) has freed the
// five slots, all three key words of each become 0xffff.
void clear_hazard_keys(HazardImageKeys& keys);

}  // namespace is::world
