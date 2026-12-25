// The flight role's hooks (flight_hooks.h). Win32 only: the host build compiles this file empty.
//
// The frame hook of state 1 runs, in the original's order, the wave pass (update.h wave_pass)
// and the wave frame (wave_frame) on the pass that precedes each due frame [DESIGN ADR 0001].
// The previous state-1 frame hook (the briefing's stand-in, which calls M7's seg10:0x7b48) runs
// at the frame's seg7:0xcaf, where the original calls seg10:0x7b48.
#ifdef _WIN32
#include "world/flight_hooks.h"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <string>
#include <utility>

#include "app/app.h"
#include "app/store_string.h"
#include "app/todo_once.h"
#include "audio/audio.h"
#include "base/input_state.h"
#include "shell/rng.h"
#include "world/ambulance.h"
#include "world/debris.h"
#include "world/effects.h"
#include "world/flight_runtime_win32.h"
#include "world/fuel_balls.h"
#include "world/hooks.h"
#include "world/module_win32.h"
#include "world/shift.h"
#include "world/shots.h"
#include "world/world.h"

namespace is::world {

app::TodoOncePerSite flight_todo_once;

FlightRuntime& rt() { return *app::g.world_module->flight; }
KeyActions* default_actions_hud() { return rt().default_actions.hud; }
World* rt_world() { return rt().world; }

namespace {

using app::g;

// The INI keys the flight model reads (seg6:0xb3e: `Braking` DGROUP:0x8ff6, `JoyStick`
// DGROUP:0x8ff4, `JBtn0` ... `JBtn3` DGROUP:0x1dcc) and the remap strings 2900 and 2901
// (seg6:0x178d) [BYTES seg6:0xcf4 seg6:0xc4a seg6:0xbeb seg6:0x1785-0x17a4].
void read_settings(FlightRuntime& r) {
    try {
        if (g.ini) {
            r.g.braking = static_cast<std::int16_t>(g.ini->get_int(settings::kGameSection, "Braking", 0));
            r.g.joystick = static_cast<std::int16_t>(g.ini->get_int(settings::kGameSection, "JoyStick", 0));
            for (int i = 0; i < 4; ++i)
                r.jb.config[static_cast<std::size_t>(i)] = static_cast<std::int16_t>(
                    g.ini->get_int(settings::kGameSection, "JBtn" + std::to_string(i), i));
        }
        if (g.store) {
            const auto a = g.store->find_string(2900);
            const auto b = g.store->find_string(2901);
            r.remap = KeyRemap::from_strings(a.value_or(""), b.value_or(""));
            if (!a || !b) r.remap.from[0] = 'Y';  // no strings: no remap [DESIGN]
        } else {
            r.remap.from[0] = 'Y';
        }
    } catch (const std::exception& x) {
        app::log(std::string("flight settings: ") + x.what());
        r.remap.from[0] = 'Y';
    }
    r.settings_read = true;
}

// The World's set-up values into the flight globals, before each frame [DESIGN]: the set-up
// owns these DGROUP words; the flight role keeps its own and writes back the shared ones.
void sync_in(FlightRuntime& r, shell::GameState& s) {
    World& w = *r.world;
    WaveGlobals& gl = r.g;
    gl.now = s.now();
    gl.player = w.player;
    gl.last_ship = w.last_ship;
    gl.ship_pool = w.roles.ships;
    gl.rock_pool = w.roles.rocks;
    gl.pool5 = w.roles.pool5;
    gl.gates = w.gates;
    gl.play_mode = w.play_mode;
    gl.player_game = w.player_game;
    gl.wave_kind = w.kind;
    gl.size = w.size;
    gl.detail = w.detail;
    gl.demons_gate = w.handover.demons_gate;
    gl.amb_state = w.amb_state;
    // DGROUP:0x952e, 0x9e5b and 0x6da8: the ambulance's words (ambulance.h), copied in as
    // DGROUP:0x9e49 is (M4 s3 fixer, review H2) [DESIGN].
    gl.served_ship = w.served_ship;
    gl.served_alive = ambulance_state(current()).served_alive;
    r.f.reentry_due = ambulance_state(current()).reentry_due;
    gl.race_started = static_cast<std::uint8_t>(w.race_started);
    gl.crowding = w.crowding;
    // DGROUP:0x951a: the World's word is the one copy; seg11:0xaece and the pan write both
    // (shift.h, view.h) [DESIGN] (M5 s3 integrate, ENTRY binding 6).
    gl.autopilot = w.autopilot;
    gl.game_frames = w.frames;
    gl.burst_count = w.burst_count;
    r.f.race = w.handover.race;
    r.f.duel = w.handover.duel;
    r.f.tank_mover_on = w.tank_mover_on;
    r.f.entry_pending = w.entry_pending;
    r.f.info_mode = w.info_mode;
    // DGROUP:0x95fc, the watch window's handle, which the HUD's window code holds (M5 s4 integrate).
    r.f.watch_window = wave_links().watch_window && wave_links().watch_window() ? 1 : 0;
    r.view.play_w = w.W;
    r.view.play_h = w.H;
    r.view.shift = w.shift;
}

void sync_out(FlightRuntime& r) {
    World& w = *r.world;
    w.frames = r.g.game_frames;
    w.burst_count = r.g.burst_count;
    w.entry_pending = r.f.entry_pending;
    w.info_mode = r.f.info_mode;
    w.play_mode = r.g.play_mode;
    w.player_game = r.g.player_game;  // DGROUP:0x95bc: the think's hand-back writes 1 [BYTES seg4:0x4cc seg4:0x5d8] (M5 s5)
}

}  // namespace

UpdateCtx make_ctx(FlightRuntime& r) {
    World& w = *r.world;
    return UpdateCtx{FlightCtx{w.pools, w.ships, r.g, r.keys, r.h(), g.rng},
                     r.f, r.view, r.h(), r.joy, r.jb};
}

namespace {

// The wave tick's frame count: every wave frame increments DGROUP:0x586; once the game clock
// DGROUP:0x1e50 passes the deadline DGROUP:0x1e8c (`jae` skips while deadline >= now, unsigned)
// the deadline becomes now + 1000, the count goes to DGROUP:0x59a whatever DGROUP:0x592 and the
// rate are, WM_PAINT goes to the left display DGROUP:0xa7c while DGROUP:0xa76 = 4 (the speed
// display) and the count restarts [BYTES seg7:0xa60 seg7:0xa6c seg7:0xa71 seg7:0xa7b seg7:0xad9
// seg7:0xadc seg7:0xadf seg7:0xaf2 seg7:0xaf7]. The threshold rule between (seg7:0xa7b-0xad5)
// is the scheduler's (ADR 0001) and stays there. The screen states' writer of the same words
// (seg7:0x232c) is not ported, so before the wave's first second DGROUP:0x59a reads 0
// [OPEN seg7:0x232c].
void frame_count(FlightRuntime& r) {
    ++r.frames_this_second;  // [BYTES seg7:0xa60]
    if (r.second_due >= r.g.now) return;  // [BYTES seg7:0xa6c seg7:0xa71]
    r.second_due = r.g.now + 1000u;     // [BYTES seg7:0xa7b]
    r.frames_last_second = static_cast<std::int16_t>(r.frames_this_second);  // [BYTES seg7:0xad9 seg7:0xadc]
    if (r.f.info_mode == 4 && default_actions_hud())          // [BYTES seg7:0xadf seg7:0xaf2]
        default_actions_hud()->info_repaint();
    r.frames_this_second = 0;  // [BYTES seg7:0xaf7]
}

// The state-1 frame hook: the pass, then the frame.
void wave_hook(shell::GameState& s) {
    FlightRuntime& r = rt();
    if (!r.world) {
        r.default_host.sound_frame();
        return;
    }
    if (!r.settings_read) read_settings(r);
    // The tick's deadline block seg7:0x5ce-0x707 before the pass: a deadline that fires ends
    // the tick there (the wave end, the history MessageBox, state 5) [DESIGN ADR 0001] (wave_end.h).
    if (run_wave_deadlines(s) == DeadlineResult::kEndPass) return;
    sync_in(r, s);
    UpdateCtx c = make_ctx(r);
    wave_pass(c, g.scheduler.rate() > shell::kMaxRateThreshold);
    frame_count(r);
    wave_frame(c);
    sync_out(r);
}

// State 1's input: the router seg11:0x6aa8 (the remap seg11:0xb306 of WM_KEYDOWN and WM_KEYUP)
// and the switch seg11:0x6b64 for the keys of this stage. Everything else goes on to the
// previous route_input (the briefing's ESC).
bool route_wave(shell::GameState& s, const shell::Input& in) {
    FlightRuntime& r = rt();
    if (s.state() != shell::kWave || !r.world) return false;
    if (r.g.inner_demon != 0) return false;  // seg18:0xd4e [OPEN]
    // The WM_KEYDOWN, 0x99b and 0x99e keys, and WM_KEYUP for the cheat keys '1' ... '9' and F3
    // ... F9 (seg11:0x6d19-0x6d69): key_message returns kNotMine for every other key-up, so ESC,
    // Enter, Z, CAPS and P go on to the previous route_input (M5 s4 integrate, KEYS binding 1).
    if (in.msg != kWmKeyDown && in.msg != kWmKeyUp && in.msg != kMsgAltKey && in.msg != kMsgCtrlKey) return false;
    if (!r.settings_read) read_settings(r);
    std::uint16_t key = static_cast<std::uint16_t>(in.wparam);
    if (in.msg == kWmKeyDown || in.msg == kWmKeyUp) key = r.remap.map(key);
    const World& w = *r.world;
    const int p = w.player;
    const std::uint32_t lockout = w.ships[static_cast<std::size_t>(p)].lockout.get();
    const std::int16_t pstate = w.pools.records(w.roles.ships) > p ? w.pools.rec(w.roles.ships, p).state : 0;
    r.g.now = s.now();
    if (r.zoom) r.ks.zoom = r.zoom();  // DGROUP:0xa6c is the radar's (M3 s2 fixer)
    const KeyResult res = key_message(current(), in.msg, key, r.g, lockout, pstate, r.keys.down(kVkControl),
                                      r.keys.down(kVkMenu), r.ks, r.a());
    return res != KeyResult::kNotMine;  // the others go on (the shell logs them)
}

}  // namespace

// seg10:0x754a's mode-1, mode-2 and mode-3 points (sound.md "INSPACE wrappers" step 3): object
// words +4, +6 of record b of pool a; shot slot b's world head (+0x30, +0x48) + 12·row, row 1
// when the slot's word +0x84 (barrel 0 alive) is 0, else row 0 (shots.h) (M4 s2 fixer); and the
// dword DGROUP:0x5144 (effects.h EffectState::sound_x). Step 4's seg8:0x29ea is the flight
// view's (M4 s1 fixer, review M14) [BYTES seg10:0x76d9-0x775c seg10:0x778b].
bool sound_source(int mode, int a, int b, int& x, int& y) {
    const World* w = rt().world;
    if (!w) return false;
    if (mode == 1) {
        if (a < 0 || a >= kPoolCount || b < 0 || b >= w->pools.records(a)) return false;
        const ObjectRecord& o = w->pools.rec(a, b);
        x = o.x;
        y = o.y;
        return true;
    }
    if (mode == 2) {
        if (b < 0 || b >= kShotSlots) return false;
        const ShotState& s = shot_state(current());
        const int row = s.word(b, shot::kAlive) == 0 ? 1 : 0;  // DGROUP:0x611c + 0x94·b
        x = s.word(b, shot::kWorldX + 12 * row);              // DGROUP:0x60c8
        y = s.word(b, shot::kWorldY + 12 * row);              // DGROUP:0x60e0
        return true;
    }
    if (mode == 3) {
        x = effect_state(current()).sound_x;
        y = effect_state(current()).sound_y;
        return true;
    }
    return false;
}

void bind_flight_world(World* w) {
    FlightRuntime& r = rt();
    r.world = w;
    if (w)
        g.sound->set_world_source(
            sound_source,
            [](int& x, int& y) {
                const ScreenPoint p = flight_to_screen(static_cast<std::int16_t>(x), static_cast<std::int16_t>(y));
                x = p.x;
                y = p.y;
            },
            w->roles.ships);  // DGROUP:0x9324
    else
        g.sound->set_world_source(nullptr, nullptr, -1);
    // seg10:0x7896's player point, the Size wrap's centre and Size, and the activity rectangles
    // (audio/wave_view.h; M4 s8 sound track) [BYTES seg10:0x78d0-0x78e0 seg10:0x77e0-0x781d
    // seg10:0x7914-0x792b].
    if (w)
        g.sound->set_wave_view([](audio::WaveView& v) {
            FlightRuntime& rr = rt();
            const World* ww = rr.world;
            if (!ww) return false;
            const int ships = ww->roles.ships;  // DGROUP:0x9324
            if (ww->player < 0 || ww->player >= ww->pools.records(ships)) return false;
            const ObjectRecord& o = ww->pools.rec(ships, ww->player);  // record DGROUP:0x9646
            v.x = o.x;
            v.y = o.y;
            v.scr_x = o.scr_x;
            v.scr_y = o.scr_y;
            v.size = ww->size;                    // DGROUP:0x9156
            v.rect_count = rr.view.active_count;  // DGROUP:0x9158
            for (int i = 0; i < 4; ++i) {
                const ViewRect& a = rr.view.active[static_cast<std::size_t>(i)];  // DGROUP:0x23e0
                v.rects[i][0] = a.left;
                v.rects[i][1] = a.top;
                v.rects[i][2] = a.right;
                v.rects[i][3] = a.bottom;
            }
            return true;
        });
    else
        g.sound->set_wave_view(nullptr);
    // The flight globals stand for DGROUP words and live for the run, as DGROUP does (the 0 ... 8
    // cycle DGROUP:0x95f6 runs on across waves); the INI keys are read again for the new wave
    // [DESIGN].
    if (w) r.settings_read = false;
}
void set_update_host(UpdateHost* host) { rt().host = host; }
void set_key_actions(KeyActions* actions) { rt().default_actions.hud = actions; }
WaveLinks& wave_links() { return *app::g.world_module->wave_links; }
PilotLinks& pilot_links() { return *app::g.world_module->pilot_links; }
void program_think(int ship) {
    FlightRuntime& r = rt();
    if (!r.world) return;
    PilotCtx c = program_pilot_ctx(r);
    think(c, ship);  // seg4:0x78(ship)
}
void set_zoom_source(std::function<std::int32_t()> zoom) { rt().zoom = std::move(zoom); }
void wave_started() {
    FlightRuntime& r = rt();
    r.keys.clear_pressed();
    reset_collide_wave(r.collide);  // [DESIGN ADR 0015] decision 1
    r.repair.due = 0;               // [BYTES seg9:0x668d], the port at the wave start [DESIGN]
    // The debris table's reset at the wave start is the port's [DESIGN]; the smoke counters are
    // the placement's (setup_place.cpp smoke_place) [BYTES seg9:0x6747-0x675d].
    r.debris = DebrisTable{};
}
CollideLinks& collide_links() { return *app::g.world_module->collide_links; }
void destroy_object(int pool, int rec) { rt().default_host.destroy(pool, rec); }
CollideGlobals& collide_globals() { return rt().collide; }
RepairState& repair_state() { return rt().repair; }
void repair_tick() {
    FlightRuntime& r = rt();
    if (!r.world) return;
    r.collide_host.u = &r.h();
    auto_repair(*r.world, r.repair, r.h().collide_host());  // seg11:0x1d7c
}
int frame_rate_actual() { return rt().frames_last_second; }
WaveGlobals& flight_globals() { return rt().g; }
FrameGlobals& frame_globals() { return rt().f; }
ViewState& flight_view() { return rt().view; }
KeyLatch& key_latch() { return rt().keys; }
KeyState& key_state() { return rt().ks; }

void recentre_view(World& w) {
    FlightRuntime& r = rt();
    r.view.play_w = w.W;
    r.view.play_h = w.H;
    r.view.shift = w.shift;
    ViewInputs vi;
    const ObjectRecord& p = w.pools.rec(w.roles.ships, w.player);
    vi.player_x = p.x;
    vi.player_y = p.y;
    vi.autopilot = r.g.autopilot;
    vi.shake = r.g.shake_vx;
    vi.wave_kind = w.kind;
    vi.race_over = r.g.race_over;
    // The pan's words (shift.h, view.h pan_view) (M5 s3 integrate, ENTRY binding 4).
    vi.world = &w;
    vi.shift = &linked_shift_host(w);
    vi.frame = &r.g;
    vi.now = r.g.now;
    recentre(r.view, vi);
}

ScreenPoint flight_to_screen(std::int16_t x, std::int16_t y) {
    FlightRuntime& r = rt();
    return world_to_screen(r.view, x, y, r.g.wave_kind, r.g.race_over, r.g.inner_demon);
}

void feed_key(std::uint32_t msg, std::uintptr_t wparam, std::intptr_t lparam) {
    const auto vk = static_cast<std::uint16_t>(wparam & 0xff);
    if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN)
        rt().keys.key_down(vk, (static_cast<std::uintptr_t>(lparam) & (1u << 30)) != 0);
    else if (msg == WM_KEYUP || msg == WM_SYSKEYUP)
        rt().keys.key_up(vk);
}

