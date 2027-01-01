// The flight role's runtime and what the four files of its hooks share (flight_hooks.cpp,
// frame_host_win32.cpp, combat_host_win32.cpp, pilot_host_win32.cpp): the frame's host, the
// collisions' host and the key switch's actions, the words the role keeps beside the World, and the
// contexts over both. The other parts of the program use flight_hooks.h. Win32 only.
#pragma once

#ifdef _WIN32
#include "world/flight_hooks.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>

#include "app/app.h"
#include "app/sound.h"
#include "app/store_string.h"
#include "app/todo_once.h"
#include "shell/game_state.h"
#include "world/callin.h"
#include "world/collide.h"
#include "world/commands.h"
#include "world/damage.h"
#include "world/debris.h"
#include "world/effects.h"
#include "world/flight.h"
#include "world/hooks.h"
#include "world/input.h"
#include "world/missile.h"
#include "world/pilot_steer.h"
#include "world/pilot_think.h"
#include "world/player_sheet.h"
#include "world/rescale.h"
#include "world/smoke.h"
#include "world/sprite_win32.h"
#include "world/target_shown.h"
#include "world/tether.h"
#include "world/update.h"
#include "world/view.h"
#include "world/world.h"

namespace is::world {

// The missing links' log lines: one object for the four files, so that a text two of them log
// appears once (flight_hooks.cpp).
extern app::TodoOncePerSite flight_todo_once;

struct FlightRuntime;
// The program's one runtime, WorldModule::flight (flight_hooks.cpp).
FlightRuntime& rt();
World* rt_world();                  // FlightRuntime::world
KeyActions* default_actions_hud();  // DefaultActions::hud

// The contexts over the runtime's words and its World; r.world must be set.
UpdateCtx make_ctx(FlightRuntime& r);               // flight_hooks.cpp
CollideCtx program_collide_ctx(FlightRuntime& r);   // combat_host_win32.cpp
SmokeCtx program_smoke_ctx(FlightRuntime& r);       // combat_host_win32.cpp
PilotCtx program_pilot_ctx(FlightRuntime& r);       // pilot_host_win32.cpp

void size_sync(FlightRuntime& r);                   // frame_host_win32.cpp
void crime_report_logged(int ship, int code);       // combat_host_win32.cpp
SteerHost& program_steer_host();                    // FlightRuntime::steer_host (pilot_host_win32.cpp)

// The hosts the runtime holds through their interfaces, each made beside its class.
std::unique_ptr<PilotHost> make_pilot_host();       // pilot_host_win32.cpp
std::unique_ptr<SteerHost> make_steer_host();       // pilot_host_win32.cpp
std::unique_ptr<CommandHost> make_command_host();   // pilot_host_win32.cpp
std::unique_ptr<EffectHost> make_effect_host();     // combat_host_win32.cpp

// The steps of install_flight_hooks that fill the slots of the logic's modules on the program's
// World.
void bind_missile_links();    // combat_host_win32.cpp
void bind_tether_links();     // combat_host_win32.cpp
void bind_lightning_links();  // combat_host_win32.cpp
void bind_effect_links();     // combat_host_win32.cpp
void bind_pilot_links();      // pilot_host_win32.cpp
void bind_callin_links();     // pilot_host_win32.cpp
void bind_law_links();        // pilot_host_win32.cpp

// ---- the logging defaults

class DefaultHost final : public UpdateHost {
public:
    shell::GameState::Hook prev_frame;  // seg10:0x7b48's stand-in
    shell::GameState* state = nullptr;

