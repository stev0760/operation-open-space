// The wave's update (update.h).
#include "world/update.h"

#include "world/pilot.h"
#include "world/record_checks.h"
#include "world/rock_images.h"
#include "world/shift.h"

#include "world/command_line.h"
#include "world/damage.h"
#include "world/defender_mover.h"
#include "world/defenders.h"
#include "world/fragments.h"
#include "world/fuel_balls.h"
#include "world/hazard_blocks.h"
#include "world/hazard_guns.h"
#include "world/icon_mover.h"
#include "world/lightning.h"
#include "world/missile.h"
#include "world/player_tick.h"
#include "world/pods.h"
#include "world/race.h"
#include "world/race_pilot.h"
#include "world/race_walls.h"
#include "world/tank.h"
#include "world/tether.h"
#include "world/viruses.h"

namespace is::world {

const char* mover_address(Mover m) {
    switch (m) {
    case Mover::kViruses: return "seg12:0x532c";
    case Mover::kHazards: return "seg12:0x633e";
    case Mover::kDefenders: return "seg8:0x8256";
    case Mover::kIcons: return "seg7:0x309c";
    case Mover::kFragments: return "seg7:0x32d0";
    case Mover::kBalls: return "seg7:0x40c4";
    case Mover::kMissiles: return "seg12:0x0";
    case Mover::k6_73f6: return "seg6:0x73f6";
    case Mover::k6_7c14: return "seg6:0x7c14";
    case Mover::kSmoke: return "seg7:0x5e04";
    case Mover::kHooks: return "seg12:0x3148";
    case Mover::kPods: return "seg12:0x6b1e";
    case Mover::kTanks: return "seg12:0xae4";
    }
    return "?";
}


// seg8:0x9464 and seg8:0x9564, the defenders' launch and its warning on the frame's World
// (defenders.h); wave_pass holds a FrameScope, so frame_ctx is set.
void UpdateHost::launch_defenders() {
    if (frame_ctx) ::is::world::launch_defenders(*frame_ctx);  // [BYTES seg7:0x8ad]
}
void UpdateHost::launch_warning() {
    if (frame_ctx) ::is::world::launch_warning(*frame_ctx);  // [BYTES seg7:0x8d0]
}

// The race's calls of the ship mover on the frame's World; nothing without one.
void UpdateHost::race_player_flags() {
    if (!frame_ctx) return;
    if (World* w = frame_world(frame_ctx->flight.pools)) ::is::world::race_player_flags(*frame_ctx, *w);
}
void UpdateHost::race_pilot(int ship, int full) {
    if (!frame_ctx) return;
    if (World* w = frame_world(frame_ctx->flight.pools)) ::is::world::race_pilot(*frame_ctx, *w, ship, full != 0);
}
void UpdateHost::race_line_up(int ship, std::int16_t from_y) {
    if (!frame_ctx) return;
    if (World* w = frame_world(frame_ctx->flight.pools)) line_up_ship(*frame_ctx, *w, ship, from_y);
}

World* UpdateHost::frame_world(Pools& pools) {
    return world && &world->pools == &pools ? world : nullptr;
}

std::uint16_t UpdateHost::select_rock_brush(int b) {
    Blitter* out = blitter();
    if (!out || !world || b < 1 || b > 9) return 0;
    return out->select_brush(kDcWindow, wave_graphics(*world).heat[static_cast<std::size_t>(b)]);
}

void UpdateHost::restore_brush(std::uint16_t old) {
    if (Blitter* out = blitter(); out && old != 0) out->select_brush(kDcWindow, old);
}

// ---- the collisions

namespace {

// The frame's context on the host while a mover runs; nested scopes keep the outer one.
struct FrameScope {
    UpdateHost& h;
    UpdateCtx* prev = nullptr;
    FrameScope(UpdateHost& host, UpdateCtx& c) : h(host), prev(host.frame_ctx) {
        if (!prev) h.frame_ctx = &c;
    }
    ~FrameScope() { h.frame_ctx = prev; }
    FrameScope(const FrameScope&) = delete;
    FrameScope& operator=(const FrameScope&) = delete;
};

CollideCtx collide_ctx(UpdateHost& h, UpdateCtx& c, World& w) {
    return CollideCtx{w, c.flight.g, h.collide_globals(), h.collide_host(),
                      c.view, h.visible_list(), c.flight.rng, c.f.collider_pool,
                      c.f.collider_rec, c.f.rock_heat};
}

}  // namespace

void UpdateHost::Forward::flame_off(int ship) {
    if (u->frame_ctx) ship_touched(u->frame_ctx->flight, ship);  // seg13:0x6716
}

void UpdateHost::Forward::erase(int x, int y, int w, int h) {
    erase_window(u->blitter(), x, y, w, h);
}

void UpdateHost::CaptureForward::erase(int x, int y, int w, int h) {
    erase_window(u->blitter(), x, y, w, h);
}

// ---- the cloak, the shield and the small movers

std::int16_t UpdateHost::cloak_toggle(int ship) {
    if (!frame_ctx) return 0;
    World* w = frame_world(frame_ctx->flight.pools);
    if (!w) return 0;
    SystemsCtx sc{*w, frame_ctx->flight.g.now, frame_ctx->flight.g.game_frames, systems_host(*w)};
    return ::is::world::cloak_toggle(sc, ship);  // seg11:0x4c72 [BYTES seg13:0x45f]
}

std::int16_t UpdateHost::shield_toggle(int ship) {
    if (!frame_ctx) return 0;
    World* w = frame_world(frame_ctx->flight.pools);
    if (!w) return 0;
    SystemsCtx sc{*w, frame_ctx->flight.g.now, frame_ctx->flight.g.game_frames, systems_host(*w)};
    return ::is::world::shield_toggle(sc, ship);  // seg11:0x4b00 [BYTES seg13:0x491]
}

void UpdateHost::strategy_notice(std::uint32_t ids) {
    if (!frame_ctx) return;
    World* w = frame_world(frame_ctx->flight.pools);
    if (!w) return;
    SystemsCtx sc{*w, frame_ctx->flight.g.now, frame_ctx->flight.g.game_frames, systems_host(*w)};
    ::is::world::strategy_notice(sc, ids);  // seg3:0x332e [BYTES seg13:0x4a3]
}

void UpdateHost::command_mode_line() {
    if (!frame_ctx) return;
    World* w = frame_world(frame_ctx->flight.pools);
    if (!w) return;
    // The table has 80 entries: a record past them reads 0 [DESIGN ADR 0016 decision 2]
    // (hazard_blocks.h hazard_entry) [BYTES seg11:0x6544-0x654e].
    if (hazard_entry(*w, ship_at(*w, frame_ctx->flight.g.player).est_rec).weapon() != kFanSucks) return;
    // 515 "Being Sucked By A Fan!" and 516 "I've Got To Escape!", with no space between them
    // [BYTES seg11:0x6550-0x65a2].
    command_line_notice(*w, loaded_40(lang(515)) + loaded_40(lang(516)));
}

void UpdateHost::draw_command_line() {
    if (world && small_mover_links(*world).draw_command_line) small_mover_links(*world).draw_command_line();
}

void UpdateHost::gate_hand_on(int k) {
    if (frame_ctx) ship_goal_text(*frame_ctx, k);
}

const ImageSlotTable* UpdateHost::images() {
    if (!world || !small_mover_links(*world).images) return nullptr;
    return small_mover_links(*world).images();
}

namespace {
DissolveOut dissolve_out(UpdateHost& h) {
    DissolveOut d;
    d.out = h.blitter();
    d.images = h.images();
    d.window_dc = kDcWindow;
    d.player_sprite = [&h] { h.player_sprite(); };
    d.in_use = [&h](int pool, int rec) { h.collide_host().recount_in_use(pool, rec); };
    return d;
}
}  // namespace

void UpdateHost::tank_dissolve(int rec) {
    if (!frame_ctx) return;
    if (World* w = frame_world(frame_ctx->flight.pools)) ::is::world::tank_dissolve(*w, rec, dissolve_out(*this));
}

void UpdateHost::pod_dissolve(int pool, int rec) {
    if (!frame_ctx) return;
    World* w = frame_world(frame_ctx->flight.pools);
    if (!w) return;
    ::is::world::pod_dissolve(*w, pool, rec, dissolve_out(*this),
                              [this](int wpn, int off) { return weapon_word(wpn, off); });
}

bool UpdateHost::fragment_has_bitmap(int r) {
    if (!world || !small_mover_links(*world).fragment_has_bitmap) return false;
    return small_mover_links(*world).fragment_has_bitmap(r);
}

void UpdateHost::draw_fragment(std::int16_t pr, int r) {
    if (world && small_mover_links(*world).draw_fragment) small_mover_links(*world).draw_fragment(pr, r);
}

void UpdateHost::set_design_captures(int design, std::int16_t v) {
    if (!frame_ctx) return;
    World* w = frame_world(frame_ctx->flight.pools);
    if (!w || design < 0 || design >= kShipCount) return;
    w->design_ratings[static_cast<std::size_t>(design)].captures = v;
}

CollideCtx frame_collide_ctx(UpdateCtx& c, World& w) { return collide_ctx(c.host, c, w); }

// ---- the gun and the shots (shots.h)

void UpdateHost::fire(int ship) {
    with_shots([ship](ShotCtx& sc) { ::is::world::fire(sc, ship); });  // seg11:0x4e0a(ship)
}

std::int16_t UpdateHost::beam(int i, int j) {
    std::int16_t r = 0;
    with_shots([&](ShotCtx& sc) { r = shot_update(sc, i, j); });  // seg8:0x3aec(j, i)
    return r;
}

void UpdateHost::ShotForward::seg13_4eec(int ship, int arg) {
    if (!u->frame_ctx) return;
    if (World* w = u->frame_world(u->frame_ctx->flight.pools))
        ::is::world::seg13_4eec(ship_at(*w, ship), static_cast<std::int16_t>(arg));  // capture.h seg13:0x4eec
}

void UpdateHost::ShotForward::thrust_step(int mode, int ship) {
    if (u->frame_ctx) ::is::world::thrust_step(u->frame_ctx->flight, static_cast<std::int16_t>(mode), ship);
}

// SelectObject(DGROUP:0x13dc, DGROUP:0x3b4c[n]): WaveGraphics::star holds the 20 brushes of
// seg10:0x4dfe; an index past them (ship byte +0xe3 >= 2) reaches DGROUP:0x3b74, the heat
// brushes, in the original [OPEN] and selects nothing here [DESIGN].
void UpdateHost::ShotForward::select_brush(int n) {
    Blitter* out = u->blitter();
    if (!out || !u->world) return;
    WaveGraphics& wg = wave_graphics(*u->world);
    create_wave_brushes(*out, wg);
    if (n >= 0 && n < static_cast<int>(wg.star.size())) out->select_brush(kDcWindow, wg.star[static_cast<std::size_t>(n)]);
}

void UpdateHost::ShotForward::patblt(std::int16_t x, std::int16_t y, std::int16_t w, std::int16_t h,
                                     std::uint32_t rop) {
    if (Blitter* out = u->blitter()) out->pat_blt(kDcWindow, x, y, w, h, rop);
}

std::uint16_t UpdateHost::collide(std::int16_t pool_rec) {
    if (!frame_ctx) return 0xffffu;
    World* w = frame_world(frame_ctx->flight.pools);
    if (!w) return 0xffffu;
    CollideCtx x = collide_ctx(*this, *frame_ctx, *w);
    return find_pair(x, pool_rec);
}

void UpdateHost::rock_hit(int rock, std::uint16_t hit) {
    if (!frame_ctx) return;
    World* w = frame_world(frame_ctx->flight.pools);
    if (!w) return;
    CollideCtx x = collide_ctx(*this, *frame_ctx, *w);
    const int pool = x.g.rock_pool;
    ObjectRecord& o = obj(*w, pool, rock);
    // seg8:0x546c(+0x44, +0x20 + 2, &+0x0e, &+0x0c, hit) [BYTES seg7:0x4014-0x4049]
    const std::int16_t amount = respond(x, o.mass, add16(o.extent, 2), &o.vy, &o.vx, hit);
    // seg8:0x5df2(DGROUP:0x934a, i, hit pool, hit rec, amount) [BYTES seg7:0x404e-0x4065]; the
    // site passes a separating response's -1 on as it is, and the dispatcher ends it for every
    // attacker but a seg18 one (collide.cpp dispatch) [BYTES seg7:0x404e seg8:0x5e93].
    dispatch(x, pool, rock, hit >> 8, hit & 0xff, amount);
}

void UpdateHost::post_hit(int rec, std::uint16_t hit) {
    if (!frame_ctx) return;
    World* w = frame_world(frame_ctx->flight.pools);
    if (!w) return;
    CollideCtx x = collide_ctx(*this, *frame_ctx, *w);
    ObjectRecord& o = obj(*w, kPoolGatePosts, rec);
    // [BYTES seg12:0x1d79-0x1da9]; the post site leaves DGROUP:0x9454 at 0 (s1-hit-verify.md 36)
    const std::int16_t amount = respond(x, o.mass, add16(o.extent, 2), &o.vy, &o.vx, hit);
    dispatch(x, kPoolGatePosts, rec, hit >> 8, hit & 0xff, amount);  // [BYTES seg12:0x1dae-0x1dc3]
}

void UpdateHost::ship_collide(int i) {
    if (!frame_ctx) return;
    World* w = frame_world(frame_ctx->flight.pools);
    if (!w) return;
    UpdateCtx& c = *frame_ctx;
    const int ships = c.flight.g.ship_pool;
    ObjectRecord& o = obj(*w, ships, i);
    // The object's word +0x1a = 0 jumps to seg13:0xcf9 past the hit test and the weapon tail
    // alike (verified claim 10: the ship's object in pool DGROUP:0x9324, not the ship record)
    // [BYTES seg13:0xb69 seg13:0xb6e].
    if (o.on_screen == 0) return;
    c.f.collider_rec = static_cast<std::int16_t>(i);  // [BYTES seg13:0xb75 seg13:0xb7d]
    c.f.collider_pool = static_cast<std::int16_t>(ships);
    const std::uint16_t hit = collide(pool_rec(ships, i));  // [BYTES seg13:0xb8a]
    if (hit != 0xffffu) {                                    // else to seg13:0xc95 [BYTES seg13:0xb93]
        CollideCtx x = collide_ctx(*this, c, *w);
        ObjectRecord& s = obj(*w, ships, i);
        // The response on every hit, before the touch branches (verified claim 5): a touch still
        // bounces [BYTES seg13:0xb97-0xbd1]; the dispatcher call seg8:0x5df2(DGROUP:0x9324, ...)
        // drops its return [BYTES seg13:0xc79-0xc95] (core.md Ship against ship, C025).
        const std::int16_t amount = respond(x, s.mass, add16(s.extent, 2), &s.vy, &s.vx, hit);
        const int hp = hit >> 8, hr = hit & 0xff;
        ObjectRecord& H = obj(*w, hp, hr);
        ShipRecord& S = ship_at(*w, i);
        CaptureCtx cc{x, c.flight, capture_host()};
        // The missile entry's weapon DGROUP:0x66e4 + 0x1c·rec (records.h Pools::missile) and the
        // ship's selected weapon byte +0xb8 + slot [BYTES seg13:0xc12-0xc5b].
        auto weapon_of = [](const World& wr, int rec) -> int { return wr.pools.missile(rec).weapon; };
        const int sel = selected_weapon(S);
        if (H.capturable != 0 && S.shielded == 0) {
            // [BYTES seg13:0xbee-0xc0e]. In a normal wave this site meets only ships (pool >= 14);
            // whether a ship's object byte +0x53 is ever not 0 is [OPEN] (s2-capture.md 1a).
            touch(cc, i, static_cast<std::int16_t>(hit));
        } else if (hp == 6 && x.h.weapon_end(*w, weapon_of(*w, hr)) == 6 && x.h.weapon_end(*w, sel) == 6) {
            // [BYTES seg13:0xc12-0xc77]: dead code in a normal wave (the pair finder hands a
            // pool-6 pair to the pool-6 mover, seg12:0x3ad-0x40b, its live copy). +0x53 = 1 before
            // the call (verified claim 6), and the count byte +0xae + slot (the slot re-read)
            // rises whatever the touch did, an early exit included.
            H.capturable = 1;
            touch(cc, i, static_cast<std::int16_t>(hit));
            const int s2 = ship_at(*w, i).weapon_slot;
            if (s2 >= 0 && s2 < 10) ++ship_at(*w, i).weapon_count[static_cast<std::size_t>(s2)];
        } else {
            dispatch(x, ships, i, hp, hr, amount);  // [BYTES seg13:0xc79-0xc92]
        }
    }
    // The weapon tail seg13:0xc95-0xcf6, hit or not (verified claims 7-9) [BYTES seg13:0xc9e].
    const int wsel = selected_weapon(ship_at(*w, i));
    if (wsel == 0x18 || wsel == 0x1a) seg18_551a(ships, i);  // [BYTES seg13:0xca6-0xcb7]
    if ((wsel == 0x1a || wsel == 0x19) && (c.flight.g.game_frames & 7u) == 0 &&
        (c.flight.keys.test(0x0d, kMaskDown) || c.flight.keys.test(0x5a, kMaskDown)))
        seg18_59ec(ships, i);  // no test that i is the player [BYTES seg13:0xcbf-0xcf1]
}

namespace {

// seg8:0x158a(arg) at seg7:0xb87 with the frame's words (draw.h draw_stars), or the host's
// stars() while the frame has no World or Blitter.
void frame_stars(UpdateCtx& c, int arg) {
    UpdateHost& h = c.host;
    World* w = h.frame_world(c.flight.pools);
    Blitter* out = h.blitter();
    if (!w || !out) {
        h.stars(arg);
        return;
    }
    // The brush tables on first use, when the load did not make them (rock_images.h) [DESIGN].
    create_wave_brushes(*out, wave_graphics(*w));
    const WaveGlobals& g = c.flight.g;
    StarInputs in;
    in.ship_pool = g.ship_pool;
    in.player = g.player;
    in.size = g.size;
    in.autopilot = g.autopilot;
    in.shake = g.shake_vx;
    in.shake_x = c.view.shake_x;  // DGROUP:0x2390
    in.shake_y = c.view.shake_y;  // DGROUP:0x2392
    in.demons_gate = g.demons_gate;
    // DGROUP:0x2394 / 0x2396, the pan's step (view.h pan_view).
    in.auto_vx = c.view.pan_dx;
    in.auto_vy = c.view.pan_dy;
    draw_stars(*w, in, wave_graphics(*w), *out, c.flight.rng, arg,
               [&h](int a) { h.bright_stars(a); });
}

// seg12:0x3778 at seg7:0xbed (draw.h draw_lines), or the host's lines() without a World.
void frame_lines(UpdateCtx& c) {
    World* w = c.host.frame_world(c.flight.pools);
    if (!w) {
        c.host.lines();
        return;
    }
    draw_lines(*w, c.flight.g.ship_pool, kDcWindow, c.host.link_hooks());
}

}  // namespace

// seg7:0x7fe-0x993 [BYTES seg7:0x7fe-0x998]
void wave_pass(UpdateCtx& c, bool max_rate) {
    FrameScope scope(c.host, c);
    WaveGlobals& g = c.flight.g;
    FrameGlobals& f = c.f;
    UpdateHost& h = c.host;
    // seg7:0x7d5-0x7dc: the 'P' latch DGROUP:0x1032 calls seg11:0xaece before the DGROUP:0x58c
    // block and step 1 (shift.h).
    World* const pass_world = h.frame_world(c.flight.pools);
    if (pass_world) shift_pass(*pass_world, c.view, linked_shift_host(*pass_world), &g);
    // A changed command line is drawn at once: the block's third test, dword DGROUP:0x5bc < now, always
    // holds, because nothing writes that word [BYTES seg7:0x7e1-0x7fb DGROUP:0x5bc].
    if (pass_world && pass_world->command_line_changed != 0 && g.autopilot == 0) h.draw_command_line();
    // 1. Turn follow-up and radar. The pass that precedes a due frame stands for the original's
    // counter >= threshold [DESIGN ADR 0001]; with threshold 0 (FrameRateSet > 1000) the test is
    // dword DGROUP:0x5a8 % 3 = 0 [BYTES seg7:0x7fe-0x83d].
    if (g.turned != 0 || !max_rate || g.frames % 3u == 0) {
        g.turned = 0;
        h.fuel_mass();
        h.turn_followup();
        h.radar_refresh();
    }
    h.select_clip();  // seg7:0x84a
    // 2. Pending input (seg7:0x863): the port's GameState::pass routes it before this pass and
    // ends the pass when it does (shell/game_state.cpp) [DESIGN ADR 0001].
    // 3. The fire poll seg11:0x4db0 on the player in play (input.h fire_poll), then the gun
    // seg11:0x4e0a(player) [BYTES seg7:0x871-0x881 seg11:0x4dba-0x4e00].
    ObjectRecord& player = c.flight.ship_obj(g.player);
    if (player.state == 0 &&
        fire_poll(g, c.flight.keys, c.flight.ships[static_cast<std::size_t>(g.player)].lockout.get(),
                  c.flight.play_mode))
        h.fire(g.player);
    // The 10 s defender block [BYTES seg7:0x886-0x8d0]: DGROUP:0x1e6c is the World's defender_launch_due and
    // DGROUP:0x92f0 = DGROUP:0x92ec + 2·2, pool 2's allocated count (`cmp word [0x92f0], 0` at
    // seg7:0x898), not its storage size, which is never 0 once the pool exists (records.h).
    if (f.defender_launches != 0) {
        World* fw = h.frame_world(c.flight.pools);
        std::uint32_t& due = fw ? fw->defender_launch_due : f.defender_launch_due;
        const bool defenders = fw ? fw->pools.allocated(2) != 0 : f.defenders_allocated != 0;
        if (!(g.now < due) && defenders) {
            due = g.now + 10000u;
            h.launch_defenders();
            f.launch_warned = 0;
        }
        if (!(due - 500u > g.now) && f.launch_warned == 0) h.launch_warning();
    }
    // [BYTES seg7:0x8d5-0x922]
    if (player.state == 0) {
        if (!(g.now < f.dg_5a4)) f.dg_5a4 = g.now + 50u;
        if (deadline_passed(f.violence_decay_due, g.now)) {
            f.violence_decay_due = g.now + 10000u;
            h.decay_violence();
        }
    }
    // 4. The shot slots: five sub-steps of every slot j < DGROUP:0x598 + DGROUP:0x594, the
    // bound re-read each time (shots.h run_shots, here through the host's seg8:0x3aec) [BYTES
    // seg7:0x938-0x970]; the original's DGROUP:0x9144 / frame-skip gate is the one pass per frame
    // [DESIGN ADR 0001].
    {
        ShotState& ss = h.shots();
        ss.last_update_result = 0;
        for (int i = 0; i < 5; ++i) {
            for (int j = 0; add16(ss.defender_slots, ss.gun_slots) > j; ++j) ss.last_update_result = h.beam(i, j);
            ++ss.substep;
        }
    }
    // 5. Effects and the particle burst [BYTES seg7:0x972-0x993]. DGROUP:0x9430 is tested once;
    // the loop bound DGROUP:0x9434 is read again on every iteration (`mov ax,[0x9434]` inside the
    // loop at seg7:0x98b), so the entries a finished death entry starts run in the same pass
    // (s1-death.md 1) [BYTES seg7:0x972 seg7:0x98b]. Both words are the World's.
    if (World* w = h.frame_world(c.flight.pools); w && w->effect_count > 0)
        for (int k = 0; k <= w->last_effect && k < kEffectCount; ++k) h.effect(k);
    particle_burst(c);  // seg7:0x375a [BYTES seg7:0x993]
}

// seg7:0x375a [BYTES seg7:0x3769-0x3a33] with seg8:0x83e(n, k) [BYTES seg8:0x84c-0x897].
void particle_burst(UpdateCtx& c) {
    WaveGlobals& g = c.flight.g;
    if (g.burst_count >= 50) return;  // [BYTES seg7:0x3769-0x376e]
    UpdateHost& h = c.host;
    Blitter* out = h.blitter();
    World* w = h.frame_world(c.flight.pools);
    WaveGraphics no_brushes;
    WaveGraphics& wg = w ? wave_graphics(*w) : no_brushes;  // without a World the DC keeps its brush [DESIGN]
    if (out && w) create_wave_brushes(*out, wg);
    const std::int16_t groups = add16(add16(g.detail, g.detail), 3);  // [bp-0xe] [BYTES seg7:0x3772-0x377a]
    const std::int16_t life = shl16(add16(g.detail, 7), 2);          // [bp-0x10] [BYTES seg7:0x377d-0x3786]
    // A group past the table (Detail 4 or more: 2·Detail + 3 groups of 4 in a 40-entry table) reads
    // zero and drops its write [DESIGN ADR 0016 decision 2] [BYTES seg7:0x375a].
    const auto entry = [&g](int n, int k) -> BurstEntry* {
        const int ix = 4 * n + k;  // stride 0x16, group stride 0x58
        if (ix >= 0 && ix < static_cast<int>(g.burst.size())) return &g.burst[static_cast<std::size_t>(ix)];
        static LogOnce once;
        guard_todo(once, "a particle burst group past the 40-entry table", "seg7:0x375a");
        return nullptr;
    };
    const bool ship_ok = g.burst_rec >= 0 && g.burst_rec < kShipCount;
    for (std::int16_t n = 0; n < groups; n = add16(n, 1)) {  // [bp-4] [BYTES seg7:0x37f7-0x37fd]
        // Group n = DGROUP:0x9510 starts at the burst's ship while DGROUP:0x9510 < groups - 1: the
        // object's position plus its rear muzzle entry 16 + frame of design +0x4e (<< 3), the step
        // -4·the heading's (dx, dy), age 0 [BYTES seg7:0x3801-0x38b2].
        if (sub16(groups, 1) > g.burst_count && n == g.burst_count) {
            const bool obj_ok = g.burst_pool >= 0 && g.burst_pool < kPoolCount &&
                                g.burst_rec >= 0 && g.burst_rec < c.flight.pools.records(g.burst_pool);
            if (!obj_ok) {
                static LogOnce once;
                guard_todo(once, "the particle burst of an object outside the pools", "seg7:0x3819");
            }
            for (int k = 0; k < 4; ++k) {
                BurstEntry* e = entry(g.burst_count, k);
                if (!e || !obj_ok) continue;
                const ObjectRecord& o = c.flight.pools.rec(g.burst_pool, g.burst_rec);
                const int hd = o.frame & 15;
                const int dn = ship_ok ? c.flight.ships[static_cast<std::size_t>(g.burst_rec)].design_index : 0;
                e->x = add16(o.x, shl16(h.shots().mx(dn, 16 + hd), 3));  // [BYTES seg7:0x382b-0x3865]
                e->y = add16(o.y, shl16(h.shots().my(dn, 16 + hd), 3));  // [BYTES seg7:0x3869-0x3879]
                e->vx = sub16(0, shl16(heading_dx(hd), 2));                // [BYTES seg7:0x387d-0x388d]
                e->vy = sub16(0, shl16(heading_dy(hd), 2));                // [BYTES seg7:0x3891-0x38a1]
                e->age = 0;                                                 // [BYTES seg7:0x38a5]
            }
        }
        // [BYTES seg7:0x38b6-0x38c9]
        if (!(add16(add16(life, groups), 1) > g.burst_count) || n > g.burst_count) continue;
        for (int k = 0; k < 4; ++k) {  // [bp-6]
            BurstEntry* e = entry(n, k);
            if (!e) continue;
            if (e->age < life && e->age > 0) {  // [BYTES seg7:0x38e2-0x38ed]
                // seg8:0x83e(n, k): the screen point by seg8:0x29ea; the old one becomes the point
                // to erase [BYTES seg8:0x858-0x897].
                const ScreenPoint sp = world_to_screen(c.view, e->x, e->y, g.wave_kind, c.flight.race.phase, g.inner_demon);
                e->sx = sp.x;
                e->sy = sp.y;
                e->ex = e->lx;
                e->ey = e->ly;
                e->lx = e->sx;
                e->ly = e->sy;
                // Brush DGROUP:0x3b4c[age sar 2 + 10·sbyte +0xe3]; indices 20 ... read the heat
                // brushes that follow (DGROUP:0x3b74 + 2n); a 0 word selects nothing and the DC
                // keeps its brush, as SelectObject(hdc, 0) does. The brush stays selected
                // [BYTES seg7:0x38fa-0x3919].
                const std::int8_t row = ship_ok ? static_cast<std::int8_t>(c.flight.ships[static_cast<std::size_t>(g.burst_rec)].shot_row) : std::int8_t{0};
                const int bi = sar16(e->age, 2) + 10 * row;
                BrushId b = kBrushNone;
                if (bi >= 0 && bi < static_cast<int>(wg.star.size()))
                    b = wg.star[static_cast<std::size_t>(bi)];
                else if (bi >= 20 && bi - 20 < static_cast<int>(wg.heat.size()))
                    b = wg.heat[static_cast<std::size_t>(bi - 20)];
                if (out) {
                    if (b != kBrushNone) out->select_brush(kDcWindow, b);
                    out->pat_blt(kDcWindow, e->sx, e->sy, 2, 2, kPatCopy);    // [BYTES seg7:0x391e-0x3933]
                    out->pat_blt(kDcWindow, e->ex, e->ey, 2, 2, kBlackness);  // [BYTES seg7:0x3938-0x394c]
                }
            }
            e->x = add16(e->x, e->vx);  // [BYTES seg7:0x3951-0x3969]
            e->y = add16(e->y, e->vy);
            e->age = add16(e->age, 1);  // [BYTES seg7:0x396d]
            if (e->age >= sub16(life, 1) && out)  // [BYTES seg7:0x3971-0x398f]
                out->pat_blt(kDcWindow, e->sx, e->sy, 2, 2, kBlackness);
        }
        // The group's four steps turn: by the full and half step while particle 0's age >= life / 3,
        // else by the quarter and eighth [BYTES seg7:0x399f-0x3a20 seg7:0x3790-0x37f0].
        BurstEntry* e0 = entry(n, 0);
        BurstEntry* e1 = entry(n, 1);
        BurstEntry* e2 = entry(n, 2);
        BurstEntry* e3 = entry(n, 3);
        if (!e0 || !e1 || !e2 || !e3) continue;
        const bool late = e0->age >= idiv16(life, 3);
        const int a = late ? 0 : 2, b = late ? 1 : 3;  // the shifts of particles 0 / 3 and 1 / 2
        std::int16_t t = e0->vx;
        e0->vx = sub16(e0->vx, sar16(e0->vy, a));
        e0->vy = add16(e0->vy, sar16(t, a));
        t = e1->vx;
        e1->vx = sub16(e1->vx, sar16(e1->vy, b));
        e1->vy = add16(e1->vy, sar16(t, b));
        t = e2->vx;
        e2->vx = add16(e2->vx, sar16(e2->vy, b));
        e2->vy = sub16(e2->vy, sar16(t, b));
        t = e3->vx;
        e3->vx = add16(e3->vx, sar16(e3->vy, a));
        e3->vy = sub16(e3->vy, sar16(t, a));
    }
    g.burst_count = add16(g.burst_count, 1);  // [BYTES seg7:0x3a23-0x3a29]
    if (add16(life, groups) == g.burst_count) g.burst_pool = -1;  // [BYTES seg7:0x3a2d-0x3a33]
}

namespace {

// 6. The OverThruster re-arm, every eighth frame [BYTES seg7:0xafd-0xb2b].
void rearm_overthrusters(UpdateCtx& c, const WaveGlobals& g, FrameGlobals& f) {
    f.overthrust_rearm_count = add16(f.overthrust_rearm_count, 1);
    if (f.overthrust_rearm_count >= 8) {
        f.overthrust_rearm_count = 0;
        for (int i = 0; i <= g.last_ship && i < kShipCount; ++i) {
            ShipRecord& s = c.flight.ships[static_cast<std::size_t>(i)];
            if (s.overthrust_cool != 0) --s.overthrust_cool;
        }
    }
}

// 8. The view, centred on the player [BYTES seg7:0xb8c].
void recentre_on_player(UpdateCtx& c, WaveGlobals& g, UpdateHost& h) {
    ObjectRecord& p = c.flight.ship_obj(g.player);
    ViewInputs vi;
    vi.player_x = p.x;
    vi.player_y = p.y;
    vi.autopilot = g.autopilot;
    vi.shake = g.shake_vx;
    vi.wave_kind = g.wave_kind;
    vi.race_phase = c.flight.race.phase;
    // The pan's words (shift.h, view.h pan_view).
    vi.world = h.frame_world(c.flight.pools);
    vi.shift = vi.world ? &linked_shift_host(*vi.world) : nullptr;
    vi.frame = &g;
    vi.now = g.now;
    recentre(c.view, vi);
}

// 9. Information displays [BYTES seg7:0xc1c-0xc5b]
void show_direction_marks(const WaveGlobals& g, FrameGlobals& f, UpdateHost& h) {
    if (deadline_passed(f.info_due, g.now)) {
        f.info_due = g.now + 280u;
        if (f.info_mode == 2)
            h.direction_mark(0);
        else if (f.info_mode == 3)
            h.direction_mark(1);
        if (f.watch_window != 0) h.direction_mark(2);
    }
}

// 10. The movers in their order [BYTES seg7:0xcd3-0xd2e]
void run_movers(UpdateCtx& c, const FrameGlobals& f, UpdateHost& h) {
    move_ships(c.flight);  // seg13:0x0
    move_rocks(c);         // seg7:0x3bae
    if (World* w = h.frame_world(c.flight.pools))  // seg12:0x532c, the pool-9 mover (viruses.h)
        move_viruses(c, *w);
    else
        h.mover(Mover::kViruses);
    if (World* w = h.frame_world(c.flight.pools))  // seg12:0x633e
        move_hazard_pool(c, *w);  // hazard_blocks.h
    else
        h.mover(Mover::kHazards);
    if (World* w = h.frame_world(c.flight.pools))  // seg8:0x8256, the pool-2 mover (defender_mover.h)
        move_defenders(c, *w);
    else
        h.mover(Mover::kDefenders);
    if (World* w = h.frame_world(c.flight.pools))  // seg7:0x309c
        move_icons(c, *w);
    else
        h.mover(Mover::kIcons);
    if (World* w = h.frame_world(c.flight.pools))  // seg7:0x32d0, pool 1 (fragments.h)
        move_fragments(c, *w);
    else
        h.mover(Mover::kFragments);
    if (World* w = h.frame_world(c.flight.pools))  // seg7:0x40c4, the pool-5 mover (fuel_balls.h)
        move_pool5(c, *w);
    else
        h.mover(Mover::kBalls);
    if (World* w = h.frame_world(c.flight.pools))  // seg12:0x0, the pool-6 mover (missile.h)
        move_missiles(*w, c);
    else
        h.mover(Mover::kMissiles);
    h.mover(Mover::k6_73f6);
    h.mover(Mover::k6_7c14);
    if (World* w = h.frame_world(c.flight.pools); w && w->smoke_count > 0) h.mover(Mover::kSmoke);
    if (World* w = h.frame_world(c.flight.pools))  // seg12:0x3148, the pool-10 mover (tether.h)
        move_hooks(c, *w);
    else
        h.mover(Mover::kHooks);
    // seg12:0x6b1e (pool 11), seg12:0xae4 (pool 4) while DGROUP:0x9600 != 0, then seg12:0x3e98(0)
    // [BYTES seg7:0xd1b seg7:0xd20 seg7:0xd27 seg7:0xd2e] (s3-fuel-verify.md claim 58).
    // DGROUP:0x9600 has one writer, seg9:0x6833 (= 1), and nothing clears it: once a placement
    // has run, the pool-4 mover runs on every later frame of the session (verified claim 57).
    if (World* w = h.frame_world(c.flight.pools)) {
        move_pods(c, *w);
        if (f.tank_mover_on != 0) move_tanks(c, *w);
    } else {
        h.mover(Mover::kPods);
        if (f.tank_mover_on != 0) h.mover(Mover::kTanks);
    }
    if (World* w = h.frame_world(c.flight.pools)) wall_pass(c, *w);  // it brings a race's tanks back too (race_walls.h)
}

}  // namespace

// seg7:0x9ce-0x118d [BYTES seg7:0x9d6-0x118d]
void wave_frame(UpdateCtx& c) {
    FrameScope scope(c.host, c);
    WaveGlobals& g = c.flight.g;
    FrameGlobals& f = c.f;
    UpdateHost& h = c.host;
    f.frame_cycle = add16(f.frame_cycle, 1);  // [BYTES seg7:0x9dc-0x9e7]
    if (f.frame_cycle > 54) f.frame_cycle = 0;
    // seg7:0x9ed-0xaf7, the adaptive threshold: not ported [DESIGN ADR 0001 decision 7].
    rearm_overthrusters(c, g, f);
    ++g.frames;       // DGROUP:0x5a8 [BYTES seg7:0xb2d]
    ++g.game_frames;  // DGROUP:0x1e68 [BYTES seg7:0xb32]
    // 7. Joystick [BYTES seg7:0xb37-0xb5f]
    if (g.joystick != 0) {
        if (deadline_passed(f.joy_due, g.now)) {
            f.joy_due = g.now + 50u;
            // seg11:0x72b2: the read runs only while the player's byte +0xe2 is 0, and a result
            // of 0xa7 clears `JoyStick` (world.md "Joystick") [BYTES
            // seg11:0x72c2 seg11:0x72c9 seg11:0x72ce seg11:0x72d3].
            if (c.flight.ships[static_cast<std::size_t>(g.player)].tumbling == 0 && h.joy_read() == 0xa7)
                g.joystick = 0;
        }
        joystick_poll(g, c.joy, c.joy_buttons, c.flight.ship_obj(g.player).frame, c.flight.play_mode,
                      [&h](std::uint32_t msg, std::uint16_t key) { h.post_key(msg, key); });
    }
    if (g.inner_demon != 0) {  // [BYTES seg7:0xb64-0xb70]
        h.inner_demon_frame();
        return;
    }
    if (f.size_reread != 0) {  // [BYTES seg7:0xb73-0xb7f]
        h.size_reread();
        f.size_reread = 0;
    }
    frame_stars(c, 0);  // seg7:0xb87 seg8:0x158a(0)
    recentre_on_player(c, g, h);
    if (f.entry_pending != 0) ship_entry(c);  // [BYTES seg7:0xb91-0xb99]
    f.visible_count = 0;
    h.visibility();  // seg7:0xba2
    // The speed display's end [BYTES seg7:0xba7-0xbea]
    if (f.speed_shown != 0 && f.speed_shown < g.now) {
        f.speed_shown = 0;
        if (f.repeat_request != 0)
            h.repeat_request_message();
        else
            h.show_target_display();
    }
    frame_lines(c);  // seg7:0xbed seg12:0x3778
    // The icon dissolves [BYTES seg7:0xbf2-0xc1a] [OPEN Draw order]
    for (int i = 0; i < c.flight.pools.in_use(kPoolIcons) && i < c.flight.pools.records(kPoolIcons);
         ++i)
        if (c.flight.pools.rec(kPoolIcons, i).race_status != 0) h.dissolve(i);
    show_direction_marks(g, f, h);
    // [BYTES seg7:0xc61-0xc8f]: pool 7, record 0
    if (c.flight.pools.records(kPool7) > 0 && c.flight.pools.rec(kPool7, 0).state == 0) {
        h.ambulance_move();
    } else if (f.reentry_due != 0 && deadline_passed(f.reentry_due, g.now)) {
        if (h.ambulance_reentry_clear()) h.ambulance_reentry();
    }
    f.frame_toggle = f.frame_toggle == 0 ? 1 : 0;  // [BYTES seg7:0xc94-0xc9d]
    // DGROUP:0x1016 is the bolt's word (lightning.h BoltState::pending) [BYTES seg7:0xca0-0xca9].
    // Without a frame World it reads 0 [DESIGN].
    if (World* w = h.frame_world(c.flight.pools); w && bolt_state(*w).pending != 0) h.bolt_frame(1);
    h.sound_frame();  // seg7:0xcaf
    if (World* w = h.frame_world(c.flight.pools); w && g.wave_kind == kRaceWave) draw_finish_line(c, *w);  // [BYTES seg7:0xcb4-0xcbb]
    if (g.dg_913a != 0 || g.dg_913c != 0) h.seg18_d94();
    run_movers(c, f, h);
    // [BYTES seg7:0xd34-0xd78]
    if (deadline_passed(f.music_due, g.now) && f.duel == 0 && f.race == 0 && g.demons_gate == 0 &&
        g.inner_demon == 0)
        h.music_due();
    if (g.game_frames % 300u == 0) h.warrant_check();
    // The player's sprite or the 1500 ms tick [BYTES seg7:0xd7d-0x117d]: with DGROUP:0x58a,
    // DGROUP:0x588 or ship byte +0xeb set and DGROUP:0x951a = 0, the sprite unless DGROUP:0x238c
    // != 0 skips both [BYTES seg7:0xd98-0xdac]; otherwise, DGROUP:0x951a != 0 included
    // (seg7:0xd9d jumps to seg7:0xdaf), the tick path seg7:0xdaf-0x117d (player_tick.h): the
    // tick once ship dword +0x156 has passed, whose seg13:0x6716 redraws the player every
    // 1500 ms and so shows a cloaked ship's ghost at rest.
    const ShipRecord& ps = c.flight.ships[static_cast<std::size_t>(g.player)];
    if ((f.player_redraw != 0 || f.dg_588 != 0 || ps.no_turn != 0) && g.autopilot == 0) {
        if (g.shake_vx == 0) h.player_sprite();  // seg7:0xda9
    } else {
        player_tick(c);  // seg7:0xdaf-0x117d
    }
    if (f.entry_effects_running > 0) h.entry_step();  // [BYTES seg7:0x1182-0x118d]
    h.move_debris();
}

// seg7:0x1d0c [BYTES seg7:0x1d1b-0x1f2c], docs/re/world.md "Ship entry (seg7:0x1d0c)". The entry
// moves the player from the set-up's gate centre to the post [BYTES seg7:0x1dd0 seg9:0x6320];
// the start heading stays [OPEN Start heading].
void ship_entry(UpdateCtx& c) {
    WaveGlobals& g = c.flight.g;
    FrameGlobals& f = c.f;
    Pools& pools = c.flight.pools;
    if (c.flight.ship_obj(g.player).state == kStateOffWorld) c.host.player_sprite();  // [BYTES seg7:0x1d24]
    for (int i = 0; i <= g.last_ship && i < kShipCount; ++i) {
        ShipRecord& si = c.flight.ships[static_cast<std::size_t>(i)];
        if (!(si.entry_time.get() < g.now)) continue;  // [BYTES seg7:0x1efe-0x1f16]
        const std::int16_t kind = c.flight.host.design_kind(si.design_index);  // DGROUP:0x970a
        // When ship i waits off-world, only the first later waiting ship gets now + 5000: the
        // store falls through out of the j loop [BYTES seg7:0x1d4c seg7:0x1d57
        // seg7:0x1d70 seg7:0x1d78].
        for (int j = i + 1; j <= g.last_ship && j < kShipCount; ++j) {
            if (c.flight.ship_obj(i).state == kStateOffWorld && c.flight.ship_obj(j).state == kStateOffWorld) {
                c.flight.ships[static_cast<std::size_t>(j)].entry_time.set(g.now + 5000u);
                break;
            }
        }
        ObjectRecord& o = c.flight.ship_obj(i);
        if (o.state != kStateOffWorld) continue;                          // [BYTES seg7:0x1d80]
        if (kind == 7 && ship_sb(si, pw::kClass) == 1) continue;  // byte +0x5e [BYTES seg7:0x1d89-0x1d99]
        std::int16_t gate = g.gates != 0 ? imod16(static_cast<std::int16_t>(c.flight.rng.rand()), g.gates) : 0;
        if (i == g.player) gate = 0;  // [BYTES seg7:0x1daa-0x1db2]
        const int post = gate * 2;     // 0xe0 bytes: records 2g and 2g + 1 of pool 8
        if (pools.records(kPoolGatePosts) <= post + 1) return;  // [DESIGN] storage bound
        const ObjectRecord& p0 = pools.rec(kPoolGatePosts, post);
        const ObjectRecord& p1 = pools.rec(kPoolGatePosts, post + 1);
        o.x = p0.x;  // dword +0x04 [BYTES seg7:0x1dc0-0x1dd4]
        o.y = p0.y;
        const std::int16_t e0 = pools.rec(kPoolGatePosts, 0).extent;  // record 0's +0x20
        const std::int16_t hs = idiv16(o.extent, 2);
        const std::int16_t off =
            add16(sub16(idiv16(sub16(p1.x, p0.x), 2), hs), idiv16(e0, 2));  // [BYTES seg7:0x1dea-0x1e27]
        o.x = add16(o.x, off);
        o.state = 0;  // [BYTES seg7:0x1e35]
        if (i == g.player) c.host.set_design_captures(si.design_index, 1);  // DGROUP:0x9714 + 0xad n
        {
            ObjectRecord& p = c.flight.ship_obj(g.player);  // seg8:0x0 [BYTES seg7:0x1e54]
            ViewInputs vi;
            vi.player_x = p.x;
            vi.player_y = p.y;
            vi.autopilot = g.autopilot;
            vi.shake = g.shake_vx;
            vi.wave_kind = g.wave_kind;
            vi.race_phase = c.flight.race.phase;
            vi.world = c.host.frame_world(pools);  // the pan's words
            vi.shift = vi.world ? &linked_shift_host(*vi.world) : nullptr;
            vi.frame = &g;
            vi.now = g.now;
            recentre(c.view, vi);
        }
        c.flight.host.sound(0x27, 0x0e, i, 1);  // seg10:0x754a(0x27, 14, i, 1)
        c.host.ship_entered(i);                 // seg12:0x2556(14, i), seg7:0x13b2(2, 14, i)
        f.entry_pending = 0;                    // [BYTES seg7:0x1e85-0x1eb9]
        for (int j = 0; j <= g.last_ship && j < kShipCount; ++j)
            if (c.flight.ship_obj(j).state == kStateOffWorld && c.flight.ships[static_cast<std::size_t>(j)].alive != 0)
                f.entry_pending = 1;
        if (f.entry_pending == 0 && g.wave_kind == kDuelWave) {  // [BYTES seg7:0x1ebb-0x1ec9]
            // DGROUP:0x668a is gate 0's speed word World::gate[0].speed, its one copy.
            if (World* w = c.host.frame_world(pools)) w->gate[0].speed = 1;
        }
        if ((f.race != 0 || f.duel != 0) && i != g.player) c.host.competitor_entered();  // [BYTES seg7:0x1ecf-0x1eee]
        return;
    }
}

// seg7:0x3bae [BYTES seg7:0x3bbd-0x40ba]
void move_rocks(UpdateCtx& c) {
    FrameScope scope(c.host, c);
    WaveGlobals& g = c.flight.g;
    FrameGlobals& f = c.f;
    Pools& pools = c.flight.pools;
    UpdateHost& h = c.host;
    const int pool = g.rock_pool;  // DGROUP:0x934a
    for (int i = 0; i < pools.in_use(pool) && i < pools.records(pool); ++i) {
        ObjectRecord& o = pools.rec(pool, i);
        if (o.state != 0) continue;
        const std::int16_t pr = pool_rec(pool, i);
        auto heat = [&o]() { return static_cast<std::int8_t>(o.flame); };
        if (o.on_screen != 0) {
            int slot = 0;
            int masked = 0;
            std::uint16_t old_brush = 0;
            if (heat() > 0) {  // [BYTES seg7:0x40a0-0x3c43]
                slot = g.inner_demon == 0 ? 6 : 0x24;
                old_brush = h.select_rock_brush(heat());
                masked = 1;
                if (o.cool_at.get() < g.now) {
                    o.flame = static_cast<std::uint8_t>(o.flame - 1);
                    o.cool_at.set(g.now + 3000u);
                }
            } else {  // [BYTES seg7:0x3c45-0x3ca1]
                if (heat() < 0) {
                    if (imod16(static_cast<std::int16_t>(c.flight.rng.rand()), 7) == 2)
                        h.puff(pool, i, 0);  // seg7:0x5b68(rocks, i, 0)
                    o.flame = static_cast<std::uint8_t>(o.flame + 1);
                }
                slot = g.inner_demon != 0 ? 0x23 : 7;
                masked = 0;
            }
            if (g.inner_demon == 0) {  // small cells take the next slot [BYTES seg7:0x3ca6-0x3ccd]
                if (o.size < sprite_side(30, g.size)) slot += 2;
            } else if ((g.size == 0 && o.size < 12) || (g.size == 1 && o.size < 30)) {
                slot += 2;  // [BYTES seg7:0x3cd1-0x3d12]
            }
            limit_speed(pools, 0x28, pr);   // seg8:0x1d54(0x28, ...)
            integrate(c.flight, 1, pr);     // seg8:0x1b54(1, ...)
            o.frame = idiv16(o.angle, 100);  // [BYTES seg7:0x3d40-0x3d87]
            o.src_x = add16(mul16(add16(o.size, o.gap), idiv16(o.angle, 100)), o.gap);
            h.draw_sprite(pr, 1, slot, masked);  // seg8:0xb76(pr, 1, DGROUP:0x39e8[slot], masked)
            if (heat() > 0) h.restore_brush(old_brush);
            // The spin [BYTES seg7:0x3dc5-0x3e5a]
            std::int16_t d = add16(abs16(o.vx), abs16(o.vy));
            if (o.vx < 0) d = sub16(0, d);
            o.angle = add16(o.angle, d);
            if (o.angle > 1799) o.angle = 0;
            if (o.angle < 0) o.angle = 1799;
        } else if (imod16(f.frame_cycle, 3) == 0) {  // off screen [BYTES seg7:0x3e63-0x3ef7]
            limit_speed(pools, 0x28, pr);
            integrate(c.flight, 3, pr);
            if (heat() > 0) {
                if (o.cool_at.get() < g.now) {
                    o.flame = static_cast<std::uint8_t>(o.flame - 1);
                    o.cool_at.set(g.now + 3000u);
                }
            } else if (heat() < 0) {
                o.flame = static_cast<std::uint8_t>(o.flame + 1);
            }
        }
        // Collisions [BYTES seg7:0x3efb-0x4068]
        if (o.on_screen == 0 || o.collided != 0) continue;
        f.collider_rec = static_cast<std::int16_t>(i);
        f.collider_pool = static_cast<std::int16_t>(pool);
        const std::uint16_t hit = h.collide(pr);
        if (hit == 0xffffu) continue;
        const int hp = hit >> 8, hr = hit & 0xff;
        if (hp == g.pool5 && hp < kPoolCount && hr < pools.records(hp)) {
            if (pools.rec(hp, hr).mass == 0x78) {  // [BYTES seg7:0x3f65-0x3fa9]
                std::int16_t b = add16(heat(), 1);
                if (b > 9) b = 9;
                o.flame = static_cast<std::uint8_t>(b);
                o.cool_at.set(g.now + 5000u);
            } else if (pools.rec(hp, hr).mass == 0xc8 && heat() > 0) {  // [BYTES seg7:0x3fab-0x3ffa]
                o.flame = static_cast<std::uint8_t>(-static_cast<int>(static_cast<std::uint8_t>(5 * o.flame)));
                h.puff(pool, i, 0);
            }
        }
        f.rock_heat = heat();  // [BYTES seg7:0x3ffd-0x4068]
        h.rock_hit(i, hit);
        f.rock_heat = 0;
    }
}

// ---- seg12:0x1776, seg12:0x1f7a (work/analysis/m3/s4-draw.md 1); seg12:0x633e is
// hazard_blocks.h move_hazard_pool

namespace {

// The working state of move_gate: one gate's records and the widths of its beam.
struct GateFrame {
    GateRecord& gate;
    ObjectRecord& r0;
    ObjectRecord& r1;
    Blitter* out = nullptr;
    WaveGraphics& wg;
    std::int16_t s = 0;        // DGROUP:0x9150
    int size = 0;              // DGROUP:0x9156
    std::int16_t draw_w = 0;   // [bp-0xc], the PATCOPY width
    std::int16_t erase_w = 0;  // [bp-0xe], the erase width (gap + 16)
};

// a. The gap, and the moving gate's step for one post; a gate at the end of its way turns round.
void move_post(const World& w, GateFrame& gf, bool second) {
    GateRecord& gate = gf.gate;
    ObjectRecord& r0 = gf.r0;
    ObjectRecord& r1 = gf.r1;
    std::int16_t& v = gate.speed;  // DGROUP:0x668a + 0x1c·p, the speed
    if (v == 0) {
        if (second) gf.draw_w = gf.erase_w = sub16(sub16(r1.x, r1.extent), r0.x);
    } else {
        if (second) gf.erase_w = add16(sub16(sub16(r1.x, r1.extent), r0.x), 16);
        const std::int16_t step = mul16(v, 8);
        if (!second) {
            r0.x = add16(r0.x, step);
            r0.vx = shl16(v, 3);
            gf.draw_w = sub16(sub16(r1.x, r0.x), r0.extent);
            gate.beam.l = add16(gate.beam.l, step);
        } else {
            r1.x = add16(r1.x, sub16(0, step));
            r1.vx = mul16(v, -8);
            gf.draw_w = sub16(sub16(r1.x, r1.extent), r0.x);
            gate.beam.r = add16(gate.beam.r, sub16(0, step));
        }
        if (gate.width < gf.draw_w || gf.draw_w < gate.min_width) v = w.kind == kDuelWave ? std::int16_t{0} : sub16(0, v);
    }
}

// b. The post, record r of gate p: its heat and its sprite [BYTES seg12:0x18a3-0x19e7].
void draw_post(UpdateCtx& c, const World& w, const WaveGlobals& g, UpdateHost& h, ObjectRecord& o, int p, int r) {
    int slot = kSlotGate;
    int masked = 0;
    std::uint16_t old = 0;
    const std::int8_t heat = static_cast<std::int8_t>(o.flame);  // byte +0x2f
    if (heat < 3) {
        if (heat < 0) {  // [BYTES seg12:0x195b seg12:0x1969 seg12:0x1972 seg12:0x1982]
            if (imod16(static_cast<std::int16_t>(c.flight.rng.rand()), 7) == 2)
                c.flight.host.puff(kPoolGatePosts, r, 0);  // seg7:0x5b68(8, r, 0)
            o.flame = static_cast<std::uint8_t>(o.flame + 1);
        }
    } else {
        slot = kSlotGateMask;  // [BYTES seg12:0x18ad-0x1940]
        masked = 1;
        int b = heat < 5 ? heat + w.beam_index - 1 : heat - w.beam_index;
        if (b < 1) b = 1;
        old = h.select_rock_brush(b);  // DGROUP:0x3b74[b]
        if (o.cool_at.get() < g.now) {
            o.flame = static_cast<std::uint8_t>(o.flame - 1);
            o.cool_at.set(g.now + 3000u);
        }
    }
    // +0x10 = (size + gap)·((r - 2p) % 2) + gap: cell 0 for 2p, cell 1 for 2p + 1
    // [BYTES seg12:0x19a1 seg12:0x19ad seg12:0x19b5 seg12:0x19bb].
    o.src_x = add16(mul16(add16(o.size, o.gap), static_cast<std::int16_t>((r - 2 * p) % 2)), o.gap);
    // seg8:0xb76((char)r | 0x800, 1, DGROUP:0x39e8[slot], masked) [BYTES seg12:0x19d5].
    h.draw_sprite(pool_rec(kPoolGatePosts, r), 1, slot, masked);
    if (old != 0) h.restore_brush(old);
}

// c. The beam between the posts, drawn anew at the gap's width.
void draw_beam(const UpdateCtx& c, const World& w, const WaveGlobals& g, GateFrame& gf) {
    GateRecord& gate = gf.gate;
    ObjectRecord& r0 = gf.r0;
    Blitter* out = gf.out;
    WaveGraphics& wg = gf.wg;
    const std::int16_t s = gf.s;
    const int size = gf.size;
    const std::size_t bi = static_cast<std::size_t>(w.beam_index);
    const BrushId old =
        out && bi < wg.beam.size() ? out->select_brush(kDcWindow, wg.beam[bi]) : kBrushNone;
    gate.old_beam_x = gate.beam_x;
    gate.old_beam_y = gate.beam_y;
    std::int16_t px = r0.scr_x, py = r0.scr_y;
    if (r0.on_screen == 0) {  // seg8:0x29ea(r0.x, r0.y) [BYTES seg12:0x1a54]
        const ScreenPoint sp = world_to_screen(c.view, r0.x, r0.y, g.wave_kind, c.flight.race.phase, g.inner_demon);
        px = sp.x, py = sp.y;
    }
    gate.beam_x = add16(px, r0.size);
    gate.beam_y = add16(sprite_side(15, size), py);
    if (out) {
        if (gate.beam_x != gate.old_beam_x || gate.beam_y != gate.old_beam_y)
            out->pat_blt(kDcWindow, gate.old_beam_x, gate.old_beam_y,
                         add16(sprite_side(1, size), sar16(gf.erase_w, s & 15)),
                         sprite_side(2, size), kBlackness);
        out->pat_blt(kDcWindow, gate.beam_x, gate.beam_y, sar16(gf.draw_w, s & 15),
                     sprite_side(2, size), kPatCopy);
        if (old != kBrushNone) out->select_brush(kDcWindow, old);
    }
}

// d. The OUT sign, painted into the gate's cells.
void flash_out_sign(const WaveGlobals& g, World& w, GateFrame& gf) {
    ObjectRecord& r1 = gf.r1;
    Blitter* out = gf.out;
    WaveGraphics& wg = gf.wg;
    const int size = gf.size;
    // The OUT sign flashes once the icons are gone (DGROUP:0x91fc = 0) [BYTES seg12:0x1b3b
    // seg12:0x1b5d seg12:0x1b63 seg12:0x1b73 seg12:0x1c0e seg12:0x1c64]. The second
    // frame lands one column right of seg10:0x3ea2's (2 gap + size + 7 against 2 (gap +
    // 3) + size), as the bytes say.
    if (w.icons_b == 0 && w.out_due < g.now) {
        w.out_due = g.now + 400u;
        w.out_frame = w.out_frame == 0 ? 1 : 0;
        if (out && wg.gate_dc != kDcNone && wg.out_sign != kDcNone) {
            const std::int16_t fw = sprite_side(kOutSignW, size), fh = sprite_side(kOutSignH, size);
            const std::int16_t sy = add16(sprite_side(10, size), r1.gap);
            out->bit_blt(wg.gate_dc, add16(sprite_side(2, size), r1.gap), sy, fw, fh,
                         wg.out_sign, mul16(fw, w.out_frame), 0, kSrcCopy);
            out->bit_blt(wg.gate_dc, add16(add16(mul16(r1.gap, 2), r1.size), sprite_side(7, size)),
                         sy, fw, fh, wg.out_sign, mul16(fw, w.out_frame), 0, kSrcCopy);
        }
    }
}

// e. Collisions: post r against the other pools; a ball of pool 5 heats or cools it.
void collide_post(const WaveGlobals& g, FrameGlobals& f, UpdateHost& h, Pools& pools, ObjectRecord& o, int r) {
    f.collider_pool = kPoolGatePosts;
    f.collider_rec = static_cast<std::int16_t>(r);
    const std::uint16_t hit = h.collide(pool_rec(kPoolGatePosts, r));
    if (hit != 0xffffu) {
        const int hp = hit >> 8, hr = hit & 0xff;
        if (hp == g.pool5 && hp < kPoolCount && hr < pools.records(hp)) {
            const std::int8_t heat = static_cast<std::int8_t>(o.flame);
            if (pools.rec(hp, hr).mass == 0x78) {  // [BYTES seg12:0x1d06 seg12:0x1d17]
                o.flame = static_cast<std::uint8_t>(heat + 1 > 9 ? 9 : heat + 1);
                o.cool_at.set(g.now + 5000u);
            } else if (pools.rec(hp, hr).mass == 200 && heat > 0) {  // [BYTES seg12:0x1d2a seg12:0x1d56]
                o.flame = static_cast<std::uint8_t>(heat * -5);
            }
        }
        h.post_hit(r, hit);  // seg8:0x546c, seg8:0x5df2 [BYTES seg12:0x1da9 seg12:0x1dbe] (M4)
    }
}

// f. The passage: whoever goes through gate p leaves the wave.
void pass_gate(UpdateCtx& c, World& w, const WaveGlobals& g, UpdateHost& h, Pools& pools, int p, Blitter* out) {
    const std::uint16_t t = gate_test(c, w, p);  // [BYTES seg12:0x1dca]
    const int tp = t >> 8, tr = t & 0xff;
    if (t == 0xffffu || tp >= kPoolCount || tr >= pools.records(tp)) return;
    // Ship byte +0xe8 (DGROUP:0x7178) [BYTES seg12:0x1dda seg12:0x1dff].
    const std::int8_t cloaked = tp == g.ship_pool && tr < kShipCount
                                    ? static_cast<std::int8_t>(c.flight.ships[static_cast<std::size_t>(tr)].cloaked)
                                    : std::int8_t{0};
    ObjectRecord& to = pools.rec(tp, tr);
    if (to.vanish_state != 0 && cloaked == 0) return;
    h.gate_passed(tp, tr);  // seg12:0x2288 [OPEN]
    if (tp == g.ship_pool && tr == g.player) {
        w.wave_end_due = g.now + 1000u;  // [BYTES seg12:0x1e11 seg12:0x1e28]
    } else {
        // [BYTES seg12:0x1e81 seg12:0x1eb2 seg12:0x1ebd]
        if (out) out->pat_blt(kDcWindow, to.scr_x, to.scr_y, to.size, to.size, kBlackness);
        c.flight.host.sound(0x27, tp, tr, 1);
    }
}

}  // namespace

void move_gate(UpdateCtx& c, World& w, int p) {
    FrameScope scope(c.host, c);
    WaveGlobals& g = c.flight.g;
    FrameGlobals& f = c.f;
    UpdateHost& h = c.host;
    Pools& pools = w.pools;
    const int r0i = 2 * p, r1i = 2 * p + 1;
    if (p < 0 || p >= kMaxGates || pools.records(kPoolGatePosts) <= r1i) return;  // [DESIGN] bounds
    GateRecord& gate = w.gate[static_cast<std::size_t>(p)];
    ObjectRecord& r0 = pools.rec(kPoolGatePosts, r0i);
    ObjectRecord& r1 = pools.rec(kPoolGatePosts, r1i);
    const std::int16_t s = w.shift;  // DGROUP:0x9150
    const int size = g.size;          // DGROUP:0x9156
    Blitter* out = h.blitter();
    WaveGraphics& wg = wave_graphics(w);
    if (out) create_wave_brushes(*out, wg);  // on first use (rock_images.h) [DESIGN]
    r0.collided = 0;  // [BYTES seg12:0x178f-0x17a9]
    r1.collided = 0;
    // The beam brush index, gate 0 only [BYTES seg12:0x17ab-0x17cd].
    if (w.beam_index != 0 && p == 0) {
        w.beam_index = add16(w.beam_index, w.beam_step);
        if (w.beam_index > 4 || w.beam_index < 2) w.beam_step = sub16(0, w.beam_step);
    }
    GateFrame gf{gate, r0, r1, out, wg, s, size};
    for (int r = r0i; r <= r1i; ++r) {
        ObjectRecord& o = pools.rec(kPoolGatePosts, r);
        const bool second = r == r1i;
        // a. The gap and the moving gate [BYTES seg12:0x1862-0x1888 seg12:0x1ed6-0x1f6a
        // seg12:0x17dc-0x1860].
        move_post(w, gf, second);
        if (o.on_screen != 0) draw_post(c, w, g, h, o, p, r);
        // c. The beam and d. the OUT sign, on r1 [BYTES seg12:0x19fa-0x1c9d].
        if (second && (r0.on_screen != 0 || r1.on_screen != 0)) {
            draw_beam(c, w, g, gf);
            flash_out_sign(g, w, gf);
        }
        // e. Collisions and f. the passage [BYTES seg12:0x1ca2-0x1ebd].
        if (o.on_screen == 0 || o.collided != 0) continue;
        collide_post(g, f, h, pools, o, r);
        pass_gate(c, w, g, h, pools, p, out);
    }
}

std::uint16_t gate_test(UpdateCtx& c, World& w, int p) {
    WaveGlobals& g = c.flight.g;
    Pools& pools = w.pools;
    const GateRecord& gate = w.gate[static_cast<std::size_t>(p)];
    // A duel's closed static gate [BYTES seg12:0x1f89-0x1faf].
    if (w.kind == kDuelWave && w.gate[0].speed == 0 && pools.records(kPoolGatePosts) > 1) {
        const ObjectRecord& a = pools.rec(kPoolGatePosts, 0);
        const ObjectRecord& b = pools.rec(kPoolGatePosts, 1);
        if (sub16(sub16(b.x, a.x), a.extent) < 100) return 0xffffu;
    }
    const VisibilityGlobals* list = c.host.visible_list();
    if (!list) return 0xffffu;
    const int n = list->count < kVisibleMax ? list->count : kVisibleMax;  // DGROUP:0x9146
    for (int k = 0; k < n; ++k) {
        const int lp = static_cast<std::int8_t>(list->pool[static_cast<std::size_t>(k)]);
        const int lr = static_cast<std::int8_t>(list->rec[static_cast<std::size_t>(k)]);
        if (lp < 0 || lp >= kPoolCount || lr < 0 || lr >= pools.records(lp)) continue;
        ObjectRecord& o = pools.rec(lp, lr);
        if (o.state != 0) continue;
        const bool ship = lp == g.ship_pool && lr < kShipCount;
        const Rect16 sq = rect16(o.x, o.y, o.x + o.extent, o.y + o.extent);
        if (intersect(gate.beam, sq)) {
            bool due = true;
            if (ship) {  // dword +0x88 + 300 (the player) or + 3000, unsigned [BYTES seg12:0x2040-0x20a6]
                const std::uint32_t t =
                    c.flight.ships[static_cast<std::size_t>(lr)].entry_time.get() + (lr == g.player ? 300u : 3000u);
                due = t < g.now;
            }
            if (lp != 7 && o.mass != 0xdac && due) {
                if (o.vanish_state != 1 || (ship && c.flight.ships[static_cast<std::size_t>(lr)].w2e == 2))
                    return static_cast<std::uint16_t>((lp << 8) | (lr & 0xff));
            }
        }
        // A computer ship heading for this gate (ship words +0x32 = 12, +0x34 = the centre
        // record, +0x38 = 2) stops near it and gets its AI words (M5) [BYTES seg12:0x206f-0x21ca].
        if (!ship) continue;
        ShipRecord& sr = c.flight.ships[static_cast<std::size_t>(lr)];
        if (sr.goal_pool != 12 || sr.goal_rec != gate.post || sr.goal_act != 2) continue;
        if (c.flight.action_player(lr)) continue;
        if (pools.records(kPoolGateCentres) <= gate.post || gate.post < 0) continue;
        const ObjectRecord& centre = pools.rec(kPoolGateCentres, gate.post);
        const Rect16 around = rect16(o.x - 320, o.y - 320, o.x + 800, o.y + 800);
        if (!pt_in_rect(around, centre.x, centre.y)) continue;
        o.vx = 0;
        o.vy = 0;
        // The hand-off runs when the gate stands, or closes (speed < 0) with the beam within 16
        // of 480 wide: seg9:0x88ba is abs, its argument beam.r - beam.l - 0x1e0
        // [BYTES seg12:0x216e-0x218c].
        const std::int16_t sp = gate.speed;
        const std::int16_t off = sub16(sub16(gate.beam.r, gate.beam.l), 0x1e0);
        const std::int16_t aoff = off < 0 ? sub16(0, off) : off;
        if (sp == 0 || (sp < 0 && aoff <= 16)) {
            const std::int16_t next = add16(gate.post, 1);
            sr.goal_pool = 12;
            sr.est_pool = 12;
            sr.goal_rec = next;
            sr.est_rec = next;
            sr.goal_act = 2;
            sr.est_act = 2;
            sr.goal_app = 2;
            sr.est_app = 2;
            // A fault of the original, kept: seg13:0x2f30 takes a ship and gets the place k in the
            // list, so the player's line is rebuilt when the ship stands at place DGROUP:0x9646
            // [BYTES seg12:0x218e seg12:0x21c9-0x21ca].
            c.host.gate_hand_on(k);
        }
    }
    return 0xffffu;
}

}  // namespace is::world
