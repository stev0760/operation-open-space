// The target display's picture of a pool-8 record (src/hud/target.h plan_hazard_picture,
// seg13:0x5c22 case 8; docs/re/hazards.md 3.10 "The gun mover's draw and the target display"):
// the slot from the entry word +0x1e, the source cell from the frame word, the destination from
// the unscaled extent at every Size, a destroyed record drawn too, and a block's stale slot. Worked
// from the listing seg13:0x5c30-0x60e1 and checked against hazards-0001's snow blower (the cell
// 1:1 at Size 1). M5 stage 6, track IMAGES.
#include "doctest.h"
#include "hud/target.h"

using namespace is::hud;

namespace {

// A pool-8 record as the target display reads it: extent +0x20, size +0x22, gap +0x24, src_y
// +0x12, frame +0x28 and the entry's slot word +0x1e.
CellInputs hazard(int extent, int size, int gap, int frame, int slot) {
    CellInputs in;
    in.pool = kHazardPool;
    in.rec = 10;
    in.x = 0;
    in.y = 0;
    in.flag = 1;  // the target display's repaint (seg13:0x58dc with flag 1)
    in.scale = 0;
    in.kind = target_kind_371c(kHazardPool, 10);
    in.obj.extent = extent;
    in.obj.size = size;
    in.obj.gap = gap;
    in.obj.src_y = gap;  // seg9:0x6624's +0x12 = +0x24
    in.obj_w28 = frame;
    in.hazard_slot = slot;
    return in;
}

}  // namespace

TEST_CASE("hud target: seg13:0x5c22 case 8, a gun hazard at Size 1 (hazards-0001's snow blower)") {
    // h2's snow blower records: size 34, gap 4, extent 272, slot 0x1b; the cell 1:1 at (4, 4) of
    // the 45-pixel cell, the source 38·frame + 4 [ORACLE hazards-0001].
    int glint = 0;
    const CellPlan p = plan_cell(hazard(272, 34, 4, 5, 0x1b), glint);
    CHECK(p.hazard);
    CHECK(p.picture);
    CHECK_FALSE(p.other_pool);
    CHECK(p.slot == 0x1b);
    CHECK(p.sx == 38 * 5 + 4);
    CHECK(p.sy == 4);
    CHECK(p.sw == 34);
    CHECK(p.sh == 34);
    CHECK(p.dx == 4);  // (43 - 34) / 2 toward zero
    CHECK(p.dy == 4);
    CHECK(p.dw == 34);
    CHECK(p.dh == 34);
    CHECK(p.rop == 0x00CC0020u);  // SRCCOPY [BYTES seg13:0x5c9d-0x5ca5]
    CHECK(p.clear);               // flag 1: the cell blacked first [BYTES seg13:0x5ab0-0x5ad3]
    // The turret: extent 208, a = 26, (43 - 26) / 2 = 8.
    const CellPlan t = plan_cell(hazard(208, 26, 4, 15, 0x1a), glint);
    CHECK(t.dx == 8);
    CHECK(t.dw == 26);
    CHECK(t.sx == 30 * 15 + 4);
}

TEST_CASE("hud target: seg13:0x5c22 case 8 at Size 0 and after a live rescale to Size 2") {
    int glint = 0;
    // Size 0 after a placement: the extent is the unscaled 272, the cell 17 with gap 2, so the
    // target display stretches the halved cell back to 34 [BYTES seg9:0x1c9b-0x1caa].
    const CellPlan z = plan_cell(hazard(272, 17, 2, 3, 0x1b), glint);
    CHECK(z.sx == 19 * 3 + 2);
    CHECK(z.sw == 17);
    CHECK(z.dw == 34);
    CHECK(z.dx == 4);
    // Size 2 after a live rescale that rebuilt the hazards: extent = 68 << 3, a = 68, the offset
    // (43 - 68) / 2 = -12 toward zero, the picture 12 pixels past each side of the cell
    // [BYTES seg10:0x9efd-0x9f0c seg13:0x6096-0x60a1].
    const CellPlan s = plan_cell(hazard(544, 68, 8, 2, 0x1b), glint);
    CHECK(s.dw == 68);
    CHECK(s.dx == -12);
    CHECK(s.dy == -12);
    CHECK(s.sx == 76 * 2 + 8);
    // A scale shift (the column's VScale path of seg13:0x5a6a) halves the destination, sar.
    CellInputs h = hazard(272, 34, 4, 0, 0x1b);
    h.scale = 1;
    h.x = 7;
    const CellPlan v = plan_cell(h, glint);
    CHECK(v.dx == (4 + 7) >> 1);
    CHECK(v.dw == 17);
}

TEST_CASE("hud target: seg13:0x5c22 case 8 draws a destroyed record and a block's stale slot") {
    int glint = 0;
    // `state` 1: both branches of seg13:0x5f2c reach the StretchBlt for a pool other than 0.
    CellInputs dead = hazard(272, 34, 4, 9, 0x1a);
    dead.obj.state = 1;
    const CellPlan d = plan_cell(dead, glint);
    CHECK(d.picture);
    CHECK(d.slot == 0x1a);
    CHECK_FALSE(d.glint);
    // An unflagged call (the icon column's path) skips nothing for pool 8 either.
    dead.flag = 0;
    CHECK(plan_cell(dead, glint).picture);
    // A hazard block (kind 1): its slot word was never written, so it names the slot 0 of a new
    // process (the DEF sheet) or what an earlier wave's gun record left at the index [DESIGN ADR
    // 0016 decisions 3 and 2]; the block's own size 34 and gap 6 cut the source.
    const CellPlan b = plan_cell(hazard(272, 34, 6, 0, 0), glint);
    CHECK(b.slot == 0);
    CHECK(b.sx == 6);
    CHECK(b.sy == 6);
}

TEST_CASE("hud target: plan_hazard_picture fills only the picture of a plan") {
    CellPlan c;
    c.clear = true;
    c.clear_x = 3;
    plan_hazard_picture(hazard(256, 32, 4, 1, 0x19), c);
    CHECK(c.clear);
    CHECK(c.clear_x == 3);
    CHECK(c.hazard);
    CHECK(c.slot == 0x19);
    CHECK(c.sx == 36 + 4);  // the FAN's 32-pixel cells
    CHECK(c.dw == 32);
    CHECK(c.dx == 5);
}
