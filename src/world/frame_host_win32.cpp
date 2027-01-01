// The frame's host (flight_runtime_win32.h DefaultHost): the calls of the wave pass and the wave
// frame on the program's World, the key switch's actions, and the Size change with its entry points
// of flight_hooks.h. Win32 only: the host build compiles this file empty.
#ifdef _WIN32
#include "world/flight_runtime_win32.h"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <optional>
#include <string>

#include "app/app.h"
#include "base/input_state.h"
#include "shell/rng.h"
#include "world/aggression.h"
#include "world/ambulance.h"
#include "world/debris.h"
#include "world/defender_mover.h"
#include "world/effects.h"
#include "world/hooks.h"
#include "world/law.h"
#include "world/lightning.h"
#include "world/pilot_steer.h"
#include "world/pilot_think.h"
#include "world/pilot_tick.h"
#include "world/rescale.h"
#include "world/roster_build.h"
#include "world/setup.h"
#include "world/smoke.h"
#include "world/world.h"

namespace is::world {

using app::g;

void DefaultHost::warrant_check() {
    if (World* w = rt_world()) warrant_check_program(*w);  // seg13:0xb93a() [BYTES seg7:0xd78]
}

void DefaultHost::watch_refresh() {
    FlightRuntime& r = rt();
    if (!r.world) {
        if (wave_links().pictures) wave_links().pictures();
        return;
    }
    PilotCtx c = program_pilot_ctx(r);
    ::is::world::watch_refresh(c);  // seg13:0x675e [BYTES seg13:0x675e-0x688d]
}

void DefaultHost::steer(int ship) {
    FlightRuntime& r = rt();
    if (!r.world) return;
    with_flight([&](FlightCtx& f) { steer_frame(*r.world, f, program_steer_host(), ship); });  // seg4:0xbde(i)
}

void DefaultHost::think(int ship) { program_think(ship); }  // seg4:0x78(i)

void DefaultHost::weapon_choice(int ship) { program_steer_host().weapon_choice(ship); }  // seg4:0x6e70(i)

std::int16_t DefaultHost::design_kind(int design) {
    const World* w = rt().world;
    return w ? design_team(*w, design) : std::int16_t{0};  // DGROUP:0x970a + 0xad·n
}

std::int16_t DefaultHost::special_places() {
    const World* w = rt().world;
    return w ? w->place_count : std::int16_t{0};  // DGROUP:0x9344
}

RingPlace DefaultHost::special_place(int k) {
    const World* w = rt().world;
    if (!w || k < 0 || k >= static_cast<int>(w->places.size())) return RingPlace{};  // [DESIGN ADR 0016 decision 2]
    const SpecialPlace& p = w->places[static_cast<std::size_t>(k)];
    return RingPlace{p.radius, p.x, p.y};  // DGROUP:0x4f30, 0x4f36 + 0x10·k
}

CollideHost& DefaultHost::collide_host() {
    FlightRuntime& r = rt();
    r.collide_host.u = &r.h();
    return r.collide_host;
}
CollideGlobals& DefaultHost::collide_globals() { return rt().collide; }

void DefaultHost::puff(int pool, int rec, int arg) {
    FlightRuntime& r = rt();
    if (!r.world) return;
    SmokeCtx c = program_smoke_ctx(r);
    smoke_puff(c, pool, rec, arg);
}

void DefaultHost::decay_violence() {
    FlightRuntime& r = rt();
    if (r.world) ::is::world::decay_violence(*r.world, r.g.now);  // [BYTES seg7:0x91d-0x922]
}

void DefaultHost::player_sprite() {
    if (wave_links().player_sprite) {
        wave_links().player_sprite();
    } else {
        flight_todo_once("the player's sprite", "seg7:0x1208");
    }
}

void DefaultHost::bolt_frame(int arg) {
    FlightRuntime& r = rt();
    if (r.world) bolt_frame_on(*r.world, r.g.now, arg);
}

void DefaultHost::effect(int k) {
    with_effects([k](EffectCtx& c) { effect_frame(c, k); });
}

void DefaultHost::move_debris() {
    FlightRuntime& r = rt();
    if (!r.world) return;
    World& w = *r.world;
    // W, H: DGROUP:0x90ea, 0x90ec
    // The debris's puffs seg7:0x5d6a go to the World's smoke table DGROUP:0x58bc (smoke.h
    // smoke_start).
    DebrisCtx c{r.debris, w.smoke, w.smoke_count, w.pools,
                g.rng, r.g.size, r.g.inner_demon, w.W,
                w.H, r.g.detail, wave_blitter(current()), flight_to_point16,
                last_visibility(current()), [] { rt().h().player_sprite(); }};
    ::is::world::move_debris(c);
}

void DefaultHost::gate_passed(int pool, int rec) { run_gate_exit(pool, rec, rt().g.now); }

void DefaultHost::destroy(int pool, int rec) {
    with_effects([&](EffectCtx& c) { object_destroyed(c, pool, rec); });
}

void DefaultHost::repeat_request_message() {
    FlightRuntime& r = rt();
    if (!r.world) return;
    const int p = r.g.player;
    r.collide_host.message(p, r.g.ship_pool, ship_at(*r.world, p).order_by, 2);  // [BYTES seg7:0xbcc-0xbdf]
}

void DefaultHost::show_target_display() {
    if (wave_links().info_target) return wave_links().info_target();
    flight_todo_once("the information display back to the target", "seg7:0x119c");
}

std::int16_t DefaultHost::thrusters_powerup(int roster) {
    const World* w = rt().world;
    if (!w || roster < 0 || roster >= static_cast<int>(w->roster.size())) return 0;
    return w->roster[static_cast<std::size_t>(roster)].powerup[1];
}

// ISPACE.DLL ordinal 41 (seg10:0x6b54), which seg11:0x72b2 calls every 50 ms (world.md
// "Joystick") with joystick 0 and the far pointer DGROUP:0x1e4c [BYTES seg10:0x6b5e seg10:0x6b60
// seg10:0x6b65]. Ordinal 41 reads the PC game port itself: seg9:0x3ffe takes the buttons from
// `in al, 0x201` and times axis bits 0 and 1 of port 0x201 with interrupts off; a count that
// reaches 3 * 65536 (no stick, or no game port) returns 0, and ordinal 41 then calls
// MessageBeep(0) and returns 0xa7, so the caller clears `JoyStick` [BYTES ISPACE.DLL seg9:0x4010
// seg9:0x401f seg9:0x405d seg9:0x406f seg9:0x4079 seg9:0x4094 seg9:0x40c6 seg9:0x3ebf
// seg9:0x3ec4 seg9:0x3ec9]. On success it stores the words x, y at info+0, +2 and the four
// button bytes at info+4 ... +7; when ISPACE.DLL DGROUP:0x2294 = 3 the axes are rescaled to
// 0 ... 0xffff from the calibration [BYTES ISPACE.DLL seg9:0x3ed4 seg9:0x3f03 seg9:0x3f4d
// seg9:0x3f51 seg9:0x3f9b seg9:0x3fe8]. Win32 user mode cannot read port 0x201: the port reads
// joystick 0 with winmm's joyGetPos, whose 0 ... 65535 axes stand for the calibrated range, and
// any failure reads as the original's 0xa7 with its beep [DESIGN ADR 0013 decision 6,
// win16-translation.md "joystick"].
std::uint16_t DefaultHost::joy_read() {
    FlightRuntime& r = rt();
    const std::optional<JoystickReading> stick = app::g.doors.input->joystick();
    if (!stick) {
        r.joy = JoyState{};
        r.joy.x = r.joy.y = 0x8000;  // centred
        MessageBeep(0);              // [BYTES ISPACE.DLL seg9:0x3ec3 seg9:0x3ec4]
        return 0xa7;                 // [BYTES ISPACE.DLL seg9:0x3ec9]
    }
    r.joy.x = static_cast<std::uint16_t>(stick->x);
    r.joy.y = static_cast<std::uint16_t>(stick->y);
    for (int i = 0; i < 4; ++i)
        r.joy.buttons[static_cast<std::size_t>(i)] = (stick->buttons & (1u << i)) ? 1 : 0;
    return 0;
}

void DefaultHost::mover(Mover m) {
    FlightRuntime& r = rt();
    // seg12:0x3e98 returns at once outside a kind-6 wave [BYTES seg12:0x3ea8-0x3eaf]: only a race
    // wave misses its body.
    if (m == Mover::kRaceMover && r.g.wave_kind != 6) return;
    // seg7:0x5e04, the smoke (smoke.h move_smoke); update.cpp calls it while DGROUP:0x9456 > 0
    // [BYTES seg7:0xd0a-0xd11].
    if (m == Mover::kSmoke) {
        if (!r.world) return;
        SmokeCtx c = program_smoke_ctx(r);
        return move_smoke(c);
    }
    // seg8:0x8256 runs as defender_mover.h move_defenders from update.cpp when the frame has a
    // World; without one only its head runs (DGROUP:0x9452, 0x186c, 0x1874 and the colour cycle
    // DGROUP:0xb6a), with no wave word (DGROUP:0x91f8 read as 0).
    if (m == Mover::kDefenders) {
        defender_mover_head(defender_mover_state(current()), effect_state(current()), r.g.now, r.world ? r.world->wave : 0);
        return;
    }
    flight_todo_once("wave mover", mover_address(m));
}

void DefaultHost::ambulance_move() {
    FlightRuntime& r = rt();
    if (r.world && frame_ctx) ambulance_frame(*frame_ctx, *r.world);
}

bool DefaultHost::ambulance_reentry_clear() {
    FlightRuntime& r = rt();
    return r.world && ambulance_reentry_clear_program(*r.world, r.g.now);
}

void DefaultHost::ambulance_reentry() {
    FlightRuntime& r = rt();
    if (r.world) ambulance_reentry_program(*r.world, r.g, r.f);
}

void DefaultHost::served_ship_move(int ship) {
    FlightRuntime& r = rt();
    if (r.world && frame_ctx) served_ship_move_program(frame_ctx->flight, *r.world, ship);
}

// Alt + and Alt - : seg10:0x7e1c's rate rule, the scheduler's rate (ADR 0001 decision 2), the
// speed display (DGROUP:0xa76 = 4 for 5000 ms) and `FrameRateSet` in INSPACE.INI. The original
// sets the display's deadline and mode and posts its WM_PAINT only while the left display
// DGROUP:0xa7c exists [BYTES seg10:0x7e2a seg10:0x7e2f seg10:0x7e51]; in a wave it always
// exists, and the port's key switch runs only in a wave [DESIGN].
void DefaultActions::speed_step(int d) {
    FlightRuntime& r = rt();
    const int rate = speed_step_rate(g.scheduler.rate(), d);
    g.scheduler.set_rate(rate, app::now_tick());
    r.f.speed_shown = r.g.now + 5000u;  // DGROUP:0x870c [BYTES seg10:0x7e35]
    r.f.info_mode = 4;                  // [BYTES seg10:0x7e3f]
    // DGROUP:0xa76 is the World's word; the frame's sync would otherwise undo the 4, and the
    // left display repaints.
    if (r.world) r.world->info_mode = 4;
    if (default_actions_hud()) default_actions_hud()->info_repaint();
    app::log("FrameRateSet " + std::to_string(rate) + " (seg10:0x7e1c)");
    try {
        if (g.ini) {
            g.ini->set_int(settings::kGameSection, "FrameRateSet", rate);
            g.ini->save();
        }
    } catch (const std::exception& x) {
        app::log_caught(std::string("INSPACE.INI: ") + x.what());
    }
}

void DefaultActions::ambulance(bool ctrl, bool alt) {
    FlightRuntime& r = rt();
    if (!r.world) return;
    const int code = ambulance_key_program(*r.world, r.g.now, ctrl, alt);
    if (code != 0) app::log("wave: H, the ambulance's reply " + std::to_string(code) + " (seg11:0x6fd1)");
    // The frame's copies of DGROUP:0x9e49 / 0x952e (the next sync_in copies them too) [DESIGN].
    r.g.amb_state = r.world->amb_state;
    r.g.served_ship = r.world->served_ship;
}

// ---- the Size change (world/rescale.h) on the program's World

// DGROUP:0x9156 and DGROUP:0x9150 are one word each in the original, so the rest of a frame
// that rescaled reads the new Size: the flight role's copies follow at once [DESIGN].
void size_sync(FlightRuntime& r) {
    if (!r.world) return;
    r.g.size = r.world->size;
    r.view.shift = r.world->shift;
}

namespace {

// Runs `change`, a rescale of `w`. Where the Size brings a view of another size, the wave's screen is laid out at
// once and not by DGROUP:0x1038 at the next wave pass: a frame that rescales [BYTES seg7:0xb73] has passed the
// look at that word already [BYTES seg7:0x793] and draws on, and after a key the pass may leave the wave before it
// looks. True: it was laid out [DESIGN ADR 0006 decision 6].
template <class Change>
bool change_size(FlightRuntime& r, World& w, Change change) {
    const std::int16_t shift = w.shift;
    change();
    size_sync(r);
    return w.shift != shift && app::relayout_if_view_changed();
}

}  // namespace

void DefaultActions::rescale_step(int d) {
    FlightRuntime& r = rt();
    if (!r.world || !r.rescale_host) {
        flight_todo_once("rescale " + std::to_string(d) + " without the drawing side", "seg10:0x9a2a");
        return;
    }
    (void)change_size(r, *r.world, [&r, d] {
        world::rescale_step(*r.world, d, *r.rescale_host);  // seg10:0x9a2a(d) [BYTES seg11:0x7207 seg11:0x7266]
    });
}

void DefaultHost::size_reread() {
    FlightRuntime& r = rt();
    if (!r.world || !r.rescale_host) {
        flight_todo_once("the INI Size reread without the drawing side", "seg10:0x7f88");
        return;
    }
    const bool laid_out = change_size(r, *r.world, [&r] {
        world::size_reread(*r.world, *r.rescale_host);  // seg10:0x7f88 [BYTES seg7:0xb7a]
    });
    if (laid_out) select_clip();  // the rest of the frame draws in the new play rectangle
}

void set_rescale_host(RescaleHost* host) { rt().rescale_host = host; }
// seg10:0x7f88 on DGROUP:0x9156's one home, the program's World (world/hooks.h current()), for
// the Options dialog's seg10:0x7f58 and ordinal 10's tail seg10:0x8409 (src/dialogs/hooks.cpp).
void program_size_reread() {
    if (!rt().rescale_host) {
        flight_todo_once("the INI Size reread without the drawing side", "seg10:0x7f88");
        return;
    }
    (void)change_size(rt(), current(), [] {
        world::size_reread(current(), *rt().rescale_host);  // [BYTES seg10:0x7f58 seg10:0x8409]
    });
}
void program_reset_game_images() {
    if (rt().rescale_host) world::reset_game_images(current(), *rt().rescale_host);
}
void program_load_size_reread(int ini_size) {
    if (rt().rescale_host) {
        world::load_size_reread(current(), *rt().rescale_host);  // [BYTES seg9:0x23e4-0x2418]
    } else {
        // No drawing side (the host tests): the INI's Size and shift only, the table untouched.
        struct IniOnly final : RescaleHost {
            int v = 0;
            explicit IniOnly(int s) : v(s) {}
            int ini_size() override { return v; }
        } h(ini_size);
        world::load_size_reread(current(), h);
    }
    size_sync(rt());
}
void program_new_game_logo() {
    if (rt().rescale_host) world::new_game_logo(current(), *rt().rescale_host);  // [BYTES seg9:0xd38-0xd5c]
}
void program_icon_overlays() {
    FlightRuntime& r = rt();
    if (!r.world) return;
    r.collide_host.u = &r.h();
    CollideCtx x = program_collide_ctx(r);
    icon_overlay_pass(x);  // seg9:0x94ba [BYTES seg10:0x9fb3]
}
void program_icon_crack(int i) {
    FlightRuntime& r = rt();
    if (!r.world) return;
    r.collide_host.u = &r.h();
    CollideCtx x = program_collide_ctx(r);
    icon_damage(x, 0, i, 0);  // seg7:0x233c(0, i, 0): no sound, no rand() [BYTES seg10:0x9fbf-0x9fd7]
}

}  // namespace is::world
#endif  // _WIN32