void release_unheld_keys() {
    rt().keys.release_unheld([](std::uint16_t vk) { return app::g.doors.input->key_down(vk); });
}

}  // namespace is::world

namespace is::app {

void install_flight_hooks(App& app) {
    using namespace is::world;
    auto& h = app.game.hooks();
    FlightRuntime& r = rt();
    r.default_host.world = &current();  // the frame's own drawing reads this World (update.h, M3 s4 DRAW)
    r.default_host.prev_frame = h.frame[shell::kWave];
    bind_missile_links();
    bind_tether_links();     // M4 s7 TETHER
    bind_lightning_links();  // M4 s7 RING
    // The program's pool-5 tables for the set-up's seg9:0x6624 (fuel_balls.h) (M4 s7 FUEL).
    set_pool5_tables(current(), []() -> CollideGlobals* { return &rt().h().collide_globals(); });
    bind_effect_links();
    bind_pilot_links();   // M5 s3 integrate
    bind_callin_links();  // M5 s3 integrate
    bind_law_links();     // M5 s4 integrate
    h.frame[shell::kWave] = [](shell::GameState& s) {
        rt().default_host.state = &s;
        wave_hook(s);
    };
    auto prev_route = h.route_input;
    h.route_input = [prev_route](shell::GameState& s, const shell::Input& in) {
        if (route_wave(s, in)) return;
        if (prev_route) prev_route(s, in);
    };
}

}  // namespace is::app

#endif  // _WIN32
