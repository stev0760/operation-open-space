// What a computer pilot goes for (pilot_think.h): the greed level seg4:0x84de, the goal choice
// seg4:0x2f98, the answer to a call for help seg13:0x78b8, the call to help seg4:0x485c, and the
// player's activity estimate seg4:0x59bc with its scorer seg4:0x8626. Portable.
// The goal choice seg4:0x2f98 and the greed level seg4:0x84de are this track's readings of the
// listing (work/world/m5s3/think-report.md, "Readings no verifier has checked").
#include "world/pilot_think.h"

#include <algorithm>
#include <array>

#include "base/arith16.h"
#include "world/defenders.h"
#include "world/design_words.h"
#include "world/effects.h"
#include "world/hazard_blocks.h"
#include "world/pilot_guards.h"
#include "world/pilot_orders.h"
#include "world/pilot_think_internal.h"
#include "world/pilot_tick.h"
#include "world/world.h"

namespace is::world {

namespace {

// DGROUP:0x9316 as this file's loops read it.
int last_ship(PilotCtx& c) { return last_ship_bound(c.g.last_ship, pilot_log_once.last, "seg4:0x367b"); }

// The nearest-gate loop of seg4:0x429f and seg4:0x4648: for k = 0, 2, ... < 2·DGROUP:0x9318,
// d = seg8:0x285a(own, pool-12 record k) widened by `cwd`; each record nearer than the best so
// far becomes the estimate (12, k) with message 0xb7 [BYTES seg4:0x42a7-0x433c seg4:0x4678-0x4702].
void head_for_nearest_gate(PilotCtx& c, int i, std::int32_t best, bool return_defenders) {
    Pilot P = c.p(i);
    for (int k = 0; k < 2 * c.g.gates; k += 2) {
        const std::int32_t d = sext(cells_from(c.obj(kPoolShips, i), c.obj(kPoolGateCentres, k)));
        if (!(d < best)) continue;
        if (return_defenders) c.host.defenders_return(i);  // [BYTES seg4:0x42fd]
        best = d;
        c.host.message(c.g.player, kPoolShips, i, 0xb7);  // "I'm Heading For The Exit" [BYTES seg4:0x430b-0x4317]
        P.est_pool(12);
        P.est_rec(static_cast<std::int16_t>(k));
        P.est_act(2);
        P.est_app(2);
    }
}

}  // namespace

// --- seg4:0x84de, the greed level -------------------------------------------------------------
void greed_level(PilotCtx& c) {
    std::int16_t v = add16(mul16(c.w.score_level, 7), 0x2d);  // [BYTES seg4:0x84ec-0x84f1]
    if (v > 100) v = 100;
    std::int16_t& gr = c.pg.greed;
    gr = v;  // [BYTES seg4:0x84fc]
    const std::uint32_t frames = c.g.game_frames;  // DGROUP:0x1e68
    if (frames < 500u) {  // [BYTES seg4:0x84ff-0x8529]
        const std::uint32_t t = (700u - frames) >> 3;  // `sub eax; shr eax, 3`
        gr = sub16(v, to_i16(t));
    } else {  // [BYTES seg4:0x852f-0x8557]: frame#/100 (seg5:0x2b4, unsigned) + v, at most 100
        const std::uint32_t q = frames / 100u;
        const std::uint32_t s = q + static_cast<std::uint32_t>(static_cast<std::int32_t>(v));
        gr = (s > 100u) ? std::int16_t{100} : to_i16(s);  // `or bx, bx; jne` then `cmp cx, 0x64; jbe`
    }
    if (gr < 3) gr = 3;  // [BYTES seg4:0x855b-0x8562]
    const ShipRecord& Pl = ship_or_zero<ThinkScratch>(c, c.g.player, pilot_log_once.ship, "seg4:0x8568");
    const std::int32_t m = resources_and_credit(Pl);
    if (m < 100) gr = sub16(gr, 20);    // [BYTES seg4:0x8579-0x8581]
    if (m > 250) gr = add16(gr, 20);    // [BYTES seg4:0x8597-0x859f]
    if (m > 1000) gr = add16(gr, 30);   // [BYTES seg4:0x85b5-0x85bd]
    // The live icons among pool-0 records 0 ... 7 (`state` 0, whatever the in-use count)
    // [BYTES seg4:0x85c2-0x85e5].
    std::int16_t n = 0;
    for (int k = 0; k < 8; ++k)
        if (c.obj(kPoolIcons, k).state == 0) n = add16(n, 1);
    // (n·10)/(DGROUP:0x9316 + 1) [BYTES seg4:0x85e7-0x85f1]; a divisor of 0 (DGROUP:0x9316 = -1, no
    // wave) would trap: the port takes r = 0 [DESIGN ADR 0016].
    const std::int16_t div = add16(c.g.last_ship, 1);
    std::int16_t r = 0;
    if (div == 0)
        guard_todo(pilot_log_once.greed_div, "a zero divisor in the greed level", "seg4:0x85f1");
    else
        r = idiv16(mul16(n, 10), div);
    if (r < 15) gr = sub16(gr, 10);
    if (r < 10) gr = sub16(gr, 10);
    if (r < 5) gr = sub16(gr, 10);
    if (c.w.complex_class == 0) gr = -10;  // [BYTES seg4:0x8611-0x8618]
}

// --- seg4:0x2f98, the goal choice ----------------------------------------------------------------
namespace {

// The working state of choose_goal: the cheapest candidate of each kind and what the steps share.
struct GoalChoice {
    bool keep = false;         // [bp-0x5e]: the old goal stays out of the search
    std::int16_t team = 0;     // [bp-0x12]
    int last = 0;              // the last ship index
    std::int16_t enemies = 0;  // cbw(+0x5e)
    std::int16_t allies = 0;   // cbw(+0x5d)
    // The ships
    std::int32_t help = 80000, att = 80000;         // [bp-0x26], [bp-0x2a]
    std::int16_t best_help = -1, best_att = -1;     // [bp-0x4c], [bp-0x4e]
    std::array<std::int16_t, kShipCount> desire{};  // [bp-0x22 + 2j]: the desire to attack j
    std::int16_t defender = -1;                     // [bp-0x58]: the attacker of best_help
    // The objects
    std::int32_t cap = 80000, attobj = 80000;  // [bp-0x2e], [bp-0x32]
    std::int16_t cap_pool = -1, cap_rec = -1, ao_pool = -1, ao_rec = -1;  // [bp-0x50 ... -0x56]
    std::int16_t greed10 = 0;  // the greed level, at least 10
    // The choice
    std::int16_t pick = -1;  // [bp-0x5a]: 0 help, 1 attack a ship, 2 capture, 3 attack an object
    std::int32_t help4 = 0, att4 = 0, cap4 = 0, attobj4 = 0;  // the four costs compared
    std::uint32_t now = 0;  // the clock when the choice is made
};

// The estimate becomes (pool, rec) with the activity `act`.
void set_estimate(Pilot P, std::int16_t pool, std::int16_t rec, std::int16_t act) {
    P.est_pool(pool);
    P.est_rec(rec);
    P.est_act(act);
    P.est_app(2);
}

// An Enforcer's goal: the pod or an order of its own by its class [BYTES seg4:0x3032-0x3146].
void enforcer_goal(PilotCtx& c, int i, Pilot P) {
    WaveGlobals& g = c.g;
    if (P.cls() >= 2) {  // Patrol class
        if (P.goal_pool() == 11 && c.obj(11, P.goal_rec()).state == 0) {  // [BYTES seg4:0x30cf-0x311a]
            P.est_pool(11);
            P.est_rec(0);  // `mov dword [+0x06], 0xb`
            P.est_act(2);
            P.est_app(2);
            // seg4:0x6700(i) [BYTES seg4:0x3112-0x3116]
            rivals(c, i);
            return;
        }
        P.order(0x14);  // [BYTES seg4:0x30eb-0x30f0]
        return;
    }
    if (P.order_pool() == 14 && g.dg_913c == 0 && g.dg_913a == 0) {  // [BYTES seg4:0x3048-0x305b]
        c.host.message(g.player, kPoolShips, i, 0xb7);  // [BYTES seg4:0x311d-0x3129]
        P.est_pool(12);
        P.est_rec(0);
        P.est_act(2);
        P.est_app(2);  // [BYTES seg4:0x473a]
        return;
    }
    P.order(P.cls() == 1 ? std::int16_t{0x16} : std::int16_t{0x17});  // [BYTES seg4:0x305f-0x3078]
    P.order_pool(14);                                                 // [BYTES seg4:0x3083]
    if (P.called_for() >= 0) {
        P.order_rec(P.called_for());  // [BYTES seg4:0x3089-0x3095]
    } else if (P.order_rec() < 0 || P.order_rec() > g.last_ship) {  // [BYTES seg4:0x309b-0x30bc]
        P.order_rec(g.player);
        P.order(0x14);
    }
    P.one_shot(1);  // [BYTES seg4:0x30c7]
}

// Ship j as a friend to help: its cost against the best so far [BYTES seg4:0x33fe-0x34a5].
void score_friend(PilotCtx& c, Pilot P, int j, std::int32_t cost, GoalChoice& s) {
    Pilot J = c.p(j);
    if (J.goal_act() == 1) {
        cost = sar32(cost, 1);
        if (J.goal_pool() == P.goal_pool() && J.goal_rec() == P.goal_rec())
            cost = div32(add32(cost, cost), 3);
    }
    // `mov al, 3; imul byte [+0x5d]`: 3·allies in 16 bits, + 4
    cost = div32(mul32(cost, sext(add16(mul16(3, s.allies), 4))), 6);
    if (s.team == 4) cost = sub32(cost, sar32(cost, 2));  // seg5:0x346
    if (cost < s.help) {
        s.help = cost;
        s.best_help = static_cast<std::int16_t>(j);
    }
}

// Ship j as a target: its cost against the best so far, and the desire to attack it
// [BYTES seg4:0x34a8-0x3675].
void score_target(PilotCtx& c, int i, Pilot P, int j, std::int32_t cost, std::int16_t str, GoalChoice& s) {
    ShipRecord& S = P.rec();
    Pilot J = c.p(j);
    std::int16_t& aj = s.desire[static_cast<std::size_t>(j)];
    cost = div32(mul32(cost, sext(add16(add16(s.enemies, 2), add16(s.enemies, 2)))), 6);
    aj = sub16(aj, s.enemies);
    if (str > 300 || str < 50) {
        cost = add32(add32(cost, 100), add32(cost, 100));
        aj = sub16(aj, 1);
    }
    if (pod_recipient_of(c, j, "seg4:0x350d") == i) cost = add32(cost, 100000);
    if (str < 25 || S.engine_health < 40) {
        cost = mul32(add32(cost, 150), 2);
        aj = sub16(aj, 2);
    }
    if (s.team == 2 || s.team == 4 || s.team == 5) {
        cost = mul32(add32(cost, 500), 2);
        aj = sub16(aj, 2);
    }
    if (s.team == 3 || s.team == 6) {
        cost = sub32(cost, sar32(cost, 2));
        aj = add16(aj, 1);
        if (s.team == 3) {
            if (J.resources() > 250) cost = sub32(cost, sar32(cost, 2));
            if (P.called_for() == j) cost = add32(cost, div32(cost, -3));
        }
    }
    if (s.team == 1 && c.team(j) == 2) {
        cost = div32(cost, 2);
        aj = add16(aj, 2);
    }
    if (P.memory_kind(j) > 5) cost = add32(cost, 80000);  // byte +0xee + j
    if (J.cloaked() != 0) cost = shl32(cost, 2);
    if (P.goal_pool() == 14 && P.goal_rec() == j) cost = div32(add32(cost, cost), 3);
    if (cost < s.att) {
        s.att = cost;
        s.best_att = static_cast<std::int16_t>(j);
    }
}

// The ships: the cost of each and the desire to attack it [BYTES seg4:0x3149-0x36c4].
void score_ships(PilotCtx& c, int i, Pilot P, GoalChoice& s) {
    WaveGlobals& g = c.g;
    ShipRecord& S = P.rec();
    // s.last is last_ship()'s bound already; it is said again at the loop, where the optimiser
    // must see that every subscript of s.desire is inside the table.
    const int last = std::min(s.last, kShipCount - 1);
    for (int j = 0; j <= last; ++j) {
        // One draw per j, whatever follows [BYTES seg4:0x3683-0x36a1].
        s.desire[static_cast<std::size_t>(j)] = sub16(add16(static_cast<std::int16_t>(c.rng.rand() % 2), 1), s.enemies);
        std::int16_t& aj = s.desire[static_cast<std::size_t>(j)];
        const bool consider = !(s.keep && P.goal_pool() == 14 && P.goal_rec() == j);  // [bp-0x60]
        if (c.obj(kPoolShips, j).state != 0 || c.s(j).alive == 0 || j == i || !consider) continue;  // [BYTES seg4:0x316c-0x3195]
        Pilot J = c.p(j);
        // The distance from j to i plus 300 (16-bit `add`, then `cwd`) [BYTES seg4:0x3198-0x31bf]
        std::int32_t cost = sext(add16(cells_from(c.obj(kPoolShips, j), c.obj(kPoolShips, i)), 300));
        if (cost < 250) aj = add16(aj, 1);                     // [BYTES seg4:0x31c2-0x31d2]
        const std::int16_t str = c.host.strength(i, j);        // [bp-0xe] [BYTES seg4:0x31d5-0x31e2]
        std::int16_t rel = c.host.relation(i, j);              // [bp-0x10] [BYTES seg4:0x31e5-0x31f3]
        if (j == g.player) cost = sub32(cost, sar32(cost, 2));  // [BYTES seg4:0x31f6-0x3206]
        if (abs16(rel) > 160) cost = sub32(cost, sar32(cost, 2));  // [BYTES seg4:0x320a-0x3220]
        aj = sub16(aj, idiv16(rel, 100));                      // [BYTES seg4:0x3224-0x3232]
        if (P.revenge(j) > 3) {                                // word +0x72 + 2j [BYTES seg4:0x3235-0x3252]
            cost = sub32(cost, sar32(cost, 2));
            aj = add16(aj, 1);
        }
        if (i == g.player) aj = add16(aj, 1);  // [BYTES seg4:0x3255-0x3262]
        if (P.goal_pool() == 14 && P.goal_rec() == j) {  // [BYTES seg4:0x3265-0x32d7]
            if (P.goal_act() == 1) {
                cost = sar32(cost, 1);  // `sar dx, 1; rcr cx, 1`
                aj = add16(aj, 2);
                if (S.reaction == 8) {  // byte +0x146 [BYTES seg4:0x3299]
                    aj = add16(aj, 2);
                    cost = sar32(cost, 3);
                    if (cost > 70) cost = 70;
                }
            } else {
                aj = add16(aj, 1);
                cost = sub32(cost, sar32(cost, 2));
            }
        }
        if (J.goal_pool() == 14 && J.goal_rec() == i) {  // [BYTES seg4:0x32db-0x334e]
            if (J.goal_act() == 1) {
                const std::int8_t f = P.fight(j);  // byte +0x13e + j
                if (f < -2) {
                    // -(cbw(f) idiv 2), a byte quotient, times the cost (seg5:0x314)
                    const std::int16_t q = static_cast<std::int16_t>(static_cast<std::int8_t>(f / 2));
                    cost = mul32(cost, sext(sub16(0, q)));
                } else {
                    cost = sar32(cost, 1);
                    aj = add16(aj, 2);
                    rel = sub16(rel, 300);
                }
            } else {
                aj = add16(aj, 1);
                cost = sar32(cost, 1);
            }
        }
        const std::int8_t gr = P.grudge(j);  // byte +0xc2 + j [BYTES seg4:0x3351-0x33c6]
        if (gr == -1) {
            cost = mul32(add32(cost, 1000), 5);
        } else if (gr > 0 && gr < 9) {
            cost = div32(mul32(cost, sext(sub16(9, gr))), 10);
            aj = add16(aj, static_cast<std::int16_t>(static_cast<std::int8_t>(gr / 2)));
        }
        // A liked ship competes for help, the others for attack [BYTES seg4:0x33c9-0x33fa]
        const bool liked = mul16(sub16(s.allies, 1), 50) < rel || (s.team == 4 && rel > -100) || c.team(j) == s.team;
        if (liked) {
            score_friend(c, P, j, cost, s);
            continue;
        }
        score_target(c, i, P, j, cost, str, s);
    }
}

// The cost of an object by its pool [BYTES seg4:0x3786-0x37be seg4:0x380e-0x3974]. Returns whether
// the pool's objects can be captured.
bool price_by_pool(PilotCtx& c, int i, Pilot P, int pool, int rec, const ObjectRecord& O, std::int32_t& cost,
                   const GoalChoice& s) {
    WaveGlobals& g = c.g;
    ShipRecord& S = P.rec();
    bool to_capture = false;
    switch (pool) {  // [BYTES seg4:0x3786-0x37a6]
    case 3:  // [BYTES seg4:0x37a8-0x37be]
        cost = shl32(add32(cost, 450), 2);
        break;
    case 8:  // [BYTES seg4:0x380e-0x3860]
        if (rec < 2 * g.gates) {
            cost = shl32(add32(cost, 1500), 3);
        } else {
            // The side table is indexed by the pool number, 8, not by the record (`imul bx,
            // [bp-4], 0x34`): every hazard reads entry 8's kind and class. The original's
            // fault, kept (ruling R1) [BYTES seg4:0x3823 seg4:0x3845].
            const Pool8Entry& E = c.w.pool8[8];
            if (E.w[0x1c / 2] == 2) {
                if (E.w[0x0a / 2] == -3) cost = shl32(add32(cost, 2500), 3);
            } else {
                cost = add32(add32(cost, 350), add32(cost, 350));
            }
        }
        break;
    case 0:  // [BYTES seg4:0x3863-0x38b1]
        if (O.fixed != 0 && S.engine_health < 50) cost = mul32(add32(cost, 200), 2);
        if (c.w.complex_class > 1) cost = sub32(cost, div32(cost, 4));
        to_capture = true;
        break;
    case 11: {  // [BYTES seg4:0x38b4-0x391c]
        const bool kind3 = c.host.pod_word(rec, podw::kKind) == 3;
        if (kind3 || g.wave_kind == 7) {
            if (pod_recipient_of(c, c.host.pod_word(rec, podw::kRec), "seg4:0x38d9") == i) cost = div32(cost, 5);
            if (s.team == 3) cost = div32(cost, 3);
        } else if (s.team == 3) {
            cost = div32(cost, 3);
        } else {
            cost = mul32(cost, 3);
        }
        to_capture = true;
        break;
    }
    case 4:  // [BYTES seg4:0x391e-0x3974]
        if (S.fuel > 200) {
            cost = shl32(cost, 2);
            const std::int16_t tank = c.host.design_word(S.design_index, desw::kTank);
            if (!(sub16(tank, 100) >= S.fuel)) cost = add32(cost, 80000);
        } else if (S.fuel < 150) {
            cost = sar32(cost, 3);
        }
        to_capture = true;
        break;
    default:  // pool 9
        break;
    }
    return to_capture;
}

// The object as a capture: its cost, with the other claimants, against the best so far
// [BYTES seg4:0x3977-0x3b47].
void score_capture(PilotCtx& c, int i, int pool, int rec, std::int32_t cost, GoalChoice& s) {
    WaveGlobals& g = c.g;
    if (s.team == 2 || s.team == 5) cost = sar32(cost, 2);
    if (s.team == 6) cost = sub32(cost, sar32(cost, 2));
    if (c.w.complex_class < 2 && i != g.player) {
        if (pool == 0)
            cost = div32(mul32(add32(sub32(cost, sext(mul16(c.pg.greed, 5))), 300), 100), s.greed10);
        else
            cost = div32(mul32(cost, s.greed10), 100);
    }
    for (int k = 0; k <= s.last; ++k) {  // the other claimants [BYTES seg4:0x3a22-0x3b24]
        if (k == i) continue;
        Pilot K = c.p(k);
        if (K.claim_pool() != pool || K.claim_rec() != rec) continue;
        if (c.s(k).alive == 0 || c.obj(kPoolShips, k).state != 0 || s.team == 6) continue;
        const std::int16_t rk = c.host.relation(i, k);
        if (c.team(k) != s.team && rk <= -200) continue;
        std::int32_t v = add32(add32(sext(rk), cost), 300);
        if (v < 800) v = 800;
        cost = mul32(v, sext(add16(sub16(6, s.allies), sub16(6, s.allies))));
        if (rk > 100) cost = add32(cost, 80000);
    }
    if (cost < s.cap) {
        s.cap = cost;
        s.cap_pool = static_cast<std::int16_t>(pool);
        s.cap_rec = static_cast<std::int16_t>(rec);
    }
}

// The object as a target: its cost against the best so far [BYTES seg4:0x37d8-0x3c3e].
void score_attack_object(PilotCtx& c, int i, Pilot P, int pool, int rec, std::int32_t cost, GoalChoice& s) {
    WaveGlobals& g = c.g;
    ShipRecord& S = P.rec();
    cost = add32(cost, 100);
    if (i == g.player)
        cost = mul32(add32(cost, 400), 2);
    else
        cost = div32(mul32(cost, s.greed10), 100);
    cost = div32(mul32(cost, sext(add16(add16(s.enemies, 2), add16(s.enemies, 2)))), 6);
    if (s.team == 6)
        cost = sub32(cost, sar32(cost, 2));
    else if (s.team == 2)
        cost = add32(cost, sar32(cost, 1));
    if (mul16(add16(s.enemies, 6), 5) > S.engine_health || !(resources_and_credit(S) > 200)) {
        if (pool == 0)
            cost = mul32(cost, 3);
        else if (mul16(sub16(9, c.w.score_level), 20) < add16(c.pg.greed, c.pg.greed))
            cost = add32(cost, 80000);
        else
            cost = shl32(cost, 2);
    }
    if (cost < s.attobj) {
        s.attobj = cost;
        s.ao_pool = static_cast<std::int16_t>(pool);
        s.ao_rec = static_cast<std::int16_t>(rec);
    }
}

// The objects of pools 0, 3, 4, 8, 9, 11 [BYTES seg4:0x36c7-0x3cab].
void score_objects(PilotCtx& c, int i, Pilot P, GoalChoice& s) {
    static constexpr int kPools[] = {0, 3, 4, 8, 9, 11};
    for (int pool : kPools) {
        for (int rec = 0; rec < c.pools.in_use(pool); ++rec) {
            const bool consider = !(s.keep && P.goal_pool() == pool && P.goal_rec() == rec);
            ObjectRecord& O = c.obj(pool, rec);
            if (O.state != 0 || !consider) continue;  // [BYTES seg4:0x36fe-0x370b]
            std::int32_t cost = sext(add16(cells_from(O, c.obj(kPoolShips, i)), 300));  // [BYTES seg4:0x370e-0x373c]
            if (P.goal_pool() == pool && P.goal_rec() == rec) {  // [BYTES seg4:0x373f-0x3782]
                std::int32_t t = sub32(cost, 100);
                if (t < 1) t = 1;
                cost = div32(add32(t, t), 3);
            }
            const bool to_capture = price_by_pool(c, i, P, pool, rec, O, cost, s);
            if (to_capture && O.capturable == 1) score_capture(c, i, pool, rec, cost, s);
            if (O.capturable == 1) continue;  // [BYTES seg4:0x37c1-0x37d4]
            score_attack_object(c, i, P, pool, rec, cost, s);
        }
    }
}

// The cost of helping the best friend, by the ships that attack it [BYTES seg4:0x3cad-0x3e00].
void price_help(PilotCtx& c, int i, Pilot P, GoalChoice& s) {
    ShipRecord& S = P.rec();
    s.help = add32(s.help, sar32(s.help, 2));
    for (int k = 0; k <= s.last; ++k) {
        Pilot K = c.p(k);
        if (c.obj(kPoolShips, k).state != 0 || c.s(k).alive == 0 || k == i || k == s.best_help) continue;
        if (K.goal_act() != 1 || K.goal_pool() != 14 || K.goal_rec() != s.best_help) continue;
        if (pod_recipient_of(c, k, "seg4:0x3ddb") == i) continue;
        s.defender = static_cast<std::int16_t>(k);
        if (c.host.strength(s.best_help, k) >= 60)
            s.help = sub32(s.help, sar32(s.help, 2));
        else
            s.help = sar32(s.help, 2);
        // The same team adds twice (the test is made twice) [BYTES seg4:0x3cd2-0x3d24]
        if (c.team(k) == s.team) s.help = add32(s.help, 80000);
        if (c.team(k) == s.team)
            s.help = add32(s.help, 80000);
        else if (add16(c.host.relation(i, k), 100) > c.host.relation(i, s.best_help))
            s.help = add32(s.help, 80000);
        if (mul16(add16(s.allies, 3), 10) > S.engine_health) s.help = add32(s.help, 80000);
        if (resources_and_credit(S) < -50 && P.cls() > 0 && S.engine_health < 65) s.help = add32(s.help, 80000);
        if (s.team == 4) s.help = sub32(s.help, sar32(s.help, 2));
    }
}

// The cheapest of the four candidates; with three dear ones the first live icon decides
// [BYTES seg4:0x3e03-0x3eec].
void pick_cheapest(PilotCtx& c, GoalChoice& s) {
    std::array<std::int32_t, 4> cost4 = {s.help, s.att, s.cap, s.attobj};  // [bp-0x46], -0x42, -0x3e, -0x3a
    if (s.help > 20000 && s.att > 20000 && s.cap > 20000) {
        cost4 = {90000, 90000, 90000, 90000};
        for (int k = 0; k < c.pools.in_use(kPoolIcons); ++k) {
            const ObjectRecord& I = c.obj(kPoolIcons, k);
            if (I.state != 0) continue;
            if (I.capturable == 1)
                cost4[2] = 100;
            else
                cost4[3] = 100;
            break;
        }
    }
    std::int32_t best = 80000;  // [bp-0x4a]
    for (int k = 0; k < 4; ++k) {
        if (cost4[static_cast<std::size_t>(k)] < best) {
            best = cost4[static_cast<std::size_t>(k)];
            s.pick = static_cast<std::int16_t>(k);
        }
    }
    s.help4 = cost4[0], s.att4 = cost4[1], s.cap4 = cost4[2], s.attobj4 = cost4[3];
}

// Help the best friend against its attacker, or join its attack [BYTES seg4:0x3eee-0x40d0].
// Returns true when the goal is chosen.
bool take_help(PilotCtx& c, int i, Pilot P, const GoalChoice& s) {
    WaveGlobals& g = c.g;
    ShipRecord& S = P.rec();
    if (s.defender != -1) {
        const std::int16_t st = c.host.strength(i, s.defender);
        const bool kept = s.keep && P.goal_pool() == 14 && P.goal_rec() == s.defender;
        if (shl16(s.allies, 5) < st && P.grudge(s.defender) != -1 && !kept) {
            set_estimate(P, 14, s.defender, 1);
            if (s.best_help == g.player) c.host.announce_help(i, 14, s.defender, 5);
            ship_reaction(c, i, 14, s.defender, 1);
            return true;
        }
    }
    ShipRecord& Hs = ship_or_zero<ThinkScratch>(c, s.best_help, pilot_log_once.ship, "seg4:0x3f91");
    Pilot H(Hs);
    if (H.goal_act() == 1) {
        bool ok = true;
        if (H.goal_pool() == 14) {
            if (c.team(H.goal_rec()) == s.team)
                ok = false;
            else if (!(add16(c.host.relation(i, H.goal_rec()), 100) < c.host.relation(i, s.best_help)))
                ok = false;
        }
        if (ok && S.engine_health <= 35) ok = false;
        if (ok && c.obj(H.goal_pool(), H.goal_rec()).state != 0) ok = false;
        if (ok && s.keep && H.goal_pool() == P.goal_pool() && H.goal_rec() == P.goal_rec()) ok = false;
        if (ok && i == g.player && (H.goal_pool() == 3 || H.goal_pool() == 8) &&
            !(P.goal_pool() == H.goal_pool() && P.goal_rec() == H.goal_rec())) {
            if (c.rng.rand() % 30 != 2) ok = false;  // [BYTES seg4:0x4069-0x4077]
        }
        if (ok) {  // [BYTES seg4:0x4079-0x40d0]
            set_estimate(P, H.goal_pool(), H.goal_rec(), 1);
            if (s.best_help == g.player) c.host.announce_help(i, H.goal_pool(), H.goal_rec(), 2);
            if (ship_reaction(c, i, P.est_pool(), P.est_rec(), 2) != 0) return true;
        }
    }
    return false;
}

// Another pick in place of the help [BYTES seg4:0x40d4-0x4124 seg4:0x4239-0x429b
// seg4:0x429f-0x433c]. Returns true when no candidate is left and the ship heads for a gate.
bool revise_pick(PilotCtx& c, int i, Pilot P, GoalChoice& s) {
    WaveGlobals& g = c.g;
    ShipRecord& S = P.rec();
    bool pick_open = true;
    if (s.cap4 < 80000) {
        const std::int16_t r = add16(static_cast<std::int16_t>(c.rng.rand() % 30), add16(c.pg.greed, c.pg.greed));
        if (r > add16(mul16(c.w.score_level, -20), 0xbe) || i == g.player || c.w.complex_class == 2 ||
            (P.goal_pool() == 0 && P.goal_act() == 2)) {
            s.pick = 2;
            pick_open = false;
        }
    }
    if (pick_open) {  // [BYTES seg4:0x4239-0x429b]
        if (s.cap4 < 80000 && (mul16(add16(s.enemies, 6), 5) > S.engine_health || !(resources_and_credit(S) > 200))) {
            s.pick = 2;
        } else if (s.attobj4 < 80000) {
            s.pick = 3;
        } else if (s.att4 < 80000) {
            s.pick = 1;
        } else if (s.cap4 < 80000) {
            s.pick = 2;
        } else {
            head_for_nearest_gate(c, i, 30000, true);  // [BYTES seg4:0x429f-0x433c]
            return true;
        }
    }
    return false;
}

// The Pirate's robbery of the best target [BYTES seg4:0x41bb-0x4236].
void start_robbery(PilotCtx& c, int i, Pilot P, const GoalChoice& s) {
    P.order_pool(14);
    P.order_rec(s.best_att);
    P.called_for(static_cast<std::int8_t>(s.best_att & 0xff));
    ship_reaction(c, i, 14, s.best_att, 0xd);
    P.order(4);
    P.order_until(s.now + 30000);
    P.order_by(static_cast<std::int16_t>(i));
    P.one_shot(0);
    c.host.clear_tallies();  // DGROUP:0x9680/0x9682 and dwords DGROUP:0x8e00/0x8e04 = 0
    c.host.message(s.best_att, kPoolShips, i, 0x67);
    P.replan_at(s.now + 500);
}

// Attack the best target when the desire is strong enough, else pick an object
// [BYTES seg4:0x4129-0x438d]. Returns true when the goal is chosen.
bool take_attack(PilotCtx& c, int i, Pilot P, GoalChoice& s) {
    WaveGlobals& g = c.g;
    ShipRecord& S = P.rec();
    const std::int16_t r = static_cast<std::int16_t>(c.rng.rand() % 3 + 1);
    if (r < s.desire[static_cast<std::size_t>(s.best_att)] && mul16(add16(s.enemies, 2), 10) < S.engine_health &&
        resources_and_credit(S) > -50) {
        set_estimate(P, 14, s.best_att, 1);
        c.host.target(i, 14, s.best_att);  // [BYTES seg4:0x4195-0x419d]
        if (s.team == 3 && c.s(s.best_att).resources > 400) {  // the Pirate's robbery [BYTES seg4:0x41bb-0x4236]
            start_robbery(c, i, P, s);
            return true;
        }
        ship_reaction(c, i, 14, s.best_att, 3);  // [BYTES seg4:0x433f-0x4344]
        return true;
    }
    // [BYTES seg4:0x4347-0x438d]
    if (s.cap4 < 80000) {
        if (mul16(sub16(9, c.w.score_level), 20) < add16(c.pg.greed, c.pg.greed) || i == g.player ||
            c.w.complex_class == 2 || !(s.attobj4 < 80000))
            s.pick = 2;
        else
            s.pick = 3;
    } else if (s.attobj4 < 80000) {
        s.pick = 3;
    }
    return false;
}

// Go for the best capture; a badly hurt ship may go to the best target or friend instead
// [BYTES seg4:0x4394-0x4531].
void take_capture(PilotCtx& c, int i, Pilot P, const GoalChoice& s) {
    WaveGlobals& g = c.g;
    ShipRecord& S = P.rec();
    if (s.team != 6 && P.cls() < 1 && s.team == 4) {  // the Knight's test [BYTES seg4:0x43c3-0x4429]
        const std::int16_t r = static_cast<std::int16_t>(c.rng.rand() % 600);
        const std::int32_t v = sext(add16(mul16(add16(s.enemies, 2), 150), r));
        if (v < resources_and_credit(S) && S.engine_health > 50) {
            set_estimate(P, s.cap_pool, s.cap_rec, 1);
            ship_reaction(c, i, s.cap_pool, s.cap_rec, 4);
            return;
        }
    }
    c.host.defenders_return(i);  // [BYTES seg4:0x442c]
    if (S.engine_health < 40 && s.cap_pool == 0 && c.obj(0, s.cap_rec).fixed != 0) {  // [BYTES seg4:0x4435-0x44b6]
        c.host.target(i, s.cap_pool, s.cap_rec);
        c.host.capture_command(i);
        if (s.att4 < 20000) {
            set_estimate(P, 14, s.best_att, 3);
            return;
        }
        if (s.help4 < 20000) {
            set_estimate(P, 14, s.best_help, 3);
            return;
        }
    }
    P.est_pool(s.cap_pool);  // [BYTES seg4:0x44b9-0x4531]
    P.est_rec(s.cap_rec);
    P.est_act(2);
    if (mul16(sub16(9, c.w.score_level), 20) > add16(c.pg.greed, c.pg.greed) && i != g.player && c.w.complex_class < 2)
        P.est_act(3);
    P.est_app(2);
    if (s.cap_pool == 0 && static_cast<std::int8_t>(c.obj(0, s.cap_rec).flame) < 0) {
        P.est_act(1);
        choose_weapon(c, i);  // [BYTES seg4:0x452d]
    }
    rivals(c, i);  // seg4:0x6700 [BYTES seg4:0x3112-0x3116]
}

// Attack the best object [BYTES seg4:0x4534-0x4645]. Returns true when the goal is chosen.
bool take_object(PilotCtx& c, int i, Pilot P, const GoalChoice& s) {
    WaveGlobals& g = c.g;
    ShipRecord& S = P.rec();
    bool nothing = false;
    if (i == g.player && g.player_game != 0 && (s.attobj >= 600 || S.engine_health <= 45) && s.cap >= 80000 && s.ao_pool != 0 &&
        s.ao_pool != 9 && s.ao_pool != 2)
        nothing = true;
    if (!nothing && (s.ao_pool == -1 || s.ao_rec == -1 || s.ao_pool > 14)) nothing = true;
    if (!nothing) {
        bool far_branch = false;  // to seg4:0x4604
        if (s.team != 6) {
            const std::int16_t r = static_cast<std::int16_t>(c.rng.rand());
            const std::int16_t dd = add16(s.enemies, 2);
            std::int16_t m = 0;
            if (dd == 0 || (r == -32768 && dd == -1)) {  // `idiv` traps [DESIGN ADR 0016]
                guard_todo(pilot_log_once.divisor, "a zero divisor (enemies byte -2)", "seg4:0x45b5");
            } else {
                m = imod16(r, dd);
            }
            if (m >= 2 && P.est_act() != 1 && (s.ao_pool == 3 || s.ao_pool == 8)) far_branch = true;
        }
        if (!far_branch && mul16(add16(s.enemies, 2), 10) < S.engine_health) {  // [BYTES seg4:0x45d0-0x4601]
            set_estimate(P, s.ao_pool, s.ao_rec, 1);
            ship_reaction(c, i, s.ao_pool, s.ao_rec, 5);
            return true;
        }
        // [BYTES seg4:0x4604-0x4645]
        if (g.game_frames < 1200u && s.cap < 40000 && (s.help < 10000 || s.att < 10000)) {
            c.host.defenders_return(i);
            set_estimate(P, s.ao_pool, s.ao_rec, 3);
            return true;
        }
    }
    return false;
}

// Nothing chosen: head for the nearest gate, or early in the wave go to pool-8 record 0 for a while
// [BYTES seg4:0x4648-0x473a].
void take_nothing(PilotCtx& c, int i, Pilot P, const GoalChoice& s) {
    WaveGlobals& g = c.g;
    if (g.game_frames > 800u || (P.est_pool() == 8 && P.est_rec() == 0 && P.est_act() == 3)) {
        head_for_nearest_gate(c, i, 20000, false);
        return;
    }
    P.order_until(s.now + 3000);
    P.order_by(static_cast<std::int16_t>(i));
    set_estimate(P, 8, 0, 3);
}

}  // namespace

void choose_goal(PilotCtx& c, int i) {
    WaveGlobals& g = c.g;
    Pilot P = c.p(i);
    GoalChoice s;
    // [BYTES seg4:0x2fa7-0x2fc5]: an order of -1 becomes 0 and keeps the old goal out of the search
    if (P.order() == -1) {
        s.keep = true;
        P.order(0);
    }
    P.replan_at(g.now + 3000);                 // [BYTES seg4:0x2fc5-0x2fdb]
    s.team = c.team(i);                        // [BYTES seg4:0x2fdf-0x2fe9]
    // The ambulance-served ship while the ambulance (pool 7 record 0) is in play [BYTES seg4:0x2fec-0x302f]
    if (c.obj(kPool7, 0).state == 0 && i == g.served_ship) {
        P.order(7);
        P.order_until(g.now + 10000);
        P.order_by(static_cast<std::int16_t>(i));
        P.next_talk_at(g.now + 5000);
        P.one_shot(0);
        return;
    }
    if (s.team == 7) {
        enforcer_goal(c, i, P);
        return;
    }

    s.last = last_ship(c);
    s.enemies = static_cast<std::int16_t>(P.cls());
    s.allies = static_cast<std::int16_t>(P.allies());
    score_ships(c, i, P, s);
    s.greed10 = c.pg.greed < 10 ? std::int16_t{10} : c.pg.greed;
    score_objects(c, i, P, s);
    price_help(c, i, P, s);
    pick_cheapest(c, s);
    s.now = g.now;

    if (s.pick == 0 && s.best_help != -1) {
        if (take_help(c, i, P, s)) return;
        if (revise_pick(c, i, P, s)) return;
    }
    if (s.pick == 1 && s.best_att != -1) {
        if (take_attack(c, i, P, s)) return;
    }
    if (s.pick == 2 && s.cap_pool != -1 && s.cap_rec != -1) {
        take_capture(c, i, P, s);
        return;
    }
    if (s.pick == 3) {
        if (take_object(c, i, P, s)) return;
    }
    take_nothing(c, i, P, s);
}

// seg13:0x78b8(i, j), cdecl (pilot_think.h) [BYTES seg13:0x78b8-0x7b3f].
std::int16_t help_answer(PilotCtx& c, int i, int j) {
    ShipRecord& S = c.s(i);
    Pilot P(S);
    ShipRecord& J = ship_or_zero<ThinkScratch>(c, j, pilot_log_once.ship, "seg13:0x7905");
    if (idiv16(c.host.design_word(S.design_index, desw::kTank), 10) > S.fuel) return -6;  // [BYTES seg13:0x78c6-0x78e4]
    std::int16_t l8 = c.host.relation(i, j);  // [BYTES seg13:0x78e7-0x78f3]
    if (c.team(j) == c.team(i)) l8 = add16(l8, 200);
    const std::int8_t ja = ship_sb(J, pw::kAllies);
    if (ja < 3) l8 = add16(l8, shl16(sub16(3, ja), 2));  // [BYTES seg13:0x7920-0x7934]
    // `imul byte`: 20·i's byte +0xfc + 9j and 40·byte +0xfe + 9j [BYTES seg13:0x7937-0x7953]
    auto byte_i = [&](int off) -> std::int16_t {
        if (off < 0 || off >= static_cast<int>(kShipRecordSize)) {
            guard_todo(pilot_log_once.grudge, "a hurt byte past the ship record", "seg13:0x7944");
            return 0;
        }
        return ship_sb(S, off);
    };
    l8 = add16(l8, mul16(20, byte_i(pw::kEvents0 + 9 * j + 6)));
    l8 = add16(l8, mul16(40, byte_i(pw::kEvents0 + 9 * j + 8)));
    if (P.called_for() == j) l8 = add16(l8, 0x258);
    for (int k = 0; k <= last_ship(c); ++k) {  // [BYTES seg13:0x7a61-0x7b32]
        if (c.obj(kPoolShips, k).state != 0 || k == i || k == j || c.s(k).alive == 0) continue;
        Pilot K = c.p(k);
        if (K.goal_pool() != P.order_pool() || K.goal_rec() != P.order_rec()) continue;
        if (K.goal_act() != 1 && !(c.host.relation(k, j) < 0)) continue;
        std::int16_t l6 = c.host.relation(i, k);
        if (c.team(k) == c.team(i)) l6 = add16(l6, 200);
        if (c.team(k) == 7) {
            const std::int16_t ti = c.team(i);
            if (ti == 3 || ti == 6)
                l6 = sub16(l6, 150);
            else if (ti == 1 || ti == 5)
                l6 = add16(l6, 20);
            else
                l6 = add16(l6, 100);
        }
        // k's hurt byte +0xf7 + 9j, times 25 (`imul byte`) [BYTES seg13:0x7990-0x799f]
        l6 = add16(l6, mul16(25, ship_sb(c.s(k), (pw::kHurt0 + 9 * j) < static_cast<int>(kShipRecordSize) ? pw::kHurt0 + 9 * j : pw::kHurt0)));
        std::int16_t la = c.host.strength(i, k);
        la = add16(la, idiv16(mul16(static_cast<std::int16_t>(P.allies()), la), -5));  // [BYTES seg13:0x79b3-0x79c6]
        // j's team, not k's: `imul bx, [bp+8], 0x15a` [BYTES seg13:0x79c9-0x79e9]
        if (c.team(j) == c.team(i) || c.team(i) == 4) la = shl16(la, 1);
        if (P.called_for() == j) la = add16(la, 0x32);
        if (la < 0x32) return -2;
        if (l8 < l6) {  // [BYTES seg13:0x7a0b-0x7a58]
            if (c.team(k) == 7) return -3;
            const std::int16_t a = add16(ship_sb(J, (pw::kHurt0 + 9 * k) < static_cast<int>(kShipRecordSize) ? pw::kHurt0 + 9 * k : pw::kHurt0), 2);
            const std::int16_t b = ship_sb(c.s(k), (pw::kHurt0 + 9 * j) < static_cast<int>(kShipRecordSize) ? pw::kHurt0 + 9 * j : pw::kHurt0);
            return a < b ? std::int16_t{-4} : std::int16_t{-5};
        }
        return static_cast<std::int16_t>(k);
    }
    return -1;  // [BYTES seg13:0x7b35]
}

namespace {

// frame#/10 (seg5:0x2b4, unsigned 32-bit) minus a sign-extended stamp, with the original's test
// "high word 0 and low word below n" [BYTES seg4:0x5aa1-0x5acb].
bool within(std::uint32_t frames, std::uint32_t div, std::int16_t stamp, std::uint16_t n) {
    const std::uint32_t q = frames / div;
    const std::uint32_t v = q - static_cast<std::uint32_t>(static_cast<std::int32_t>(stamp));
    return (v >> 16) == 0 && (v & 0xffffu) < n;
}

}  // namespace

// --- seg4:0x485c, the call to help a ship under attack ------------------------------------------
void after_choice(PilotCtx& c, int i, std::int16_t /*a*/) {
    Pilot P = c.p(i);
    const std::int16_t team = c.team(i);
    if (team == 7 || team == 6) return;  // [BYTES seg4:0x486f-0x4893]
    std::int16_t chosen = -1;            // [bp-0x12], kept across the j loop
    const int last = last_ship(c);
    for (int j = 0; j <= last; ++j) {    // [BYTES seg4:0x4cbb-0x4cf1]
        if (c.obj(kPoolShips, j).state != 0 || j == i || c.s(j).alive == 0) continue;
        bool skip = false;  // [bp-0x16]
        for (int k = 0; k <= last; ++k) {  // already helped [BYTES seg4:0x489e-0x48ca]
            const Pilot K = c.p(k);
            if ((K.order() == 5 || K.order() == 1) && K.order_rec() == j) {
                skip = true;
                break;
            }
        }
        if (team == 3 && c.team(j) != 3) skip = true;
        if (P.grudge(j) > 0) skip = true;
        if (P.memory_kind(j) > 0 && P.memory_kind(j) <= 5) skip = true;
        const Pilot J = c.p(j);
        if (J.goal_pool() == 14 && J.goal_rec() == i && J.goal_act() == 1) skip = true;
        for (int k = 1; k <= 5; ++k)  // i's bytes +0xf6 + 9j + k [BYTES seg4:0x4944-0x496a]
            if (ship_sb(c.s(i), pw::kEvents0 + 9 * j + k) > 5) skip = true;
        if (skip) continue;
        std::int16_t l8 = 10, l18 = 0;
        const ShipRecord& Js = c.s(j);
        if (Js.engine_health < 50) l18 = 1;
        if (J.goal_act() == 4) l18 = add16(l18, 1);
        std::int16_t hunters = 0, haters = 0;  // [bp-0x10], [bp-0x14]
        for (int k = 0; k <= last; ++k) {  // [BYTES seg4:0x49ac-0x4a4f]
            const Pilot K = c.p(k);
            if (c.obj(kPoolShips, k).state == 0 && k != i && k != j && c.s(k).alive != 0 && K.goal_pool() == 14 &&
                K.goal_rec() == j && K.goal_act() == 1) {
                l8 = add16(l8, idiv16(c.host.relation(i, k), 45));
                const std::int16_t st = c.host.strength(j, k);
                hunters = add16(hunters, 1);
                if (st < mul16(hunters, 40)) chosen = static_cast<std::int16_t>(j);
            }
            if (c.host.relation(k, j) < -50 && k != j && c.s(k).alive != 0) haters = add16(haters, 1);
        }
        if (chosen != -1) l18 = add16(l18, 1);
        if (hunters > 1) l18 = add16(l18, 1);
        if (hunters != 0) l18 = add16(l18, 1);
        if (add16(static_cast<std::int16_t>(P.cls()), static_cast<std::int16_t>(P.allies())) < 3) l18 = add16(l18, 1);
        if (l18 <= 1) continue;
        // [BYTES seg4:0x4a91-0x4c5e]
        if (cells_from(c.obj(kPoolShips, i), c.obj(kPoolShips, j)) < 1000) l8 = sub16(l8, 10);
        if (c.team(j) == team || team == 4) l8 = sub16(l8, 15);
        l8 = add16(l8, shl16(static_cast<std::int16_t>(P.allies()), 2));
        if (!(c.host.relation(i, j) < mul16(l8, 10))) {
            for (int k = 0; k < c.pools.in_use(2); ++k)  // defenders of j [BYTES seg4:0x4b13-0x4b41]
                if (c.host.defender_word(c.w, k, defw::kState) == 15 && c.host.defender_word(c.w, k, defw::kTargetPool) == 14 &&
                    c.host.defender_word(c.w, k, defw::kTargetRec) == j)
                    hunters = add16(hunters, 1);
            if (add16(haters, hunters) > 0) {
                if (hunters > 2) chosen = static_cast<std::int16_t>(j);
                std::int16_t v = add16(mul16(hunters, 9), 14);
                if (Js.gun_health < v || Js.thruster_health < v) chosen = static_cast<std::int16_t>(j);
                v = add16(add16(shl16(haters, 2), mul16(hunters, 10)), 0x15);
                if (v > Js.engine_health) chosen = static_cast<std::int16_t>(j);
                const std::int16_t r = c.host.relation(i, j);
                l8 = add16(l8, 15);
                if (mul16(sub16(l8, mul16(hunters, 6)), 10) > r || hunters == 0) {  // [BYTES seg4:0x4c2e-0x4c59]
                    if (haters > 2 && Js.engine_health < 0x23 && mul16(add16(l8, 10), 10) < c.host.relation(i, j))
                        chosen = static_cast<std::int16_t>(j);
                } else if (ship_sb(Js, pw::kClass) > 0 && ship_sb(Js, pw::kAllies) < 3) {  // [BYTES seg4:0x4bc1-0x4c2c]
                    if (hunters > 1) chosen = static_cast<std::int16_t>(j);
                    if (Js.gun_health < 0x1e || Js.thruster_health < 0x1e) chosen = static_cast<std::int16_t>(j);
                    if (Js.engine_health < 0x2d || !(mul16(add16(l8, 12), 10) >= c.host.relation(i, j)))
                        if (j == c.g.player) chosen = static_cast<std::int16_t>(j);
                }
            }
        }
        if (chosen < 0) continue;  // [BYTES seg4:0x4c61-0x4c65]
        if (help_answer(c, i, j) < -1) continue;  // seg13:0x78b8(i, j) [BYTES seg4:0x4c67-0x4c78]
        P.one_shot(1);  // [BYTES seg4:0x4c7a-0x4cb4]
        P.order(1);
        P.order_pool(14);
        P.order_rec(static_cast<std::int16_t>(j));
        P.order_by(static_cast<std::int16_t>(i));
        P.order_until(c.g.now + 18000);
        P.replan_at(c.g.now + 300);
        return;
    }
}

// --- seg4:0x59bc and seg4:0x8626, the player's activity estimate ------------------------------------
std::int16_t estimate_score(PilotCtx& c, int pool, int rec, int /*a*/) {
    WaveGlobals& g = c.g;
    const std::uint32_t now = g.now;
    std::int16_t l8 = 10, sc = 0;  // [bp-8], [bp-6]
    c.pg.hunter_head_on = 0;
    c.pg.attacked = (c.w.player_fired_time + 2000u > now) ? std::int16_t{1} : std::int16_t{0};  // `jbe` [BYTES seg4:0x8642-0x865a]
    std::int16_t att = c.pg.attacked;  // [bp-0x36]
    const Pilot Pl = c.p(g.player);
    if (Pl.goal_act() == 1 && c.w.player_fired_time + 3000u > now && Pl.goal_pool() == pool && Pl.goal_rec() == rec) {
        c.pg.attacked = 1;
        att = 1;
    }
    c.pg.capture_gate = 0;  // DGROUP:0x9688
    const ObjectRecord& O = c.obj(pool, rec);
    if (pool == 14 || O.capturable != 0) {  // [BYTES seg4:0x86a1-0x86c0]
        sc = 30;
    } else if (pool == 9 || (pool == 8 && pool8_word(c, rec, HazardEntryLayout::kKind) == 2) ||
               (pool == 2 && c.host.defender_word(c.w, rec, defw::kState) == 15)) {
        sc = 20;
    } else if (pool == 5) {
        sc = -200;
    }
    if (sc != 0 && att != 0) sc = add16(sc, 25);  // [BYTES seg4:0x86fc-0x8706]
    const ObjectRecord& me = c.obj(kPoolShips, g.player);
    std::int16_t dx = 0, dy = 0;
    const std::int16_t d = cells_between(O, me.x, me.y, dx, dy);  // [bp-0xe] [BYTES seg4:0x870a-0x873a]
    // The bearing of O from the player against the heading, in degrees [BYTES seg4:0x873d-0x8773]
    const std::int16_t dir = direction16(sub16(0, dy), sub16(0, dx));  // seg8:0x19b0(den -dx, num -dy)
    const std::int16_t t = mul16(sub16(me.frame, dir), 0x168);
    const std::int16_t ang = sar16(add16(t, t < 0 ? std::int16_t{0xf} : std::int16_t{0}), 4);
    const std::int32_t facing = sext(cos128(ang));  // [bp-0x24] seg6:0x720c
    const std::int32_t vx = sext(me.vx), vy = sext(me.vy);
    const std::int32_t speed = sext(magnitude(vx, vy));  // [bp-0x20] seg8:0x35d0
    std::int32_t q = 0;
    if (d == 0) {  // seg5:0x110 traps [DESIGN ADR 0016]
        guard_todo(pilot_log_once.estimate0, "the player on the scored object (a zero divisor)", "seg4:0x87ed");
    } else {
        q = div32(add32(mul32(vy, sext(dy)), mul32(vx, sext(dx))), sext(d));  // [BYTES seg4:0x87bb-0x87ed]
    }
    const std::int32_t closing = sub32(0, q);  // [bp-0x34] `neg ax; adc dx, 0; neg dx`
    // seg8:0x35d0 returns at least 1 [BYTES seg8:0x367b]; the guard keeps the port defined
    // [DESIGN ADR 0016].
    const std::int32_t approach =
        speed == 0 ? 0 : div32(shl32(closing, 7), speed);  // [bp-0x28] [BYTES seg4:0x87ff-0x8815]
    std::int16_t hits = 0, recent = 0, fresh = 0;  // [bp-0x1a], [bp-0x18], [bp-0x16]
    if (pool == 14) {  // the target ship's hit stamps +0x44 ... +0x4c [BYTES seg4:0x8824-0x88ab]
        const Pilot T(ship_or_zero<ThinkScratch>(c, rec, pilot_log_once.ship, "seg4:0x883c"));
        for (int k = 0; k < 5; ++k) {
            const std::int16_t st = T.hit_stamp(k);
            if (st == 0) continue;
            hits = add16(hits, 1);
            if (within(g.game_frames, 10, st, 0x24)) fresh = add16(fresh, 1);
            if (within(g.game_frames, 10, st, 0x12c)) recent = add16(recent, 1);
        }
    } else {  // the hit history DGROUP:0x938a/0x9392/0x937a [BYTES seg4:0x88ad-0x8936]
        for (int k = 0; k < 8; ++k) {
            const std::int16_t hp = static_cast<std::int8_t>(c.w.hit_pool[static_cast<std::size_t>(k)]);
            const std::int16_t hr = static_cast<std::int8_t>(c.w.hit_rec[static_cast<std::size_t>(k)]);
            if (hp != pool) continue;
            if (hr != rec && pool != 3) continue;
            const std::int16_t st = c.w.hit_stamp[static_cast<std::size_t>(k)];
            if (st == 0) continue;
            hits = add16(hits, 1);
            if (within(g.game_frames, 10, st, 0x24)) fresh = add16(fresh, 1);
            if (within(g.game_frames, 10, st, 0x12c)) recent = add16(recent, 1);
        }
    }
    if (att != 0) {  // [BYTES seg4:0x893a-0x8997]
        std::int16_t v = shl16(add16(add16(sub16(recent, 3), sub16(recent, 3)), hits), 2);
        v = add16(v, lo16(div32(facing, 2)));
        v = add16(v, lo16(div32(approach, 8)));
        v = add16(v, mul16(fresh, 0xb));
        sc = add16(sc, v);
        if (hits == 0) sc = sub16(sc, 30);
        if (hits == 1) sc = sub16(sc, 15);
        if (recent == 0) sc = sub16(sc, 15);
    } else {  // [BYTES seg4:0x899a-0x8a7c]
        const std::int16_t base = add16(lo16(div32(approach, 3)), lo16(div32(facing, 5)));
        std::int16_t v = add16(base, add16(recent, recent));
        v = add16(v, mul16(fresh, 3));
        v = add16(v, hits);
        sc = add16(sc, v);
        if (pool == 12 && approach > 0x4b && facing > 0x4b) sc = add16(sc, add16(base, 10));
        bool close_in = approach > 0x69 || facing > 0x69 || (approach > 0x50 && facing > 0x50) ||
                    (approach > 0x37 && facing > 0x37 && O.capturable == 1);
        if (close_in && d < 0x168) {
            c.pg.capture_gate = 1;
            if (O.capturable == 1) sc = add16(sc, add16(lo16(div32(approach, 3)), lo16(div32(facing, 5))));
        }
    }
    // A ship hunting the player, met head on [BYTES seg4:0x8a7f-0x8ae2]
    if (approach < -0x3c && facing < -0x46 && closing < -0x1e && pool == 14) {
        const Pilot T(ship_or_zero<ThinkScratch>(c, rec, pilot_log_once.ship, "seg4:0x8a9a"));
        if (T.goal_pool() == 14 && T.goal_rec() == g.player &&
            (T.goal_act() == 1 ||
             (T.order() >= 2 && T.order() <= 4 && T.order_pool() == 14 && T.order_rec() == g.player))) {
            c.pg.hunter_head_on = 1;
            att = 0;
            sc = add16(sc, sub16(25, lo16(closing)));
        }
    }
    sc = add16(sc, pool == 12 ? add16(idiv16(d, -7), 0x37) : add16(idiv16(d, -10), 0x28));  // [BYTES seg4:0x8ae5-0x8b05]
    if (Pl.est_pool() == pool && Pl.est_rec() == rec && sc > 0) l8 = 12;
    if (Pl.order() >= 2 && Pl.order() <= 4 && Pl.order_pool() == pool && Pl.order_rec() == rec) sc = add16(sc, 15);
    std::int16_t mp = -1, mr = -1;
    c.host.target_mark(mp, mr);
    if (pool == mp && rec == mr) sc = add16(sc, 30);
    return idiv16(mul16(l8, sc), 10);  // `imul; cwd; idiv` keeps the low word [BYTES seg4:0x8b69-0x8b73]
}

std::int16_t player_estimate(PilotCtx& c) {
    WaveGlobals& g = c.g;
    Pilot P = c.p(g.player);
    bool none = true;  // [bp-0x2c]
    if (P.order() == 1) {  // [BYTES seg4:0x59fa-0x5a3b]
        for (int j = 0; j <= last_ship(c); ++j) {
            const Pilot J = c.p(j);
            if (J.goal_pool() == P.order_pool() && J.goal_rec() == P.order_rec()) none = false;
        }
    }
    greed_level(c);  // seg4:0x84de [BYTES seg4:0x5a3e]
    if (P.order() >= 2 && P.order() <= 4) {  // [BYTES seg4:0x5a41-0x5b3c]
        none = false;
        bool on = false;
        if (P.est_pool() == P.order_pool()) {
            if (P.est_rec() == P.order_rec())
                on = true;
            else if (P.est_pool() == 9 && c.rng.rand() % 5 == 1)
                on = true;
        }
        if (on && P.est_act() == 1) {
            P.order(add16(P.order(), 1));
            if (P.order_pool() == 14 && within(g.game_frames, 10, ship_or_zero<ThinkScratch>(c, P.order_rec(), pilot_log_once.ship, "seg4:0x5ab1").hit_stamps[2], 0x28))
                P.order(4);
            if (P.order() >= 4) {
                if (P.order_by() != g.player) {
                    bidding_report(c, P.order_by());  // seg13:0x7b40 (pilot_orders.h) [BYTES seg4:0x5ae9-0x5aed]
                } else if (P.order_pool() == 14) {
                    const Pilot T(ship_or_zero<ThinkScratch>(c, P.order_rec(), pilot_log_once.ship, "seg4:0x5b0e"));
                    if (T.order() == 2 && T.order_rec() == g.player && T.order_by() == P.order_rec())
                        c.host.message(g.player, P.order_pool(), P.order_rec(), 0x1f);
                }
                P.order(0);
            }
        }
    }
    if (P.order() != 0) {  // [BYTES seg4:0x5b42-0x5b99]
        bool drop = false;
        if (!(P.order_until() + 20000u >= g.now)) {
            const std::int16_t st = ship_or_zero<ThinkScratch>(c, P.order_rec(), pilot_log_once.ship, "seg4:0x5b71").hit_stamps[0];
            if (!within(g.game_frames, 10, st, 0x1a)) drop = true;  // `cmp cx, 0x19; ja`
            else if (none) drop = true;
        } else if (none) {
            drop = true;
        }
        if (drop) P.order(-1);
    }
    if (P.order() == -1) P.order(0);  // [BYTES seg4:0x5b9f-0x5bac]
    // The best candidate [BYTES seg4:0x5bb2-0x5c73]
    std::int16_t best = -40;
    std::int16_t bp_ = 0, br = 0;
    // [bp-0x2e], [bp-0x30], [bp-0x32]: written only by a candidate that beats -40; the original
    // leaves the stack's word otherwise (pitfalls.md), the port 0 [DESIGN ADR 0016].
    std::int16_t best_attacked = 0, best_head_on = 0, best_capture_gate = 0;
    const int nvis = c.host.visible_count();
    for (int k = 0; k < nvis; ++k) {
        std::int8_t vp = 0, vr = 0;
        c.host.visible_entry(k, vp, vr);
        if (vp == 14 && vr == g.player) continue;
        const std::int16_t s = estimate_score(c, vp, vr, 1);
        if (s > best) {
            best = s;
            bp_ = vp;
            br = vr;
            best_attacked = c.pg.attacked;
            best_head_on = c.pg.hunter_head_on;
            best_capture_gate = c.pg.capture_gate;
        }
    }
    for (int k = 0; k < g.gates; ++k) {
        const std::int16_t r = add16(shl16(static_cast<std::int16_t>(k), 1), 1);
        const std::int16_t s = estimate_score(c, 12, r, 1);
        if (s > best) {
            best = s;
            bp_ = 12;
            br = r;
            best_attacked = c.pg.attacked;
            best_head_on = c.pg.hunter_head_on;
            best_capture_gate = c.pg.capture_gate;
        }
    }
    if (best == -40)  // no candidate wrote [bp-0x2e]: the original stores a stale stack word
        guard_todo(pilot_log_once.help, "seg4:0x59bc's [bp-0x2e] unwritten: DGROUP:0x9686 = 0 (ADR 0016)",
                   "seg4:0x5c75");
    c.pg.attacked = best_attacked;  // [BYTES seg4:0x5c75-0x5c78]
    if (!(best > 0) && (best_attacked != 0 || !(best > -40))) {  // [BYTES seg4:0x5c7b-0x5c8b]
        P.est_app(0);  // [BYTES seg4:0x5d71-0x5d92]
        P.est_pool(8);
        P.est_rec(0);
        P.est_act(3);
        P.est_app(2);
        return 0;
    }
    P.est_pool(bp_);  // [BYTES seg4:0x5c8f-0x5ca5]
    P.est_rec(br);
    P.est_app(2);
    if (c.pg.attacked == 0 && bp_ == 14) {  // [BYTES seg4:0x5cab-0x5cf9]
        const ShipRecord& T = ship_or_zero<ThinkScratch>(c, br, pilot_log_once.ship, "seg4:0x5cb7");
        // T's grudge byte against the player, +0xc2 + player of T (`imul si, rec, 0x15a; mov bx,
        // player`) [BYTES seg4:0x5ce8-0x5cf7]
        if ((T.hit_stamps[1] != 0 && within(g.game_frames, 36, T.hit_stamps[1], 10)) || ship_sb(T, pw::kGrudge0 + g.player) > 2)
            c.pg.attacked = 1;
    }
    if (c.pg.attacked != 0) {
        P.est_act(1);
    } else if ((c.obj(bp_, br).capturable != 0 || bp_ == 12) && best_capture_gate != 0) {
        P.est_act(2);
    } else if (best_head_on != 0) {
        P.est_act(4);
        P.est_app(5);
    } else {
        P.est_act(3);
    }
    return best;
}

}  // namespace is::world
