// The attack reaction, the death bookkeeping, the assist score and the wing taunts
// (ship_react.h). Every site cites the listing it ports.
#include "world/ship_react.h"

#include "base/arith16.h"
#include "world/pilot.h"
#include "world/record_checks.h"

namespace is::world {

namespace {

constexpr int kLiteralShips = 14;  // the literal pool 14 of seg4:0x5ee9, seg4:0x7669, seg4:0x771d (pitfalls.md)

// v's grudge byte +0xc2 + j (pilot.h pw::kGrudge0), signed; j outside 0 ... 7 reads 0 and is not
// written [DESIGN ADR 0016 decision 2].
std::int8_t grudge(const ShipRecord& v, int j) { return ship_ok(j) ? ship_sb(v, pw::kGrudge0 + j) : std::int8_t{0}; }
void set_grudge(ShipRecord& v, int j, std::uint8_t b) {
    if (ship_ok(j)) set_ship_b(v, pw::kGrudge0 + j, b);
}
// v's hurt byte +0xf6 + 9j + k (k = 1: +0xf7 + 9j, seg13:0x2e60's), signed.
std::int8_t hurt(const ShipRecord& v, int j, int k = 1) {
    const int off = pw::kEvents0 + 9 * j + k;
    if (!ship_ok(j) || off >= static_cast<int>(kShipRecordSize)) return 0;
    return ship_sb(v, off);
}
// The pool-14 object `state` +0x18 through the literal pointer DGROUP:0x1e30 [BYTES seg4:0x639d-0x63a1].
bool in_play14(const World& w, int j) {
    return j >= 0 && j < w.pools.records(kPoolShips) && w.pools.rec(kPoolShips, j).state == 0;
}

}  // namespace

AttitudeOut attitude_out(CollideCtx& x) {
    AttitudeOut o;
    CollideHost* h = &x.h;
    o.message = [h](int r, int p, int rec, int code) { h->message(r, p, rec, code); };
    o.info_mode = [h]() { return h->info_mode(); };
    o.info_paint = [h]() { h->info_paint(); };
    return o;
}

// ---- seg4:0x5e8e

namespace {

// What the steps of attack_reaction share.
struct Reaction {
    // Read once, at the routine's start.
    World& w;
    WaveGlobals& g;
    ContactWords& cw;
    // The hit and the answer to it.
    std::int16_t d = 0;           // the damage
    std::int16_t cnt = 0;         // [bp-0x10], what the teams and the odds add to the limit of the grudge
    std::int16_t tv = 0, ta = 0;  // [bp-8], [bp-0xa], the teams of the ship hit and of the attacker
    std::int16_t rel = 0;         // [bp-4], the relation of the ship hit to the attacker
    std::int16_t wt = 0;          // [bp-0xc], the weight of the hit
    int victim = 0;               // [bp+6], which the FUZZY ONES' hand-over rewrites
    bool turn = false;            // the ship [bp+6] turns on the attacker: seg3:0xf4 and seg13:0x915c at seg4:0x66d0
};

// The player's kind-1 hit on a ship it does not hunt; true when the ship lets it pass
// [BYTES seg4:0x5ed0-0x5f39]
bool lets_player_hit_pass(const Reaction& re, int v, int a) {
    World& w = re.w;
    WaveGlobals& g = re.g;
    const ShipRecord& P = ship_at(w, g.player);
    const ShipRecord& V = ship_at(w, v);
    if (!(P.goal_act == 1 && P.goal_pool == kLiteralShips && P.goal_rec == v) && grudge(V, a) == 0) {
        if (re.d < 33) return true;  // `jl` [BYTES seg4:0x5f08-0x5f0c]
        const std::int16_t previous_hit = V.hit_stamps[1];
        if (previous_hit == 0) return true;  // [BYTES seg4:0x5f10-0x5f15]
        // seg5:0x2b4(frame#, 10) − sext(+0x46), 32-bit: high word 0 and low word <= 80 go on
        // [BYTES seg4:0x5f17-0x5f39]
        const std::uint32_t q = w.frames / 10u - static_cast<std::uint32_t>(static_cast<std::int32_t>(previous_hit));
        if ((q >> 16) != 0 || (q & 0xffffu) > 80u) return true;
    }
    return false;
}

// A fleeing target: the crime report or an Enforcer's warning, and the attitude
// [BYTES seg4:0x5f7b-0x6031]
void answer_as_fleeing(CollideCtx& x, const Reaction& re, const AttitudeOut& out, int v, int a, int kind) {
    World& w = re.w;
    if (team_word(w, 7, ship_team(w, v)) > -100 && team_word(w, 7, ship_team(w, a)) < 100) {
        bool charged = false;
        if (re.d > 10) {  // `jle` [BYTES seg4:0x5fb4-0x5fb8]
            // The one rand() of seg4:0x5e8e (seg5:0xdc), % 4 by a 16-bit `idiv` [BYTES seg4:0x5fbc-0x5fca]
            const std::int16_t r = static_cast<std::int16_t>(x.rng.rand());
            if (imod16(r, 4) <= 1 && ship_at(w, v).engine_health < 40) {  // [BYTES seg4:0x5fcc-0x5fd1]
                x.h.crime_report(a, 3);  // crime 3 [BYTES seg4:0x5fd8]
                charged = true;
            }
        }
        if (!charged) {
            // The first Enforcer j < DGROUP:0x9316 (`jge`: not the last record) [BYTES seg4:0x5fe2-0x6015]
            for (int j = 0; j < w.last_ship; ++j) {
                if (ship_team(w, j) != 7) continue;
                x.h.message(a, kLiteralShips, j, 0x5c);
                break;
            }
        }
    }
    attitude_change(w, out, v, a, -13, sub16(0, re.d), 0, kind);  // [BYTES seg4:0x6018-0x602e]
}

// True for a ship that does not answer: its engine is too weak, it is a friend, the attacker
// itself, or under an order about the attacker [BYTES seg4:0x605d-0x60c8]
bool stays_out(const Reaction& re, const ShipRecord& V, int v, int a, int kind) {
    World& w = re.w;
    if (V.engine_health < 41 && kind != 1) return true;  // [BYTES seg4:0x605d-0x6068]
    if (kind == 2) {                      // [BYTES seg4:0x606c-0x6095]
        if (re.ta == re.tv) return true;
        if (V.order == 9) return true;
        if (relation(w, v, a) > 100) return true;
    }
    if (a == v) return true;  // [BYTES seg4:0x6097-0x609f]
    // v holds an order 2 ... 4 that it gave itself, about ship a [BYTES seg4:0x60a2-0x60c8]
    if (V.order >= 2 && V.order <= 4 && V.order_by == v && V.order_pool == kLiteralShips && V.order_rec == a) return true;
    return false;
}

// The low-fuel plea: design +0x1e / 10 above v's fuel, the player the attacker; true when v
// pleads [BYTES seg4:0x613a-0x61cb]
bool pleads_low_fuel(CollideCtx& x, Reaction& re, ShipRecord& V, int v, int a) {
    World& w = re.w;
    WaveGlobals& g = re.g;
    const int n = V.design_index;
    const std::int16_t tank = n >= 0 && n < kShipCount ? w.design_ratings[static_cast<std::size_t>(n)].tank : std::int16_t{0};
    if (idiv16(tank, 10) > V.fuel && a == g.player) {
        x.h.message(a, kLiteralShips, v, 0xbe);
        if (grudge(V, a) == 4) {
            re.d = shl16(re.d, 1);  // [BYTES seg4:0x617c]: nothing reads it again
            if (team_word(w, 7, re.tv) > -100 && team_word(w, 7, re.ta) < 100) x.h.crime_report(a, 3);  // [BYTES seg4:0x61ac]
        } else {
            x.h.play(0x3d);  // seg10:0x744c(0x3d) [BYTES seg4:0x61b6-0x61bd]
        }
        set_grudge(V, a, 4);  // [BYTES seg4:0x61be-0x61c6]
        return true;
    }
    return false;
}

// The weight [bp-0xc] of the hit: what it leaves of the engine, its size and the relation
// [BYTES seg4:0x62b1-0x6337]
void weigh_hit(CollideCtx& x, Reaction& re, int v) {
    World& w = re.w;
    const ShipRecord& V = ship_at(w, v);
    const std::int16_t div = x.h.design(w, V.design_index).hit_div[0];  // design +0x10 DGROUP:0x96e2
    std::int16_t q = 0;
    if (div == 0) {
        // The original's `idiv` traps on a zero design +0x10 (SHP +2 below 4) [DESIGN ADR 0016
        // decision 4]: the port takes 0 for the quotient.
        static LogOnce once;
        guard_todo(once, "seg4:0x5e8e's zero design +0x10 divisor gives 0", "seg4:0x62c5");
    } else {
        q = idiv16(re.d, div);
    }
    const std::int16_t left = sub16(V.engine_health, q);  // `sub; neg`: engine − d / div
    if (left < 65) re.wt = 1;
    if (left < 45) re.wt = add16(re.wt, 1);
    if (re.d > 24) re.wt = add16(re.wt, 1);
    if (re.d > 36) re.wt = add16(re.wt, 1);
    if (re.d == 90) re.wt = add16(re.wt, ship_sb(V, pw::kClass) == 3 ? 3 : 1);  // d is never 90 here (step 1)
    if (re.rel < -100) re.wt = add16(re.wt, 1);
    if (re.rel < -210) re.wt = add16(re.wt, 1);
}

// A FUZZY ONE hands the fight to the last live AVENGER in play with engine > 40
// [BYTES seg4:0x6583-0x65f2 seg4:0x6663-0x66ce]
void hand_over_fight(Reaction& re, int v, int a) {
    World& w = re.w;
    const WaveGlobals& g = re.g;
    if (ship_team(w, v) != 2) return;
    for (int j = 0; j <= w.last_ship; ++j) {
        if (ship_team(w, j) != 0 || j == g.player || ship_at(w, j).alive == 0 || !in_play14(w, j)) continue;
        if (ship_at(w, j).engine_health <= 40 || j == a) continue;
        re.victim = j;
    }
}

// The Enforcer branch: by its class and grudge an order against the attacker, a call-in or a
// warning, and the crime counts [BYTES seg4:0x6356-0x64ea]
void answer_as_enforcer(CollideCtx& x, const Reaction& re, int v, int a) {
    World& w = re.w;
    WaveGlobals& g = re.g;
    ContactWords& cw = re.cw;
    ShipRecord& V = ship_at(w, v);
    if (ship_sb(V, pw::kClass) > 1) {
        if (grudge(V, a) < 2) {  // [BYTES seg4:0x6364-0x6405]
            bool none = true;    // [bp-0x14]: no Interceptor in play and alive
            for (int j = 0; j <= w.last_ship; ++j) {
                const ShipRecord& J = ship_at(w, j);
                if (ship_sb(J, pw::kClass) == 1 && ship_team(w, j) == 7 && in_play14(w, j) && J.alive != 0) none = false;
            }
            if (none) x.h.message(a, kLiteralShips, v, 0x3b);
            V.order = 0x15;  // the dword store 0x000e0015 [BYTES seg4:0x63de]
            V.order_pool = kLiteralShips;
            V.order_rec = static_cast<std::int16_t>(a);
            set_ship_b(V, pw::kOneShot, 1);
            set_ship_d(V, pw::kReplanAt, g.now);
            w.crimes_session = add16(w.crimes_session, 1);
            cw.crimes_wave = add16(cw.crimes_wave, 3);
        } else {  // [BYTES seg4:0x6408-0x6481]
            if (x.h.call_in(a, 0x15, 0x3c) != 0)
                cw.current_crime = 5;
            else
                x.h.message(a, kLiteralShips, v, 0x43);
            if (a == g.player) {
                // byte DGROUP:0xa152 = DGROUP:0xa14d + 5 against DGROUP:0xa15c = DGROUP:0xa157 + 5
                if (sub16(static_cast<std::int8_t>(w.crimes[5]), 1) < static_cast<std::int8_t>(w.crimes_served[5]))
                    w.crimes[5] = static_cast<std::uint8_t>(w.crimes[5] + 1);
            }
            w.crimes_session = add16(w.crimes_session, 3);
            cw.crimes_wave = add16(cw.crimes_wave, 3);
            V.order = 0x14;
            for (int j = 0; j <= w.last_ship; ++j) set_grudge(V, j, 0);
        }
    } else if (!(V.order_pool == kLiteralShips && (V.order_rec == a || ship_sb(V, pw::kClass) != 1))) {
        // An Interceptor or Terminator [BYTES seg4:0x6484-0x64ea]
        if (grudge(V, a) > 2) {
            V.order = 0x3e;
            set_ship_b(V, pw::kOneShot, 2);
            set_ship_d(V, pw::kOrderUntil, g.now + 20000u);
            V.order_pool = kLiteralShips;
            V.order_rec = static_cast<std::int16_t>(a);
        } else {
            x.h.message(a, kLiteralShips, v, 0x41);
        }
    }
}

// A ship of good relation warns while its grudge is within the limit, then turns on the attacker
// [BYTES seg4:0x64ed-0x65f2]
void answer_as_friend(CollideCtx& x, Reaction& re, int v, int a) {
    World& w = re.w;
    WaveGlobals& g = re.g;
    // [BYTES seg4:0x64ed-0x65f2]: the allies byte +0x5d (DGROUP:0x70ed) at seg4:0x64fa and
    // seg4:0x654e: lim = cnt - sbyte +0x5d + 4 (`cwde; sub ax, [bp-0x10]; neg; add 4`)
    const ShipRecord& V = ship_at(w, v);
    const std::int16_t lim = add16(sub16(re.cnt, ship_sb(V, pw::kAllies)), 4);
    const std::int8_t gv = grudge(V, a);
    if (lim >= gv) {
        if (re.d != 90) {
            x.h.message(a, kLiteralShips, v, gv > 1 ? 0x2a : 0x29);
            if (sub16(sub16(re.cnt, grudge(V, a)), ship_sb(V, pw::kAllies)) == -5 && a == g.player) {  // [BYTES seg4:0x6542-0x6555]
                x.h.message(a, kLiteralShips, v, 0x2b);
                x.h.sound(0x3e, 0, 0, 0);  // [BYTES seg4:0x6573-0x657b]
            }
        }
    } else {
        hand_over_fight(re, v, a);
        re.turn = true;
    }
}

// Any other ship does the same with a limit by its class [BYTES seg4:0x65f5-0x66ce]
void answer_as_foe(CollideCtx& x, Reaction& re, int v, int a) {
    World& w = re.w;
    WaveGlobals& g = re.g;
    const ShipRecord& V = ship_at(w, v);
    const std::int16_t lim = add16(add16(ship_sb(V, pw::kClass), re.cnt), 1);
    const std::int8_t gv = grudge(V, a);
    if (lim >= gv) {
        if (re.d != 90) {
            x.h.message(a, kLiteralShips, v, gv > 1 ? 0x2e : 0x2d);
            if (add16(sub16(ship_sb(V, pw::kClass), grudge(V, a)), re.cnt) == -2 && a == g.player) {
                x.h.message(a, kLiteralShips, v, 0x2f);
                x.h.sound(0x3e, 0, 0, 0);
            }
        }
    } else {
        hand_over_fight(re, v, a);
        re.turn = true;
    }
}

}  // namespace

void attack_reaction(CollideCtx& x, int v, int a, int d_in, int kind) {
    World& w = x.w;
    WaveGlobals& g = x.g;
    Reaction re{w, g, contact_words(w)};
    const AttitudeOut out = attitude_out(x);
    re.d = lo16(d_in);
    if (re.d == 90) re.d = 50;  // [BYTES seg4:0x5e9c-0x5ea2]
    // [BYTES seg4:0x5ea7-0x5ecd]
    attitude_change(w, out, v, a, sub16(0, add16(idiv16(re.d, 4), 4)), sub16(-8, re.d), 0, -1);
    if (kind == 1 && a == g.player && lets_player_hit_pass(re, v, a)) return;
    if (w.handover.demons_gate != 0 || w.kind == kDuelWave) return;  // DGROUP:0x92e8, DGROUP:0x9320 [BYTES seg4:0x5f3b-0x5f47]
    if (kind == 1 && hurt(ship_at(w, v), a) < 9)  // [BYTES seg4:0x5f4c-0x5f78]
        attitude_change(w, out, v, a, -8, sub16(-10, re.d), 0, 1);
    if (ship_at(w, v).goal_act == 4) {
        answer_as_fleeing(x, re, out, v, a, kind);
        return;
    }
    // [BYTES seg4:0x6034-0x605a]
    re.tv = ship_team(w, v);
    re.ta = ship_team(w, a);
    if (stays_out(re, ship_at(w, v), v, a, kind)) return;
    // The attitude is unchanged since the test above, so this one never fires (s3-contact-verify
    // Omission 1) [BYTES seg4:0x60cc-0x60e1].
    if (kind == 2 && relation(w, v, a) > 130) return;
    if (re.tv == 5 || re.ta == re.tv) re.cnt = add16(re.cnt, 1);  // [BYTES seg4:0x60e5-0x60f3]
    if (re.tv == 4) re.cnt = add16(re.cnt, 1);              // [BYTES seg4:0x60f6-0x60fc]
    {
        ShipRecord& V = ship_at(w, v);
        if (grudge(V, a) >= 20) {  // signed `jl` [BYTES seg4:0x60ff-0x6113]
            set_grudge(V, a, 0);
            return;
        }
        // v already hunts a, unless v is an Enforcer [BYTES seg4:0x6116-0x6136]
        if (V.goal_pool == kLiteralShips && V.goal_rec == a && V.goal_act == 1 && re.tv != 7) return;
        if (pleads_low_fuel(x, re, V, v, a)) return;
    }
    // [BYTES seg4:0x61ce-0x6207]
    if (kind != 1 || hurt(ship_at(w, v), a) > 8)
        attitude_change(w, out, v, a, sub16(0, add16(idiv16(re.d, 2), 7)), sub16(-10, re.d), 1, kind);
    // The player's own ship in Action mode or a player game [BYTES seg4:0x620a-0x6220]
    if (v == g.player && (player_flies(x.w.play_mode) || g.player_game != 0)) return;
    // seg4:0x5d9c(v, a) [BYTES seg4:0x6223-0x6256]
    const std::int16_t s = strength_ratio(w, v, a);
    if (ship_sb(ship_at(w, v), pw::kClass) > 1 && (s < 15 || s > 700) && re.tv != 7) return;
    if (s < 30 || s > 300) re.cnt = add16(re.cnt, 1);
    {
        ShipRecord& V = ship_at(w, v);
        // The first hurt by the player: seg10:0x754a(0x3d, 0, 0, 0) [BYTES seg4:0x6259-0x627b]
        if (grudge(V, a) == 0 && a == g.player) x.h.sound(0x3d, 0, 0, 0);
        set_grudge(V, a, static_cast<std::uint8_t>(grudge(V, a) + 1));  // `inc byte` [BYTES seg4:0x6286]
    }
    if (a == g.player && kind == 1) w.violence = add16(w.violence, idiv16(re.d, 2));  // [BYTES seg4:0x628a-0x629e]
    re.rel = relation(w, v, a);  // [bp-4] [BYTES seg4:0x62a2-0x62ae]
    weigh_hit(x, re, v);
    re.victim = v;
    if (re.tv == 7 && re.ta != 7)
        answer_as_enforcer(x, re, v, a);
    else if (re.rel > 0)
        answer_as_friend(x, re, v, a);
    else
        answer_as_foe(x, re, v, a);
    if (re.turn) {  // [BYTES seg4:0x66d0-0x66e8]
        x.h.set_target(re.victim, kLiteralShips, a);
        x.h.challenge_command(re.victim);
    }
    // The grudge step, on the ship [bp+6] holds now [BYTES seg4:0x66e9-0x66f4]
    ShipRecord& Vv = ship_at(w, re.victim);
    set_grudge(Vv, a, static_cast<std::uint8_t>(static_cast<std::uint8_t>(grudge(Vv, a)) + static_cast<std::uint8_t>(re.wt & 0xff)));
}

// ---- seg4:0x7636

void ship_killed(CollideCtx& x, int ship, int cp, int cr, int kill) {
    World& w = x.w;
    WaveGlobals& g = x.g;
    ContactWords& cw = contact_words(w);
    x.h.music_hold(g.now + 5000u);  // DGROUP:0x2384 [BYTES seg4:0x7649-0x7653]
    ShipRecord& S = ship_at(w, ship);
    const std::int16_t t = ship_team(w, ship);  // [bp-4] [BYTES seg4:0x7657-0x7666]
    // An Enforcer's kill [BYTES seg4:0x7669-0x768f]
    if (cp == kLiteralShips && ship_team(w, cr) == 7) {
        S.est_pool = kLiteralShips;
        S.est_rec = static_cast<std::int16_t>(cr);
        return;
    }
    // The goal ship that hurt it [BYTES seg4:0x7692-0x76b3]
    if (S.goal_pool == kLiteralShips && hurt(S, S.goal_rec) > 3) {
        cp = kLiteralShips;
        cr = S.goal_rec;
    }
    // The ship that hurt it most [BYTES seg4:0x76b6-0x771a]
    std::int16_t best = 7;
    int bestj = -1;
    for (int j = 0; j <= w.last_ship; ++j) {
        if (j == ship) continue;
        std::int16_t v = hurt(S, j);
        if (cp == kLiteralShips && j == cr) {
            v = add16(v, 5);
            if (v > 12) v = add16(v, 100);
        }
        if (best < v) {  // `cmp [bp-0xc], ax; jge`: the first wins a tie
            best = v;
            bestj = j;
        }
    }
    if (bestj != -1) {
        cp = kLiteralShips;
        cr = bestj;
    }
    if (cp != kLiteralShips) {  // [BYTES seg4:0x771d-0x7721 seg4:0x7977-0x79a2]
        if (ship != g.player) {
            S.est_pool = static_cast<std::int16_t>(cp);
            S.est_rec = static_cast<std::int16_t>(cr);
            x.h.message(g.player, kLiteralShips, ship, 0x62);
        }
        return;
    }
    S.est_pool = kLiteralShips;  // [BYTES seg4:0x7725-0x7734]
    S.est_rec = static_cast<std::int16_t>(cr);
    const bool team_ok = t >= 0 && t <= 7;
    if (!team_ok) {
        static LogOnce once;
        guard_todo(once, "seg4:0x7636 for a team outside 0 ... 7 keeps no tally or slot", "seg4:0x774a");
    }
    if (cr == g.player && team_ok) kill_tally(cw, t) = add16(kill_tally(cw, t), 1);  // [BYTES seg4:0x7738-0x774a]
    if (t == 7) {  // [BYTES seg4:0x774e-0x779f]
        if (ship_sb(S, pw::kClass) > 0) {
            w.warrant = ship_at(w, cr).roster_index;  // cr's +0xd6
            if (cr == g.player) {
                w.crimes[0] = static_cast<std::uint8_t>(w.crimes[0] + 1);
                cw.arrest_frame = w.frames;  // dword DGROUP:0x1e68
                cw.arrest_wave = w.wave;  // DGROUP:0x91f8
            }
        } else {
            for (int j = 0; j <= 9; ++j) w.crimes_served[static_cast<std::size_t>(j)] = w.crimes[static_cast<std::size_t>(j)];
        }
    }
    // The revenge slot [BYTES seg4:0x77a1-0x78c5]
    const bool vengeful = ship_ok(cr) ? (ship_sb(S, pw::kMemoryKind0 + cr) > 5 || S.goal_act == 4) : S.goal_act == 4;
    if (vengeful && !(t == 3 && ship_sb(S, pw::kCalledFor) == cr) && w.kind != kDuelWave && team_ok) {
        // The dead ship's design word: roster word +0x00, or DGROUP:0x4ed8 + 2·class
        const auto design_word = [&]() -> std::int16_t {
            if (S.roster_index != -1) {
                if (const RosterRecord* r = roster_of(w, ship)) return r->shp;
                static LogOnce once;
                guard_todo(once, "a roster index past the port's roster reads 0", "seg4:0x784d");
                return 0;
            }
            const int k = ship_sb(S, pw::kClass);
            const std::int16_t v = enforcer_shp_word(w, k);
            return v;
        };
        int j = 0;
        for (; j < 3; ++j) {
            const std::size_t ix = static_cast<std::size_t>(3 * t + j);
            if (w.killers[ix] != -1) continue;  // [BYTES seg4:0x7861-0x786f]
            w.killers[ix] = ship_at(w, cr).roster_index;  // [BYTES seg4:0x7871-0x787a]
            cw.killer_waves[ix] = w.wave;          // [BYTES seg4:0x787e-0x7881]
            cw.victim_designs[ix] = design_word();  // [BYTES seg4:0x7885-0x78a3 seg4:0x77e9-0x7804]
            break;
        }
        if (j == 3) {
            // No free slot: slot 0's DGROUP:0x4eec word, but the other two at index 3t + 3, the
            // next team's slot 0; for team 7, DGROUP:0x5000 and the kill tally DGROUP:0x6b40
            // [BYTES seg4:0x7815-0x7856 seg4:0x78aa-0x78c5] [DESIGN ADR 0016 decision 2].
            w.killers[static_cast<std::size_t>(3 * t)] = ship_at(w, cr).roster_index;
            const std::size_t ix = static_cast<std::size_t>(3 * t + 3);
            if (ix == 24) {
                static LogOnce once;
                guard_todo(once, "seg4:0x7636's full team 7 writes DGROUP:0x5000 (kept in ContactWords)", "seg4:0x7832");
            }
            cw.killer_waves[ix] = w.wave;
            cw.victim_designs[ix] = design_word();
        }
    }
    if (ship == g.player) return;  // [BYTES seg4:0x78c9-0x78cf]
    if (cr == ship) {              // [BYTES seg4:0x78d3-0x78df]
        x.h.message(g.player, kLiteralShips, ship, 0x89);
        return;
    }
    if (cr == g.player) {  // [BYTES seg4:0x78e2-0x7923]
        if (ship_team(w, g.player) == t && kill == 0)
            x.h.message(g.player, kLiteralShips, ship, 0x63);
        else if (kill == 0)
            x.h.message(g.player, kLiteralShips, ship, 0x5f);
        return;
    }
    // [BYTES seg4:0x7925-0x7975]: both branches rewrite +0x06 / +0x08 first
    S.est_pool = kLiteralShips;
    S.est_rec = static_cast<std::int16_t>(cr);
    if (kill == 0) x.h.message(g.player, kLiteralShips, ship, ship_team(w, g.player) == t ? 0x60 : 0x61);
}

// ---- seg8:0x7ce0

void assist_score(CollideCtx& x, int tp, int tr, std::int16_t a, std::int16_t res) {
    World& w = x.w;
    std::int16_t n = 0;  // [bp-6]
    for (int k = 0; k < 8; ++k) {  // [BYTES seg8:0x7cf7-0x7d51]
        const std::size_t i = static_cast<std::size_t>(k);
        if (static_cast<std::int8_t>(w.hit_pool[i]) != tp || static_cast<std::int8_t>(w.hit_rec[i]) != tr) continue;
        if (w.hit_stamp[i] == 0) n = add16(n, 1);
        // seg5:0x2b4(frame#, 10) − sext(word), the high word 0 and the low word below 20, unsigned
        // [BYTES seg8:0x7d1c-0x7d46]
        const std::uint32_t q = w.frames / 10u - static_cast<std::uint32_t>(static_cast<std::int32_t>(w.hit_stamp[i]));
        if ((q >> 16) == 0 && (q & 0xffffu) < 20u) n = add16(n, 3);
    }
    if (n > 6) kill_score(x, tp, tr, a, res);  // seg8:0x7be8 [BYTES seg8:0x7d53-0x7d66]
}

// ---- seg8:0x2d96-0x2e5b

void wing_taunts(CollideCtx& x, int ship) {
    World& w = x.w;
    const int ships = x.g.ship_pool;  // DGROUP:0x9324
    for (int j = 0; j <= w.last_ship; ++j) {
        const ShipRecord& J = ship_at(w, j);
        if (J.goal_pool != ships || J.goal_rec != ship || J.goal_act != 1) continue;  // [BYTES seg8:0x2e1d-0x2e39]
        const ShipRecord& S = ship_at(w, ship);
        const std::uint8_t s_wing0 = S.wing0, s_wing1 = S.wing1;
        const std::uint8_t j_wing0 = J.wing0, j_wing1 = J.wing1;
        int code = 0;
        if (j_wing0 == s_wing0 && j_wing1 == s_wing1) {  // [BYTES seg8:0x2e3b-0x2e57]
            code = 0x1b;
        } else if (s_wing0 != 0 || s_wing1 != 0) {  // [BYTES seg8:0x2da6-0x2de7]
            if (j_wing0 == 0 && j_wing1 == 0)
                code = 0x1e;
            else
                code = strength_ratio(w, ship, j) > 0x5f ? 0x1c : 0x19;
        } else {  // [BYTES seg8:0x2de9-0x2dfe]
            code = strength_ratio(w, ship, j) > 0x5f ? 0x1d : 0x1a;
        }
        x.h.message(j, ships, ship, code);  // seg3:0x6ec(j, DGROUP:0x9324, ship, code) [BYTES seg8:0x2e00-0x2e0f]
    }
}

}  // namespace is::world