    void sound_frame() override {
        if (prev_frame && state) prev_frame(*state);
    }
    std::uint16_t joy_read() override;
    // Roster byte +0x33 from the World's roster, the record seg13:0x33d6 reads too (rating.h
    // RosterRecord::powerup) [BYTES seg11:0x6644].
    std::int16_t thrusters_powerup(int roster) override;
    void mover(Mover m) override;
    // ---- The ambulance on the program's World (ambulance.h)
    // seg16:0xa2 at the pass's step 20 while pool 7 record 0 has `state` 0 [BYTES seg7:0xc61-0xc7a].
    void ambulance_move() override;
    // seg16:0x33a2 and seg16:0x3306 once the dword DGROUP:0x6da8 has passed [BYTES seg7:0xc7c-0xc8f].
    bool ambulance_reentry_clear() override;
    void ambulance_reentry() override;
    // seg13:0x3748(i), the served ship's part of the ship mover (flight.cpp) [BYTES seg13:0x3748].
    void served_ship_move(int ship) override;
    // The calls src/hud's integration links (WaveLinks); a missing link logs.
    void fuel_mass() override {
        if (wave_links().fuel_mass) return wave_links().fuel_mass();
        flight_todo_once("fuel and mass", "seg11:0x1bcc");
    }
    void radar_refresh() override {
        if (wave_links().radar_refresh) return wave_links().radar_refresh();
        flight_todo_once("radar refresh", "seg11:0x3396");
    }
    void turn_followup() override {
        if (wave_links().turn_followup) wave_links().turn_followup();
    }
    // seg11:0x4e0a and seg8:0x3aec are UpdateHost's defaults on the program's World (shots.h).
    // seg13:0x675e at the ship mover's head: the ship loop and the All Ships notice
    // (pilot_tick.h watch_refresh), whose tail calls the HUD's part (hud/wave_win32.h pictures_tick)
    // through PilotHost::watch_tail [BYTES seg13:0x15 seg13:0x675e-0x688d].
    void watch_refresh() override;
    // ---- The computer ship's body in the ship mover seg13:0x0 (flight.cpp)
    // seg4:0xbde(i), the steer (pilot_steer.h).
    void steer(int ship) override;
    // seg4:0x78(i), the think, and seg4:0x6e70(i), the weapon choice (pilot_think.h).
    void think(int ship) override;
    void weapon_choice(int ship) override;
    // The design team word DGROUP:0x970a + 0xad·n (roster_build.h design_team): the speed cap's
    // SPEED DEMONS, the entry's Enforcers, the death and the captures read it [BYTES seg11:0x5ce2
    // seg7:0x1d89].
    std::int16_t design_kind(int design) override;
    // DGROUP:0x9344 and the special places DGROUP:0x4f2c + 0x10·k (World::places) for the
    // computer speed cap [BYTES seg11:0x5d7e seg11:0x5daa seg11:0x5db9].
    std::int16_t special_places() override;
    RingPlace special_place(int k) override;
    // seg7:0x1208 through the HUD's link; the link clears the frame's DGROUP:0x58a
    // (FrameGlobals::player_redraw, which seg7:0x5e04 sets) when the sprite is drawn [BYTES seg7:0x13a2]
    // (src/hud/wave_win32.cpp player_sprite).
    void player_sprite() override;
    // seg7:0x5b68(pool, rec, arg) on the program's World (smoke.h smoke_puff).
    void puff(int pool, int rec, int arg) override;
    void visibility() override {
        if (wave_links().visibility) return wave_links().visibility();
        flight_todo_once("visibility pass", "seg8:0x4e14");
    }
    void direction_mark(int d) override {
        if (wave_links().direction_mark) return wave_links().direction_mark(d);
        flight_todo_once("direction mark " + std::to_string(d), "seg13:0x24aa");
    }
    void draw_sprite(std::int16_t pr, int kind, int slot, int masked) override {
        if (wave_links().draw_sprite) return wave_links().draw_sprite(pr, kind, slot, masked);
        flight_todo_once("sprite", "seg8:0xb76");
    }
    void dissolve(int i) override {
        if (wave_links().dissolve) wave_links().dissolve(i);
    }
    void menu_refresh() override {  // seg2:0x170e (hud/defender_menu.h)
        run_menu_refresh();
    }
    // seg13:0x59e8(14, ship), the ship mover's body thrust: the literal 14 [BYTES seg13:0x291-0x297]
    // (world/target_shown.h, the HUD's words).
    bool target_shown(int ship) override { return ::is::world::target_shown(current(), 14, ship); }
    void stars(int arg) override {
        if (wave_links().stars) wave_links().stars(arg);
    }
    void lines() override {
        if (wave_links().lines) wave_links().lines();
    }
    void select_clip() override {
        if (wave_links().select_clip) wave_links().select_clip();
    }
    void post_key(std::uint32_t msg, std::uint16_t key) override {
        if (!app::post(static_cast<UINT>(msg), key)) app::log("wave: the joystick post failed");
    }
    void ship_entered(int ship) override {
        char buf[64] = {};
        std::snprintf(buf, sizeof buf, "wave: ship %d enters", ship);
        app::log(buf);
        // seg12:0x2556 + seg7:0x13b2, the entry materialise (src/hud wave_win32.cpp install_wave)
        if (sprite_links(current()).ship_entered) sprite_links(current()).ship_entered(ship);
    }
    void entry_step() override {
        run_entry_step(current());
    }
    void flame_tail(int on, int ship) override {
        if (sprite_links(current()).flame_tail) sprite_links(current()).flame_tail(on, ship);
    }
    // seg10:0x754a(id, pool, rec, mode) through the sound engine (src/app/sound.h
    // is::sound).
    void sound(int id, int pool, int rec, int mode) override { is::sound::play_at(id, pool, rec, mode); }
    // ---- The touch routine's and the icon mover's calls
    // seg10:0x744c(id) through the sound engine.
    void play(int id) override { is::sound::play(id); }
    std::string lang(int id) override { return app::store_string_unlogged(id); }
    void seg18_551a(int, int) override { flight_todo_once("weapons 0x18/0x1a", "seg18:0x551a"); }
    void seg18_59ec(int, int) override { flight_todo_once("weapons 0x19/0x1a", "seg18:0x59ec"); }
    // seg7:0x2128, the 10-second violence decay, on the program's World (aggression.h).
    void decay_violence() override;
    CollideHost& collide_host() override;
    CollideGlobals& collide_globals() override;
    // ---- Calls on the program's World
    // seg8:0x3fbe(k) at the pass's step 5 (effects.h effect_frame).
    void effect(int k) override;
    // seg13:0x447a at the frame's end (debris.h move_debris).
    void move_debris() override;
    // seg12:0x2288(pool, rec): the gate exit (world/hooks.h run_gate_exit, gate_exit.h).
    void gate_passed(int pool, int rec) override;
    // seg12:0x274a(pool, rec) at the tumble's end of a dead ship [BYTES seg13:0x181] and from
    // CollideHost::destroy (effects.h object_destroyed).
    void destroy(int pool, int rec) override;
    // The speed or message display's end [BYTES seg7:0xba7-0xbea]: seg3:0x6ec(player, 14,
    // player word +0x58, 2) while DGROUP:0x9608 != 0, else seg7:0x119c(2, 0).
    void repeat_request_message() override;
    void show_target_display() override;
    // ---- The tethers and the bolt on the program's World
    // seg8:0x1e32(pool, rec) from the integrator seg8:0x1b54 (tether.h tether_follow).
    void follow_owner(int pool, int rec) override { tether_follow_program(current(), pool, rec); }
    // seg13:0x6e5-0xa57, the throw (tether.h tether_throw).
    void tether_throw(int ship) override { tether_throw_program(current(), ship); }
    // seg12:0x3778's erase and recount at seg7:0xbed (tether.h TetherLinkHooks).
    LinkHooks* link_hooks() override { return program_link_hooks(current()); }
    // seg11:0xa9ea(arg), the bolt's frame call (lightning.h bolt_frame).
    void bolt_frame(int arg) override;
    // seg10:0x7f88 at seg7:0xb7a while DGROUP:0x103c != 0 (world/rescale.h size_reread, the
    // program's RescaleHost).
    void size_reread() override;
    // ---- A race (races.md): the display, the map, the watch and the music
    void race_display_tick() override {  // seg11:0x4108
        if (frame_ctx && world && wave_links().race_display_tick) wave_links().race_display_tick(*frame_ctx, *world);
    }
    void race_map(bool lined) override {  // seg11:0x488c
        if (world && wave_links().race_map) wave_links().race_map(*world, lined);
    }
    void competitor_entered() override {  // seg13:0x563c(0, 0)
        if (wave_links().competitor_entered) wave_links().competitor_entered();
    }
    void music(int track, int flag) override { is::sound::music(track, flag); }  // seg10:0x7480
    // seg13:0xb93a(), the warrant, every dword frame# % 300 = 0 (law.h warrant_check) [BYTES
    // seg7:0xd60-0xd78 seg13:0xb93a-0xba03].
    void warrant_check() override;
};

// The program's collision calls out.
class ProgramCollideHost final : public CollideHost {
public:
    UpdateHost* u = nullptr;
    void sound(int id, int pool, int rec, int mode) override { u->sound(id, pool, rec, mode); }
    void message(int ship, int pool, int rec, int code) override {
        if (collide_links().message) return collide_links().message(ship, pool, rec, code);
        flight_todo_once("message " + std::to_string(code), "seg3:0x6ec");
    }
    // seg12:0x274a and seg16:0x8e4 on the program's World (effects.h).
    void destroy(int pool, int rec) override;
    void ship_destroyed(int pool, int ship) override;
    // seg8:0x2cd8's picture part: the debris entry over the torn wing with ordinal 15's strip, or
    // the cut alone (debris.h wing_picture).
    bool wing_picture(int ship, int cut, bool make_debris) override;
    // seg8:0x81f8(pool, rec): the hit history DGROUP:0x937a the 800 award searches (gate_exit.h
    // push_hit) [BYTES seg8:0x820f seg8:0x8240 seg8:0x8246 seg8:0x824c]; the routine does nothing
    // else (core.md "The 800 award").
    void push_hit(int pool, int rec) override;
    void recount_in_use(int pool, int rec) override {
        if (collide_links().in_use) return collide_links().in_use(pool, rec);
        // seg7:0x2080 on the program's World (missile.h recount_in_use).
        if (rt_world()) ::is::world::recount_in_use(rt_world()->pools, pool);
    }
    void flame_off(int ship) override;
    void course_gun_gone(int rec) override {  // seg10:0x8b1c
        if (rt_world() && wave_links().course_gun_gone) wave_links().course_gun_gone(*rt_world(), rec);
    }
    void erase(int x, int y, int w, int h) override { erase_window(u->blitter(), x, y, w, h); }
    // seg13:0xb6f2(ship, crime), the crime report (law.h) at every crime site (collide.cpp,
    // shots.cpp, icon_effects.cpp, capture.cpp, ship_react.cpp) [BYTES seg13:0xb6f2-0xb939].
    void crime_report(int ship, int code) override { crime_report_logged(ship, code); }
    // ---- The contact routines' calls
    std::int16_t call_in(int ship, int kind, int msg) override {  // seg13:0xadbe (callin.h)
        return rt_world() ? call_in_program(*rt_world(), ship, kind, msg) : std::int16_t{0};
    }
    void set_target(int ship, int pool, int rec) override;  // seg3:0xf4
    // seg13:0x915c(ship): the ship's answer to its new target, the challenge (commands.h)
    // [BYTES seg13:0x915c].
    void challenge_command(int ship) override { command_challenge(current(), ship); }
    void music_hold(std::uint32_t t) override;  // DGROUP:0x2384 (FrameGlobals::music_due)
    std::int16_t info_mode() override;          // DGROUP:0xa76, the frame's copy
    void info_paint() override {                // PostMessage(DGROUP:0xa7c, WM_PAINT, 0, 0L)
        if (pilot_links().info_paint) pilot_links().info_paint();
    }
    // seg8:0x5fdd: the holder of a hard-hit held ship lets go, seg11:0x947a(holder, 2) (tether.h).
    void tether_use(int pool, int rec, int w) override { tether_use_program(current(), pool, rec, w); }
    // seg8:0x641d: a pool-10 attacker meets its target, seg12:0x3498 (tether.h hook_meets).
    void hook_meets(int tp, int tr, int xr) override { hook_meets_program(current(), tp, tr, xr); }
    // ---- The icon's on_damage seg7:0x233c and its shatter (damage.h)
    // seg7:0x5ae8(rec, arg) on the program's World (capture.h icon_counted).
    void icon_gone(int rec, int arg) override;
    // seg7:0x65aa(pool, rec): the IS_ICON column's row (hud refresh_object through WaveEndLinks).
    void refresh_object(int pool, int rec) override {
        if (wave_end_links().refresh_object) return wave_end_links().refresh_object(pool, rec);
        flight_todo_once("the icon column's row", "seg7:0x65aa");
    }
    // The crack and the fragment pictures on the strip DC DGROUP:0x3a02 (the HUD's GDI side).
    void icon_crack(const CrackPlan& p) override {
        if (collide_links().icon_crack) return collide_links().icon_crack(p);
        flight_todo_once("the icon crack", "seg7:0x23cf");
    }
    void fragment_bitmap(int r, std::int16_t side) override {
        if (collide_links().fragment_bitmap) collide_links().fragment_bitmap(r, side);
    }
    void fragment_pictures(const FragmentPlan& p) override {
        if (collide_links().fragment_pictures) return collide_links().fragment_pictures(p);
        flight_todo_once("the icon fragments' pictures", "seg7:0x2a20");
    }
    // seg7:0x5b68 from the pod's expiry (pods.h, collide.cpp) through the frame host.
    void puff(int pool, int rec, int arg) override { u->puff(pool, rec, arg); }
    // seg7:0x2e02's source DC of a break-up, by pool (effects.h EffectLinks::break_source).
    BreakSource break_source(int pool, int rec);
    // The far call through +0x66 from seg7:0x2652 (call_on_destroy).
    void on_destroy(int pool, int rec) override;
    std::int16_t other_damage(std::uint32_t id, int pool, int, std::int16_t) override {
        char buf[64] = {};
        std::snprintf(buf, sizeof buf, "on_damage seg%u:0x%x pool %d", id >> 16, id & 0xffffu, pool);
        flight_todo_once(buf, "seg8:0x647c");
        return 0;
    }
};

// The switch's actions: the posts, the speed and the rescale are the flight role's; the target
// codes, Ctrl+T and the zoom go to the HUD's KeyActions when one is set (set_key_actions).
class DefaultActions final : public KeyActions {
public:
    KeyActions* hud = nullptr;
    void target_code(bool ctrl, int code) override {
        if (hud) return hud->target_code(ctrl, code);
        flight_todo_once("target code " + std::to_string(code) + (ctrl ? " ctrl" : ""), "seg11:0x772e");
    }
    void toggle_manual_target() override {
        if (hud) return hud->toggle_manual_target();
        flight_todo_once("Ctrl+T", "seg11:0x7138");
    }
    void zoom_changed(std::int32_t zoom) override {
        if (hud) return hud->zoom_changed(zoom);
        app::log("radar zoom " + std::to_string(zoom) + " (seg11:0x723a)");
    }
    void show_frame_rate() override {
        if (hud) return hud->show_frame_rate();
        flight_todo_once("B", "seg11:0x71d4");
    }
    void show_messages() override {
        if (hud) return hud->show_messages();
        flight_todo_once("M", "seg11:0x71a9");
    }
    void post_main(std::uint32_t msg) override {
        if (!app::post(static_cast<UINT>(msg))) app::log("wave: the post failed");
    }
    void speed_step(int d) override;
    // WM_KEYDOWN 'H' (seg11:0x6f7a-0x6fe8): ambulance.h ambulance_key_program.
    void ambulance(bool ctrl, bool alt) override;
    // Ctrl +/- (seg11:0x7207, seg11:0x7266): seg10:0x9a2a(d) on the program's World (world/rescale.h
    // rescale_step) through the program's RescaleHost.
    void rescale_step(int d) override;
    void unported(std::uint32_t msg, std::uint16_t key, const char* address) override {
        char buf[64] = {};
        std::snprintf(buf, sizeof buf, "key msg 0x%x key 0x%x", msg, key);
        flight_todo_once(buf, address);
    }
};

// WorldModule::flight. No constructor written by hand (module_win32.h).
struct FlightRuntime {
    World* world = nullptr;
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyLatch keys;
    KeyState ks;
    KeyRemap remap;
    JoyState joy;
    JoyButtons jb;
    DefaultHost default_host;
    DefaultActions default_actions;
    ProgramCollideHost collide_host;
    CollideGlobals collide;
    RepairState repair;
    // The wing debris DGROUP:0x915c (debris.h), reset at the wave start [DESIGN] (wave_started).
    // The smoke table is the World's (World::smoke, smoke.h).
    DebrisTable debris{};
    bool settings_read = false;
    std::function<std::int32_t()> zoom;  // DGROUP:0xa6c's owner
    // The frames-per-second count of the wave tick (timing.md "Every 1000 ms"): the frames
    // DGROUP:0x586, the deadline DGROUP:0x1e8c and the last second's count DGROUP:0x59a.
    std::uint16_t frames_this_second = 0;  // DGROUP:0x586
    std::uint32_t second_due = 0;          // DGROUP:0x1e8c
    std::int16_t frames_last_second = 0;   // DGROUP:0x59a

