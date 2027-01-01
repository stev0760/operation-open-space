// The purchase-applier seg16:0x3784 and its helpers (purchases.h). Every address below is
// INSPACE.EXE; the verdicts are work/analysis/m4/s3-visit-verify.md's.
#include "world/purchases.h"

#include <optional>

#include "gfx/ship_flame.h"
#include "world/design_words.h"
#include "world/missile.h"
#include "world/new_body.h"
#include "world/player_sheet.h"
#include "world/record_bytes.h"
#include "world/record_checks.h"
#include "world/rescale.h"
#include "world/roster.h"
#include "world/ship_entry.h"
#include "world/weapon_load.h"
#include "world/world.h"
#include "shell/rng.h"

namespace is::world {

void Shop::clear_flags() {
    // seg16:0x5b24's clears and seg16:0x3784's end: 0x957f, 0x9541, 0x953f, 0x9540, 0x953e,
    // 0x9542 + w and 0x9564 + w (w = 1 ... 26), 0x955d ... 0x9562 and 0x9563 [BYTES
    // seg16:0x3a99-0x3b02] (verified claim 82).
    basic = wing = refuel = double_guns = new_body = unify = 0;
    bought.fill(0);
    sold.fill(0);
    powerup.fill(0);
}

std::int32_t credit_of(const ShipRecord& s) {
    return s.credit.get_signed();
}
void set_credit(ShipRecord& s, std::int32_t v) {
    s.credit.set(static_cast<std::uint32_t>(v));
}
void charge(ShipRecord& s, std::int16_t cost) {
    // dword -= (int32)(int16)cost, `cdq`-less sign extension through `sbb` [BYTES seg16:0x37f8
    // seg16:0x3800].
    set_credit(s, static_cast<std::int32_t>(static_cast<std::uint32_t>(credit_of(s)) -
                                            static_cast<std::uint32_t>(static_cast<std::int32_t>(cost))));
}
std::int16_t& system_word(ShipRecord& s, int k) { return s.roster_word(k); }

namespace {

ObjectRecord& object_of(PurchaseCtx& c, int ship) { return c.w.pools.rec(c.w.roles.ships, ship); }
std::int16_t row(PurchaseCtx& c, const ShipRecord& s, int k) {
    return c.h.design_word(s.design_index, desw::kLampRow + 2 * k);  // DGROUP:0x96f4 + 2k
}

// The gun flags' common tail of seg16:0x3468 [BYTES seg16:0x3529-0x3714].
void gun_flags(PurchaseCtx& c, ShipRecord& S) {
    S.barrels = S.guns;  // `barrels` = +0x0a [BYTES seg16:0x352e seg16:0x3532]
    const std::int16_t r3 = row(c, S, 3);
    if (S.wing0 != 0)
        S.barrel0_alive = 1;  // [BYTES seg16:0x353f]
    else if (r3 == 3)
        S.barrel0_alive = 0;  // [BYTES seg16:0x36ab]
    if (S.wing1 != 0)
        S.barrel1_alive = 1;  // [BYTES seg16:0x36bc]
    else if (r3 == 3)
        S.barrel1_alive = 0;  // [BYTES seg16:0x36d5]
    if (S.guns == 1 || (S.wing0 == 0 && S.wing1 == 0 && r3 == 3)) {
        S.barrel0_alive = 1;  // [BYTES seg16:0x3706]
        S.barrels = 1;            // [BYTES seg16:0x370b]
    }
}

}  // namespace

void remove_slot(ShipRecord& s, int j) {
    // [BYTES seg16:0x391c-0x3974] (verified claim 79); the same shape in seg16:0x3f88
    // [BYTES seg16:0x3f9c-0x3fca].
    s.weapon[static_cast<std::size_t>(j)] = 0;
    s.weapon_count[static_cast<std::size_t>(j)] = 0;
    for (int m = j; m < 9; ++m) {
        s.weapon[static_cast<std::size_t>(m)] = s.weapon[static_cast<std::size_t>(m + 1)];
        s.weapon_count[static_cast<std::size_t>(m)] = s.weapon_count[static_cast<std::size_t>(m + 1)];
    }
    s.weapon[9] = 0;        // +0xc1 [BYTES seg16:0x3fc6]
    s.weapon_count[9] = 0;  // +0xb7 [BYTES seg16:0x3fca]
}

// ---- seg16:0x3468(ship, k) -----------------------------------------------------------------------
std::int16_t repair_system(PurchaseCtx& c, int ship, int k) {
    ShipRecord& S = c.w.ship(ship);
    // The early return 0: no new body and design row k = -1, unless k = 3 with the sheet DC
    // DGROUP:0x3a38 + 2·ship = 0 (verified claim 89, CORRECTED) [BYTES seg16:0x3477-0x34a9].
    if (c.s.new_body == 0 && row(c, S, k) == -1) {
        if (k != 3 || c.h.sheet_dc(ship)) return 0;
    }
    // k = 0 below 40: the rating dword DGROUP:0x5078 = lo32((sys + 200)·rating) / 300, `imul
    // ecx` then `cdq; idiv` of the low dword [BYTES seg16:0x34ac-0x34e0].
    if (k == 0 && system_word(S, 0) < 40) {
        const std::int32_t a = static_cast<std::int32_t>(add16(system_word(S, 0), 200));
        const std::uint32_t prod = static_cast<std::uint32_t>(a) * c.w.rating;
        const std::int32_t lo = Dword{static_cast<std::uint16_t>(prod), static_cast<std::uint16_t>(prod >> 16)}.get_signed();
        c.w.rating = static_cast<std::uint32_t>(lo / 300);
    }
    const std::int16_t cost = sub16(100, system_word(S, k));  // [BYTES seg16:0x34e4-0x34f5]
    if (c.restored == 0) system_word(S, k) = 100;             // [BYTES seg16:0x34f8-0x34ff]
    S.alive = 1;  // `alive` [BYTES seg16:0x350a]
    if (k == 1) S.gun_interval.set(2);  // the gun interval [BYTES seg16:0x3520] (verified claim 90)
    if (k == 3) {
        if (c.s.new_body != 0) {
            // [BYTES seg16:0x3547-0x35d8] (verified claim 92)
            c.h.designs_begin();
            const std::string name =
                ship == c.w.player ? c.h.ini_main_ship() : c.h.design_name(S.design_index);
            c.h.set_body(ship, c.h.body_index(name));
            c.h.designs_end();
        } else {
            // [BYTES seg16:0x35db-0x3696]
            ObjectRecord& o = object_of(c, ship);
            S.w20 = sub16(o.size, 2);                       // [BYTES seg16:0x35f7]
            S.w22 = 1;                                      // [BYTES seg16:0x35fb]
            o.mass = c.h.design_word(S.design_index, desw::kMass);  // DGROUP:0x9704 [BYTES seg16:0x3607]
            const std::int8_t wing0 = s8(S.wing0), wing1 = s8(S.wing1);
            S.wing0 = 0;               // [BYTES seg16:0x3621]
            c.h.build_sheet(ship);     // seg14:0x11a8 [BYTES seg16:0x362b]
            object_of(c, ship).src_dc = c.h.sheet_dc_word(ship);  // [BYTES seg16:0x3636-0x3645]
            if (c.restored != 0) {     // [BYTES seg16:0x3649-0x365a]
                S.wing0 = lo8(wing0);
                S.wing1 = lo8(wing1);
            }
            if (S.roster_index >= 0) {  // [BYTES seg16:0x365e-0x3692]
                c.h.set_roster_byte(S.roster_index, rosw::kWing0, S.wing0);
                c.h.set_roster_byte(S.roster_index, rosw::kWing1, S.wing1);
            }
        }
    }
    gun_flags(c, S);
    c.h.rate(ship);  // seg13:0x33d6 [BYTES seg16:0x3714]
    return mul16(idiv16(cost, 10), 10);  // `cdq; idiv cx; imul ax, 10` [BYTES seg16:0x371a-0x3723]
}

// ---- seg16:0x3730(ship, slot) --------------------------------------------------------------------
std::int16_t reload_slot(PurchaseCtx& c, int ship, int slot) {
    ShipRecord& S = c.w.ship(ship);
    const std::int8_t a = static_cast<std::int8_t>(S.weapon_count[static_cast<std::size_t>(slot)]);
    if (a == -1) return 0;  // [BYTES seg16:0x3746-0x374f] (verified claim 87, CORRECTED)
    const std::int16_t cost = mul16(sub16(a, 20), -10);
    S.weapon_count[static_cast<std::size_t>(slot)] = 20;  // [BYTES seg16:0x375b]
    S.weapon_count[0] = 0xff;                              // slot 0's +0xae [BYTES seg16:0x3766]
    return mul16(idiv16(cost, 10), 10);                    // [BYTES seg16:0x376b-0x3779]
}

// ---- seg16:0x3e80(ship) --------------------------------------------------------------------------
std::int16_t refuel_ship(PurchaseCtx& c, int ship) {
    ShipRecord& S = c.w.ship(ship);
    const std::int16_t tank = c.h.design_word(S.design_index, desw::kTank);  // DGROUP:0x96f0
    const std::int16_t cost = idiv16(sub16(tank, S.fuel), 7);          // [BYTES seg16:0x3e8e-0x3e99]
    if (c.restored == 0) S.fuel = tank;                                // [BYTES seg16:0x3e9f-0x3eae]
    return mul16(idiv16(cost, 10), 10);                                // [BYTES seg16:0x3eb5-0x3ec0]
}

// ---- seg16:0x3ece(ship) --------------------------------------------------------------------------
std::int16_t double_guns(PurchaseCtx& c, int ship) {
    ShipRecord& S = c.w.ship(ship);
    if (S.guns == 2) return 0;  // [BYTES seg16:0x3ede-0x3ee7]
    S.guns = 2;                // [BYTES seg16:0x3ef2]
    S.barrels = 2;             // [BYTES seg16:0x3ef6]
    const std::int16_t r3 = row(c, S, 3);
    S.barrel0_alive = (S.wing0 != 0 || r3 != 3) ? 1 : 0;  // [BYTES seg16:0x3efa-0x3f1e]
    S.barrel1_alive = (S.wing1 != 0 || r3 != 3) ? 1 : 0;  // [BYTES seg16:0x3f28-0x3f4d]
    if (S.wing0 == 0 && S.wing1 == 0 && r3 == 3) {                            // [BYTES seg16:0x3f57-0x3f78]
        S.barrels = 1;
        S.barrel0_alive = 1;
    }
    return 250;  // [BYTES seg16:0x3f7d]
}

// ---- seg16:0x3f88(ship) --------------------------------------------------------------------------
std::int16_t unify_forces(PurchaseCtx& c, int ship) {
    (void)ship;  // the PLAYER is changed, whatever ship is served (verified claim 84)
    ShipRecord& P = c.w.ship(c.w.player);
    for (int w = 24; w <= 25; ++w) {  // [BYTES seg16:0x3f95 seg16:0x3fd1]
        for (int j = 1; static_cast<std::int8_t>(P.slots) > j; ++j) {  // [BYTES seg16:0x3fe1-0x3ffc]
            if (static_cast<std::int8_t>(P.weapon[static_cast<std::size_t>(j)]) == w) {
                remove_slot(P, j);  // [BYTES seg16:0x3ffe-0x3fca]
                break;
            }
        }
    }
    P.slots = static_cast<std::uint8_t>(P.slots - 2);  // even when neither was found [BYTES seg16:0x4016]
    c.h.load_weapon(c.w.player, 26);                              // seg12:0x6d64(player, 26) [BYTES seg16:0x4021]
    return 250;
}

// ---- seg16:0x4030(ship, k) -----------------------------------------------------------------------
std::int16_t powerup(PurchaseCtx& c, int ship, int k) {
    ShipRecord& S = c.w.ship(ship);
    const int idx = S.roster_index;
    // The byte +0x32 + k += 1 before the index test, so index -1 writes 0x7c before the base
    // (verified claim 85) [BYTES seg16:0x405e seg16:0x4065 seg16:0x4069].
    const std::int8_t b = static_cast<std::int8_t>(c.h.roster_byte(idx, rosw::kPowerup + k) + 1);
    c.h.set_roster_byte(idx, rosw::kPowerup + k, static_cast<std::uint8_t>(b));
    if (idx != -1) {
        // `turn` +0x14 = seg5:0x110(1200·D, ((int16)((roster +0x33 + 10)·10) · thrust) / 100),
        // D = design word DGROUP:0x96f2 (verified claim 86) [BYTES seg16:0x406e-0x40ad].
        const std::int16_t thrusters = static_cast<std::int8_t>(c.h.roster_byte(idx, rosw::kThrustersPowerup));
        const std::int32_t q = static_cast<std::int32_t>(mul16(add16(thrusters, 10), 10)) *
                               static_cast<std::int32_t>(S.thrust) / 100;
        const std::int32_t n = 1200 * static_cast<std::int32_t>(c.h.design_word(S.design_index, desw::kTurnBase));
        if (q != 0) S.turn = lo16(div32(n, q));  // a zero divisor traps in the original [DESIGN]
    }
    return k > 1 ? mul16(add16(b, 1), 100) : mul16(add16(b, 3), 100);  // [BYTES seg16:0x40ad]
}

// ---- seg16:0x3b18(ship, mode) --------------------------------------------------------------------
// The computer ships' shop [BYTES seg16:0x3b26-0x3e72] (verified claims 93-97). rand() draws:
// one rand() % 3 when the budget B > 100 (seg16:0x3c8f), then ten rand() % 20 + 1 for r = 0 with
// B >= 700 (seg16:0x3d52) or three rand() % 6 for r = 1 with B >= 400 and a roster record
// (seg16:0x3da2). The player's own visit in a player game returns before any draw. [M5: the
// computer ships' visits are M5; the routine is ported whole because seg14:0xd32's mode-1 pass
// runs it for every fresh ship and its draws move the generator.]
void computer_shop(PurchaseCtx& c, int ship, int mode) {
    Shop& s = c.s;
    ShipRecord& S = c.w.ship(ship);
    if (mode != 2) {
        // 0x9563, 0x9541, 0x953f, 0x9540, 0x953e; 0x9542 + w and 0x9564 + w for w = 1 ... 26;
        // 0x955d + k for k = 0 ... 5. UNIFY 0x957f is not cleared here
        // [BYTES seg16:0x3b26-0x3b6c].
        s.basic = s.wing = s.refuel = s.double_guns = s.new_body = 0;
        for (int w = 1; w <= kShopWeapons; ++w) {
            s.bought[static_cast<std::size_t>(w)] = 0;
            s.sold[static_cast<std::size_t>(w)] = 0;
        }
        s.powerup.fill(0);
    }
    if (c.restored != 0 && ship == c.w.player) return;
    if (s.alive == 0 && mode == 0) {
        s.new_body = 1;
        return;
    }
    if (ship == c.w.player && c.player_game) return;
    std::int32_t B = credit_of(S);
    if (system_word(S, 0) < 60 || system_word(S, 2) < 40) {
        s.basic = 1;
        for (int k = 0; k < 3; ++k) {  // no lamp-row test
            const std::int16_t cst = sub16(100, system_word(S, k));
            s.cost = add16(s.cost, cst);
            B -= cst;
        }
    }
    const std::int16_t tank = c.h.design_word(S.design_index, desw::kTank);
    if ((idiv16(tank, 5) > S.fuel && c.w.pool4 < 7) || idiv16(tank, 12) > S.fuel) {
        s.refuel = 1;
        const std::int16_t cst = mul16(idiv16(sub16(tank, S.fuel), 70), 10);
        s.cost = add16(s.cost, cst);
        B -= cst;
    }
    if (B > 100) {  // signed dword [BYTES seg16:0x3c60]
        if (c.w.wave > 2 && S.guns < 2) {
            s.double_guns = 1;
            s.cost = add16(s.cost, 250);
            B -= 250;
        }
        const int r = c.h.rand() % 3;  // [BYTES seg16:0x3c8f]
        if (r == 0 && B >= 700) {
            for (int i = 0; i < 10; ++i) {
                const int w = c.h.rand() % 20 + 1;  // [BYTES seg16:0x3d52]
                if (c.plus == 0 && c.W.word(w, ww::kStandardWeapon) != -1) continue;
                bool owned = false;
                for (int j = 1; j < static_cast<std::int8_t>(S.slots); ++j)
                    if (static_cast<std::int8_t>(S.weapon[static_cast<std::size_t>(j)]) == w) owned = true;
                std::int16_t cst = 0;
                if (!owned) {
                    cst = c.W.word(w, ww::kPrice);
                } else {
                    // The ammo of slot i, the try index, not the slot found (verified claim 95)
                    // [BYTES seg16:0x3d03-0x3d0b].
                    const std::int8_t a = i < 10 ? static_cast<std::int8_t>(S.weapon_count[static_cast<std::size_t>(i)]) : 0;
                    if (a == -1 || a >= 20) continue;
                    cst = mul16(sub16(20, a), 10);
                }
                if (cst <= B) {
                    s.bought[static_cast<std::size_t>(w)] = 1;
                    B -= cst;
                    s.cost = add16(s.cost, cst);
                }
            }
        } else if (r == 1 && B >= 400 && S.roster_index >= 0) {
            for (int i = 0; i < 3; ++i) {
                const int k = c.h.rand() % 6;  // [BYTES seg16:0x3da2]
                const std::int8_t b = static_cast<std::int8_t>(c.h.roster_byte(S.roster_index, rosw::kPowerup + k));
                const std::int16_t cst = add16(mul16(add16(b, 2), 100), k < 2 ? 200 : 0);
                if (cst <= B && b < 5 && (k < 5 || row(c, S, 3) != -1)) {
                    s.powerup[static_cast<std::size_t>(k)] = static_cast<std::uint8_t>(s.powerup[static_cast<std::size_t>(k)] + 1);
                    B -= cst;
                    s.cost = add16(s.cost, cst);
                }
            }
        }
    }
    // The ship's credit, not the budget; design word DGROUP:0x96fc and system word +0x2e
    // (verified claim 97) [BYTES seg16:0x3e4c seg16:0x3e6e].
    if (credit_of(S) > 250 && c.h.design_word(S.design_index, desw::kCellSide) != -1 &&
        (S.wing0 == 0 || S.wing1 == 0)) {
        s.wing = 1;
        s.cost = add16(s.cost, sub16(100, S.w2e));
    }
}

// ---- seg16:0x3784(ship, mode) --------------------------------------------------------------------
void apply_purchases(PurchaseCtx& c, int ship, int mode) {
    // A ship outside the eight, or without its object: the original compares the ship with the
    // player and nothing else, and its helpers index the ship record, the ship pool, the system
    // words and the sheet word by it; the first read of the ship pool's record -1 faults [BYTES
    // seg16:0x378e-0x37c1 seg13:0x34a7-0x34b6]. The port buys nothing and leaves the Shop as it is
    // [DESIGN ADR 0016 decision 4].
    if (!ship_ok(ship) || !rec_ok(c.w.pools, c.w.roles.ships, ship)) {
        static LogOnce once;
        guard_todo(once, "the purchases for a ship outside the table are skipped", "seg16:0x3784");
        return;
    }
    Shop& s = c.s;
    ShipRecord& S = c.w.ship(ship);
    if (mode == 0) {  // credit += (int32)resources; resources = 0 [BYTES seg16:0x3792-0x37a8]
        set_credit(S, credit_of(S) + S.resources);
        S.resources = 0;
    }
    if (ship != c.w.player || mode != 0) computer_shop(c, ship, mode);  // [BYTES seg16:0x37ae-0x37c1]
    const bool keep = mode != 0 || ship == c.w.player;                  // [BYTES seg16:0x37c7-0x37da]
    const std::int32_t saved = credit_of(S);
    if (s.double_guns != 0) charge(S, double_guns(c, ship));
    if (s.unify != 0) charge(S, unify_forces(c, ship));
    for (int k = 0; k < kPowerups; ++k)
        for (int j = 0; j < static_cast<std::int8_t>(s.powerup[static_cast<std::size_t>(k)]); ++j)
            charge(S, powerup(c, ship, k));
    // Basic repairs: the flag in any mode, or mode != 0 with DGROUP:0x92e4 = 0 (verified claim
    // 77, CORRECTED) [BYTES seg16:0x3867-0x38a2].
    if (s.basic != 0 || (mode != 0 && c.restored == 0))
        for (int k = 0; k < 3; ++k) charge(S, repair_system(c, ship, k));
    if (s.wing == 0 && mode == 0) {
        if (s.new_body != 0) {  // (verified claim 78, CORRECTED) [BYTES seg16:0x38e8-0x3905]
            S.wing0 = 0;
            for (int k = 0; k < 4; ++k) repair_system(c, ship, k);  // costs not subtracted
        }
    } else if (ship == c.w.player || credit_of(S) > 100 || mode != 0) {
        charge(S, repair_system(c, ship, 3));  // [BYTES seg16:0x38a4-0x38d2]
    }
    for (int w = 1; w <= kShopWeapons; ++w) {
        const int cb = static_cast<std::int8_t>(S.slots);
        if (s.sold[static_cast<std::size_t>(w)] != 0) {
            for (int j = 0; j < cb; ++j) {  // the first slot only (verified claim 79)
                if (static_cast<std::int8_t>(S.weapon[static_cast<std::size_t>(j)]) == w) {
                    remove_slot(S, j);
                    S.slots = static_cast<std::uint8_t>(S.slots - 1);  // [BYTES seg16:0x3974]
                    break;
                }
            }
        } else if (s.bought[static_cast<std::size_t>(w)] != 0) {
            int j = 0;
            for (; j < cb; ++j)
                if (static_cast<std::int8_t>(S.weapon[static_cast<std::size_t>(j)]) == w) break;
            if (j < cb) {
                charge(S, reload_slot(c, ship, j));  // [BYTES seg16:0x39b7-0x39bc]
            } else {
                c.h.load_weapon(ship, w);  // seg12:0x6d64 [BYTES seg16:0x39e2]
                set_credit(S, credit_of(S) - static_cast<std::int32_t>(c.W.word(w, ww::kPrice)));  // [BYTES seg16:0x39ee-0x39f4]
            }
        }
    }
    if (s.refuel != 0 || mode != 0) charge(S, refuel_ship(c, ship));  // [BYTES seg16:0x3a16-0x3a27]
    if (keep) set_credit(S, saved);  // [BYTES seg16:0x3a39-0x3a56]
    c.h.rate(ship);                  // seg13:0x33d6 [BYTES seg16:0x3a5c]
    S.thrusting = 0;                 // [BYTES seg16:0x3a6a]
    object_of(c, ship).angle = 0;    // object word +0x26 [BYTES seg16:0x3a7a] (verified claim 81)
    if (c.h.game_state() == 1 && ship == c.w.player) c.h.post_info_paint();  // [BYTES seg16:0x3a81-0x3abb]
    s.clear_flags();
    s.alive = 1;       // the dword write DGROUP:0x9e5b = 1 [BYTES seg16:0x3b07]
    s.sold_total = 0;  // ... which also zeroes DGROUP:0x9e5d
}

void wave_setup_purchases(World& w, PurchaseHost& h, const WeaponWords& W, int ship,
                          bool player_game, std::int16_t restored, std::int16_t plus) {
    PurchaseCtx c{w, shop(w), W, h, player_game, restored, plus};
    apply_purchases(c, ship, 1);  // seg14:0xd32 [BYTES seg14:0xd16-0xd32]
}

// ---- WorldPurchaseHost --------------------------------------------------------------------------

std::int16_t WorldPurchaseHost::design_word(int design, int off) {
    if (design < 0 || design >= kShipCount) return 0;
    const DesignRating& r = w_.design_ratings[static_cast<std::size_t>(design)];
    switch (off) {
    case desw::kTank: return r.tank;  // DGROUP:0x96f0
    case desw::kTurnBase: return r.turn_base;  // DGROUP:0x96f2, the powerup's new turn word [BYTES seg16:0x406e-0x40ad]
    case desw::kLampRow: return 0;       // the lamp rows 0, 1, 2 [BYTES seg14:0x1d3b seg14:0x1d44]
    case desw::kLampRow + 2: return 1;
    case desw::kLampRow + 4: return 2;
    case desw::kSpecial: return r.special;  // DGROUP:0x96fa
    case desw::kCellSide: return design_words(w_, design).cell_side;  // DGROUP:0x96fc, the sheet build's (design_words.h) [BYTES seg14:0xba9 seg14:0xd94]
    case desw::kMass: return on_design_mass ? on_design_mass(design) : std::int16_t{0};  // DGROUP:0x9704
    default:
        todo("design word +" + std::to_string(off), "DGROUP:0x96d2");
        return 0;
    }
}
std::string WorldPurchaseHost::design_name(int design) {
    if (on_design_name) return on_design_name(design);
    todo("the design name", "DGROUP:0x9742");
    return {};
}
int WorldPurchaseHost::roster_byte(int index, int off) {
    // The record's own byte +off (record_bytes.h record_byte), so +0x72/+0x73 (the wings), +0x7a (the
    // size) and +0x7b (the gap) are the fields seg14:0x1430, the wave end and the visit read
    // [BYTES seg14:0x1337 seg16:0xdc1-0xdea seg16:0x154a-0x15e0] (+0x7b read 0 here,
    // so the visit's s4 was 120 for a size-33 ship).
    if (index >= 0 && static_cast<std::size_t>(index) < w_.roster.size())
        return record_byte(w_.roster[static_cast<std::size_t>(index)], off);
    auto it = roster_side(w_).find({index, off});
    return it == roster_side(w_).end() ? 0 : it->second;
}
void WorldPurchaseHost::set_roster_byte(int index, int off, int v) {
    if (index >= 0 && static_cast<std::size_t>(index) < w_.roster.size()) {
        set_record_byte(w_.roster[static_cast<std::size_t>(index)], off, static_cast<std::uint8_t>(v));
        return;
    }
    roster_side(w_)[{index, off}] = static_cast<std::uint8_t>(v);
}
void WorldPurchaseHost::load_weapon(int ship, int w) {
    if (on_load_weapon) return on_load_weapon(ship, w);
    // seg12:0x6d64 on the World's ship, weapon words and seg10:0x533a hook
    // (weapon_load.h) [BYTES seg16:0x39e2 seg16:0x4021 seg12:0x6d64-0x6de9].
    load_weapon_program(w_, ship, w);
}
void WorldPurchaseHost::rate(int ship) { rate_ship(w_, ship); }
// seg16:0x3468(i, 3)'s seg14:0x11a8 [BYTES seg16:0x362b] and the slot word DGROUP:0x3a38 + 2i
// it tests and stores [BYTES seg16:0x3477-0x34a9 seg16:0x3631-0x3645]: unless a slot overrides
// them, the program's sheet side (player_sheet.h build_sheet_program, sheet_dc_program,
// sheet_dc_word_program), the one port of seg14:0x11a8 after a visit's wing repair, which also
// serves roster.cpp's unbound fallback. Without the drawing side
// build_sheet_program logs once and builds nothing.
void WorldPurchaseHost::build_sheet(int ship) {
    if (on_build_sheet) return on_build_sheet(ship);
    build_sheet_program(w_, ship);
}
bool WorldPurchaseHost::sheet_dc(int ship) {
    if (on_sheet_dc) return on_sheet_dc(ship);
    return sheet_dc_program(w_, ship);
}
std::int16_t WorldPurchaseHost::sheet_dc_word(int ship) {
    return sheet_dc_word_program(w_, ship);  // DGROUP:0x3a38 + 2i, the DC
}
// seg14:0x3eda and seg14:0x4074, which bracket the search and the switch of a new body [BYTES
// seg16:0x3550 seg16:0x35d3].
void WorldPurchaseHost::designs_begin() {
    if (on_load_ships) ships_ = on_load_ships();
    if (!ships_) todo("a new body without the ship files: the ship keeps the one it has", "seg14:0x3eda");
}
void WorldPurchaseHost::designs_end() { ships_.reset(); }
std::string WorldPurchaseHost::ini_main_ship() {
    if (on_ini_main_ship) return on_ini_main_ship();
    return "EAGLE";  // the default DGROUP:0x112d [BYTES seg16:0x3566]
}
int WorldPurchaseHost::body_index(const std::string& name) {
    if (!ships_) return 0;
    const std::vector<fmt::ShipRecord>& r = ships_->ships.records;
    int i = 0;
    while (i < static_cast<int>(r.size()) && r[static_cast<std::size_t>(i)].name != name) ++i;  // lstrcmp
    return i;
}
void WorldPurchaseHost::set_body(int ship, int index) {
    if (!ships_) return;
    NewBodyCtx c{w_, ships_->ships, ships_->bodies, on_now ? on_now() : w_.clock, on_preload_sound};
    Blitter* const out = wave_blitter(w_);
    const SpriteLinks& links = sprite_links(w_);
    ImageSlotTable* const images = links.images ? links.images() : nullptr;
    gfx::FlameHeadings flame;
    std::optional<PlaceSheetCtx> sheet;
    if (out != nullptr && images != nullptr && links.render) {
        const bool has_flame = on_flame_headings && on_flame_headings(w_.size, flame);
        sheet.emplace(PlaceSheetCtx{*out, *images, w_, missile_state(w_).words, links.render, links.anim4,
                                    has_flame ? &flame : nullptr, quick_word(w_), game_state()});
        c.sheet = &*sheet;
    } else {
        todo("a new body without the drawing side: the ship's words alone", "seg14:0x11a8");
    }
    new_body(c, ship, index);
    if (on_body_changed) on_body_changed(ship);
}
void WorldPurchaseHost::post_info_paint() {
    if (on_post_info_paint) on_post_info_paint();
}
int WorldPurchaseHost::game_state() { return on_game_state ? on_game_state() : 1; }
int WorldPurchaseHost::rand() { return world_rng(w_).rand(); }
void WorldPurchaseHost::todo(const std::string& what, const char* address) {
    if (todo_log) todo_log(what, address);
}

}  // namespace is::world
