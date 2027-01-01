// The wave's end (wave_end.h). 16-bit arithmetic as the original's (ADR 0013 decision 7).
#include "world/wave_end.h"

#include "world/hazard_blocks.h"
#include "world/pilot.h"
#include "world/record_checks.h"
#include "world/relations.h"
#include "world/roster.h"

namespace is::world {

namespace {

// `cmp dword [d], 0; je skip; cmp dword [d], now; ja skip`: armed and not above now [BYTES
// seg7:0x5ce seg7:0x5da seg7:0x610 seg7:0x622 seg7:0x6ac seg7:0x6b8].
bool due(std::uint32_t d, std::uint32_t now) { return d != 0 && !(d > now); }

}  // namespace

DeadlineResult wave_deadlines(WaveEndCtx& c) {
    World& w = c.w;
    shell::GameState& s = c.s;
    const std::uint32_t now = static_cast<std::uint32_t>(s.now());
    // DGROUP:0x1e88, the ambulance [BYTES seg7:0x5ce-0x60b]: armed by the mover's states 3/4
    // (ambulance.cpp, seg16:0x568) and rewritten every frame until the vanish's end stops the
    // mover (s3-ambflight-verify.md claims 23, 52a).
    if (due(w.visit_due, now)) {
        w.visit_due = 0;  // [BYTES seg7:0x5e1]
        if (w.player == w.served_ship && w.autopilot == 0) {
            c.host.ambulance_enter();  // state 6, DGROUP:0x914a = 0, seg16:0xcfe(1) [BYTES seg7:0x5fa seg7:0x608]
            return DeadlineResult::kEndPass;
        }
        // Every other case, a player served with DGROUP:0x951a != 0 included (claim 52a as
        // corrected): seg16:0x32a0 [BYTES seg7:0x60b]. With nobody served
        // (DGROUP:0x952e = -1 after a park, the deadline still armed) the drop skips itself
        // [DESIGN ADR 0016 decision 4].
        AmbulanceCtx ac{w, c.amb ? *c.amb : ambulance_state(w), now,
                        c.amb_host ? *c.amb_host : linked_ambulance_host(w)};
        ambulance_drop(ac);
    }
    // DGROUP:0x1e80 [BYTES seg7:0x610-0x705].
    if (due(w.wave_end_due, now)) {
        if (w.player_game != 0) {  // [BYTES seg7:0x62b seg7:0x630]
            if (is_virused(w.play_mode)) w.play_mode = PlayMode::kCommand;  // [BYTES seg7:0x6dd seg7:0x6e4]
            if (ship_ok(w.player) && w.ships[static_cast<std::size_t>(w.player)].alive == 0)
                w.scores_due = now;  // [BYTES seg7:0x6f0 seg7:0x6f7]
            else
                wave_over(c);   // seg9:0x6bc2 [BYTES seg7:0x700]
            w.wave_end_due = 0;  // [BYTES seg7:0x6a0]
            return DeadlineResult::kEndPass;  // jmp seg7:0x1192 [BYTES seg7:0x6a9]
        }
        // DGROUP:0x95bc = 0: the demo, or a virus has the player's ship [BYTES seg7:0x634-0x6a0].
        if (w.dir().byte(nav::kDirState) == 2 && w.demo_pilot_done != 0) c.host.delete_demo_game();  // [BYTES seg7:0x64d]
        if (w.hall_of_justice != 0) {
            // State 8 with DGROUP:0x929c = 0 and the state-8 frame. DGROUP:0x1e80 stays set, so the
            // pass after the Hall ends the game below [BYTES seg7:0x652-0x667].
            s.set(shell::kJustice);
            c.host.hall_of_justice(w);
            return DeadlineResult::kEndPass;
        }
        if (c.setup) wave0_followups(w, *c.setup);  // seg9:0x2828's head [BYTES seg7:0x66a]
        wave_into_directory(c);
        if (ship_ok(w.player) && w.ships[static_cast<std::size_t>(w.player)].alive != 0 && w.demo_restore == 0)
            // seg6:0x885c(0, 0): demogame.sav, by the live DGROUP:0x95bc [BYTES seg7:0x687 seg6:0x8973]
            // [DESIGN ADR 0014].
            c.host.save_lastgame();
        s.enter_game_over();          // seg9:0xd6c [BYTES seg7:0x68f]
        s.request(shell::kIntro);     // DGROUP:0x13de = 1, DGROUP:0x968e = 0 [BYTES seg7:0x694 seg7:0x69a]
        w.wave_end_due = 0;
        return DeadlineResult::kEndPass;
    }
    // DGROUP:0x1e84 [BYTES seg7:0x6ac-0x6da seg7:0x1d8-0x1e6].
    if (due(w.scores_due, now)) {
        // The edition DGROUP:0x920c = 0 (the limited trial) shows the MessageBox first; the tick
        // waits in it, and DGROUP:0x1e50 keeps the value sampled before it [BYTES seg7:0x6bf
        // seg7:0x6c4 seg7:0x6d2].
        if (w.edition == 0) c.host.history_box();
        // seg7:0x1d8 clears DGROUP:0x1e84 [BYTES seg7:0x1d8]. enter_high_scores below runs the
        // same clear on GameState::scores_due, which the program binds to World::scores_due;
        // this clear keeps the word cleared where the GameState is not bound (the tests).
        w.scores_due = 0;
        // seg6:0x5d58 [BYTES seg7:0x1e1]: state 5 with DGROUP:0x1e7c = DGROUP:0x1e50 + 34000 at
        // its end. That DGROUP:0x1e50 was sampled before the MessageBox, so when the player
        // keeps the box up longer than 34 s the next pass finds DGROUP:0x1e7c passed and goes to
        // state 4 (GAME OVER) at once: the unregistered run of core-0001 waited 5.7 min and saw
        // no table [BYTES seg6:0x5f5e-0x5f6b seg7:0x430 seg7:0x437] [ORACLE core-0001]. The
        // table seg6:0x5f7a / seg6:0x62b6 and the .ded save seg6:0x885c(1, 1) (which the trial
        // refuses silently, formats.md) are the hooks' [OPEN] [DESIGN ADR 0014].
        s.enter_high_scores(false);
        return DeadlineResult::kEndPass;  // [BYTES seg7:0x1e6]
    }
    return DeadlineResult::kContinue;
}

void wave_over(WaveEndCtx& c) {
    World& w = c.w;
    c.host.music(-1, 1);              // seg10:0x7480(-1, 1) [BYTES seg9:0x6bd4]
    c.s.deadlines().debrief_nav = 0;  // DGROUP:0x1e74 [BYTES seg9:0x6bdf]
    if (w.kind == 6) c.host.race_credit();  // [BYTES seg9:0x6be3] [OPEN M6]
    if (w.hall_of_justice != 0) {  // [BYTES seg9:0x6c5b]
        c.s.set(shell::kJustice);  // DGROUP:0x90f4 = 8 [BYTES seg9:0x6c62]
        c.host.hall_of_justice(w);  // DGROUP:0x929c = 0, seg16:0x6928(0) [BYTES seg9:0x6c6a seg9:0x6c6e]
        w.warrant = -1;            // [BYTES seg9:0x6c74]
        // Only a Terminator-class Enforcer (+0x5e = 0) ordered against the player is taken off;
        // the escort (class 1) keeps `alive` [BYTES seg9:0x6c7a-0x6cb3] (verified claim 9).
        for (int k = 0; k <= w.last_ship && ship_ok(k); ++k) {
            ShipRecord& s = w.ships[static_cast<std::size_t>(k)];
            if (ship_team(w, k) == 7 && ship_sb(s, pw::kClass) == 0 && s.order_rec == w.player) s.alive = 0;
        }
        return;  // no seg9:0x6cc4 on this path [BYTES seg9:0x6cbc]
    }
    debrief_entry(c, 0);  // [BYTES seg9:0x6cb8]
}

void free_wave_buffers(const World& w, WaveEndHost& host) {
    for (int p = 0; p <= 14; ++p)
        for (int r = 0; r < w.pools.allocated(p) && r < w.pools.records(p); ++r) host.free_buffer(p, r);
}

void debrief_entry(WaveEndCtx& c, int arg) {
    World& w = c.w;
    c.host.reset_sounds();         // seg10:0x7db8 [BYTES seg9:0x6cd1]
    c.host.close_watch_windows();  // seg13:0x65f2(1) [BYTES seg9:0x6cd8]
    // DGROUP:0x1e74 = 0, state 2, DGROUP:0x92e4 = 0 [BYTES seg9:0x6ce1 seg9:0x6ce5 seg9:0x6ceb].
    c.s.enter_debriefing(false);
    w.restored = 0;
    c.host.clear_restored();
    if (w.kind == 6) c.host.race_refuel();  // seg9:0x6db0 [BYTES seg9:0x6cf6] [OPEN M6]
    // DGROUP:0x92e0: the port allocates no such block [BYTES seg9:0x6cf9-0x6d1b] [DESIGN].
    c.host.delete_wave_objects();  // seg9:0x1092 [BYTES seg9:0x6d21]
    free_wave_buffers(w, c.host);  // [BYTES seg9:0x6d30-0x6d53]
    c.host.close_hud();         // seg11:0x2f0 [BYTES seg9:0x6d5c]
    c.host.release_wave_dcs();  // seg7:0x49b6 [BYTES seg9:0x6d61]
    c.host.black_client();      // [BYTES seg9:0x6d7a]
    w.w93b2 = w.violence_class;  // [BYTES seg9:0x6d82]
    if (c.setup) wave0_followups(w, *c.setup);  // seg9:0x2828's head [BYTES seg9:0x6d85]
    wave_into_directory(c);
    c.host.free_blocks();       // seg6:0x7266 [BYTES seg9:0x6d8a]
    w.scene_off = 1;            // [BYTES seg9:0x6d8f]
    w.w9330 = 0;                // [BYTES seg9:0x6d95]
    c.host.debriefing_started();
    // arg != 0: seg9:0x6dec(1) [BYTES seg9:0x6d9b seg9:0x6da4]; the host's started hook
    // draws the first frame when it is asked to (the state-8 caller, M6) [OPEN M6].
    (void)arg;
}

void pack_remaining_icons(World& w) {
    DirRecord& d = w.dir();
    const Pools& p = w.pools;
    auto in_play = [&](int k) { return k < p.records(0) && p.rec(0, k).state == 0; };
    int s = 0;  // [bp-4]
    int j = 0;  // [bp-0x1c]
    while (j < 8) {  // [BYTES seg9:0x301f]
        int k = 0;   // [bp-0xc]
        if (!in_play(j)) {  // [BYTES seg9:0x3032 seg9:0x303b]
            for (k = j + 1; k < 8; ++k)
                if (in_play(k)) {
                    j = k;  // [BYTES seg9:0x2fa4]
                    break;
                }
        }
        if (k >= 8) break;  // [BYTES seg9:0x2fab]
        const ObjectRecord& o = p.rec(0, j);
        if (static_cast<std::int8_t>(o.flame) < 0) d.set_byte(nav::kDirIconOverlay + static_cast<std::size_t>(s), 2);  // [BYTES seg9:0x2fcb]
        if (o.capturable == 2) d.set_byte(nav::kDirIconOverlay + static_cast<std::size_t>(s), 1);  // [BYTES seg9:0x2ff1]
        d.set_word(nav::kDirIconDamage + 2 * static_cast<std::size_t>(s), o.damage);      // [BYTES seg9:0x3014]
        ++j;
        ++s;
    }
    for (; s < 8; ++s) {  // [BYTES seg9:0x305f seg9:0x3077]
        d.set_word(nav::kDirIconDamage + 2 * static_cast<std::size_t>(s), 0);
        d.set_byte(nav::kDirIconOverlay + static_cast<std::size_t>(s), 0);
    }
}

void wave_into_directory(WaveEndCtx& c) {
    World& w = c.w;
    if (!(w.wave > 0)) return;  // the wave-0 call is the load's (setup.cpp) [BYTES seg9:0x2aee]
    // The race tables (kind 6 with DGROUP:0x91f8 != 0 and QuickIntro or the demo) [OPEN M6]
    // [BYTES seg9:0x2828].
    c.host.meal_check();  // seg10:0x9672, seg10:0x552(4, 1), seg10:0x565a [BYTES seg9:0x2af0-0x2b0f]
    // Per ship [BYTES seg9:0x2e64-0x2e78 seg9:0x2b5d-0x2e59]: the flame off, then for a ship
    // with a roster record (+0xd6 != -1) the ship -> roster write-back roster_from_ship (the
    // systems, the weapons, fuel / 40, the wings, resources, the credit capped at 0x4fff6 in the
    // ship too and / 10, the class and the directory's list +0x1c0) (roster.h).
    // The class local [bp-0x10] keeps its value from ship to ship (ADR 0014 decision 5).
    RosterUpdate u;
    for (int i = 0; i <= w.last_ship && ship_ok(i); ++i) {
        c.host.flame_off(i);  // seg11:0xb09c(0, i) [BYTES seg9:0x2e69]
        if (w.ships[static_cast<std::size_t>(i)].roster_index == -1) continue;  // [BYTES seg9:0x2e73 seg9:0x2e78]
        roster_from_ship(w, i, u);
    }
    if (ship_ok(w.player)) w.player_roster = w.ships[static_cast<std::size_t>(w.player)].roster_index;  // [BYTES seg9:0x2e8c]
    if (w.frames > 500u) c.host.roster_ratings();  // [BYTES seg9:0x2e97] [OPEN]
    pack_remaining_icons(w);
    // The counts [BYTES seg9:0x3089-0x31ba].
    DirRecord& d = w.dir();
    d.set_byte(nav::kDirViruses, 0);
    d.set_byte(nav::kDirSmallRocks, 0);
    d.set_byte(nav::kDirBigRocks, 0);
    for (int k = 0; k < w.pools.in_use(9) && k < w.pools.records(9); ++k)  // DGROUP:0x9418
        if (w.pools.rec(9, k).state == 0) d.set_byte(nav::kDirViruses, d.byte(nav::kDirViruses) + 1);
    for (int k = 0; k < w.pools.in_use(3) && k < w.pools.records(3); ++k) {  // DGROUP:0x940c
        const ObjectRecord& o = w.pools.rec(3, k);
        if (o.mass == 0x15e && o.state == 0) d.set_byte(nav::kDirSmallRocks, d.byte(nav::kDirSmallRocks) + 1);
        if (o.mass == 0x578 && o.state == 0) d.set_byte(nav::kDirBigRocks, d.byte(nav::kDirBigRocks) + 1);
    }
    for (int k = 0; k < w.pools.in_use(8) && k < w.pools.records(8) && k < kPool8Max; ++k) {  // DGROUP:0x9416
        const auto kk = static_cast<std::size_t>(k);
        std::int16_t v = w.pools.rec(8, k).damage;  // [BYTES seg9:0x316b]
        if (w.pool8[kk].at(HazardEntryLayout::kWeapon) == -3) v = sub16(0, v);  // [BYTES seg9:0x3174 seg9:0x319c]
        if (nav::kDirHazardDamage + 2 * kk + 1 < kDirRecordSize) d.set_word(nav::kDirHazardDamage + 2 * kk, v);
        if (nav::kDirHazardAngle + 2 * kk + 1 < kDirRecordSize) d.set_word(nav::kDirHazardAngle + 2 * kk, w.pool8[kk].at(HazardEntryLayout::kAngle));  // DGROUP:0x3d7e [BYTES seg9:0x31ba]
    }
    // LASTGAME [BYTES seg9:0x31ca-0x31f0] (ADR 0014).
    if (ship_ok(w.player) && w.ships[static_cast<std::size_t>(w.player)].alive != 0 && w.wave > 0 &&
        (w.player_game != 0 || w.demo_restore == 0))
        c.host.save_lastgame();
}

}  // namespace is::world