    // The program's calls out of the pilots, the steer, the commands and the effects.
    std::unique_ptr<PilotHost> pilot_host = make_pilot_host();
    std::unique_ptr<SteerHost> steer_host = make_steer_host();
    std::unique_ptr<CommandHost> command_host = make_command_host();
    std::unique_ptr<EffectHost> effect_host = make_effect_host();
    // The drawing side of the Size change (set_rescale_host), borrowed; null without one.
    RescaleHost* rescale_host = nullptr;

    UpdateHost& h() { return default_host; }
    KeyActions& a() { return default_actions; }
};

// f(FlightCtx&) on the frame's flight context while the frame runs (UpdateHost::frame_ctx), else
// on one over the runtime's words; r.world must be set.
template <typename F>
auto with_flight(F f) {
    FlightRuntime& r = rt();
    UpdateHost& h = r.h();
    if (h.frame_ctx) return f(h.frame_ctx->flight);
    UpdateCtx local = make_ctx(r);
    return f(local.flight);
}

// Runs f on the effects' context of the program's World: the image table from the HUD's link,
// the wave Blitter, DGROUP:0x1e50, DGROUP:0x951a and DGROUP:0x1318 (the World's word, the
// blast gate seg8:0x5aec reads it) [BYTES DGROUP:0x1318 seg8:0x5aec].
template <typename F>
void with_effects(F f) {
    FlightRuntime& r = rt();
    if (!r.world) return;
    r.collide_host.u = &r.h();
    const EffectWords in{r.g.now, r.g.autopilot, r.world->w1318};
    EffectCtx c{*r.world, effect_state(current()),
                in, *r.effect_host,
                app::g.rng, wave_blitter(current()),
                wave_links().images ? wave_links().images() : nullptr,
                flight_to_point16, &r.f.collider_pool,
                &r.f.collider_rec};
    c.hit_alerts = &r.h().collide_globals().hit_alerts;  // DGROUP:0xb0c, one word
    c.shots = &r.h().shots();                    // DGROUP:0x6098 for seg8:0x9694
    f(c);
}

}  // namespace is::world
#endif
