// The target display's and the watch window's defender and virus (seg13:0x5c22 cases 2 and 9,
// seg3:0xf4): see defender_draw.h. M5 stage 5, track PICTURES.
#include "hud/defender_draw.h"

#include "world/world.h"

namespace is::hud {

namespace {

std::int16_t lo16(int v) { return static_cast<std::int16_t>(v); }

}  // namespace

PoolPicture plan_pool_picture(const CellInputs& in, int entry_state, int b6a) {
    PoolPicture c;
    if (in.pool != kDefenderPool && in.pool != 9) return c;
    const int s = in.scale;
    std::int16_t a = lo16(lo16(in.obj.extent) >> 3);  // sar ax, 3 [BYTES seg13:0x5c40-0x5c47]
    const std::int16_t size = lo16(in.obj.size), gap = lo16(in.obj.gap);  // [BYTES seg13:0x5c4a-0x5c55]
    // [bp-0x18]: +0x28·(gap + size) + gap, 16-bit `imul` [BYTES seg13:0x5c73-0x5c90]
    c.sx = lo16(lo16(lo16(in.obj_w28) * lo16(gap + size)) + gap);
    c.sy = lo16(in.obj.src_y);  // [BYTES seg13:0x5c58]
    if (in.pool == kDefenderPool) {
        c.slot = kDefenderSheetSlot;  // [bp-4] = 0 [BYTES seg13:0x5cb0]
        const std::int16_t n = lo16(entry_state + b6a);  // [BYTES seg13:0x5cbc-0x5cc6]
        c.brush = n >= 0 && n < world::kEffectBrushes ? n : -1;
        if (c.brush < 0) {
            // An index outside the 20 words of DGROUP:0x576c reads a word next to the table as a
            // brush, which SelectObject refuses; the port selects none and logs once
            // [DESIGN ADR 0016 decision 2].
            static bool once = false;
            world::guard_todo(once, "the target picture's defender brush index outside the 20 of DGROUP:0x576c",
                              "seg13:0x5cc6");
        }
        c.rop = world::kMergeCopy;  // dword [bp-0x12] = 0x00C000CA [BYTES seg13:0x5cd2]
    } else {
        c.slot = 0x16;  // [BYTES seg13:0x5cfd]
        c.rop = world::kSrcCopy;
    }
    // seg13:0x6096-0x60e1
    const std::int16_t off = lo16(lo16(0x2b - a) / 2);
    a = lo16(a >> s);
    c.dx = lo16(off + in.x) >> s;
    c.dy = lo16(off + in.y) >> s;
    c.dw = c.dh = a;
    c.sw = c.sh = size;
    c.picture = true;
    return c;
}

namespace {

// seg3:0x1542's cut of the 2-character code ("^N") at the end of a name string [BYTES
// seg3:0x1640-0x1659].
std::string cut_code(const std::string& s) { return s.size() >= 2 ? s.substr(0, s.size() - 2) : std::string(); }

}  // namespace

TargetLines defender_target_lines(const std::string& name154, const std::string& s2210, int owner_pool,
                                  int owner_rec, const std::string& name152, const std::string& owner_design) {
    TargetLines t;  // DGROUP:0x960a and DGROUP:0x9628 emptied [BYTES seg3:0x1b1-0x1c6]
    t.t8718 = cut_code(name154) + s2210;  // [BYTES seg3:0x2f8-0x329 seg3:0x41f-0x428]
    if (lo16(owner_pool) == 0) {
        // LoadString(152) into DGROUP:0x960a, its last two bytes cut, seg6:0xf1a(owner rec)
        // appended [BYTES seg3:0x339-0x372 seg3:0x2ac-0x2b1]
        t.t960a = cut_code(name152) + std::to_string(lo16(owner_rec));
    } else {
        t.t960a = owner_design;  // lstrcpy(DGROUP:0x960a, DGROUP:0x9742 + 0xad·n) [BYTES seg3:0x375-0x38e]
    }
    return t;
}

TargetLines virus_target_lines(const std::string& name170) {
    TargetLines t;
    t.t8718 = cut_code(name170);  // [BYTES seg3:0x3d7-0x3db seg3:0x40b-0x428]
    return t;
}

}  // namespace is::hud
