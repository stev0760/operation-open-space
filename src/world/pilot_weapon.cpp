// The computer pilot's weapon choice seg4:0x6e70 with its scorer seg4:0x6a78 (pilot_think.h).
// Portable.
#include "world/pilot_think.h"

#include "base/arith16.h"
#include "world/pilot_guards.h"
#include "world/pilot_think_internal.h"
#include "world/world.h"

namespace is::world {

// --- seg4:0x6a78 and seg4:0x6e70, the weapon choice -----------------------------------------------
std::int16_t weapon_score(PilotCtx& c, int i, int k) {
    ShipRecord& S = c.s(i);
    Pilot P(S);
    const std::int16_t w = ship_sb(S, pw::kWeapon0 + k);  // [bp-4]
    const std::int16_t gp = P.goal_pool(), gr = P.goal_rec();
    auto W = [&](int off) { return c.host.weapon_word(w, off); };
    if (W(ww::kPilotGrade) == 0) return -2000;  // [BYTES seg4:0x6aa4-0x6ab1]
    if (gp != 14) {
        if (ship_sb(S, pw::kWeaponCount0 + k) < 14 && c.host.weapon_word(ship_sb(S, pw::kWeapon0 + k), ww::kKind) != 0) return -2000;
        if (W(ww::kW2c) > 3) return -2000;
    }
    std::int16_t sc = 0;  // [bp-0x16]
    std::int16_t rel = -100, str = 100;  // [bp-0x10], [bp-0x12]
    if (gp == 14) {
        rel = c.host.relation(i, gr);
        str = c.host.strength(i, gr);
    }
    std::int16_t want = rel < 0 ? std::int16_t{8} : std::int16_t{6};  // [bp-0x14] [BYTES seg4:0x6b25-0x6b37]
    if (rel < -60) want = add16(want, 1);
    if (rel > 60) want = sub16(want, 1);
    if (rel < -270) want = add16(want, 1);
    if (rel > 250) want = sub16(want, 1);
    want = sub16(want, static_cast<std::int16_t>(P.cls()));
    if (str < 60) want = add16(want, 1);
    if (str < 25) want = add16(want, 1);
    const std::int16_t team = c.team(i);
    if (team == 3 || team == 1 || team == 4) want = add16(want, 2);
    {
        const int off = pw::kFight0 + gr;  // byte +0x13e + goal rec
        std::int8_t f = 0;
        if (off >= 0 && off < static_cast<int>(kShipRecordSize))
            f = ship_sb(S, off);
        else
            guard_todo(pilot_log_once.grudge, "a fight byte past the ship record", "seg4:0x6bac");
        want = sub16(want, static_cast<std::int16_t>(static_cast<std::int8_t>(f / 2)));
    }
    if (P.order() == 3 || P.order() == 4) want = add16(want, 2);
    if (W(ww::kPilotGrade) < want) {  // [BYTES seg4:0x6bcb-0x6bea]: += (3·(W − want)) / 4 toward zero
        const std::int16_t t = mul16(sub16(W(ww::kPilotGrade), want), 3);
        want = add16(want, sar16(add16(t, t < 0 ? std::int16_t{3} : std::int16_t{0}), 2));
    }
    if (gp == 14 && ship_or_zero<ThinkScratch>(c, gr, pilot_log_once.ship, "seg4:0x6bf8").tumbling != 0 && W(ww::kTumbles) == 0) sc = add16(sc, 7);
    if (W(ww::kTumbles) != 0 && gp != 14) return 0;
    if (W(ww::kPilotGrade) < 3) return 0;
    if (sub16(W(ww::kPilotGrade), 3) > want) return 0;
    const std::int16_t r = static_cast<std::int16_t>(c.rng.rand() % 3);  // [BYTES seg4:0x6c3f-0x6c63]
    sc = add16(sc, add16(sub16(r, abs16(sub16(want, W(ww::kPilotGrade)))), 12));
    if (w == 2) {  // heavy rocks and posts near the ship [BYTES seg4:0x6c6e-0x6d47]
        std::int16_t n = 0;
        for (int pool : {3, 8}) {
            for (int q = 0; q < c.pools.in_use(pool); ++q) {
                const ObjectRecord& R = c.obj(pool, q);
                if (R.state != 0 || !(R.mass > 0x1f4)) continue;
                if (!(cells_from(R, c.obj(kPoolShips, i)) < 0x140)) continue;
                n = add16(n, 1);
                if (n > 1) break;
            }
        }
        if (n == 0) return 0;
        if (n > 1) sc = add16(sc, 2);
    }
    if (P.goal_act() == 4) {  // [BYTES seg4:0x6d4b-0x6d71]
        if (W(ww::kLaunch) == 2) sc = add16(sc, 12);
        if (W(ww::kLaunch) == 3) sc = add16(sc, 7);
    }
    if (S.fuel < 250 && W(ww::kFuel) != 0) {  // [BYTES seg4:0x6d75-0x6dbe]
        sc = sub16(sc, 2);
        if (S.fuel < 0x4b) sc = sub16(sc, 2);
        if (W(ww::kFuel) > 0x32) sc = sub16(sc, 2);
        if (add16(W(ww::kFuel), W(ww::kFuel)) > S.fuel) return 0;
    }
    if (W(ww::kW2c) != 0 && mul16(add16(W(ww::kW2c), 5), 5) > S.engine_health) {  // [BYTES seg4:0x6dc2-0x6dfd]
        sc = sub16(sc, W(ww::kW2c));
        if (add16(mul16(W(ww::kW2c), 3), 0xd) > S.engine_health || gp != 14) return -100;
    }
    if (sc > 0 && W(ww::kTumbles) != 0 && gp == 14) {  // [BYTES seg4:0x6dff-0x6e62]
        if (P.wait2() > 0) return 0;
        if (P.goal_act() == 4) sc = add16(sc, 3);
        if (str > 0xfa) return 0;
        const int off = pw::kFight0 + gr;
        const std::int8_t f = (off >= 0 && off < static_cast<int>(kShipRecordSize)) ? ship_sb(S, off) : std::int8_t{0};
        if (f < 0) sc = add16(sc, sub16(3, add16(f, f)));
    }
    return sc;
}

void choose_weapon(PilotCtx& c, int i) {
    ShipRecord& S = c.s(i);
    Pilot P(S);
    P.weapon_class(0);  // [BYTES seg4:0x6e8a]
    if (static_cast<std::int8_t>(S.slots) <= 1) return;  // [BYTES seg4:0x6e99-0x6e9e]
    std::int16_t best = -1000, bk = -1;  // [bp-6], [bp-8]
    for (int k = 1; k < static_cast<std::int8_t>(S.slots); ++k) {  // [BYTES seg4:0x6ea2-0x6f14]
        if (!(ship_sb(S, pw::kWeaponCount0 + k) > 0)) continue;
        std::int16_t sc = 0;
        if (P.goal_pool() == 0 && static_cast<std::int8_t>(c.obj(0, P.goal_rec()).flame) < 0 && ship_sb(S, pw::kWeapon0 + k) == 5)
            sc = 10000;
        else
            sc = weapon_score(c, i, k);
        if (sc > best) {
            bk = static_cast<std::int16_t>(k);
            best = sc;
        }
    }
    auto select = [&](std::int16_t k) {  // [BYTES seg4:0x6f1c-0x7002]
        const std::int16_t cls = c.host.weapon_word(ship_sb(S, pw::kWeapon0 + k), ww::kLaunch);
        P.weapon_class(cls == 2 ? 2 : cls == 3 ? 3
                                               : 1);
        S.weapon_slot = k;
    };
    if (best > 0) {
        select(bk);
    } else if (best == -100) {  // the cheapest affordable slot [BYTES seg4:0x6f5c-0x6fbc]
        std::int16_t cheap = 100;
        for (int k = 1; k < static_cast<std::int8_t>(S.slots); ++k) {
            if (ship_sb(S, pw::kWeaponCount0 + k) < 0) continue;
            const std::int8_t w = ship_sb(S, pw::kWeapon0 + k);
            if (!(c.host.weapon_word(w, ww::kFuel) < S.fuel)) continue;
            if (!(c.host.weapon_word(w, ww::kW2c) < cheap)) continue;
            cheap = c.host.weapon_word(w, ww::kW2c);
            bk = static_cast<std::int16_t>(k);
        }
        if (cheap < 100) {
            select(bk);
        } else {
            S.weapon_slot = 0;
            P.weapon_class(1);
        }
    } else {
        S.weapon_slot = 0;  // the gun [BYTES seg4:0x7008-0x7013]
        P.weapon_class(1);
    }
    if (i == c.g.player) c.host.weapon_display();  // seg11:0x2f8c [BYTES seg4:0x7018-0x7020]
}

}  // namespace is::world
