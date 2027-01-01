// The computer pilots' side of the flight role (flight_runtime_win32.h) on the program's World: the
// hosts of the think, the steer and the commands, a command key's routine, and the slots of the
// player's tick, the call-ins, the law and the keys. Win32 only: the host build compiles this file
// empty.
#ifdef _WIN32
#include "world/flight_runtime_win32.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>

#include "app/app.h"
#include "app/sound.h"
#include "settings/settings.h"
#include "shell/rng.h"
#include "world/ambulance.h"
#include "world/callin.h"
#include "world/cheats.h"
#include "world/commands.h"
#include "world/death.h"
#include "world/defenders.h"
#include "world/design_words.h"
#include "world/effects.h"
#include "world/flight.h"
#include "world/hooks.h"
#include "world/input.h"
#include "world/missile.h"
#include "world/pilot.h"
#include "world/pilot_orders.h"
#include "world/pilot_steer.h"
#include "world/pilot_think.h"
#include "world/pilot_tick.h"
#include "world/player_tick.h"
#include "world/race.h"
#include "world/reactions.h"
#include "world/record_bytes.h"
#include "world/relations.h"
#include "world/roster_build.h"
#include "world/visibility.h"
#include "world/world.h"

namespace is::world {

using app::g;

// ---- The computer pilots on the program's World (pilot_think.h, pilot_tick.h,
// pilot_steer.h), the bindings of work/world/m5s3/think-report.md, steer-report.md and
// contact-report.md

namespace {

std::string hex_word(int v) {
    char b[16] = {};
    std::snprintf(b, sizeof b, "%x", v & 0xffff);
    return b;
}

// The pilot's calls out on the program (pilot_think.h PilotHost); the subjects of later stages
// (the law, the commands, the reactions, Demon's Gate) keep PilotHost's logged-once defaults.
class ProgramPilotHost final : public PilotHost {
public:
    // DGROUP:0x96d2 + 0xad·n + off: the words of rating.h DesignRating (World::design_ratings).
    std::int16_t design_word(int n, int off) override {
        const World* w = rt().world;
        if (!w || n < 0 || n >= kShipCount) return 0;  // [DESIGN ADR 0016 decision 2]
        const DesignRating& d = w->design_ratings[static_cast<std::size_t>(n)];
        switch (off) {
        case desw::kHitDiv: return d.armor4a;   // DGROUP:0x96e2
        case desw::kTank: return d.tank;      // DGROUP:0x96f0
        case desw::kSpecial: return d.special;   // DGROUP:0x96fa
        case desw::kMass: return d.mass;      // DGROUP:0x9704
        case desw::kTeam: return d.team;      // DGROUP:0x970a
        case desw::kCaptures: return d.captures;  // DGROUP:0x9714
        case desw::kCloak: return d.cloak;     // DGROUP:0x971c
        case desw::kRepair: return d.repair;    // DGROUP:0x971e
        default:
            flight_todo_once("the pilot's design word +0x" + hex_word(off), "DGROUP:0x96d2");
            return 0;
        }
    }
    std::int16_t relation(int a, int b) override {  // seg13:0x2688 (relations.h)
        return rt().world ? ::is::world::relation(*rt().world, a, b) : std::int16_t{0};
    }
    std::int16_t strength(int a, int b) override {  // seg4:0x5d9c (relations.h)
        return rt().world ? strength_ratio(*rt().world, a, b) : std::int16_t{100};
    }
    std::int16_t team_word(int x, int y) override { return ::is::world::team_word(current(), x, y); }  // DGROUP:0x3824
    void message(int recipient, int pool, int rec, int code) override {  // seg3:0x6ec
        rt().collide_host.message(recipient, pool, rec, code);
    }
    void target(int ship, int pool, int rec) override {  // seg3:0xf4
        if (pilot_links().set_target) return pilot_links().set_target(ship, pool, rec);
        if (World* w = rt().world; w && ship >= 0 && ship < kShipCount) {
            w->ship(ship).target_pool = static_cast<std::int16_t>(pool);  // +0x3e [BYTES seg3:0x10a]
            w->ship(ship).target_rec = static_cast<std::int16_t>(rec);    // +0x40 [BYTES seg3:0x111]
        }
    }
    std::int16_t visible(int pool, int rec) override {  // seg3:0x0
        return pilot_links().visible && pilot_links().visible(pool, rec) ? std::int16_t{1} : std::int16_t{0};
    }
    // seg13:0x9a18(i, pool, rec), the defenders sent after (pool, rec) with the homing store
    // DGROUP:0x52f6 (commands.h send_defenders).
    void send_defenders(int i, int pool, int rec) override { command_send_defenders(current(), i, pool, rec); }
    // ---- The commands and the reactions (commands.h, reactions.h)
    void reactions(int i) override { command_reactions(current(), i); }                // seg13:0x7ba2
    void command_report() override { command_request_reply(current()); }               // seg13:0xa65a
    void defenders_return(int i) override { command_defenders_return(current(), i); }  // seg13:0x9ae8
    void capture_command(int i) override { command_capture(current(), i); }            // seg13:0x9ce0
    void announce_help(int i, int pool, int rec, int kind) override {                  // seg4:0x474c
        FlightRuntime& r = rt();
        if (!r.world) return;
        PilotCtx c = program_pilot_ctx(r);
        ::is::world::announce_help(c, help_quiet_until_, i, pool, rec, kind);
    }
    // seg11:0x4c72 / seg11:0x4b00 / seg3:0x332e inside the frame (update.h UpdateHost).
    std::int16_t cloak_toggle(int i) override { return rt().h().cloak_toggle(i); }
    std::int16_t shield_toggle(int i) override { return rt().h().shield_toggle(i); }
    void notice(std::uint32_t ids) override { rt().h().strategy_notice(ids); }
    void sound(int id, int pool, int rec, int mode) override { rt().h().sound(id, pool, rec, mode); }  // seg10:0x754a
    std::string lang(int id) override { return pilot_links().lang ? pilot_links().lang(id) : std::string{}; }
    std::string pilot_name() override { return pilot_links().pilot ? pilot_links().pilot() : std::string{}; }
    std::string shp_name(int n) override { return pilot_links().shp_name ? pilot_links().shp_name(n) : std::string{}; }
    std::int16_t weapon_system(int i) override {  // seg4:0x5654 (pilot_steer.h)
        World* w = rt().world;
        if (!w) return 0;
        return with_flight([&](FlightCtx& f) { return weapon_decision_frame(*w, f, program_steer_host(), i); });
    }
    void weapon_use(int k, int s, int life) override {  // seg4:0x584c (pilot_steer.h)
        World* w = rt().world;
        if (!w) return;
        with_flight([&](FlightCtx& f) { use_weapon_frame(*w, f, program_steer_host(), k, s, life); });
    }
    void thrust(int i, int mode) override {  // seg11:0x5ab6(mode, i) (flight.h)
        if (!rt().world) return;
        with_flight([&](FlightCtx& f) { thrust_step(f, static_cast<std::int16_t>(mode), i); });
    }
    void gun(int i) override { rt().h().fire(i); }  // seg11:0x4e0a (shots.h through UpdateHost)
    std::int16_t call_in(int s, int kind, int msg) override {  // seg13:0xadbe (callin.h)
        return rt().world ? call_in_program(*rt().world, s, kind, msg) : std::int16_t{0};
    }
    void through_gate(int pool, int rec) override { run_gate_exit(pool, rec, rt().g.now); }  // seg12:0x2288
    std::int16_t ambulance_call(int i) override {  // seg16:0xb4e (ambulance.h)
        FlightRuntime& r = rt();
        if (!r.world) return 0;
        const std::int16_t v = ambulance_call_program(*r.world, r.g.now, i);
        // The frame's copies of DGROUP:0x9e49 / 0x952e / 0x9e5b, as ambulance_frame keeps them [DESIGN].
        r.g.amb_state = r.world->amb_state;
        r.g.served_ship = r.world->served_ship;
        r.g.served_alive = ambulance_state(current()).served_alive;
        return v;
    }
    void touched(int i) override {  // seg13:0x6716 (flight.h)
        if (!rt().world) return;
        with_flight([&](FlightCtx& f) { ship_touched(f, i); });
    }
    void weapon_display() override {  // seg11:0x2f8c
        if (pilot_links().weapon_display) pilot_links().weapon_display();
    }
    void set_manual_target() override {  // DGROUP:0xa62 = 1 [BYTES seg4:0x62b]
        if (pilot_links().manual_target) pilot_links().manual_target();
    }
    // DGROUP:0x8560 + 0x34·rec + off (effects.h PodRecord, the original's 0x34 bytes).
    std::int16_t pod_word(int rec, int off) override {
        if (rec < 0 || rec >= kPodRecords) return 0;  // [DESIGN ADR 0016 decision 2]
        return record_word(effect_state(current()).pods[static_cast<std::size_t>(rec)], off);
    }
    void clear_tallies() override {  // DGROUP:0x9680, 0x9682, 0x8e00, 0x8e04 [BYTES seg4:0x41f9-0x4213]
        ContactWords& c = contact_words(current());
        c.hits_dealt = c.hits_taken = 0;
        c.damage_dealt = c.damage_taken = 0;
    }
    std::int16_t weapon_word(int w, int off) override { return missile_state(current()).words.word(w, off); }  // DGROUP:0x2f54
    // DGROUP:0x9146 and the bytes DGROUP:0x507c / 0x50e0 of the last visibility pass.
    int visible_count() override {
        const VisibilityGlobals* v = last_visibility(current());
        return v ? v->count : 0;
    }
    void visible_entry(int k, std::int8_t& pool, std::int8_t& rec) override {
        const VisibilityGlobals* v = last_visibility(current());
        if (!v || k < 0 || k >= kVisibleMax) {
            pool = -1;
            rec = 0;
            return;
        }
        pool = static_cast<std::int8_t>(v->pool[static_cast<std::size_t>(k)]);
        rec = static_cast<std::int8_t>(v->rec[static_cast<std::size_t>(k)]);
    }
    void target_mark(std::int16_t& pool, std::int16_t& rec) override {  // DGROUP:0x6e54 / 0x6e52
        pool = -1;
        rec = -1;
        if (pilot_links().mark0) pilot_links().mark0(pool, rec);
    }
    void watch_ship(int i) override {  // seg13:0x6890(i) [BYTES seg13:0x6890-0x68ff]
        if (pilot_links().watch_ship) pilot_links().watch_ship(i);
    }
    // seg13:0x50b0(0, 0), seg13:0x58dc(0, 0), seg7:0x64ac(0, 0, -1) [BYTES seg13:0x67f2-0x6821]:
    // seg13:0x50b0 is the watch window's painter (hud/watch.h watch_tail, PilotLinks::watch_tail),
    // and the HUD's pictures_tick (WaveLinks::pictures) is the other two.
    void watch_tail() override {
        if (pilot_links().watch_tail) pilot_links().watch_tail();
        if (wave_links().pictures) wave_links().pictures();
    }
    // DGROUP:0x95fe != 0, the IS_SMART window (hud/watch.h smart_exists).
    bool smart_window() override { return pilot_links().smart_window && pilot_links().smart_window(); }
    // DGROUP:0x8f74 (INI SmWnd) and DGROUP:0x131c (INI ShipAnim, default 1) [BYTES seg6:0x13e
    // seg6:0xd0a].
    std::int16_t smwnd() override { return static_cast<std::int16_t>(g.keys.sm_wnd); }
    std::int16_t ship_anim() override {
        return static_cast<std::int16_t>(g.ini ? g.ini->get_int(settings::kGameSection, "ShipAnim", 1) : 1);
    }
    // DGROUP:0x95fa = n and PostMessage(main, 0x9b4) [BYTES seg13:0x6870-0x6881] (hud/watch.h
    // all_ships_notice).
    void all_ships_notice(int n) override {
        if (pilot_links().all_ships_notice) return pilot_links().all_ships_notice(n);
        flight_todo_once("the All Ships window 0x9b4 (IS_SMART)", "seg13:0x6881");
    }

private:
    // DGROUP:0x1d06, the time before which no helper speaks to the player again. Nothing resets it,
    // so it runs on across the waves and the games of a session, as this host does.
    std::uint32_t help_quiet_until_ = 0;
};

}  // namespace

std::unique_ptr<PilotHost> make_pilot_host() { return std::make_unique<ProgramPilotHost>(); }

// The pilot's context on the program's World (pilot_think.h PilotCtx): the World's pools and
// ships, the flight globals (the frame's own, make_ctx), the wave's PilotGlobals, rand() and the
// host. r.world must be set.
PilotCtx program_pilot_ctx(FlightRuntime& r) {
    World& w = *r.world;
    return PilotCtx{w.pools, w.ships, r.g, w, w.pilot, g.rng, *r.pilot_host};
}

namespace {

// The steer's calls into the think (pilot_steer.h SteerHost); the touch, the
// view and the launchers keep SteerHost's MissileLinks defaults.
class ProgramSteerHost final : public SteerHost {
public:
    void think(int ship) override { program_think(ship); }  // seg4:0x78
    void hazard_step(int ship) override {  // seg4:0x4fc8
        FlightRuntime& r = rt();
        if (!r.world) return;
        PilotCtx c = program_pilot_ctx(r);
        ::is::world::hazard_step(c, ship);
    }
    void weapon_choice(int ship) override {  // seg4:0x6e70
        FlightRuntime& r = rt();
        if (!r.world) return;
        PilotCtx c = program_pilot_ctx(r);
        choose_weapon(c, ship);
    }
    void race_pilot(int ship, int full) override { rt().h().race_pilot(ship, full); }  // seg4:0x144c (race_pilot.h)
};

}  // namespace

std::unique_ptr<SteerHost> make_steer_host() { return std::make_unique<ProgramSteerHost>(); }
SteerHost& program_steer_host() { return *rt().steer_host; }

// The player's 1500 ms tick calls (player_tick.h PlayerTickLinks), the attitude change's calls
// out (relations.h AttitudeOut) and the MISSILE kind-5 aim's relation (missile.h MissileLinks)
// on the program's World.
void bind_pilot_links() {
    PlayerTickLinks& t = player_tick_links(current());
    t.player_estimate = []() -> std::int16_t {  // seg4:0x59bc
        FlightRuntime& r = rt();
        if (!r.world) return 0;
        PilotCtx c = program_pilot_ctx(r);
        return player_estimate(c);
    };
    t.rivals = [](int ship) {  // seg4:0x6700
        FlightRuntime& r = rt();
        if (!r.world) return;
        PilotCtx c = program_pilot_ctx(r);
        rivals(c, ship);
    };
    t.claim_reset = [] {  // seg13:0x3302
        FlightRuntime& r = rt();
        if (!r.world) return;
        PilotCtx c = program_pilot_ctx(r);
        claim_reset(c);
    };
    t.callins = [] {  // seg4:0x7e2a
        FlightRuntime& r = rt();
        if (!r.world) return;
        PilotCtx c = program_pilot_ctx(r);
        // DGROUP:0x9648's one home is relations.h ContactWords::crimes_wave (the attack reaction adds
        // to it); the pilot's copy follows it before the read [DESIGN].
        c.pg.crimes_wave = contact_words(current()).crimes_wave;
        callins(c);
    };
    t.cloak_guess = [] {  // seg4:0x83ae
        FlightRuntime& r = rt();
        if (!r.world) return;
        PilotCtx c = program_pilot_ctx(r);
        cloak_guess(c);
    };
    t.bidding_report = [](int k) {  // seg13:0x7b40 (pilot_orders.h) [BYTES seg7:0xfae-0xfb4]
        FlightRuntime& r = rt();
        if (!r.world) return;
        PilotCtx c = program_pilot_ctx(r);
        bidding_report(c, k);
    };
    t.attitude_change = [](int a, int b, int dt, int ds, int prop, int kind) {  // seg13:0x2714
        if (rt().world) attitude_change(*rt().world, a, b, dt, ds, prop, kind);
    };
    t.defenders_gate_check = [] {  // seg8:0x9ab8 (defenders.h defenders_gate_check) [BYTES seg7:0x107a]
        FlightRuntime& r = rt();
        if (!r.world) return;
        struct Gate final : DefenderHost {
            void sound(int id, int pool, int rec, int mode) override { rt().h().sound(id, pool, rec, mode); }
            void gate_exit(int pool, int rec) override { rt().h().gate_passed(pool, rec); }  // seg12:0x2288
        } fwd;
        DefenderCtx c{*r.world, defender_table(current()), fwd};
        c.now = r.g.now;
        defenders_gate_check(c);
    };
    t.ship_defenders_tick = [] {  // seg8:0x9b4e (defenders.h ship_defenders_tick) [BYTES seg7:0x1174]
        if (rt().world) ship_defenders_tick(*rt().world, defender_table(current()));
    };
    AttitudeOut& ao = attitude_links(current());
    ao.message = [](int recipient, int pool, int rec, int code) {  // seg3:0x6ec
        FlightRuntime& r = rt();
        r.collide_host.u = &r.h();
        r.collide_host.message(recipient, pool, rec, code);
    };
    ao.info_mode = [] { return rt().f.info_mode; };  // DGROUP:0xa76
    ao.info_paint = [] {
        if (pilot_links().info_paint) pilot_links().info_paint();
    };
    missile_links(current()).relation = [](int s, int rec) -> std::int16_t {  // seg13:0x2688
        return rt().world ? ::is::world::relation(*rt().world, s, rec) : std::int16_t{0};
    };
}

// seg13:0xadbe's program side (callin.h CallInLinks): the sounds, the music, the
// messages, the team words, DGROUP:0x3824, 0x2384, 0x1e50, 0x1e68, 0xa163 and the pilots' one
// DGROUP:0x964c / 0x8e2c (pilot.h PilotGlobals). The roster build is the drawing side's
// (src/hud/roster_host_win32.cpp).
void bind_callin_links() {
    CallInLinks& cl = callin_links(current());
    cl.play = [](int id) { rt().h().play(id); };                                                  // seg10:0x744c
    cl.sound = [](int id, int pool, int rec, int mode) { rt().h().sound(id, pool, rec, mode); };  // seg10:0x754a
    cl.music = [](int track, int flag) { is::sound::music(track, flag); };                        // seg10:0x7480
    cl.message = [](int recipient, int pool, int rec, int code) {                                 // seg3:0x6ec
        FlightRuntime& r = rt();
        r.collide_host.u = &r.h();
        r.collide_host.message(recipient, pool, rec, code);
    };
    cl.team = [](int design) { return rt().world ? design_team(*rt().world, design) : std::int16_t{0}; };
    cl.team_table = [] { return roster_words(current()).team_table.data(); };  // DGROUP:0x3824
    cl.current_crime = [] { return std::int16_t{contact_words(current()).current_crime}; };  // DGROUP:0xa163
    cl.music_due = [] { return &rt().f.music_due; };                  // DGROUP:0x2384
    cl.now = [] { return rt().g.now; };                               // DGROUP:0x1e50
    cl.frames = [] { return rt().g.game_frames; };                    // DGROUP:0x1e68
    cl.called_in = [] { return &current().pilot.called_in; };         // DGROUP:0x964c (World::pilot)
    cl.callin_frame = [] { return &current().pilot.callin_frame; };   // DGROUP:0x8e2c
    cl.last_ship = [] { return &rt().g.last_ship; };                  // DGROUP:0x9316 as the frame reads it
    cl.todo = [](const std::string& what, const char* address) { flight_todo_once(what, address); };
    // seg4:0x8346(k, 14, ship, 0xd) for a Pirates' call-in (pilot_orders.h ship_reaction), the
    // cheat key '4''s path [BYTES seg13:0xb2de-0xb2f3].
    cl.ship_reaction = [](int s, int pool, int rec, int kind) {
        FlightRuntime& r = rt();
        if (!r.world) return;
        PilotCtx c = program_pilot_ctx(r);
        (void)ship_reaction(c, s, pool, rec, kind);
    };
}

// ---- The law, the cheat keys and the commands on the program's World
// (work/world/m5s4/law-report.md, keys-report.md, commands-report.md)

namespace {

// The commands' calls PilotHost does not carry (commands.h CommandHost):
// the defender table DGROUP:0x52ec (CommandHost's default, defenders.h defender_table()) and seg13:0x498e, the
// resource pack (death.h drop_pod on the program's EffectCtx, as effects.cpp's seg16:0xb3c).
// seg13_4eec and attitude_change keep CommandHost's defaults (missile_links().seg13_4eec,
// relations.h attitude_change).
class ProgramCommandHost final : public CommandHost {
public:
    std::string object_name(int pool, int rec) override {  // seg3:0x1542(0, pool, rec, buf, 0)
        const CommandLinks& l = command_links(current());
        return l.object_name ? l.object_name(pool, rec) : std::string{};
    }
    void drop_pod(int s, int flag) override {
        with_effects([&](EffectCtx& c) { ::is::world::drop_pod(c, s, flag); });  // seg13:0x498e(s, flag)
    }
};

// A command key's routine (input.h Command) in the bytes' order of seg11:0x6b64's letters: the
// decode (input.cpp key_message) has picked the routine by Ctrl and Alt, so each runs alone
// [BYTES seg11:0x6f20-0x7130 seg11:0x6f3a-0x6f55].
void run_command(Command k, int P) {
    command_links(current()).with_ctx([&](CommandCtx& c) {
        World& w = c.p.w;
        switch (k) {
        case Command::kCtrlA: attack_command(c, P); break;  // seg13:0x8570(P)
        case Command::kAltA:  // seg13:0x9a18(P, P's +0x3e, +0x40), read after Ctrl's call [BYTES seg11:0x707b]
            if (P >= 0 && P < kShipCount)
                send_defenders(c, P, w.ship(P).target_pool, w.ship(P).target_rec);
            break;
        case Command::kStrategyA: strategy_attack(c); break;   // seg13:0xa186
        case Command::kCtrlC: capture_command(c, P); break;    // seg13:0x9ce0(P)
        case Command::kStrategyC: strategy_capture(c); break;  // seg13:0xa234
        case Command::kCtrlD: defend_command(c, P); break;     // seg13:0x8e98(P)
        case Command::kStrategyD: strategy_help(c); break;     // seg13:0xa4f4
        case Command::kCtrlE: exit_command(c, P); break;       // seg13:0x9f3e(P)
        case Command::kAltE: defenders_leave(c); break;        // seg11:0x70bb-0x7113
        case Command::kStrategyE: strategy_exit(c); break;     // seg13:0xa3c8
        case Command::kCtrlF: challenge_command(c, P); break;  // seg13:0x915c(P)
        case Command::kCtrlG: gas_command(c, P); break;        // seg13:0xa01c(P)
        case Command::kStrategyG: strategy_gas(c); break;      // seg13:0xa47c
        case Command::kCtrlH: help_command(c, P); break;       // seg13:0x81c2(P)
        case Command::kAltH: defenders_return(c, P); break;    // seg13:0x9ae8(P)
        case Command::kCtrlS: preserve_command(c, P); break;   // seg13:0x9810(P)
        case Command::kCtrlAltS: arrest_command(c, P); break;  // seg13:0x4ac4(P)
        case Command::kStrategyS: strategy_needs(c); break;    // seg13:0xa568
        case Command::kSelfDestruct: {  // seg16:0x8e4(DGROUP:0x9324, P) [BYTES seg11:0x6f48-0x6f50]
            FlightRuntime& r = rt();
            r.collide_host.u = &r.h();
            r.collide_host.ship_destroyed(r.g.ship_pool, P);
            break;
        }
        }
    });
}

}  // namespace

std::unique_ptr<CommandHost> make_command_host() { return std::make_unique<ProgramCommandHost>(); }

void bind_law_links() {
    // The commands' context: the pilot's (program_pilot_ctx), the host above and the words.
    command_links(current()).with_ctx = [](const std::function<void(CommandCtx&)>& f) {
        FlightRuntime& r = rt();
        if (!r.world) return;
        PilotCtx pc = program_pilot_ctx(r);
        CommandCtx c{pc, *r.command_host, command_words(current())};
        f(c);
    };
    // The key switch's slots (input.h KeyLinks). The watch key W is the HUD's
    // (src/hud/hooks.cpp). DGROUP:0x104c is the one CollideGlobals::god_mode damage.cpp reads, and
    // DGROUP:0x1048 the frame's FrameGlobals::defender_launches.
    KeyLinks& kl = key_links(current());
    kl.cheat_gate = [] {  // seg11:0x6ee7
        FlightRuntime& r = rt();
        if (!r.world) return;
        const bool let = cheat_gate_program(*r.world, r.h().collide_globals().god_mode, r.f.defender_launches);
        app::log("cheat gate seg11:0x6ee7: edition " + std::to_string(r.world->edition) + (let ? ", " : " (refused), ") +
                 "DGROUP:0x951c = " + std::to_string(cheat_state(current()).cheat_mode));
    };
    kl.cheat_key = [](std::uint16_t vk) {  // seg11:0x72e0(vk)
        FlightRuntime& r = rt();
        if (!r.world) return;
        char buf[64] = {};
        std::snprintf(buf, sizeof buf, "cheat key seg11:0x72e0(0x%x)", vk);
        app::log(buf);
        cheat_key_program(*r.world, r.h().collide_globals().god_mode, r.f.defender_launches, vk);
    };
    kl.command = [](Command k, int player) { run_command(k, player); };
    // The cheat keys' calls (cheats.h CheatLinks): play, sound and message fall back to
    // callin_links(); F6's crime is seg13:0xb6f2; the score redraw is the HUD's (src/hud/hooks.cpp).
    cheat_links(current()).crime = [](int s, int code) { crime_report_logged(s, code); };
    cheat_links(current()).race_finish = [] { with_frame_ctx(finish_player); };  // seg4:0x2da2 (race.h)
    // Ctrl+H and Alt+H through the ambulance's decode (ambulance.h AmbulanceHost::ctrl_h, alt_h)
    // are bound in ambulance.cpp.
}

}  // namespace is::world
#endif  // _WIN32
