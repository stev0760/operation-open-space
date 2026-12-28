// The fight's side of the flight role (flight_runtime_win32.h) on the program's World: the
// collisions' host, the effects' host, the contexts of the collisions and the smoke, the crime
// report, and the slots of the missiles, the tethers, the break-up and the lightning. Win32 only: the
// host build compiles this file empty.
#ifdef _WIN32
#include "world/flight_runtime_win32.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>

#include "app/app.h"
#include "gfx/surface.h"
#include "shell/rng.h"
#include "world/capture.h"
#include "world/collide.h"
#include "world/debris.h"
#include "world/effects.h"
#include "world/flight.h"
#include "world/fuel_balls.h"
#include "world/gate_exit.h"
#include "world/hazard_blocks.h"
#include "world/hooks.h"
#include "world/icon_effects.h"
#include "world/law.h"
#include "world/lightning.h"
#include "world/missile.h"
#include "world/relations.h"
#include "world/ring.h"
#include "world/shift.h"
#include "world/shots.h"
#include "world/smoke.h"
#include "world/sprite_win32.h"
#include "world/tank.h"
#include "world/tether.h"
#include "world/visibility.h"
#include "world/wildcard.h"
#include "world/world.h"

namespace is::world {

using app::g;

// seg13:0xb6f2(ship, crime) on the program's World (law.h), with a line in the log [DESIGN: a
// diagnostic of the port] (M5 s4 integrate).
void crime_report_logged(int ship, int code) {
    World* w = rt_world();
    if (!w) return;
    crime_report_program(*w, ship, code);
    char buf[96];
    std::snprintf(buf, sizeof buf, "law: seg13:0xb6f2(%d, %d): DGROUP:0x9648 %d, 0xa163 %d", ship, code,
                  contact_words(current()).crimes_wave, contact_words(current()).current_crime);
    app::log(buf);
}

// The pool-6 mover's and the weapon system's calls (missile.h MissileLinks) on the program's
// World (M4 s2 fixer); paint_weapons is the HUD's (src/hud/wave_win32.cpp).
void bind_missile_links() {
    MissileLinks& l = missile_links(current());
    l.sound = [](int id, int pool, int rec, int mode) { rt().h().sound(id, pool, rec, mode); };  // seg10:0x754a
    l.seg13_4eec = [](int ship, int v) {  // seg13:0x4eec
        if (rt().world) seg13_4eec(ship_at(*rt().world, ship), static_cast<std::int16_t>(v));
    };
    l.destroy = [](int pool, int rec) { rt().h().destroy(pool, rec); };  // seg12:0x274a
    l.on_destroy = [](int pool, int rec) {
        FlightRuntime& r = rt();
        r.collide_host.u = &r.h();
        r.collide_host.on_destroy(pool, rec);
    };
    l.to_screen = flight_to_point16;  // seg8:0x29ea
    l.touch = [](int ship, std::int16_t pr) {  // seg13:0x16ac
        FlightRuntime& r = rt();
        if (!r.world) return;
        UpdateHost& h = r.h();
        UpdateCtx local = make_ctx(r);
        UpdateCtx& c = h.frame_ctx ? *h.frame_ctx : local;
        CollideCtx x = frame_collide_ctx(c, *r.world);
        CaptureCtx cc{x, c.flight, h.capture_host()};
        ::is::world::touch(cc, ship, pr);
    };
    l.ship_touched = [](int ship) {  // seg13:0x6716
        FlightRuntime& r = rt();
        if (!r.world) return;
        UpdateCtx c = make_ctx(r);
        ship_touched(c.flight, ship);
    };
    l.unported = [](const char* address, int, int) { flight_todo_once("missile branch", address); };
    // ---- M4 s7: the weapon system's other routines (MissileHost's named calls); particle (M6)
    // and relation (M5) stay unbound.
    // seg11:0x8a42, RING OF DEATH (the weapon system's case 0) [BYTES seg11:0xad5a-0xad66] (M4 s7 RING).
    l.ring_of_death = [](int pool, int rec) {
        FlightRuntime& r = rt();
        if (r.world) ring_of_death(*r.world, effect_state(current()).sides, r.g.now, pool, rec);
    };
    // seg11:0x947a, cases 1 and 14 with (DGROUP:0x9324, DGROUP:0x9646, 2 or 0xf) (tether.h)
    // (M4 s7 TETHER).
    l.tether_use = [](int pool, int rec, int w) { tether_use_program(current(), pool, rec, w); };
    // seg11:0x9fdc, LIGHTNING (case 2) and BATTERIES' seg12:0x66e3 (6, m) [BYTES seg11:0xad82-0xad8e]
    // (M4 s7 RING).
    l.lightning = [](int pool, int rec) {
        FlightRuntime& r = rt();
        if (r.world) lightning_search_on(*r.world, r.g.now, pool, rec);
    };
    // seg13:0x1318 (fuel_balls.h) (M4 s7 FUEL).
    l.fuel_ball = [](int pool, int rec, int life, int kind) {
        FlightRuntime& r = rt();
        if (!r.world) return;
        SoundFuelHost fh([](int id, int p, int q, int m) { rt().h().sound(id, p, q, m); });
        FuelCtx fc{*r.world, r.g, r.h().collide_globals(), fh};
        launch_fuel_ball(fc, pool, rec, lo16(life), lo16(kind));
    };
    // seg12:0x2db6, FIRE DEMONS' fire (fuel_balls.h) (M4 s7 FUEL).
    l.pool5_shot = [](int pool, int rec, int heading, int life, int kind) {
        FlightRuntime& r = rt();
        if (!r.world) return;
        SoundFuelHost fh([](int id, int p, int q, int m) { rt().h().sound(id, p, q, m); });
        FuelCtx fc{*r.world, r.g, r.h().collide_globals(), fh};
        spawn_fuel_ball(fc, pool, rec, lo16(heading), lo16(life), lo16(kind));
    };
    // seg11:0x9078, WILDCARD DEFENSE (wildcard.h); its run-time W(27) stores go to
    // missile_state().words, the copy the pool-6 mover reads (M4 s7 FUEL, LAUNCHED binding 3).
    l.wildcard = [](int pool, int rec) {
        FlightRuntime& r = rt();
        if (!r.world) return;
        wildcard(*r.world, r.g, missile_state(current()).words, g.rng, linked_wildcard_host(current()),
                 pool, rec);
    };
}

// The tethers' calls (tether.h TetherLinks) on the program's World (M4 s7 TETHER).
void bind_tether_links() {
    TetherLinks& t = tether_links(current());
    t.world = [] { return rt_world(); };
    t.globals = [] { return &rt().g; };
    t.play_size = [] { return std::make_pair(rt().view.play_w, rt().view.play_h); };
    t.sound = [](int id, int pool, int rec, int mode) { rt().h().sound(id, pool, rec, mode); };  // seg10:0x754a
    t.command = [](int id) { rt().h().play(id); };                                                // seg10:0x744c
    t.to_screen = flight_to_point16;  // seg8:0x29ea
    t.blitter = [] { return rt().h().blitter(); };
    t.player_sprite = [] { rt().h().player_sprite(); };  // seg7:0x1208
    t.weapon_word = [](int w, int off) { return rt().h().weapon_word(w, off); };
    t.visible = [] { return rt().h().visible_list(); };  // DGROUP:0x507c
}

void ProgramCollideHost::set_target(int ship, int pool, int rec) { rt().pilot_host->target(ship, pool, rec); }
void ProgramCollideHost::music_hold(std::uint32_t t) { rt().f.music_due = t; }
std::int16_t ProgramCollideHost::info_mode() { return rt().f.info_mode; }

void ProgramCollideHost::flame_off(int ship) {
    FlightRuntime& r = rt();
    if (!r.world) return;
    UpdateCtx c = make_ctx(r);
    ship_touched(c.flight, ship);  // seg13:0x6716
}

// ---- M4 s1 fixer: the effects, the death, the debris and the gate on the program's World

// The collision words of the program for a call outside the movers (the blast of seg8:0x5ab0
// runs in the pass): the pass's own view, visibility list and DGROUP:0x943a / 0x943c / 0x9454.
CollideCtx program_collide_ctx(FlightRuntime& r) {
    return CollideCtx{*r.world, r.g, r.h().collide_globals(), r.h().collide_host(), r.view,
                      last_visibility(current()), g.rng, r.f.collider_pool, r.f.collider_rec,
                      r.f.rock_heat};
}

namespace {

// The far call of a record's `on_destroy` (+0x66) [BYTES seg13:0x4a1d]: the two handlers the
// port has, seg16:0x8e4 (a ship) and seg12:0x274a (the generic one); any other logs [OPEN].
void call_on_destroy(EffectCtx& c, int pool, int rec) {
    const std::uint32_t id = obj(c.w, pool, rec).on_destroy.get();
    if (id == kDestroyShip) return ship_destroyed(c, pool, rec);
    if (id == kDestroyGeneric) return object_destroyed(c, pool, rec);
    // seg7:0x2e02 (the pick-up) and seg12:0x6a60 (pool 11) through collide.h run_on_destroy
    // (M4 s3 fixer, review M5) [BYTES seg7:0x2e02 seg12:0x6a60].
    if (id == kDestroyPickup || id == kDestroyPool11) {
        FlightRuntime& r = rt();
        if (!r.world) return;
        r.collide_host.u = &r.h();
        CollideCtx x = program_collide_ctx(r);
        return run_on_destroy(x, pool, rec);
    }
    char buf[64];
    std::snprintf(buf, sizeof buf, "on_destroy seg%u:0x%x pool %d", id >> 16, id & 0xffffu, pool);
    flight_todo_once(buf, "seg13:0x4a1d");
}

class ProgramEffectHost final : public EffectHost {
public:
    void sound(int id, int pool, int rec, int mode) override { rt().h().sound(id, pool, rec, mode); }
    void player_sprite() override { rt().h().player_sprite(); }
    // seg8:0x5df2 from the blast (COLLIDE's dispatcher; a negative amount is its `neg` path).
    void hit(int pool, int rec, int sp, int sr, std::int16_t amount) override {
        FlightRuntime& r = rt();
        if (!r.world) return;
        r.collide_host.u = &r.h();
        CollideCtx x = program_collide_ctx(r);
        dispatch(x, pool, rec, sp, sr, amount);
    }
    std::int16_t design_kind(int design) override { return rt().h().design_kind(design); }
    // seg11:0xaece at the demo player's death (shift.h perspective_shift) [BYTES seg16:0xb2b]
    // (M5 s3 integrate, ENTRY binding 6).
    void perspective_shift() override {
        FlightRuntime& r = rt();
        if (r.world) ::is::world::perspective_shift(*r.world, r.view, linked_shift_host(current()), &r.g);
    }
    void destroy(int pool, int rec) override;
    void recount_in_use(int pool, int rec) override { rt().collide_host.recount_in_use(pool, rec); }
};

void ProgramEffectHost::destroy(int pool, int rec) {
    with_effects([&](EffectCtx& c) { call_on_destroy(c, pool, rec); });
}

}  // namespace

std::unique_ptr<EffectHost> make_effect_host() { return std::make_unique<ProgramEffectHost>(); }

// The smoke's context on the program's World (smoke.h; M4 s5 EFFECTS): DGROUP:0x58bc, 0x9456,
// the pools, the ship records and the muzzle tables, rand(), Detail, Size, DGROUP:0x9324,
// 0x9646, 0x9130, the window Blitter, slot 12, seg8:0x29ea, the visibility list and the frame's
// DGROUP:0x58a.
SmokeCtx program_smoke_ctx(FlightRuntime& r) {
    World& w = *r.world;
    SmokeCtx c{w.smoke, w.smoke_count, w.pools, g.rng};
    c.ships = &w.ships;
    c.shots = &r.h().shots();
    c.detail = r.g.detail;
    c.size = r.g.size;
    c.ship_pool = r.g.ship_pool;
    c.player = r.g.player;
    c.inner_demon = r.g.inner_demon;
    c.out = wave_blitter(current());
    c.images = wave_links().images ? wave_links().images() : nullptr;
    c.to_screen = flight_to_point16;
    c.visible = last_visibility(current());
    c.player_redraw = &r.f.player_redraw;
    c.sound = [](int id, int pool, int rec, int mode) { rt().h().sound(id, pool, rec, mode); };
    c.unported = [](const char* address) { flight_todo_once("smoke in the seg18 mode", address); };
    return c;
}

// seg7:0x303f-0x306e and seg7:0x2e5c-0x2ec2 [BYTES seg7:0x303f-0x306e seg7:0x2e5c-0x2ec2]
// (s5-effects.md 1.7, verified claim 30).
BreakSource ProgramCollideHost::break_source(int pool, int rec) {
    World* w = rt_world();
    if (!w) return {};
    const ImageSlotTable* im = wave_links().images ? wave_links().images() : nullptr;
    auto slot = [im](int s) -> DcId {
        return im && s >= 0 && s < kImageSlots ? (*im)[static_cast<std::size_t>(s)] : kDcNone;
    };
    switch (pool) {
    case 1: {
        // CreateCompatibleDC(DGROUP:0x13dc) and SelectObject of the fragment's bitmap
        // DGROUP:0x4e94 + 2·rec [BYTES seg7:0x3046-0x306a]: the port binds the fragment's image to a
        // DC id of its own, which keeps that picture while a new shatter remakes the record's
        // (seg7:0x2768), and which the end deletes as the original deletes its DC [DESIGN ADR 0013].
        const DcId f = effect_links(current()).fragment_dc ? effect_links(current()).fragment_dc(rec) : kDcNone;
        if (f == kDcNone) {
            flight_todo_once("the fragment's DC for the break-up", "seg7:0x3046");
            return {};
        }
        if (auto* gb = dynamic_cast<GdiBlitter*>(wave_blitter(current()))) {
            if (std::shared_ptr<gfx::Surface> img = gb->image(f)) return BreakSource{gb->bind(img), true};
        }
        return BreakSource{f, false};
    }
    case 8:  // DGROUP:0x39e8[word DGROUP:0x3d6e + 0x34·rec] [BYTES seg7:0x2e5c-0x2e79]
        return rec >= 0 && rec < kPool8Max ? BreakSource{slot(w->pool8[static_cast<std::size_t>(rec)].at(HazardEntryLayout::kImageSlot)), false}
                                           : BreakSource{};
    case 6: {  // DGROUP:0x39e8[word DGROUP:0x2f50 + 0x50·w], w = DGROUP:0x66e4 + 0x1c·rec [BYTES seg7:0x2e7c-0x2e9e]
        if (rec < 0 || rec >= w->pools.records(6)) return {};
        const std::int16_t wpn = w->pools.missile(rec).weapon;
        return BreakSource{slot(missile_state(current()).words.word(wpn, ww::kSlot)), false};
    }
    case 4:  // DGROUP:0x39f0, slot 4 (the tank) [BYTES seg7:0x2ea8-0x2ec2]
        return BreakSource{slot(kSlotTank), false};
    default:  // no DC (seg7:0x2ea8 `jne seg7:0x2eca`) (A4)
        return {};
    }
}

// The break-up's links (effects.h EffectLinks); EffectLinks::fragment_dc is the HUD's
// (src/hud/wave_win32.cpp, WaveDrawing::fragment_dc).
void bind_effect_links() {
    EffectLinks& l = effect_links(current());
    l.break_source = [](int pool, int rec) {
        FlightRuntime& r = rt();
        r.collide_host.u = &r.h();
        return r.collide_host.break_source(pool, rec);
    };
    l.release = [](DcId dc) {  // SelectObject back + DeleteDC [BYTES seg7:0x301f-0x3039 seg8:0x45b2-0x45c3]
        if (Blitter* b = wave_blitter(current())) b->delete_image(dc);
    };
}

// The LIGHTNING routines' calls out (lightning.h LightningLinks) on the program's World
// (M4 s7 RING).
void bind_lightning_links() {
    LightningLinks& l = lightning_links(current());
    l.sound = [](int id, int a, int b, int mode) { rt().h().sound(id, a, b, mode); };  // seg10:0x754a
    l.dispatch = [](int tp, int tr, int xp, int xr, std::int16_t a) -> std::int16_t {  // seg8:0x5df2
        FlightRuntime& r = rt();
        if (!r.world) return 0;
        r.collide_host.u = &r.h();
        CollideCtx x = program_collide_ctx(r);
        return dispatch(x, tp, tr, xp, xr, a);
    };
    l.icon_overlay = [](int icon, int k) {  // seg7:0x2512 (icon_effects.h)
        FlightRuntime& r = rt();
        if (!r.world) return;
        r.collide_host.u = &r.h();
        CollideCtx x = program_collide_ctx(r);
        icon_overlay(x, icon, k);
    };
    l.to_screen = flight_to_point16;  // seg8:0x29ea
    l.team = [](int design) -> std::int16_t {  // DGROUP:0x970a + 0xad·n, as the dispatcher reads it
        FlightRuntime& r = rt();
        return r.world ? r.h().collide_host().design(*r.world, design).team : std::int16_t{0};
    };
    l.collider_pool = &rt().f.collider_pool;  // the words program_collide_ctx hands the dispatcher
    l.collider_rec = &rt().f.collider_rec;
    // USER.15 GetCurrentTime at the strike, the program's clock app::now_tick, which seeds the
    // bolt's srand [BYTES seg11:0xa4b5-0xa4bb] (lightning.h current_time; review L5).
    l.current_time = [] { return static_cast<std::uint32_t>(app::now_tick()); };
}

void ProgramCollideHost::icon_gone(int rec, int arg) {
    FlightRuntime& r = rt();
    if (r.world) icon_counted(*r.world, rec, arg, r.g.ship_pool);  // seg7:0x5ae8
}

void ProgramCollideHost::on_destroy(int pool, int rec) {
    with_effects([&](EffectCtx& c) { call_on_destroy(c, pool, rec); });  // [BYTES seg7:0x26b1]
}

void ProgramCollideHost::destroy(int pool, int rec) {
    with_effects([&](EffectCtx& c) { object_destroyed(c, pool, rec); });  // seg12:0x274a
}

void ProgramCollideHost::ship_destroyed(int pool, int ship) {
    with_effects([&](EffectCtx& c) { ::is::world::ship_destroyed(c, pool, ship); });  // seg16:0x8e4
}

bool ProgramCollideHost::wing_picture(int ship, int cut, bool make_debris) {
    FlightRuntime& r = rt();
    if (!r.world) return false;
    return ::is::world::wing_picture(*r.world, r.debris, wave_blitter(current()),
                                     wave_links().images ? wave_links().images() : nullptr, ship, cut, make_debris);
}

void ProgramCollideHost::push_hit(int pool, int rec) {
    if (rt().world) ::is::world::push_hit(*rt().world, pool, rec);
}

}  // namespace is::world
#endif  // _WIN32
