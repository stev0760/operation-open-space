// What a computer pilot decides (src/world/pilot_think.h). The think seg4:0x78 follows
// s3-tick.md 2.2 as corrected by s3-tick-verify.md (claims 25-33 and the Omissions on seg4:0x78).
#include "world/pilot_think.h"

#include "base/arith16.h"
#include "world/defenders.h"
#include "world/design_words.h"
#include "world/guard_scratch.h"
#include "world/pilot_guards.h"
#include "world/pilot_orders.h"
#include "world/pilot_think_internal.h"
#include "world/record_checks.h"
#include "world/roster_build.h"
#include "world/world.h"

namespace is::world {

PilotLogOnce pilot_log_once;

// --- PilotHost defaults -------------------------------------------------------------------------
std::int16_t PilotHost::design_word(int, int) {
    guard_todo(pilot_log_once.design, "the design table", "DGROUP:0x96d2");
    return 0;
}
std::int16_t PilotHost::relation(int, int) {
    guard_todo(pilot_log_once.relation, "the attitude read", "seg13:0x2688");
    return 0;
}
std::int16_t PilotHost::strength(int, int) {
    guard_todo(pilot_log_once.strength, "the strength ratio", "seg4:0x5d9c");
    return 0;
}
std::int16_t PilotHost::team_word(int, int) {
    guard_todo(pilot_log_once.team, "the team table", "DGROUP:0x3824");
    return 0;
}
void PilotHost::message(int, int, int, int) { guard_todo(pilot_log_once.message, "a pilot's message", "seg3:0x6ec"); }
void PilotHost::target(int, int, int) { guard_todo(pilot_log_once.target, "the target words", "seg3:0xf4"); }
std::int16_t PilotHost::visible(int, int) {
    guard_todo(pilot_log_once.visible, "the visibility test", "seg3:0x0");
    return 0;
}
void PilotHost::set_manual_target() { guard_todo(pilot_log_once.manual, "the target display's MANUAL flag", "DGROUP:0xa62"); }
std::int16_t PilotHost::weapon_system(int) {
    guard_todo(pilot_log_once.wsys, "the weapon system decision", "seg4:0x5654");
    return 0;
}
void PilotHost::weapon_use(int, int, int) { guard_todo(pilot_log_once.wuse, "the weapon use", "seg4:0x584c"); }
void PilotHost::thrust(int, int) { guard_todo(pilot_log_once.thrust, "a computer ship's thrust step", "seg11:0x5ab6"); }
void PilotHost::gun(int) { guard_todo(pilot_log_once.gun, "a computer ship's gun", "seg11:0x4e0a"); }
std::int16_t PilotHost::call_in(int, int, int) {
    guard_todo(pilot_log_once.callin, "a call-in", "seg13:0xadbe");
    return 0;
}
void PilotHost::through_gate(int, int) { guard_todo(pilot_log_once.gate, "an exit through the gate", "seg12:0x2288"); }
std::int16_t PilotHost::ambulance_call(int) {
    guard_todo(pilot_log_once.ambulance, "a computer ship's ambulance call", "seg16:0xb4e");
    return 0;
}
void PilotHost::touched(int) { guard_todo(pilot_log_once.touched, "ship_touched", "seg13:0x6716"); }
void PilotHost::weapon_display() { guard_todo(pilot_log_once.wdisplay, "the player's weapon display", "seg11:0x2f8c"); }
std::int16_t PilotHost::pod_word(int, int) {
    guard_todo(pilot_log_once.pod_word, "the pod table (effects.h pods)", "DGROUP:0x8560");
    return 0;
}
void PilotHost::clear_tallies() {
    guard_todo(pilot_log_once.tallies, "the player's hit tallies DGROUP:0x9680/0x9682/0x8e00/0x8e04", "seg4:0x41ff");
}
void PilotHost::reactions(int) { guard_todo(pilot_log_once.reactions, "the reactions to other ships", "seg13:0x7ba2"); }
void PilotHost::gate_goal(int) { guard_todo(pilot_log_once.gate_goal, "the gate goal", "seg13:0x3678"); }
void PilotHost::command_report() { guard_todo(pilot_log_once.report, "the command report", "seg13:0xa65a"); }
void PilotHost::defenders_return(int) { guard_todo(pilot_log_once.defenders_return, "the ship's defenders called back", "seg13:0x9ae8"); }
void PilotHost::capture_command(int) { guard_todo(pilot_log_once.capture_command, "the capture command", "seg13:0x9ce0"); }
void PilotHost::announce_help(int, int, int, int) { guard_todo(pilot_log_once.announce_help, "the help announced to the player", "seg4:0x474c"); }
void PilotHost::demons_gate(int) { guard_todo(pilot_log_once.demons, "the think's Demon's Gate block (M6)", "seg4:0x174"); }

// --- The context ----------------------------------------------------------------------------------
ObjectRecord& PilotCtx::obj(int pool, int rec) {
    if (pool >= 0 && pool < kPoolCount && rec >= 0 && rec < pools.records(pool)) return pools.rec(pool, rec);
    ObjectRecord& zero = guard_scratch(w).pilot_object;
    zero = ObjectRecord{};
    guard_todo(pilot_log_once.obj, "a pilot's object index outside the pools", "seg4:0x78");
    return zero;
}

std::int16_t PilotCtx::team(int i) {
    if (!ship_ok(i)) {
        guard_todo(pilot_log_once.ship, "a ship index outside the ship table", "DGROUP:0x970a");
        return host.design_word(0, desw::kTeam);
    }
    return host.design_word(s(i).design_index, desw::kTeam);
}

std::int16_t cells_between(const ObjectRecord& first, std::int16_t sx2, std::int16_t sy2,
                           std::int16_t& dx, std::int16_t& dy) {
    // dx = (second.x >> 3) - (first.x >> 3) [BYTES seg8:0x2872-0x2888]
    return distance_cells(sx2, sy2, first.x, first.y, dx, dy);
}

std::int16_t gate_kind(std::int16_t pool, std::int16_t rec) {
    if (pool != 12) return 0;            // [BYTES seg13:0x3729-0x3731]
    return (rec & 1) == 0 ? 1 : 2;       // `test byte [bp+8], 1` [BYTES seg13:0x3733-0x373e]
}

namespace {

bool held_by_ambulance(PilotCtx& c, int i) {  // i = DGROUP:0x952e with 1 <= DGROUP:0x9e49 <= 6
    return i == c.g.served_ship && c.g.amb_state >= 1 && c.g.amb_state <= 6;
}

// The working state of think: what its steps share.
struct ThinkState {
    std::uint32_t now = 0;
    std::int16_t team = 0;
    std::int16_t ep = 0, er = 0;  // [bp-0x3e], [bp-0x40]: the estimate
    std::int16_t d = 0;           // [bp-0x12]: the distance to the aim point, in cells
};

}  // namespace

// DGROUP:0x8680 + 2k (World::pod_recipient) with the port's bound.
std::int16_t pod_recipient_of(PilotCtx& c, int k, const char* address) {
    if (ship_ok(k)) return c.w.pod_recipient[static_cast<std::size_t>(k)];
    guard_todo(pilot_log_once.ship, "DGROUP:0x8680 past its 8 words", address);
    return 0;
}

// --- seg4:0x78, the think -----------------------------------------------------------------------
namespace {

// The clean-ups: a goal the ship must not keep brings the re-plan forward [BYTES seg4:0xa1-0x16b].
void drop_barred_goal(PilotCtx& c, int i, Pilot P, const ThinkState& s) {
    WaveGlobals& g = c.g;
    ShipRecord& S = P.rec();
    if (s.team == 7 && P.goal_pool() == 14 && c.team(P.goal_rec()) == 7) {
        P.goal_pool(0);
        P.goal_rec(0);
        P.replan_at(0);
        P.order_rec(0);
        P.order_pool(0);
        P.order(0);
    }
    if (P.goal_pool() == 14 && ship_or_zero<ThinkScratch>(c, P.goal_rec(), pilot_log_once.ship, "seg4:0xf1").alive == 0) P.replan_at(0);
    if (is_virused(c.w.play_mode) && i == g.player && c.w.strategy_replan_at < s.now && S.engine_health < 40) P.replan_at(0);
    if (P.goal_act() == 1 && P.goal_pool() == 14 && pod_recipient_of(c, P.goal_rec(), "seg4:0x152") == i && s.team != 7) {
        P.order(0);
        P.replan_at(0);
    }
}

// The Strategy player's step back to the plain play mode [BYTES seg4:0x4a4-0x4e8].
void step_strategy_back(PilotCtx& c) {
    WaveGlobals& g = c.g;
    if (returns_to_player(c.w.play_mode)) {
        g.player_game = 1;
        c.w.player_game = 1;  // the World's word at once too, as at the capture (capture.cpp)
    }
    c.w.play_mode = mode_after_virus(c.w.play_mode);
    c.w.strategy_replan_at = 0;
    c.host.message(g.player, 7, 0, 0xa4);
}

// A new estimate, from the goal choice or the order, and the goal it becomes
// [BYTES seg4:0x567-0x6eb].
void renew_estimate(PilotCtx& c, int i, Pilot P, const ThinkState& s) {
    WaveGlobals& g = c.g;
    const bool strategy_player = i == g.player && flies_by_orders(c.w.play_mode, g.player_game);
    if (P.order() < 1 && !strategy_player) {
        P.one_shot(0);                         // [BYTES seg4:0x5b2]
        if (P.est_act() != 4) choose_goal(c, i);  // seg4:0x2f98(i, 1)
        after_choice(c, i, -1);                // seg4:0x485c(i, -1)
    } else {
        order_executor(c, i);  // seg13:0x6900(i)
    }
    if (P.est_pool() < 0) {  // `mov dword [+0x06], 0` [BYTES seg4:0x5f4-0x5fb]
        P.est_pool(0);
        P.est_rec(0);
    }
    if (i == g.player && g.player_game == 0 && c.host.visible(P.est_pool(), P.est_rec()) != 0) {
        c.host.set_manual_target();  // DGROUP:0xa62 = 1 [BYTES seg4:0x62b]
        c.host.target(i, P.est_pool(), P.est_rec());
    }
    if (g.wave_kind != kRaceWave) {  // [BYTES seg4:0x641-0x681]
        bool report = false;
        if ((P.order() == 3 || P.order() == 4) && g.wave_kind != kDuelWave) report = true;
        if (!report && i == g.player && flies_by_orders(c.w.play_mode, g.player_game)) report = true;
        if (report)
            c.host.command_report();  // seg13:0xa65a
        else
            needs(c, i);  // seg4:0x4d00
    }
    if (!P.estimate_is_goal()) {  // [BYTES seg4:0x686-0x6eb]
        P.goal_since2(s.now);
        P.goal_since(s.now);
        P.copy_estimate_to_goal();
    }
}

// The Enforcer's self-order [BYTES seg4:0x6ef-0x814].
void order_enforcer(PilotCtx& c, int i, Pilot P, const ThinkState& s) {
    WaveGlobals& g = c.g;
    P.order(0x16);
    if (P.called_for() >= 0 && P.cls() < 2) {  // [BYTES seg4:0x726-0x784]
        if (ship_or_zero<ThinkScratch>(c, P.called_for(), pilot_log_once.ship, "seg4:0x739").alive == 0) {
            c.host.message(g.player, kPoolShips, i, 0xb7);
            P.est_pool(12);
            P.est_rec(0);
            P.est_act(2);
            P.est_app(2);
        } else {
            P.order_pool(14);
            P.order_rec(P.called_for());
        }
    } else if (P.goal_pool() == 14 || P.cls() == 0) {  // [BYTES seg4:0x786-0x7b9]
        P.order_pool(14);
        P.order_rec(P.goal_rec());
        if (P.cls() == 0) P.order(0x17);
    } else if (P.order_pool() == 14 && P.cls() == 0) {  // [BYTES seg4:0x7bb-0x7cc]
        P.order(0x17);
    } else if (P.order_pool() == 14 && P.cls() == 1) {  // [BYTES seg4:0x7ce-0x7e0]
        P.order(0x16);
    } else {
        P.order(0x14);  // [BYTES seg4:0x7e2-0x7e7]
    }
    P.one_shot(2);  // [BYTES seg4:0x7ed-0x808]
    P.order_by(static_cast<std::int16_t>(i));
    P.replan_at(s.now);
    P.goal_act(3);
    // seg13:0x6900(i): for team 7 the Enforcer's executor seg13:0xa6bc
    // (pilot_orders.cpp) [BYTES seg4:0x80e-0x80f].
    order_executor(c, i);
}

// seg4:0x24f-0x382, at every think in a duel: ship i gets its order on its opponent back, whatever a command has made of
// it, unless it is at a ship already or on its way to a tank in play (races.md "The opponents' orders"). The player's own
// ship under the computer, in the demo or with a virus in it, takes the next ship when its opponent is gone, and leaves
// when there is none.
void hold_duel_order(PilotCtx& c, int i) {
    Pilot P = c.p(i);
    const WaveGlobals& g = c.g;
    if (P.order() == 4 && P.goal_pool() == kPoolShips) return;  // [BYTES seg4:0x26e-0x27a]
    if (P.goal_pool() == kPool4 && c.obj(kPool4, P.goal_rec()).state == 0) return;  // [BYTES seg4:0x283-0x2a7]
    P.order(4);
    if (c.obj(P.order_pool(), P.order_rec()).state != 1 || i != g.player) {  // [BYTES seg4:0x2b6-0x2dd seg4:0x367-0x382]
        P.goal_pool(P.order_pool());
        P.goal_rec(P.order_rec());
        P.goal_act(1);
        P.goal_app(2);
        return;
    }
    // The next ship alive and in play; the goal stays as it is in this think [BYTES seg4:0x2e0-0x327].
    const int last = last_ship_bound(g.last_ship, pilot_log_once.last, "seg4:0x2ea");
    for (int k = 0; k <= last; ++k)
        if (k != i && c.obj(kPoolShips, k).state != 1 && c.s(k).alive != 0) return P.order_rec(static_cast<std::int16_t>(k));
    if (P.goal_pool() == kPoolGateCentres) return;
    c.host.message(g.player, kPoolShips, i, 0xb7);  // [BYTES seg4:0x329-0x35f]
    P.goal_pool(kPoolGateCentres);
    P.goal_rec(0);
    P.goal_act(2);
    P.order(0);
}

// seg4:0x451-0x49e, in the re-plan of a duel for a ship whose goal and order object are both out of play: with the goal
// gone for good, the first other ship that is not gone becomes the record of its order, and without one the order ends.
// So the opponents turn on each other once the player is dead. The order's pool stays as it is, and a ship that waits
// off-world or is destroyed counts too, as in the original [BYTES seg4:0x455-0x49e].
void next_duel_target(PilotCtx& c, int i) {
    Pilot P = c.p(i);
    if (c.obj(P.goal_pool(), P.goal_rec()).state != 1) return;
    const int last = last_ship_bound(c.g.last_ship, pilot_log_once.last, "seg4:0x466");
    for (int k = 0; k <= last; ++k)
        if (k != i && c.obj(kPoolShips, k).state != 1) return P.order_rec(static_cast<std::int16_t>(k));
    P.order(0);
}

// The re-plan [BYTES seg4:0x3b1-0x863].
void replan(PilotCtx& c, int i, Pilot P, const ThinkState& s) {
    WaveGlobals& g = c.g;
    // a. A gone goal whose order object has gone too [BYTES seg4:0x3ec-0x49e]
    if (c.obj(P.goal_pool(), P.goal_rec()).state != 0 && P.order() != 0 && P.order() != 7 &&
        P.order_pool() != -1 && c.obj(P.order_pool(), P.order_rec()).state != 0) {
        if (g.wave_kind == kDuelWave)
            next_duel_target(c, i);  // [BYTES seg4:0x451-0x497]
        else
            P.order(0);  // [BYTES seg4:0x499-0x49e]
    }
    // b. The Strategy player's step back [BYTES seg4:0x4a4-0x4e8]
    if (i == g.player && is_virused(c.w.play_mode)) step_strategy_back(c);
    // c. [BYTES seg4:0x4eb-0x562]
    bool to_f = revenge_recall(c, i) != 0;  // seg4:0x702e
    if (!to_f && gate_kind(P.goal_pool(), P.goal_rec()) != 0 && P.goal_app() == 2 && P.goal_act() == 2 &&
        !(i == g.player && g.player_game != 0) && s.team != 7)
        to_f = true;
    if (to_f) {
        // f. [BYTES seg4:0x816-0x857]
        if (gate_kind(P.goal_pool(), P.goal_rec()) == 2) c.host.gate_goal(i);
        c.host.target(i, P.goal_pool(), P.goal_rec());
        P.replan_at(s.now + 3000);
    } else {
        c.host.reactions(i);  // seg13:0x7ba2
        if (P.next_talk_at() == 1) P.next_talk_at(s.now + 5000);
        // d. [BYTES seg4:0x567-0x6eb]
        if (!(P.goal_act() == 4 || (g.wave_kind == kRaceWave && s.team != 7))) renew_estimate(c, i, P, s);
        // e. The Enforcer's self-order [BYTES seg4:0x6ef-0x814]
        if (s.team == 7 && P.order() < 0x14 && P.goal_pool() != 11 && P.goal_pool() != 12 && P.goal_pool() != 4)
            order_enforcer(c, i, P, s);
    }
    cloak_shield(c, i);  // g. seg4:0x79ae(i) [BYTES seg4:0x85c-0x860]
}

// The estimate, its aim point (a cloaked ship's guessed place) and the distance to it
// [BYTES seg4:0x88e-0x8ad seg4:0x8c9-0x8e9].
void measure_estimate(PilotCtx& c, int i, Pilot P, ThinkState& s) {
    WaveGlobals& g = c.g;
    s.ep = P.est_pool(), s.er = P.est_rec();
    std::int16_t ax = 0, ay = 0;  // the aim point [bp-0x24], [bp-0x22]
    if (s.ep == 14 && ship_or_zero<ThinkScratch>(c, s.er, pilot_log_once.ship, "seg4:0x893").cloaked != 0 && g.demons_gate == 0) {  // [BYTES seg4:0x88e-0x8ad]
        Pilot T(ship_or_zero<ThinkScratch>(c, s.er, pilot_log_once.ship, "seg4:0x8a5"));
        ax = T.guess_x();
        ay = T.guess_y();
    } else {
        const ObjectRecord& O = c.obj(s.ep, s.er);
        ax = O.x;
        ay = O.y;
    }
    std::int16_t ddx = 0, ddy = 0;
    s.d = cells_between(c.obj(kPoolShips, i), ax, ay, ddx, ddy);
}

// Defend: the weapons, and a burst of thrust close to the goal [BYTES seg4:0x8ec-0x967].
void defend(PilotCtx& c, int i, Pilot P, const ThinkState& s) {
    WaveGlobals& g = c.g;
    if (s.d < 400 && s.ep == 14 && P.goal_pool() == s.ep && P.goal_rec() == s.er && !held_by_ambulance(c, i)) {
        if (static_cast<std::int8_t>(P.weapon_wait()) <= 0) c.host.weapon_system(i);  // seg4:0x5654
        P.weapon_wait(static_cast<std::uint8_t>(P.weapon_wait() + static_cast<std::uint8_t>(4 - g.detail)));
        if (s.d < 100) c.host.thrust(i, 2);
    }
    P.no_cap(1);
    P.est_app(5);
}

// The approach with a class-2 weapon: away while no missile of its own flies, else toward the
// target [BYTES seg4:0x994-0xa47].
void approach_with_class2(PilotCtx& c, int i, Pilot P, const ThinkState& s) {
    if (P.goal_act() == 1) {
        if (s.d < 160) {
            bool none = true;  // [bp-0x4a]: no live pool-6 record of its own
            for (int k = 0; k < c.pools.in_use(6); ++k) {
                const MissileSlot& M = c.pools.missile(k);
                if (c.obj(6, k).state == 0 && M.launcher_pool == 14 && M.launcher_rec == i) none = false;
            }
            if (none) {
                P.est_app(5);
                P.goal_app(5);
                P.weapon_wait(0);
            } else {
                P.est_app(2);
                P.goal_app(2);
            }
        } else if (s.d > 210) {
            P.est_app(2);
            P.goal_app(2);
        } else if (P.goal_app() == 5) {
            P.est_app(5);
        }
    } else {
        P.weapon_class(0);
    }
}

// The waits [BYTES seg4:0xa4c-0xa76]: cbw, dec, a negative result becomes 0.
void count_down_waits(Pilot P) {
    auto dec_floor_b = [](std::uint8_t b) {
        const std::int16_t v = sub16(static_cast<std::int16_t>(static_cast<std::int8_t>(b)), 1);
        return static_cast<std::uint8_t>(v < 0 ? 0 : v & 0xff);
    };
    P.weapon_wait(dec_floor_b(P.weapon_wait()));
    P.gun_wait(dec_floor_b(P.gun_wait()));
    {
        const std::int16_t v = sub16(P.wait2(), 1);
        P.wait2(v < 0 ? std::int16_t{0} : v);
    }
}

// Near the same target too long: mark the grudge and choose another goal
// [BYTES seg4:0xaed-0xafd seg4:0xb1e].
void change_stale_goal(PilotCtx& c, int i, Pilot P, const ThinkState& s) {
    ShipRecord& S = P.rec();
    if (P.goal_pool() == 14) {  // grudge byte +0xc2 + goal rec = 0xff [BYTES seg4:0xaed-0xafd]
        const int off = pw::kGrudge0 + P.goal_rec();
        if (off >= 0 && off < static_cast<int>(kShipRecordSize))
            set_ship_b(S, off, 0xff);
        else
            guard_todo(pilot_log_once.grudge, "a grudge byte past the ship record", "seg4:0xafd");
    }
    P.replan_at(0);
    P.order(-1);
    choose_goal(c, i);  // seg4:0x2f98(i, 1) [BYTES seg4:0xb1e]
    P.goal_since2(s.now);
    P.goal_since(s.now);
    P.copy_estimate_to_goal();
}

// The near path: the weapons on a target within 400 cells [BYTES seg4:0xa83-0xba6].
void fight_near(PilotCtx& c, int i, Pilot P, const ObjectRecord& own, const ThinkState& s) {
    WaveGlobals& g = c.g;
    ShipRecord& S = P.rec();
    if (i != g.player && static_cast<std::uint32_t>(P.goal_since() + 19000u) < s.now &&
        (P.order() == 0 ||
         (P.order_until() < s.now && P.order() != 4 && P.order() != 1 && P.order() != 0x17)))
        change_stale_goal(c, i, P, s);
    std::int16_t w = 0;  // [bp-6]
    if (static_cast<std::int8_t>(P.weapon_wait()) <= 0 && own.on_screen != 0) w = c.host.weapon_system(i);
    if (P.est_app() == 2 && w == 0 && static_cast<std::int8_t>(P.gun_wait()) <= 0 &&
        !(s.ep == 0 && selected_weapon(S) == 5))
        c.host.gun(i);  // seg11:0x4e0a(i) [BYTES seg4:0xba3-0xba6]
}

}  // namespace

void think(PilotCtx& c, int i) {
    WaveGlobals& g = c.g;
    if (g.wave_kind == kRaceWave && c.w.race.phase == kRaceRuns) return;  // [BYTES seg4:0x87-0x93]
    if (!ship_ok(i)) {
        guard_todo(pilot_log_once.ship, "a ship index outside the ship table", "seg4:0x97");
        return;
    }
    Pilot P = c.p(i);
    ShipRecord& S = c.s(i);
    ThinkState s;
    s.now = g.now;
    P.no_cap(0);  // [BYTES seg4:0x9c]
    s.team = c.team(i);
    drop_barred_goal(c, i, P, s);
    if (g.demons_gate != 0) c.host.demons_gate(i);  // [BYTES seg4:0x174-0x249] (M6)
    if (g.wave_kind == kDuelWave && (g.player_game == 0 || i != g.player)) hold_duel_order(c, i);  // [BYTES seg4:0x24f-0x382]
    if (g.wave_kind == kRaceWave && P.goal_pool() != 12 && s.team != 7) P.replan_at(s.now);  // [BYTES seg4:0x388-0x3ac]

    // ---- the re-plan [BYTES seg4:0x3b1-0x863]
    const bool due = P.replan_at() < s.now || c.obj(P.goal_pool(), P.goal_rec()).state != 0;
    if (due) replan(c, i, P, s);

    // ---- every think [BYTES seg4:0x864-0xbd2]
    P.thinks(add16(P.thinks(), 1));
    if (c.w.play_mode != PlayMode::kVirusedAction) hazard_step(c, i);  // seg4:0x4fc8 [BYTES seg4:0x86d-0x878]
    measure_estimate(c, i, P, s);
    if (P.goal_act() == 4) defend(c, i, P, s);
    if (held_by_ambulance(c, i)) return;  // [BYTES seg4:0x97c-0x990]
    if (P.weapon_class() == 2 && P.goal_act() != 4) approach_with_class2(c, i, P, s);
    count_down_waits(P);
    if (P.est_act() != 1) return;  // [BYTES seg4:0xa7a-0xa7f]
    const ObjectRecord& own = c.obj(kPoolShips, i);
    if (s.d < 400 && (g.detail > 1 || own.on_screen != 0)) {
        fight_near(c, i, P, own, s);
        return;
    }
    if (S.fuel > 150 && s.d > 700) {  // [BYTES seg4:0xbad-0xbcd]
        c.host.thrust(i, 2);
        P.no_cap(1);
    }
}

// --- more PilotHost defaults ------------------------------------------------------------------------
std::int16_t PilotHost::weapon_word(int, int) {
    guard_todo(pilot_log_once.wword, "the weapon table", "DGROUP:0x2f54");
    return 0;
}
std::int16_t PilotHost::defender_word(const World& w, int k, int off) {
    return defender_table(w).at(k).word_b(off);  // DGROUP:0x52fe + 0x24·k + off (defenders.h)
}
int PilotHost::visible_count() {
    guard_todo(pilot_log_once.vcount, "the visibility list", "DGROUP:0x9146");
    return 0;
}
void PilotHost::visible_entry(int, std::int8_t& pool, std::int8_t& rec) {
    guard_todo(pilot_log_once.ventry, "the visibility list", "DGROUP:0x507c");
    pool = -1;
    rec = 0;
}
void PilotHost::target_mark(std::int16_t& pool, std::int16_t& rec) {
    guard_todo(pilot_log_once.mark, "the words DGROUP:0x6e52/0x6e54", "seg4:0x8b55");
    pool = -1;
    rec = -1;
}
void PilotHost::steal_text(int, int, int) {
    guard_todo(pilot_log_once.steal, "the demo's command line as a rival (M6)", "seg4:0x6906");
}
void PilotHost::watch_ship(int) { guard_todo(pilot_log_once.watch, "the watch windows' ship refresh", "seg13:0x6890"); }
void PilotHost::watch_tail() { guard_todo(pilot_log_once.tail, "the watch windows' tail calls", "seg13:0x67f2"); }
bool PilotHost::smart_window() { return false; }
std::int16_t PilotHost::smwnd() { return 0; }
std::int16_t PilotHost::ship_anim() { return 0; }  // hud/target.h ship_anim
void PilotHost::all_ships_notice(int) {
    guard_todo(pilot_log_once.notice, "the All Ships notice", "seg13:0x6881");
}

// --- seg4:0x474c, the helper's announcement -------------------------------------------------------
namespace {

// The message for a helper that joins the player's attack on (pool, rec); 0 for a pool without one.
int joined_attack_message(PilotCtx& c, int i, int pool, int rec) {
    switch (pool) {
    case kPoolRocks:
    case kPoolGatePosts:
    case 1: return 0xa6;  // the icon fragments [BYTES seg4:0x4799-0x47ab]
    case kPool9: return 0xa7;          // a virus [BYTES seg4:0x47b1-0x47b7]
    case kPoolIcons:                   // `capturable` 1, else any other value [BYTES seg4:0x47bd-0x47dd]
        return c.obj(kPoolIcons, rec).capturable == 1 ? 0xa8 : 0xa9;
    case 2: return 0xaa;  // a defender [BYTES seg4:0x47e2-0x47e8]
    case kPoolShips:      // [BYTES seg4:0x47ed-0x483f]
        if (c.host.relation(i, rec) >= 0) return 0xac;
        return c.team(rec) == kTeamPirates ? 0xad : 0xab;
    default: return 0;
    }
}

}  // namespace

void announce_help(PilotCtx& c, std::uint32_t& quiet_until, int i, int pool, int rec, int kind) {
    if (quiet_until > c.g.now) return;                    // unsigned, `ja` [BYTES seg4:0x4757-0x4764]
    if (c.obj(kPoolShips, i).on_screen == 0) return;      // the literal 14 [BYTES seg4:0x4766-0x4773]
    quiet_until = c.g.now + 20000u;                       // [BYTES seg4:0x4778-0x4781]
    const int code = kind == 5 ? 0xa5 : kind == 2 ? joined_attack_message(c, i, pool, rec)
                                                  : 0;
    if (code != 0) c.host.message(c.g.player, kPoolShips, i, code);  // [BYTES seg4:0x4842-0x484b]
}

// --- seg4:0x4d00, the needs -------------------------------------------------------------------------
void needs(PilotCtx& c, int i) {
    Pilot P = c.p(i);
    ShipRecord& S = c.s(i);
    if (P.est_pool() == 12 && P.est_act() == 2) return;  // leaving [BYTES seg4:0x4d0f-0x4d20]
    if (c.g.demons_gate != 0) return;                     // [BYTES seg4:0x4d24-0x4d29]
    // Defenders hunting i [BYTES seg4:0x4d2d-0x4e17]
    if (c.pools.in_use(2) != 0 && c.team(i) != 7 && c.g.detail >= 2 && (P.order() == 0 || P.order() == 7)) {
        const std::int16_t bound = 20000;  // [bp-0xe], never lowered: the last match is kept
        std::int16_t last_k = -1, n = 0;
        for (int k = 0; k < c.pools.in_use(2); ++k) {
            if (c.obj(2, k).state != 0) continue;
            if (c.host.defender_word(c.w, k, defw::kTargetPool) != 14 || c.host.defender_word(c.w, k, defw::kTargetRec) != i ||
                c.host.defender_word(c.w, k, defw::kState) != 15)
                continue;
            n = add16(n, 1);
            const std::int16_t d = cells_from(c.obj(kPoolShips, i), c.obj(2, k));
            if (d < bound) last_k = static_cast<std::int16_t>(k);
        }
        if (n > 1 || bound < 180) {
            P.est_pool(2);
            P.est_rec(last_k);
            P.est_act(1);
            P.est_app(2);
            ship_reaction(c, i, 2, last_k, 6);
        }
    }
    // Fuel [BYTES seg4:0x4e1a-0x4f57]
    if (idiv16(c.host.design_word(S.design_index, desw::kTank), 10) > S.fuel) {
        if (S.fuel != 0) {
            const std::int16_t r = static_cast<std::int16_t>(c.rng.rand());
            const std::int16_t m = (S.fuel == -1) ? std::int16_t{0} : imod16(r, S.fuel);
            if (m > 150) return;  // [BYTES seg4:0x4e40-0x4e4e]
        }
        std::int16_t best = 20000, k4 = -1;
        for (int k = 0; k < c.pools.in_use(4); ++k) {
            if (c.obj(4, k).state != 0) continue;
            const std::int16_t d = cells_from(c.obj(kPoolShips, i), c.obj(4, k));
            if (d < best) {
                best = d;
                k4 = static_cast<std::int16_t>(k);
            }
        }
        if (k4 >= 0) {  // [BYTES seg4:0x4eb9-0x4ee6]
            P.est_pool(4);
            P.est_rec(k4);
            P.est_act(2);
            P.replan_at(c.g.now + 4000);
            P.est_app(2);
            P.order(0);
            return;
        }
        if (resources_and_credit(S) < 200) {  // [BYTES seg4:0x4ee9-0x4f57]
            if (c.g.wave_kind != kDuelWave) {
                c.host.message(c.g.player, kPoolShips, i, 0xb7);
                P.est_pool(12);
                P.est_rec(0);
                P.est_act(2);
                P.est_app(2);
            }
        } else if (c.host.ambulance_call(i) != 0) {
            P.est_pool(7);
            P.est_rec(0);
            P.est_act(3);
            P.est_app(2);
        }
    }
    // Held by another ship's tether: attack the holder [BYTES seg4:0x4f5b-0x4fb6]
    const ObjectRecord& O = c.obj(kPoolShips, i);
    if (O.owner_pool != 14 || P.est_act() == 4) return;
    if (P.est_pool() == 14 && O.owner_rec == P.est_rec()) return;
    P.est_pool(14);
    P.est_rec(O.owner_rec);
    P.est_app(2);
    P.est_act(1);
    P.order(0);
}

}  // namespace is::world
