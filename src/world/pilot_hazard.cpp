// The computer pilot's hazard step seg4:0x4fc8 with the obstacle search seg13:0x1076
// (pilot_think.h). Portable.
#include "world/pilot_think.h"

#include "base/arith16.h"
#include "world/hazard_blocks.h"
#include "world/pilot_guards.h"
#include "world/pilot_think_internal.h"
#include "world/world.h"

namespace is::world {

// The pool-8 side table word DGROUP:0x3d50 + 0x34·rec + off; past the table 0 [DESIGN ADR 0016].
std::int16_t pool8_word(PilotCtx& c, int rec, int off) {
    if (rec >= 0 && rec < kPool8Max) return c.w.pool8[static_cast<std::size_t>(rec)].w[static_cast<std::size_t>(off / 2)];
    guard_todo(pilot_log_once.obj, "a pool-8 side-table index past the table", "DGROUP:0x3d50");
    return 0;
}

// --- seg13:0x1076, the obstacle ahead --------------------------------------------------------------
std::int16_t obstacle_ahead(PilotCtx& c, int pool, int rec) {
    std::int16_t gp = 0, gr = 0, ga = 0;  // [bp-0x2a], -0x2c, -0x2e
    if (pool == c.g.ship_pool) {  // [BYTES seg13:0x108b-0x10b2]
        const Pilot P = c.p(rec);
        gp = P.goal_pool();
        gr = P.goal_rec();
        ga = P.goal_act();
    } else if (pool == 6) {  // [BYTES seg13:0x10b4-0x10d0]
        const MissileSlot& M = c.pools.missile(rec);
        gp = M.target_pool;
        gr = M.target_rec;
        ga = 2;
    }
    const ObjectRecord& own = c.obj(pool, rec);
    std::int16_t best = 20000, bp_ = -1, br = 0;  // [bp-0x20], [bp-0x1c], [bp-0x1e]
    const int nvis = c.host.visible_count();
    for (int k = 0; k < c.g.gates + nvis; ++k) {  // [BYTES seg13:0x12cb-0x12f4]
        std::int16_t cp = 12, cr = 0;
        if (k < nvis) {
            std::int8_t vp = 0, vr = 0;
            c.host.visible_entry(k, vp, vr);
            cp = vp;
            cr = vr;
        } else {
            cr = add16(shl16(static_cast<std::int16_t>(k - nvis), 1), 1);
        }
        bool use = true;  // [bp-0x4c] [BYTES seg13:0x110e-0x1157]
        if (cp == pool && cr == rec) use = false;
        if (cp == 2 || cp == 9 || cp == 4) use = false;
        if (ga == 2 && cp == gp && cr == gr) use = false;
        if (ga == 2 && cp == 0) use = false;
        if (!use) continue;
        const ObjectRecord& O = c.obj(cp, cr);
        std::int16_t dx = 0, dy = 0;
        const std::int16_t d = cells_between(own, O.x, O.y, dx, dy);  // [BYTES seg13:0x1164-0x11a5]
        if (d >= 300 || d <= 0) continue;
        const std::int32_t dvx = sext(sub16(own.vx, O.vx)), dvy = sext(sub16(own.vy, O.vy));
        (void)magnitude(dvx, dvy);  // seg8:0x35d0, its result [bp-0x64] has no reader [BYTES seg13:0x11ee-0x1200]
        // The closing speed toward O: (dvy·dy + dvx·dx) / d, 32-bit [BYTES seg13:0x1203-0x1252]
        const std::int32_t s = div32(add32(mul32(dvy, sext(dy)), mul32(dvx, sext(dx))), sext(d));
        if (s <= 0) continue;
        const std::int16_t t = sub16(d, lo16(div32(mul32(s, 3), 2)));  // [BYTES seg13:0x1261-0x127e]
        if (t >= best) continue;
        if (!(t < 60)) {
            if (!(cp == 8 && cr < 2 * c.g.gates && t < 120)) continue;
        }
        if (c.g.wave_kind == kRaceWave && c.w.race.phase == kRaceRuns && cp == 8) continue;  // [BYTES seg13:0x12a5-0x12b7]
        best = t;
        bp_ = cp;
        br = cr;
    }
    if (bp_ == -1) return -1;  // 0xffff [BYTES seg13:0x12f7-0x130a]
    // `mov al, [bp-0x1e]; cbw; mov ch, [bp-0x1c]; sub cl, cl; or ax, cx` [BYTES seg13:0x12fd-0x1306]
    const std::uint16_t lo = static_cast<std::uint16_t>(static_cast<std::int16_t>(static_cast<std::int8_t>(br & 0xff)));
    return to_i16(lo | static_cast<std::uint16_t>((bp_ & 0xff) << 8));
}

// --- seg4:0x4fc8, the hazard step ------------------------------------------------------------------
namespace {
// +0x3a = 4 when the cross product of the relative position and the relative velocity is
// positive, else 3 [BYTES seg4:0x50aa-0x5186 seg4:0x5212-0x5312].
std::int16_t veer(const ObjectRecord& O, const ObjectRecord& own) {
    const std::int32_t dxr = sext(sub16(O.x, own.x)), dyr = sext(sub16(O.y, own.y));
    const std::int32_t dvx = sext(sub16(O.vx, own.vx)), dvy = sext(sub16(O.vy, own.vy));
    const std::int32_t cross = sub32(mul32(dxr, dvy), mul32(dyr, dvx));
    return cross > 0 ? std::int16_t{4} : std::int16_t{3};
}
}  // namespace

void hazard_step(PilotCtx& c, int i) {
    Pilot P = c.p(i);
    const ObjectRecord& own = c.obj(kPoolShips, i);
    bool copy_goal = own.on_screen == 0;  // [BYTES seg4:0x4fef-0x4ff4]
    if (!copy_goal) {
        const std::int16_t h = obstacle_ahead(c, 14, i);  // seg13:0x1076(14, i) [BYTES seg4:0x4ff8-0x5003]
        if (h != -1) {  // [BYTES seg4:0x5014-0x5186]
            const std::int16_t hp = static_cast<std::int16_t>((static_cast<std::uint16_t>(h) >> 8) & 0xff);
            const std::int16_t hr = static_cast<std::int16_t>(h & 0xff);
            P.est_pool(hp);
            P.est_rec(hr);
            P.est_act(3);
            if (hp == 8 && pool8_word(c, hr, HazardEntryLayout::kWeapon) == -3) {
                P.est_app(5);
            } else if (P.goal_pool() == 12 && P.goal_act() == 2 && hp == 8 && hr < 2 * c.g.gates) {
                P.est_app((hr & 1) == 0 ? 4 : 3);  // the posts of the gate it leaves by
            } else {
                P.est_app(veer(c.obj(hp, hr), own));
            }
        } else {
            // the nearest virus [BYTES seg4:0x5189-0x5318]
            std::int16_t best = 350, kv = 0;  // [bp-0xc], [bp-0xe]
            for (int k = 0; k < c.pools.in_use(9); ++k) {
                const ObjectRecord& V = c.obj(9, k);
                if (V.state != 0 || V.on_screen == 0) continue;
                if (P.goal_pool() == 9 && P.goal_rec() == k) continue;
                const std::int16_t d = cells_from(own, V);
                if (d < best) {
                    best = d;
                    kv = static_cast<std::int16_t>(k);
                }
            }
            if (best < 250) {
                P.est_pool(9);
                P.est_rec(kv);
                P.est_act(3);
                P.est_app(veer(c.obj(9, kv), own));
                best = 20000;
            } else {
                best = 18888;  // 0x49c8 [BYTES seg4:0x531f]
            }
            // the nearest missile [BYTES seg4:0x5324-0x539c]
            std::int16_t km = kv;
            for (int k = 0; k < c.pools.in_use(6); ++k) {
                if (c.obj(6, k).state != 0) continue;
                const MissileSlot& M = c.pools.missile(k);
                if (M.launcher_pool == 14 && M.launcher_rec == i) continue;
                if (M.weapon == 0x1b) continue;
                const std::int16_t d = cells_from(own, c.obj(6, k));
                if (d < best) {
                    best = d;
                    km = static_cast<std::int16_t>(k);
                }
            }
            if (best < 160) {  // fire the first slot whose weapon has W+0x46 [BYTES seg4:0x539e-0x5408]
                ShipRecord& S = c.s(i);
                for (int k = 1; k <= static_cast<std::int8_t>(S.slots); ++k) {
                    const std::int8_t w = ship_sb(S, pw::kWeapon0 + k);
                    if (c.host.weapon_word(w, ww::kAggression) == 0) continue;
                    bool fire = true;
                    if ((w & 0xff) == 2) {
                        // the hook only while idle, and the launch-kind test on the missile entry
                        // indexed by the slot number k (the original's index) [BYTES seg4:0x53d9-0x53fd]
                        if (own.held_pool != -1) fire = false;
                        const std::int16_t lk = c.host.weapon_word(c.pools.missile(k).weapon, ww::kKind);
                        if (fire && lk != 1 && lk != 5) fire = false;
                    }
                    if (fire) c.host.weapon_use(k, i, 0);  // seg4:0x584c(k, i, 0)
                    break;
                }
            }
            if (best < 400) {  // the dodge [BYTES seg4:0x540b-0x5439]
                if (add16(mul16(15, static_cast<std::int16_t>(P.cls())), 0x28) > c.s(i).engine_health) {
                    P.est_pool(6);
                    P.est_rec(km);
                    P.est_act(3);
                    P.est_app(5);
                }
            } else if (best == 18888) {
                copy_goal = true;
            }
        }
    }
    if (copy_goal) P.copy_goal_to_estimate();  // [BYTES seg4:0x5443-0x5464]
    // Off screen, through the gate of a gate goal [BYTES seg4:0x5468-0x5505]
    if (gate_kind(P.goal_pool(), P.goal_rec()) == 0 || own.on_screen != 0) return;
    const Rect16 box = rect16(own.x - 0x320, own.y - 0x320, own.x + own.size + 0x320, own.y + own.size + 0x320);
    const int g = idiv16(P.goal_rec(), 2);
    if (g < 0 || g >= kMaxGates) {
        guard_todo(pilot_log_once.obj, "a gate index outside the gate table", "seg4:0x54d3");
        return;
    }
    if (!intersect(c.w.gate[static_cast<std::size_t>(g)].beam, box)) return;
    if (!(static_cast<std::uint32_t>(P.entry_time() + 3000u) < c.g.now)) return;
    c.host.through_gate(14, i);  // seg12:0x2288(14, i)
}

}  // namespace is::world
