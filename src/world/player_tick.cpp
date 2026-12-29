// The player's 1500 ms tick seg7:0xdaf-0x117d (src/world/player_tick.h). The readings are
// work/world/m4s8/tick-report.md's "Readings no verifier has checked" [BYTES seg7:0xdaf-0x117d
// seg13:0x2f30-0x3005]. 16-bit arithmetic as the original's (ADR 0013 decision 7).
#include "world/player_tick.h"

#include "world/ambulance.h"
#include "world/flight.h"
#include "world/pilot.h"
#include "world/record_checks.h"
#include "world/update.h"
#include "world/world.h"

namespace is::world {

namespace {

// The one-time logs, one flag for each kind of line: the first place that meets it logs its own
// address, the other places stay silent.
struct PlayerTickLogOnce {
    LogOnce player, ship, object, pool;
    LogOnce wave_event, duel_tank_respawn, mirror, player_estimate;
    LogOnce bidding_report, attitude_change, rivals, defenders_gate_check;
    LogOnce claim_reset, callins, cloak_guess, ship_defenders_tick;
    LogOnce text;
};
PlayerTickLogOnce g_log_once;

// A ship record through an index from a record word: outside the table it reads a zeroed scratch
// record [DESIGN ADR 0016 decision 2].
const ShipRecord& ship_at_or_zero(UpdateCtx& c, int i, const char* address) {
    if (ship_ok(i)) return c.flight.ships[static_cast<std::size_t>(i)];
    static const ShipRecord zero{};
    guard_todo(g_log_once.ship, "a ship index outside the ship table", address);
    return zero;
}

// Record i of pool 14 through the pool pointer DGROUP:0x1e30; outside the pool's storage a zeroed
// scratch record [DESIGN ADR 0016 decision 2].
const ObjectRecord& pool14_or_zero(UpdateCtx& c, int i, const char* address) {
    Pools& p = c.flight.pools;
    if (i >= 0 && i < p.records(kPoolShips)) return p.rec(kPoolShips, i);
    static const ObjectRecord zero{};
    guard_todo(g_log_once.object, "a pool-14 record outside the pool", address);
    return zero;
}

// The ambulance's re-entry watch [BYTES seg7:0xdfb-0xe32]: with dword DGROUP:0x6da8 = 0, a served
// ship (DGROUP:0x952e >= 0) and DGROUP:0x9e49 in 0 ... 8 (signed), DGROUP:0x6da8 = 1 when the
// state is 6 ... 8, or when the visit deadline dword DGROUP:0x1e88 is 0 while the ambulance (pool 7
// record 0, far DGROUP:0x1e14) has `state` != 0; the frame's step 20 then runs seg16:0x33a2 and
// seg16:0x3306 (update.cpp) [BYTES seg7:0xc7c-0xc8f].
void reentry_watch(UpdateCtx& c, World* w) {
    WaveGlobals& g = c.flight.g;
    if (c.f.reentry_due != 0) return;  // [BYTES seg7:0xdfb seg7:0xe01]
    if (g.served_ship < 0) return;  // [BYTES seg7:0xe03 seg7:0xe08]
    if (g.amb_state < 0 || g.amb_state >= 9) return;  // [BYTES seg7:0xe0a-0xe16]
    if (g.amb_state < 6) {  // [BYTES seg7:0xe18 seg7:0xe1d]
        // Without a frame World (a test) DGROUP:0x1e88 reads 0 [DESIGN].
        const std::uint32_t visit_due = w ? w->visit_due : 0u;
        if (visit_due != 0) return;  // [BYTES seg7:0xe1f seg7:0xe25]
        Pools& p = c.flight.pools;
        const std::int16_t a_state = p.records(kPool7) > 0 ? p.rec(kPool7, 0).state : std::int16_t{0};
        if (a_state == 0) return;  // [BYTES seg7:0xe27-0xe30]
    }
    // [BYTES seg7:0xe32]. The frame's FrameGlobals::reentry_due and AmbulanceState::reentry_due stand
    // for the one word; the next frame's sync copies the store in, so both are written (ambulance.h)
    // [DESIGN]. Without a frame World (a test) the frame's word is the only one.
    c.f.reentry_due = 1;
    if (w) ambulance_state(*w).reentry_due = 1;
}

// The Action-mode block seg7:0xf07-0x1079 (PlayMode = 0).
void action_goal(UpdateCtx& c, const PlayerTickLinks& links, PlayerTickState& st, int p) {
    WaveGlobals& g = c.flight.g;
    ShipRecord& P = c.flight.ships[static_cast<std::size_t>(p)];
    // seg4:0x59bc, the player's goal estimate; its AX goes to [bp-8], which nothing reads
    // [BYTES seg7:0xf07 seg7:0xf0c].
    if (links.player_estimate)
        (void)links.player_estimate();
    else
        guard_todo(g_log_once.player_estimate, "the player's goal estimate (M5)", "seg4:0x59bc");
    // The goal words from the estimate's words [BYTES seg7:0xf0f-0xf31].
    P.goal_pool = P.est_pool;
    P.goal_rec = P.est_rec;
    P.goal_act = P.est_act;
    P.goal_app = P.est_app;
    // A pool-9 goal with +0x38 = 1 stamps dword DGROUP:0x8714 = frame# [BYTES seg7:0xf35-0xf4b].
    if (P.goal_pool == 9 && P.goal_act == 1) st.virus_goal_frame = g.game_frames;
    // [BYTES seg7:0xf4f-0xf84]: +0x38 = 1, word +0x52 = 1 or 5, and pool-14 record +0x56 in play.
    const bool hunt = P.goal_act == 1 && (P.order == 1 || P.order == 5) &&
                      pool14_or_zero(c, P.order_rec, "seg7:0xf7f").state == 0;
    if (hunt) {
        // A ship goal q whose own goal is ship +0x56 with its +0x38 = 1: seg13:0x7b40(+0x56)
        // [BYTES seg7:0xf88-0xfb4].
        if (P.goal_pool == 0xe) {
            const ShipRecord& Q = ship_at_or_zero(c, P.goal_rec, "seg7:0xf91");
            if (Q.goal_act == 1 && Q.goal_pool == 0xe && Q.goal_rec == P.order_rec) {
                if (links.bidding_report)
                    links.bidding_report(P.order_rec);
                else
                    guard_todo(g_log_once.bidding_report, "the goal ship's report (M5)", "seg13:0x7b40");
            }
        }
    } else {
        // [BYTES seg7:0xfb8-0xfe7]: the goal is ship q (+0x38 = 1) and q's goal is a ship other
        // than the player (q's +0x38 = 1).
        bool chase = P.goal_pool == 0xe && P.goal_act == 1;
        const ShipRecord* Q = nullptr;
        if (chase) {
            Q = &ship_at_or_zero(c, P.goal_rec, "seg7:0xfcc");
            chase = Q->goal_act == 1 && Q->goal_pool == 0xe && Q->goal_rec != p;
        }
        if (chase) {
            // DGROUP:0x596 + 1, and above 1 the call with b = min(10, q's signed byte +0xfd + 9p)
            // [BYTES seg7:0xfe9-0x1026]: seg13:0x2714(q's +0x34, player, 2(10 - b), 5(10 - b),
            // 0, 7), then DGROUP:0x596 = -4.
            st.chase_pace = add16(st.chase_pace, 1);
            if (st.chase_pace > 1) {
                std::int8_t b = ship_sb(*Q, pw::kEvents0 + 9 * p + 7);  // [BYTES seg7:0xfff-0x1009]
                if (b > 10) b = 10;
                const std::int16_t a = sub16(10, b);  // `sub ax, 0xa; neg ax` [BYTES seg7:0x100a-0x100d]
                if (links.attitude_change)
                    links.attitude_change(Q->goal_rec, p, add16(a, a), mul16(a, 5), 0, 7);  // [BYTES seg7:0x100f-0x101e]
                else
                    guard_todo(g_log_once.attitude_change, "the attitude change (M5)", "seg13:0x2714");
                st.chase_pace = -4;  // [BYTES seg7:0x1026]
            }
        } else if (P.goal_pool != 0xe || P.goal_act == 1) {
            st.chase_pace = 0;  // [BYTES seg7:0x102e-0x1042]
        }
    }
    // A goal of pool 0, 4 or 11 with +0x38 = 2: seg4:0x6700(player) [BYTES seg7:0x1048-0x1079].
    if ((P.goal_pool == 0 || P.goal_pool == 4 || P.goal_pool == 0xb) && P.goal_act == 2) {
        if (links.rivals)
            links.rivals(p);
        else
            guard_todo(g_log_once.rivals, "the player's goal object (M5)", "seg4:0x6700");
    }
}

// The ship loop seg7:0x10b9-0x1166 over i = 0 ... DGROUP:0x9316 (signed `jle`).
void ship_loop(UpdateCtx& c, int p) {
    WaveGlobals& g = c.flight.g;
    Pools& pools = c.flight.pools;
    ShipRecord& P = c.flight.ships[static_cast<std::size_t>(p)];
    for (int i = 0; i <= g.last_ship; ++i) {
        if (!ship_ok(i)) {  // [DESIGN ADR 0016 decision 2] a ship count past the table
            guard_todo(g_log_once.ship, "a ship index outside the ship table", "seg7:0x10c9");
            break;
        }
        ShipRecord& S = c.flight.ships[static_cast<std::size_t>(i)];
        if (i != p) {  // [BYTES seg7:0x10c1-0x10c7]
            // Ship i's signed byte +0xc2 + player in 1 ... 19 falls by 1 once frame# / 10 (seg5:0x2b4,
            // unsigned 32-bit) minus ship i's sign-extended word +0x44 is not 0 ... 60 (32-bit,
            // `or bx, bx; jne` then `cmp cx, 0x3c; jbe`), and both ships' bytes +0x13e + the other
            // go to 0 [BYTES seg7:0x10d2-0x111b].
            const std::int8_t r = ship_sb(S, pw::kGrudge0 + p);
            if (r > 0 && r < 0x14) {
                const std::uint32_t t = g.game_frames / 10u;
                const std::uint32_t d = t - static_cast<std::uint32_t>(static_cast<std::int32_t>(S.hit_stamps[0]));
                if (d > 60u) {
                    set_ship_b(S, pw::kGrudge0 + p, lo8(r - 1));  // [BYTES seg7:0x1108]
                    set_ship_b(S, pw::kFight0 + p, 0);  // [BYTES seg7:0x110e]
                    set_ship_b(P, pw::kFight0 + i, 0);  // [BYTES seg7:0x111b]
                }
            }
        }
        // A team-7 ship (design word DGROUP:0x970a = 7) destroyed (`state` 1) with byte +0x5e = 1
        // goes back off-world, `state` 100, with `alive` +0xec = 1; the record is pool DGROUP:0x9324's
        // through the pool table DGROUP:0x1df8 [BYTES seg7:0x111f-0x1158].
        if (i < pools.records(g.ship_pool)) {
            ObjectRecord& o = pools.rec(g.ship_pool, i);
            if (o.state == 1 && c.flight.host.design_kind(S.design_index) == 7 && ship_sb(S, pw::kClass) == 1) {
                o.state = 100;  // [BYTES seg7:0x1152]
                S.alive = 1;    // [BYTES seg7:0x1158]
            }
        } else {
            guard_todo(g_log_once.object, "a ship-pool record outside the pool", "seg7:0x112e");
        }
    }
}

}  // namespace

void player_tick(UpdateCtx& c) {
    WaveGlobals& g = c.flight.g;
    Pools& pools = c.flight.pools;
    const int p = g.player;
    if (!ship_ok(p)) {  // [DESIGN ADR 0016 decision 2]
        guard_todo(g_log_once.player, "the player index outside the ship table", "seg7:0xdb6");
        return;
    }
    ShipRecord& P = c.flight.ships[static_cast<std::size_t>(p)];
    // Due once dword +0x156 is at or below now: `ja` past the tick on the high word, then on the
    // low word, unsigned [BYTES seg7:0xdaf-0xdca].
    if (P.refresh_at.get() > g.now) return;
    // DGROUP:0x951a != 0 jumps to seg7:0x1179: seg13:0x2f30 alone, +0x156 not re-armed, so it
    // runs on every frame of the autopilot [BYTES seg7:0xdce seg7:0xdd3 seg7:0x1179 seg7:0x117d].
    if (g.autopilot != 0) {
        ship_goal_text(c, p);
        return;
    }
    // +0x156 = now + 1500, `add 0x5dc; adc 0` [BYTES seg7:0xdd7-0xde1], then seg13:0x6716(player)
    // (flight.h ship_touched): seg7:0x1208 without a shake, else +0x156 = now - 1, so a shaking
    // screen makes the tick due again on the next frame [BYTES seg7:0xde5-0xdee seg13:0x6720-0x6753].
    // The cloaked player's ghost is that seg7:0x1208: object byte +0x2e = 0xfe takes seg8:0xb76's
    // mask (sprite.cpp) [BYTES seg8:0x11ea-0x1231] [ORACLE core-0010].
    P.refresh_at.set(g.now + 1500u);
    ship_touched(c.flight, p);
    World* w = c.host.frame_world(pools);
    // Without a frame World (a test) every slot is empty [DESIGN].
    const PlayerTickLinks no_links;
    const PlayerTickLinks& links = w ? player_tick_links(*w) : no_links;
    // DGROUP:0x913e != 0 (the wave start's chance block, or a kind-2 pod): seg18:0x5cec
    // [BYTES seg7:0xdef-0xdf6]. Without a frame World it reads 0 [DESIGN].
    if (w && w->wave_event_pending != 0) {
        if (links.wave_event)
            links.wave_event();
        else
            guard_todo(g_log_once.wave_event, "the wave's chance event", "seg18:0x5cec");
    }
    reentry_watch(c, w);
    // A ship whose byte +0xeb is still set while its object byte +0x2e is 0 (pool 14 through
    // DGROUP:0x1e30, i = 0 ... DGROUP:0x9316) gets +0xeb = 0 [BYTES seg7:0xe3b-0xe6f]. For the
    // player the frame's branch keeps the tick off while +0xeb is set (update.cpp), so only other
    // ships meet it.
    for (int i = 0; i <= g.last_ship; ++i) {
        if (!ship_ok(i)) {  // [DESIGN ADR 0016 decision 2]
            guard_todo(g_log_once.ship, "a ship index outside the ship table", "seg7:0xe42");
            break;
        }
        ShipRecord& S = c.flight.ships[static_cast<std::size_t>(i)];
        if (S.no_turn != 0 && pool14_or_zero(c, i, "seg7:0xe58").vanish_state == 0) S.no_turn = 0;  // [BYTES seg7:0xe61]
    }
    // A kind-7 wave: seg12:0x515e [BYTES seg7:0xe71-0xe78].
    if (g.wave_kind == 7) {
        if (links.duel_tank_respawn)
            links.duel_tank_respawn();
        else
            guard_todo(g_log_once.duel_tank_respawn, "the kind-7 respawn (M6)", "seg12:0x515e");
    }
    // Demon's Gate (DGROUP:0x92e8) in a player game (DGROUP:0x95bc != 0): PlayMode = 0; with
    // DGROUP:0x94b2 != 0, the player alone (DGROUP:0x9316 = 0) and frame# > 100 (unsigned), the
    // mirror [BYTES seg7:0xe7d-0xefb]. Without a frame World DGROUP:0x94b2 reads 0 [DESIGN].
    if (g.demons_gate != 0 && g.player_game != 0) {
        if (w) w->play_mode = PlayMode::kAction;  // [BYTES seg7:0xe8b]
        if (w && w->w94b2 != 0 && g.last_ship == 0 && g.game_frames > 100u) {
            if (links.demons_gate_mirror)
                links.demons_gate_mirror(p);
            else
                guard_todo(g_log_once.mirror, "Demon's Gate's mirror (M6)", "seg7:0xea7");
        }
    }
    if (player_flies(c.flight.play_mode)) {  // [BYTES seg7:0xefe seg7:0xf03]
        // Without a frame World (a test) the block's words start from 0 at each tick [DESIGN].
        PlayerTickState no_words;
        action_goal(c, links, w ? player_tick_state(*w) : no_words, p);
    }
    if (links.defenders_gate_check)  // [BYTES seg7:0x107a]
        links.defenders_gate_check();
    else
        guard_todo(g_log_once.defenders_gate_check, "pool 2 at its gate (M5)", "seg8:0x9ab8");
    if (links.claim_reset)  // [BYTES seg7:0x107f]
        links.claim_reset();
    else
        guard_todo(g_log_once.claim_reset, "the goal reports, message 0xb8 (M5)", "seg13:0x3302");
    // The in-use clamp of pools 0 ... DGROUP:0x9324 (records.h clamp_in_use) [BYTES seg7:0x1084-0x10b7].
    if (g.ship_pool >= 0 && g.ship_pool < kPoolCount) {
        pools.clamp_in_use(g.ship_pool);
    } else {  // [DESIGN ADR 0016 decision 2]
        guard_todo(g_log_once.pool, "a ship pool outside the pool table", "seg7:0x10b1");
        return;
    }
    ship_loop(c, p);
    if (links.callins)  // [BYTES seg7:0x116a]
        links.callins();
    else
        guard_todo(g_log_once.callins, "the computer ships' tick (M5)", "seg4:0x7e2a");
    if (links.cloak_guess)  // [BYTES seg7:0x116f]
        links.cloak_guess();
    else
        guard_todo(g_log_once.cloak_guess, "the hunters' fix on a cloaked ship (M5)", "seg4:0x83ae");
    if (links.ship_defenders_tick)  // [BYTES seg7:0x1174]
        links.ship_defenders_tick();
    else
        guard_todo(g_log_once.ship_defenders_tick, "pool 2's goals (M5)", "seg8:0x9b4e");
    ship_goal_text(c, p);  // [BYTES seg7:0x1179 seg7:0x117d]
}

void ship_goal_text(UpdateCtx& c, int ship) {
    WaveGlobals& g = c.flight.g;
    if (ship != g.player) return;  // [BYTES seg13:0x2f44-0x2f4a]
    if (!ship_ok(ship)) {          // [DESIGN ADR 0016 decision 2]
        guard_todo(g_log_once.player, "the player index outside the ship table", "seg13:0x2f4e");
        return;
    }
    ShipRecord& S = c.flight.ships[static_cast<std::size_t>(ship)];
    if (S.est_pool < 0) {  // signed [BYTES seg13:0x2f53-0x2f60]
        S.est_pool = 0;
        return;
    }
    // Object +0x1a != 0 or the ship is the player: always, here [BYTES seg13:0x2f81-0x2f8e]. Mode 1
    // for another ship or in Strategy mode, 0 for the player in Action mode [BYTES seg13:0x2f90-0x2fa7].
    const int mode = computer_flies(c.flight.play_mode) ? 1 : 0;
    World* w = c.host.frame_world(c.flight.pools);
    if (!w || !player_tick_links(*w).activity_text) {
        guard_todo(g_log_once.text, "the ship activity text of the command line", "seg3:0x1d0a");
        return;
    }
    // The text before the call (lstrcpy to [bp-0xaa]), seg3:0x1d0a(100, ship, mode) into
    // DGROUP:0x8630, and DGROUP:0x58c = 1 when lstrcmp finds them different [BYTES seg13:0x2f63-0x2fd1].
    // The trace seg13:0x4eca (OutputDebugString while INI `Aux` is set) is not ported [DESIGN].
    const std::string before = w->command_line;
    w->command_line = player_tick_links(*w).activity_text(100, ship, mode);
    if (w->command_line != before) w->command_line_changed = 1;
}

}  // namespace is::world
