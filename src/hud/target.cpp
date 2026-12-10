#include "hud/target.h"

#include "hud/defender_draw.h"
#include "world/records.h"

namespace is::hud {

namespace {

int w16(int v) { return static_cast<std::int16_t>(static_cast<std::uint16_t>(v)); }
// cwd; sub ax, dx; sar ax, 1: a signed halving toward zero.
int half(int v) { return w16(v) / 2; }
int abs16(int v) { return w16(v) < 0 ? w16(-w16(v)) : w16(v); }  // seg9:0x88ba

// The picture's cell in the target display: 43 pixels square, the picture centred in it
// (43 - a)/2 [BYTES seg13:0x6096-0x60ba].
constexpr std::int16_t kTargetCellSide = 0x2b;

// ch = the pool byte, cl = 0; al = the record byte, cbw; or ax, cx [BYTES seg13:0x236d-0x2377
// seg13:0x23f9-0x2400].
std::int16_t pack(int pool, int rec) {
    const std::uint16_t lo = static_cast<std::uint16_t>(static_cast<std::int16_t>(static_cast<std::int8_t>(rec & 0xff)));
    return static_cast<std::int16_t>(static_cast<std::uint16_t>((pool & 0xff) << 8) | lo);
}

}  // namespace

std::string icon_label(const std::string& string152, int rec) {
    std::string s = string152;
    // seg3:0x1640-0x1659: the last character is the gender mark (^M, ^F, ^N); the routine cuts
    // the last 2 characters and appends seg6:0xf1a([bp+0xa]).
    s.erase(s.size() >= 2 ? s.size() - 2 : 0);
    return s + std::to_string(w16(rec));
}

std::string fragment_label(const std::string& string892) {
    std::string s = string892;
    // The gender code "^N" off, as the analysis reads seg3:0x1542's tail from seg3:0x196d (mode 0) [OPEN]
    s.erase(s.size() >= 2 ? s.size() - 2 : 0);
    return s;
}

std::string gate_label(const std::string& string585) {
    return fragment_label(string585);  // the same cut of the code "^N" [BYTES seg3:0x164c]
}

FragmentTexts fragment_target_texts(const std::string& icon_name, const std::string& string892) {
    return FragmentTexts{icon_name, fragment_label(string892)};  // [BYTES seg3:0x2de seg3:0x428]
}

int icon_suffix_id(int b53) {
    if (b53 == 2) return 0x8a0;  // seg3:0x27f: 2208
    if (b53 == 0) return 0x8a1;  // seg3:0x28d: 2209
    return 0;
}

std::int16_t next_target(const NextTargetInputs& in, const NextTargetHost& h) {
    const int heading = w16(in.heading);
    const Point me = h.point(in.ship_pool, in.player);
    // seg13:0x224a-0x2320: the candidates in the heading's cone. The original keeps them in two
    // 20-word stack arrays ([bp-0x54], [bp-0x7c]) without a bound; the port keeps them all
    // [DESIGN].
    std::vector<std::pair<int, int>> cand;
    for (const auto& e : in.visible) {
        const int p = e.first, r = e.second;
        // seg13:0x229e-0x22a8: the entry's POOL byte compared with DGROUP:0x9324 and then with
        // DGROUP:0x9646, so only a pool equal to both is skipped [BYTES seg13:0x229e seg13:0x22a4].
        if (p == in.ship_pool && p == in.player) continue;
        const Point t = h.point(p, r);
        const int dx = w16(t.x - me.x), dy = w16(t.y - me.y);  // seg13:0x22dc, seg13:0x22e7
        const int a = w16(h.direction16(dy, dx));               // seg13:0x22f4
        bool in_cone;
        if (heading >= 0xe)  // seg13:0x22fc -> 0x225d: h - a < 3, else a = 0
            in_cone = w16(heading - a) < 3 || a == 0;
        else if (heading <= 2)  // seg13:0x2304 -> 0x224f: a - h < 3, else a = 15
            in_cone = w16(a - heading) < 3 || a == 0xf;
        else  // seg13:0x230c-0x231c: abs(h - a) < 3
            in_cone = abs16(heading - a) < 3;
        if (in_cone) cand.emplace_back(p, r);
    }
    int best = 0x4e20, bp = -1, br = 0;  // [bp-0xe], [bp-0xa], [bp-0xc]
    if (!cand.empty()) {
        // seg13:0x232b-0x2379: the last contact within 5000 ms (unsigned) when it is a candidate.
        if (in.now - in.contact_time < 0x1388u) {
            for (const auto& c : cand)
                if (c.first == w16(in.contact_pool) && c.second == w16(in.contact_rec) &&
                    h.accept(in.contact_pool, in.contact_rec))
                    return pack(in.contact_pool, in.contact_rec);
        }
        // seg13:0x237c-0x23f1: the nearest accepted candidate.
        for (const auto& c : cand) {
            if (!h.accept(c.first, c.second)) continue;
            const int d = w16(h.distance(c.first, c.second));
            if (d < best) {
                best = d;
                bp = c.first;
                br = c.second;
            }
        }
        if (bp > -1) return pack(bp, br);  // seg13:0x23f3-0x23f7: jle
    }
    // seg13:0x2403-0x2499: the nearest accepted object of pools 0 ... DGROUP:0x9324, not the
    // player.
    for (int p = 0; p <= in.ship_pool; ++p)
        for (int r = 0; r < h.in_use(p); ++r) {
            if (p == in.ship_pool && r == in.player) continue;  // seg13:0x241c-0x2429
            if (!h.accept(p, r)) continue;
            const int d = w16(h.distance(p, r));
            if (d < best) {
                best = d;
                bp = p;
                br = r;
            }
        }
    if (bp == -1) return -1;  // the uninitialised low byte [DESIGN]
    return pack(bp, br);
}

int target_kind_371c(int pool, int rec) {
    if (pool != 0xc) return 0;      // [BYTES seg13:0x3729-0x3731]
    return (rec & 1) != 0 ? 2 : 1;  // test byte [bp+8], 1 [BYTES seg13:0x3733-0x373e]
}

bool target_valid(const TargetValidity& v, int pool, int rec) {
    const std::int16_t p = w16(pool), r = w16(rec);
    if (p < 0 || r < 0 || p > w16(v.ship_pool)) return false;  // [BYTES seg3:0xe-0x20]
    if (!(w16(v.allocated(p)) > r)) return false;              // jle [BYTES seg3:0x2f-0x33]
    // Pool 14 (the constant) and not the player: 1 for `state` 0, and for another state when
    // ship byte +0x147 != 0; else on to the general tests [BYTES seg3:0x35-0x67].
    if (p == 0xe && r != w16(v.player)) {
        if (v.state(p, r) == 0) return true;
        if ((v.ship_147(r) & 0xff) != 0) return true;
    }
    if (v.state(p, r) != 0) return false;                       // [BYTES seg3:0x78-0x7d]
    if (p == 0 || p == 7 || p == 1) return true;                // [BYTES seg3:0x7f-0x8f]
    if (p == 2) {                                               // [BYTES seg3:0x91-0xb0]
        if (w16(v.def_00(r)) == 0xf) return true;
        if (w16(v.def_pool(r)) == 0xe && w16(v.def_rec(r)) == w16(v.player)) return true;
    }
    if (p == 9 || p == 0xb) return true;                        // [BYTES seg3:0xb2-0xbc]
    if (p == 8 && v.targetable_hazard(r)) return true;             // [BYTES seg3:0xbe-0xd4]
    return target_kind_371c(p, r) == 2;                         // [BYTES seg3:0xd6-0xe9]
}

void plan_hazard_picture(const CellInputs& in, CellPlan& c) {
    const int s = in.scale;
    const std::int16_t size = static_cast<std::int16_t>(in.obj.size);
    const std::int16_t gap = static_cast<std::int16_t>(in.obj.gap);
    // a = +0x20 sar 3 [BYTES seg13:0x5c40-0x5c47]
    const std::int16_t a = world::sar16(static_cast<std::int16_t>(in.obj.extent), 3);
    c.hazard = true;
    c.slot = in.hazard_slot;  // word DGROUP:0x3d6e + 0x34·rec [BYTES seg13:0x5d4e-0x5d56]
    // [bp-0x18] = +0x28·(gap + size) + gap, 16-bit `imul` [BYTES seg13:0x5c73-0x5c90]
    c.sx = world::add16(world::mul16(static_cast<std::int16_t>(in.obj_w28), world::add16(gap, size)), gap);
    c.sy = in.obj.src_y;  // +0x12 [BYTES seg13:0x5c58]
    c.sw = c.sh = size;
    // seg13:0x6096-0x60ba: (43 - a)/2 toward zero; a, x + off and y + off sar s
    const std::int16_t off = world::idiv16(world::sub16(kTargetCellSide, a), 2);
    c.dx = world::sar16(world::add16(off, static_cast<std::int16_t>(in.x)), s);
    c.dy = world::sar16(world::add16(off, static_cast<std::int16_t>(in.y)), s);
    c.dw = c.dh = world::sar16(a, s);
    c.picture = true;
}

CellPlan plan_cell(const CellInputs& in, int& glint_counter) {
    CellPlan c;
    const int s = in.scale;
    // seg13:0x5a78-0x5aab: the glint counter, reset by a flag, else 0, 1, 2, 0, ...
    if (in.flag != 0) {
        glint_counter = 0;
    } else {
        glint_counter = w16(glint_counter + 1);
        if (glint_counter > 2) glint_counter = 0;
    }
    c.glint = glint_counter == 0;
    if (in.flag == 1) {  // seg13:0x5ab0-0x5ad3
        c.clear = true;
        c.clear_x = w16(in.x) >> s;
        c.clear_y = w16(in.y) >> s;
        c.clear_size = 0x2d >> s;
    }
    // seg13:0x5ad8-0x5b14: no glint for a dead object, pool 2, a flagged call, Detail < 2, or the
    // ship pool while DGROUP:0x131c = 0.
    if (in.obj.state != 0 || in.pool == 2 || in.flag != 0 || in.detail < 2) c.glint = false;
    if (in.pool == in.ship_pool && in.dg_131c == 0) c.glint = false;
    // seg13:0x5b35-0x5bdd: an unflagged call skips some objects.
    bool draw = true;
    if (in.flag == 0) {
        if (in.pool == 7 && in.obj.state != 0) draw = false;
        if (in.pool == 1) draw = false;
        if (in.kind != 0) draw = false;
        if (in.pool == 0 && in.icon.w00 == 0 && in.obj.b51 == 0) draw = false;
        if ((in.pool == 0 || in.pool == 0xb) && in.obj.state != 0 && in.obj.b51 == 0) draw = false;
        if (in.pool == in.ship_pool) draw = false;
    }
    if (!draw) return c;
    // seg13:0x5c22.
    if (in.kind != 0) {  // seg13:0x5dcf-0x5ddc, then seg13:0x5de0-0x5e8f
        c.special = true;
        c.dx = w16(in.x + 1) >> s;  // [BYTES seg13:0x5de5-0x5dee]
        c.dy = w16(in.y + 1) >> s;  // [BYTES seg13:0x5df1-0x5df7]
        c.dw = c.dh = CellPlan::kGateSide >> s;  // [BYTES seg13:0x5e44-0x5e4a]
        c.sx = c.sy = 0;
        c.sw = c.sh = CellPlan::kGateSide;  // [BYTES seg13:0x5e52-0x5e5c]
        return c;
    }
    int a = in.obj.extent >> 3;                   // seg13:0x5c40-0x5c47: sar 3
    const int size = in.obj.size, gap = in.obj.gap;
    if (in.pool == 7) {
        // seg13:0x5dac case 7 [BYTES seg13:0x5d05-0x5d4b]: slot 5, the logo strip (shell.md "Image
        // slots"); a dead record (+0x18 != 0) shows the cell at 6·gap + 5·size, y gap, a live one
        // the source x of record 0's +0x10 with its own +0x12; the extent is halved (idiv 2).
        // Then seg13:0x5dcf (seg13:0x371c = 0 here, tested above) and seg13:0x5f1e-0x5f46 /
        // seg13:0x6070-0x6074 lead every pool-7 call to the draw at seg13:0x6096 (M4 s1 SCREENS).
        c.slot = 5;
        if (in.obj.state != 0) {
            c.sx = w16(w16(gap * 6) + w16(size * 5));
            c.sy = gap;
        } else {
            c.sx = in.pool7_w10;
            c.sy = in.obj.src_y;
        }
        a = a / 2;
        c.sw = c.sh = size;
        const int off = half(kTargetCellSide - a);  // seg13:0x6096-0x60e1
        a = a >> s;
        c.dx = w16(off + in.x) >> s;
        c.dy = w16(off + in.y) >> s;
        c.dw = c.dh = a;
        c.picture = true;
        return c;
    }
    if (in.pool == in.ship_pool) {
        // Case 14 of seg13:0x5dac [BYTES seg13:0x5cdd-0x5cfa]: slot +0x50 + 0x28, the cloak flag
        // [bp-0x14]. The source x [bp-0x18] is the gap for the ship pool while DGROUP:0x131c = 0,
        // else +0x28·(gap + size) + gap [BYTES seg13:0x5c5f-0x5c90]; y is +0x12 [BYTES
        // seg13:0x5c58]. seg13:0x371c(14, rec) = 0 and seg13:0x5f1e-0x6092 lead every state to the
        // draw at seg13:0x6096 for a pool other than 0.
        c.ship = true;
        c.cloak = in.cloaked != 0;
        c.slot = w16(in.ship_slot + 0x28);
        c.sx = in.dg_131c == 0 ? gap : w16(w16(in.obj_w28 * w16(gap + size)) + gap);
        c.sy = in.obj.src_y;
        c.sw = c.sh = size;
        const int off = half(kTargetCellSide - a);  // seg13:0x6096-0x60e1
        a = a >> s;
        c.dx = w16(off + in.x) >> s;
        c.dy = w16(off + in.y) >> s;
        c.dw = c.dh = a;
        c.picture = true;
        return c;
    }
    if (in.pool == 2 || in.pool == 9) {  // seg13:0x5c22 cases 2 and 9 (hud/defender_draw.h) (M5 s5)
        const PoolPicture q = plan_pool_picture(in, in.def_state, in.b6a);
        c.picture = c.pool_picture = q.picture;
        c.slot = q.slot;
        c.dx = q.dx, c.dy = q.dy, c.dw = q.dw, c.dh = q.dh;
        c.sx = q.sx, c.sy = q.sy, c.sw = q.sw, c.sh = q.sh;
        c.rop = q.rop;
        c.brush = q.brush;
        return c;
    }
    if (in.pool == kHazardPool) {  // seg13:0x5c22 case 8 (M5 s6 IMAGES)
        plan_hazard_picture(in, c);
        return c;
    }
    if (in.pool != 0) {
        c.other_pool = true;
        return c;
    }
    if (in.obj.state != 0) {                      // seg13:0x5f1e-0x5f46
        if (in.icon.w19 != 0) {
            // seg13:0x5f49-0x6057: [bp-0xa] = 0, the four quarters 22 apart.
            c.sub_cells = true;
            c.frag_sx = in.frag_gap;
            c.frag_size = in.frag_size;
            static const int kDx[4] = {0, 0x16, 0, 0x16}, kDy[4] = {0, 0, 0x16, 0x16};
            for (int i = 0; i < 4; ++i) {
                CellPlan::SubCell& q = c.subs[i];
                q.x = w16(w16(kDx[i] + in.x)) >> s;  // sar ax, cl [BYTES seg13:0x5f71-0x5f8a]
                q.y = w16(w16(kDy[i] + in.y)) >> s;
                q.side = 0x14 >> s;
                const CellInputs::Fragment& f = in.frags[i];
                q.frag = f.index;
                // pool-1 record k's +0x18 = 0 and DGROUP:0x6038 + 2k = rec [BYTES seg13:0x5fa3-0x5fb7]
                q.draw = f.state == 0 && w16(f.parent) == w16(in.rec);
            }
            return c;
        }
        if (in.obj.b51 == 0) return c;            // seg13:0x6070-0x6092
    }
    // seg13:0x5d5b-0x5d9b: slot 13 at (gap + size)·rec + gap, or slot rec + 14 at
    // (w02 / 2 - 1)·(gap + size) + gap.
    if (in.icon.w02 == 0) {
        c.slot = 0xd;
        c.sx = w16(w16((gap + size) * in.rec) + gap);
    } else {
        c.slot = w16(in.rec + 0xe);
        c.sx = w16(w16((half(in.icon.w02) - 1) * (gap + size)) + gap);
    }
    c.sy = in.obj.src_y;  // seg13:0x5c58
    c.sw = c.sh = size;
    // seg13:0x6096-0x60e1: centred in a 43-pixel cell, all shifted right by the scale.
    const int off = half(kTargetCellSide - a);
    a = a >> s;
    c.dx = w16(off + in.x) >> s;
    c.dy = w16(off + in.y) >> s;
    c.dw = c.dh = a;
    c.picture = true;
    return c;
}

}  // namespace is::hud
