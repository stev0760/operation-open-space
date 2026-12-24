// Where a defender and a virus show outside the play area: their pictures and texts in the target
// display and the watch window (seg13:0x5c22 cases 2 and 9, seg3:0xf4's pool-2 and pool-9 texts).
// The defender's draw in the play area, both sites of the pool-2 mover seg8:0x8256, is
// world/defender_mover.h's (draw, draw_defender) (M5 s5 fixer, review L3: one port of the draw).
// M5 stage 5, track PICTURES.
//
// Portable, no Win32.
#pragma once

#include <cstdint>
#include <string>

#include "hud/target.h"
#include "world/effects.h"
#include "world/sprite.h"

namespace is::hud {

constexpr int kDefenderPool = 2;            // pool 2, the far pointer DGROUP:0x1e00 [BYTES seg8:0x8488 seg8:0x88bd]
constexpr int kDefenderSheetSlot = 0;       // DGROUP:0x39e8, image slot 0 [BYTES seg8:0x84fa seg8:0x892c]

// ---- where else a defender and a virus show: the target display and the watch window
//
// seg13:0x5c22's cases 2 and 9 (read whole for this track [BYTES seg13:0x5c22-0x5cda
// seg13:0x5cfd-0x5d02 seg13:0x5dcf-0x5ddc seg13:0x5f1e-0x5f46 seg13:0x6070-0x60f2];
// pictures-report.md "Readings no verifier has checked"). The head reads a = `extent` +0x20 sar 3,
// `size` +0x22, `gap` +0x24 and the source y +0x12, and the source x [bp-0x18] = +0x28·(gap +
// size) + gap (the ship pool with DGROUP:0x131c = 0 is the only object that takes `gap` alone)
// [BYTES seg13:0x5c40-0x5c90]; SetStretchBltMode(hdc, COLORONCOLOR), ROP SRCCOPY [BYTES
// seg13:0x5c93-0x5ca5]. Case 2: slot 0 (DGROUP:0x39e8), SelectObject(hdc, DGROUP:0x576c[E.state +
// DGROUP:0xb6a]) and the ROP MERGECOPY [BYTES seg13:0x5cb0-0x5cda]; case 9: slot 0x16 (DGROUP:0x3a14)
// [BYTES seg13:0x5cfd-0x5d02]. seg13:0x371c is 0 for both pools, and every `state` leads a pool
// other than 0 to the draw [BYTES seg13:0x5dcf-0x5ddc seg13:0x5f1e-0x5f46 seg13:0x6070-0x6074]:
//   off = (0x2b - a) / 2 (toward zero); a >>= scale; StretchBlt(hdc, (off + x) >> scale,
//   (off + y) >> scale, a, a, slot, src_x, src_y, size, size, rop) [BYTES seg13:0x6096-0x60e1]
// and for pool 2 the old brush back [BYTES seg13:0x60e6-0x60f2]. At Size 1 a defender (extent
// 104, size 14) shows its 14 x 14 cell at 13 x 13 from (x + 15, y + 15), a virus (extent 296,
// size 38) its 38 x 38 cell at 37 x 37 from (x + 3, y + 3). The glint and the unflagged-call
// skips of seg13:0x5a6a are plan_cell's (hud/target.h); neither pool is skipped there.
struct PoolPicture {
    bool picture = false;
    int slot = 0;  // 0 (DGROUP:0x39e8) or 0x16 (DGROUP:0x3a14)
    int dx = 0, dy = 0, dw = 0, dh = 0;
    int sx = 0, sy = 0, sw = 0, sh = 0;
    std::uint32_t rop = world::kSrcCopy;  // MERGECOPY for pool 2
    int brush = -1;  // pool 2: the DGROUP:0x576c index E.state + DGROUP:0xb6a (-1 outside 0 ... 19)
};
// The picture of pool `in.pool` 2 or 9 from plan_cell's inputs (x, y, scale, the record's
// extent, size, gap, src_y and its word +0x28 in `obj_frame`), with entry k's state (DGROUP:0x52fe +
// 0x24·rec) and DGROUP:0xb6a for pool 2. Another pool gives no picture.
PoolPicture plan_pool_picture(const CellInputs& in, int entry_state, int colour_offset);

// seg3:0xf4's texts for a pool-2 and a pool-9 target (read for this track [BYTES seg3:0x1b1-0x1c6
// seg3:0x2f0-0x393 seg3:0x3d7-0x3db seg3:0x40b-0x428]): DGROUP:0x960a and DGROUP:0x9628 are first
// emptied; then
// - pool 2: the buffer = seg3:0x1542(0, 2, rec, buf, 0), string 154 "Defender^N" less its code,
//   with string 2210 lstrcat'ed (ENG_LANG.DLL's block 139 holds no 2210, so LoadString gives the
//   empty string); DGROUP:0x960a = string 152 "Icon ^N" cut by 2 and seg6:0xf1a's decimal owner
//   record when the entry's owner pool DGROUP:0x5304 + 0x24·rec is 0, else the design name
//   DGROUP:0x9742 + 0xad·n of ship DGROUP:0x5306 + 0x24·rec [BYTES seg3:0x2f8-0x393];
// - pool 9: the buffer = seg3:0x1542(0, 9, rec, buf, 0), string 170 "Virus^N" less its code
//   [BYTES seg3:0x3d7-0x3db seg3:0x40b-0x41c];
// and DGROUP:0x8718 = the buffer [BYTES seg3:0x41f-0x428]. [ORACLE ships-0006] shows "Defender /
// SKY TALON" for the player's defender; [ORACLE hazards-0001] "Virus".
struct TargetLines {
    std::string target_title, target_name, target_affiliation;
};
// `name154`, `name152` and `s2210` are the loaded strings as they are; `owner_design` the owner
// ship's design name (used for an owner pool other than 0).
TargetLines defender_target_lines(const std::string& name154, const std::string& s2210, int owner_pool,
                                  int owner_rec, const std::string& name152, const std::string& owner_design);
TargetLines virus_target_lines(const std::string& name170);

}  // namespace is::hud
