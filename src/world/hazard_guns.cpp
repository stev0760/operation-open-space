// GUNS: seg12:0x5636 with seg12:0x6706, seg12:0x67e8 and seg12:0x6dea (hazard_guns.h).
// Each step cites the original's addresses; the arithmetic is 16-bit where
// the original's is and the RTL's 32-bit where it calls seg5:0x314 / seg5:0x110 (ADR 0013
// decision 7), and every rand() draw has its own statement in the original's order.
#include "world/hazard_guns.h"

#include "base/arith16.h"
#include "world/collide.h"
#include "world/effects.h"
#include "world/flight.h"
#include "world/hazard_blocks.h"
#include "world/line.h"
#include "world/missile.h"
#include "world/places.h"
#include "world/race.h"
#include "world/rock_images.h"
#include "world/shots.h"
#include "world/update.h"
#include "world/view.h"
#include "world/visibility.h"

namespace is::world {

namespace {

constexpr int kHazardPool = kPoolGatePosts;  // pool 8: the gate posts, then the hazards
constexpr int kDustBrushFirst = 10;          // DGROUP:0x3b60 = DGROUP:0x3b4c + 2·10 [BYTES seg12:0x5cb2]
constexpr int kDustShades = 5;               // brush DGROUP:0x3b60 + 2·(age % 5) [BYTES seg12:0x5ca8]
constexpr std::int16_t kDustSide = 2;        // the mark's square (2 << Size) sar 1 [BYTES seg12:0x5c42-0x5c47]

// The key `mov al, [bp+6]; cbw; or ah, 8` of the gun's calls: pool·256 + r for r < 128 (the
// mover guards r below 80) [BYTES seg12:0x579c-0x57a2 seg12:0x6288-0x628e seg12:0x62d4-0x62d8].
std::int16_t gun_key(int r) { return pool_rec(kHazardPool, r); }

ObjectRecord& gun(World& w, int r) { return obj(w, kHazardPool, r); }

// The heading table's word of heading f on one axis (DGROUP:0x1050 + 4f, DGROUP:0x1052 + 4f).
// A heading outside 0 ... 15 reads past the table in the original; it reads 0 here, logged
// once [DESIGN ADR 0016 decision 2] (the placement and the movers keep a gun's heading in range).
std::int16_t heading_word(std::int16_t f, bool y_axis) {
    if (f < 0 || f > 15) {
        static LogOnce once;
        guard_todo(once, "a gun's heading outside 0 ... 15 reads the heading table as 0", "seg12:0x613b");
        return 0;
    }
    return y_axis ? heading_dy(f) : heading_dx(f);
}

// The target word of seg12:0x6706, (DGROUP:0x9324 << 8) | ship: `cbw` of the ship's low byte, OR'd with
// DGROUP:0x9324's low byte as the high byte [BYTES seg12:0x6738-0x673f].
std::int16_t target_key(const WaveGlobals& g, std::int16_t ship) {
    const auto low = static_cast<std::uint16_t>(static_cast<std::int16_t>(s8(lo8(ship))));
    return to_i16(low | (static_cast<std::uint32_t>(lo8(g.ship_pool)) << 8));
}

// ---- steps 1 and 2: the call counter and the re-target

// DGROUP:0xd16 += 1, back to 0 above 4 [BYTES seg12:0x5645-0x5650].
void count_call(GunWords& gw) {
    gw.calls = add16(gw.calls, 1);
    if (gw.calls > kGunCallsWrap) gw.calls = 0;
}

// The re-target runs when the clock DGROUP:0x6988 lies before now (unsigned, strict: `jb` on
// the high words, then on the low words), or when the gun has a target (+0x26 != -1) whose
// record is not in `state` 0 [BYTES seg12:0x5685-0x56c4].
bool retarget_due(UpdateCtx& c, World& w, int r) {
    if (w.gun_retarget_due < c.flight.g.now) return true;
    const HazardEntry e = hazard_entry(w, r);
    if (e.target_pool() == -1) return false;
    return obj(w, e.target_pool(), e.target_rec()).state != 0;
}

// The burst roll after a re-target [BYTES seg12:0x5753-0x5787]: a flagged gun (the GUN TURRET)
// takes rand() % 4 + 3 shots when rand() % 3 is 0 and keeps its count otherwise; an unflagged
// gun gets 0. No on-screen test.
void roll_burst(UpdateCtx& c, HazardEntry e) {
    if (e.burst() == 0) {
        e.burst_count() = 0;
        return;
    }
    const std::int16_t coin = imod16(shell::rand_word(c.flight.rng), 3);
    if (coin != 0) return;
    const std::int16_t shots = imod16(shell::rand_word(c.flight.rng), 4);
    e.burst_count() = add16(shots, 3);
}

// [BYTES seg12:0x56c7-0x5787]: DGROUP:0x949a = 1, the target, its distance, the burst roll.
void retarget(UpdateCtx& c, World& w, GunHost& h, int r) {
    w.gun_retargeted = 1;
    const std::int16_t t = w.kind == kRaceWave ? h.race_target(c, w, r) : nearest_ship(w, c.flight.g, r);
    HazardEntry e = hazard_entry(w, r);
    // `mov al, ah; sub ah, ah` and `mov al, [bp-0x1c]` (AH still 0): both bytes zero-extended,
    // so no target leaves +0x28 = 0xff under the -1 that follows [BYTES seg12:0x56d9-0x56e8].
    const std::uint16_t ut = static_cast<std::uint16_t>(t);
    e.target_pool() = static_cast<std::int16_t>(ut >> 8);
    e.target_rec() = static_cast<std::int16_t>(ut & 0xffu);
    if (t != -1) {
        // seg8:0x285a(target; gun), the target the last-pushed point [BYTES seg12:0x56f2-0x573d].
        const ObjectRecord& T = obj(w, e.target_pool(), e.target_rec());
        const ObjectRecord& G = gun(w, r);
        std::int16_t dx = 0, dy = 0;
        e.target_cells() = distance_cells(T.x, T.y, G.x, G.y, dx, dy);
    } else {
        e.target_pool() = -1;            // [BYTES seg12:0x5747]
        e.target_cells() = kGunNoTarget;  // [BYTES seg12:0x574d]
    }
    roll_burst(c, e);
}

// ---- steps 3 and 5: the move and the smoke

// A moving gun (`fixed` +0x54 = 0): seg8:0x1d54(key, 30) and seg8:0x1b54(key, 1), Pascal
// [BYTES seg12:0x578d-0x57b0].
void move_free_gun(UpdateCtx& c, World& w, int r) {
    if (gun(w, r).fixed != 0) return;
    limit_speed(w.pools, kGunSpeedLimit, gun_key(r));
    integrate(c.flight, 1, gun_key(r));
}

// [BYTES seg12:0x57ce-0x5838]: above 60 %, rand() % 200 below the percentage, rand() % 20 = 3
// and on screen: seg7:0x5b68(8, r, 1).
void gun_smoke(UpdateCtx& c, World& w, GunHost& h, int r) {
    const ObjectRecord& G = gun(w, r);
    const std::optional<std::int16_t> pct = gun_damage_percent(G.damage, G.max_damage);
    if (!pct) {
        static LogOnce once;
        guard_todo(once, "a gun's smoke with max_damage / 2 = 0 (a divide trap) is skipped [DESIGN ADR 0016 decision 4]",
                   "seg12:0x57ed");
        return;
    }
    if (!(*pct > kGunSmokeAbove)) return;  // `cmp ax, 0x3c; jle`
    const std::int16_t roll = imod16(shell::rand_word(c.flight.rng), 200);
    if (!(roll < *pct)) return;  // `cmp dx, [bp-0x12]; jge`
    const std::int16_t spark = imod16(shell::rand_word(c.flight.rng), 20);
    if (spark != 3) return;
    if (gun(w, r).on_screen == 0) return;  // [BYTES seg12:0x5821-0x582a]
    h.smoke(c, kHazardPool, r, 1);
}

// ---- step 6: the branch

// The spin path is taken when max_damage / 2 (toward zero) < damage, when the hold dword entry
// +0x04 lies after now (unsigned), or for a FAN [BYTES seg12:0x583b-0x587d].
bool gun_spins(UpdateCtx& c, World& w, int r) {
    const ObjectRecord& G = gun(w, r);
    if (idiv16(G.max_damage, 2) < G.damage) return true;
    const HazardEntry e = hazard_entry(w, r);
    if (e.hold_until() > c.flight.g.now) return true;
    return e.weapon() == kFanBlows || e.weapon() == kFanSucks;
}

// ---- the FAN [BYTES seg12:0x58fb-0x5ef8]

// Every visible object with `fixed` 0 within 400 cells [BYTES seg12:0x58fb-0x5a87]. The list's
// pool and record bytes are sign-extended (`cbw`).
void fan_push_objects(UpdateCtx& c, World& w, int r, std::int32_t s) {
    const VisibilityGlobals* vis = c.host.visible_list();
    const int count = vis ? vis->count : 0;  // DGROUP:0x9146
    for (int k = 0; k < count; ++k) {
        if (k >= kVisibleMax) {
            static LogOnce once;
            guard_todo(once, "the FAN's object loop stops at the visibility list's storage [DESIGN ADR 0016 decision 2]",
                       "seg12:0x5a7f");
            break;
        }
        const int pool = static_cast<std::int8_t>(vis->pool[static_cast<std::size_t>(k)]);
        const int rec = static_cast<std::int8_t>(vis->rec[static_cast<std::size_t>(k)]);
        if (obj(w, pool, rec).fixed != 0) continue;  // [BYTES seg12:0x5923-0x5928]
        const ObjectRecord& F = gun(w, r);
        const ObjectRecord& O = obj(w, pool, rec);
        std::int16_t dx = 0, dy = 0;
        const std::int16_t d = distance_cells(O.x, O.y, F.x, F.y, dx, dy);  // [BYTES seg12:0x592a-0x5962]
        if (!(d < kFanReach)) continue;
        const std::optional<VelocityStep> v = fan_object_push(s, d, dx, dy, O.mass);
        if (!v) {
            static LogOnce once;
            guard_todo(once,
                       "the FAN's push on an object of mass -199 ... -1 (a divide trap) is skipped "
                       "[DESIGN ADR 0016 decision 4]",
                       "seg12:0x59c1");
            continue;
        }
        ObjectRecord& M = obj(w, pool, rec);
        M.vx = add16(M.vx, v->vx);  // [BYTES seg12:0x5a5b]
        M.vy = add16(M.vy, v->vy);  // [BYTES seg12:0x5a78]
    }
}

// Every live gun shot j < DGROUP:0x598 + DGROUP:0x594 (0 < age < life) whose head lies within
// 400 cells: its velocity and +0x82 = 1 (the near-miss skip off) [BYTES seg12:0x5a8a-0x5bb1].
void fan_push_shots(UpdateCtx& c, World& w, int r, std::int32_t s) {
    ShotState& S = c.host.shots();
    for (int j = 0; j < add16(S.defender_slots, S.gun_slots); ++j) {
        if (!(S.word(j, shot::kAge) > 0)) continue;                  // [BYTES seg12:0x5a97-0x5a9c]
        if (!(S.word(j, shot::kLife) > S.word(j, shot::kAge))) continue;  // [BYTES seg12:0x5a9e-0x5aa6]
        const ObjectRecord& F = gun(w, r);
        std::int16_t dx = 0, dy = 0;
        const std::int16_t d =
            distance_cells(S.word(j, shot::kWorldX), S.word(j, shot::kWorldY), F.x, F.y, dx, dy);
        if (!(d < kFanReach)) continue;
        const VelocityStep v = fan_shot_push(s, d, dx, dy, w.score_level);
        S.word(j, shot::kVx) = add16(S.word(j, shot::kVx), v.vx);  // [BYTES seg12:0x5b94]
        S.word(j, shot::kVy) = add16(S.word(j, shot::kVy), v.vy);  // [BYTES seg12:0x5b98]
        S.word(j, shot::kNoSkip) = 1;                                // [BYTES seg12:0x5b9c]
    }
}

// A mark with age <= 0 or age >= life is reborn [BYTES seg12:0x5cf2-0x5d94]: age 1, a screen
// point (rand() % W, rand() % H) made a world point by seg8:0x2bbe, life rand() % 30 + 90 (+
// rand() % 100 + 20 when rand() % 10 = 2), vx and vy rand() % 12 - 6. The screen words +4/+6
// keep the last drawn point. W and H are the view's (view.h view_span): in a larger play area the
// point lies in its part that shows the world [DESIGN ADR 0006 decision 6].
void reseed_mark(UpdateCtx& c, DustMark& m) {
    m.age = 1;  // [BYTES seg12:0x5cf8]
    const ViewState& v = c.view;
    const std::int16_t W = view_span(v.play_w, v.shift);  // DGROUP:0x90ea
    const std::int16_t H = view_span(v.play_h, v.shift);  // DGROUP:0x90ec
    if (W == 0 || H == 0) {
        static LogOnce once;
        guard_todo(once,
                   "a dust mark's reseed with no play area (a divide trap) is skipped "
                   "[DESIGN ADR 0016 decision 4]",
                   "seg12:0x5d06");
        return;
    }
    const std::int16_t sx = add16(view_margin(v.play_w, v.shift), imod16(shell::rand_word(c.flight.rng), W));
    const std::int16_t sy = add16(view_margin(v.play_h, v.shift), imod16(shell::rand_word(c.flight.rng), H));
    const std::int16_t base = imod16(shell::rand_word(c.flight.rng), 30);
    m.life = add16(base, 90);
    const std::int16_t coin = imod16(shell::rand_word(c.flight.rng), 10);
    if (coin == 2) {
        const std::int16_t extra = imod16(shell::rand_word(c.flight.rng), 100);
        m.life = add16(m.life, add16(extra, 20));  // [BYTES seg12:0x5d43-0x5d4a]
    }
    const ScreenPoint p = screen_to_world(v, sx, sy, c.flight.g.inner_demon);  // seg8:0x2bbe
    m.x = p.x;
    m.y = p.y;
    const std::int16_t vx = imod16(shell::rand_word(c.flight.rng), 12);
    m.vx = sub16(vx, 6);
    const std::int16_t vy = imod16(shell::rand_word(c.flight.rng), 12);
    m.vy = sub16(vy, 6);
}

// The first FAN of the pass moves, wraps, erases and draws a mark [BYTES seg12:0x5ece-0x5ef5
// seg12:0x5bbc-0x5cef]: age + 1; x += vx, to 0 above 8W and to 8W below 0 (signed), y alike;
// the old square blacked, the new screen point kept; off screen (sx < 0, sx > W, sy < 0, sy >
// H) age 0, else with age < life the square in brush DGROUP:0x3b60 + 2·(age % 5).
void move_and_draw_mark(UpdateCtx& c, World& w, DustMark& m) {
    const WaveGlobals& g = c.flight.g;
    m.age = add16(m.age, 1);
    m.x = add16(m.x, m.vx);
    if (m.x > kWorldUnits) {
        m.x = 0;
    } else if (m.x < 0) {
        m.x = kWorldUnits;
    }
    m.y = add16(m.y, m.vy);
    if (m.y > kWorldUnits) {
        m.y = 0;
    } else if (m.y < 0) {
        m.y = kWorldUnits;
    }
    const ScreenPoint p = world_to_screen(c.view, m.x, m.y, g.wave_kind, c.flight.race.phase, g.inner_demon);  // seg8:0x29ea
    const std::int16_t q = sprite_side(kDustSide, g.size);
    Blitter* out = c.host.blitter();
    if (out) out->pat_blt(kDcWindow, m.scr_x, m.scr_y, q, q, kBlackness);  // [BYTES seg12:0x5c32-0x5c4f]
    m.scr_x = p.x;
    m.scr_y = p.y;
    if (p.x < 0 || p.x > c.view.play_w || p.y < 0 || p.y > c.view.play_h) {
        m.age = 0;  // [BYTES seg12:0x5c84]
        return;
    }
    if (!(m.age < m.life) || !out) return;
    // The age is at least 2 here (it was above 0 before the step), so age % 5 lies in 0 ... 4.
    WaveGraphics& wg = wave_graphics(w);
    create_wave_brushes(*out, wg);  // on first use (rock_images.h) [DESIGN]
    const std::size_t shade = static_cast<std::size_t>(kDustBrushFirst + imod16(m.age, kDustShades));
    const BrushId old = out->select_brush(kDcWindow, wg.star[shade]);
    out->pat_blt(kDcWindow, m.scr_x, m.scr_y, q, q, kPatCopy);  // [BYTES seg12:0x5cc0-0x5cde]
    out->select_brush(kDcWindow, old);
}

// The marks k < DGROUP:0x94a0 [BYTES seg12:0x5bb4-0x5ef8]: a dead or old mark is reborn; a live
// one within 1000 cells is pulled, then (first FAN of the pass) moved and drawn.
void fan_dust(UpdateCtx& c, World& w, GunWords& gw, int r, std::int32_t s) {
    for (int k = 0; k < w.dust_mark_count; ++k) {
        if (k >= kDustMarks) {
            static LogOnce once;
            guard_todo(once,
                       "the dust marks past the five below DGROUP:0x6988 are skipped "
                       "[DESIGN ADR 0016 decision 2]",
                       "seg12:0x5d9b");
            break;
        }
        DustMark& m = gw.marks[static_cast<std::size_t>(k)];
        if (m.age <= 0 || !(m.age < m.life)) {  // [BYTES seg12:0x5da6-0x5dc0]
            reseed_mark(c, m);
            continue;
        }
        const ObjectRecord& F = gun(w, r);
        std::int16_t dx = 0, dy = 0;
        const std::int16_t d = distance_cells(m.x, m.y, F.x, F.y, dx, dy);  // [BYTES seg12:0x5dc3-0x5deb]
        if (d < kFanDustReach) {
            const VelocityStep v = fan_dust_pull(s, d, dx, dy, w.score_level);
            m.vx = add16(m.vx, v.vx);  // [BYTES seg12:0x5ebc]
            m.vy = add16(m.vy, v.vy);  // [BYTES seg12:0x5ec0]
        }
        if (w.no_fan_yet != 0) move_and_draw_mark(c, w, m);  // [BYTES seg12:0x5ec4-0x5ecb]
    }
}

// An on-screen FAN's effects after its spin, s = ±1 the spin step (32-bit [bp-0x26]): the
// objects, the shots, the marks, then DGROUP:0x949e = 0 [BYTES seg12:0x58fb seg12:0x5ef8].
void fan_effects(UpdateCtx& c, World& w, GunWords& gw, int r, std::int32_t s) {
    fan_push_objects(c, w, r, s);
    fan_push_shots(c, w, r, s);
    fan_dust(c, w, gw, r, s);
    w.no_fan_yet = 0;
}

// ---- step 6, the aim and fire [BYTES seg12:0x5f01-0x6265]

// seg12:0x6dea(weapon, pool, rec, life), cdecl [BYTES seg12:0x6dea-0x6ed6]: the launcher for a
// launched weapon (W+0x0a != 0); the FIREBALL and SNOWBALL creator with the record's heading;
// the switch's other cases; any other weapon nothing.
void use_weapon(UpdateCtx& c, World& w, GunHost& h, std::int16_t weapon, int pool, int rec, std::int16_t life) {
    if (h.launched(w, weapon)) {
        h.launch(c, w, weapon, pool, rec);  // [BYTES seg12:0x6e00-0x6e09]
        return;
    }
    switch (weapon) {
    case kWeaponFireballs:
    case kWeaponSnowballs:
        h.ball(w, pool, rec, obj(w, pool, rec).frame, life, weapon);  // [BYTES seg12:0x6e17-0x6e5e]
        break;
    case 1:
    case 2:
    case 15:
    case 3:
    case 23:
    case 13:
        h.other_weapon(w, weapon, pool, rec);  // [BYTES seg12:0x6e60-0x6ecc]
        break;
    default:
        break;
    }
}

// The recoil after a shot on both axes, the heading re-read after the weapon use [BYTES
// seg12:0x6124-0x61cc].
void recoil(World& w, int r, std::int16_t mode) {
    ObjectRecord& G = gun(w, r);
    const std::optional<std::int16_t> ax = gun_recoil(heading_word(G.frame, false), G.mass, mode);
    const std::optional<std::int16_t> ay = gun_recoil(heading_word(G.frame, true), G.mass, mode);
    if (!ax || !ay) {
        static LogOnce once;
        guard_todo(once, "a gun's recoil with mass 0 (a divide trap) is skipped [DESIGN ADR 0016 decision 4]",
                   "seg12:0x6142");
    }
    if (ax) G.vx = sub16(G.vx, *ax);
    if (ay) G.vy = sub16(G.vy, *ay);
}

// The shot of an aim pass in range or in mode 5 [BYTES seg12:0x60a9-0x61cc]: an unflagged gun
// draws a coin first (odd with weapon 1: a gun shot, which no class reaches); then rand() & 3 =
// 0, or a flagged gun with shots left and rand() % 3 < 2, fires any weapon but 1: in mode 5 at
// once with life 16, in mode 2 only when seg12:0x6ed8 allows it, with life R/16; the recoil.
void fire(UpdateCtx& c, World& w, GunHost& h, int r, std::int16_t mode, std::int16_t range) {
    const HazardEntry e = hazard_entry(w, r);
    if (e.burst() == 0) {
        const std::int16_t coin = shell::rand_word(c.flight.rng);  // `test al, 1` [BYTES seg12:0x60b4-0x60c4]
        if ((coin & 1) != 0 && e.weapon() == kWeaponTurret) {
            h.gun_shot(c, w, kHazardPool, r);  // seg13:0x1fc2(8, r) [BYTES seg12:0x60c6-0x60cb]
            return;
        }
    }
    const std::int16_t roll = shell::rand_word(c.flight.rng);  // `test al, 3` [BYTES seg12:0x60d3-0x60da]
    bool shoot = (roll & 3) == 0;
    if (!shoot && e.burst() != 0 && e.burst_count() != 0) {
        const std::int16_t third = imod16(shell::rand_word(c.flight.rng), 3);  // [BYTES seg12:0x60ee-0x60fc]
        shoot = third < 2;
    }
    if (!shoot || e.weapon() == kWeaponTurret) return;  // [BYTES seg12:0x6102-0x6107]
    if (mode == kAimAway) {
        use_weapon(c, w, h, e.weapon(), kHazardPool, r, kGunChaseLife);  // [BYTES seg12:0x6112-0x6121]
        recoil(w, r, mode);
        return;
    }
    if (!h.may_fire(c, w, r)) return;  // seg12:0x6ed8(r) [BYTES seg12:0x615f-0x6169]
    // R/16 toward zero: `cwd; and dx, 0xf; add ax, dx; sar ax, 4` [BYTES seg12:0x616b-0x6174].
    use_weapon(c, w, h, e.weapon(), kHazardPool, r, idiv16(range, 16));
    recoil(w, r, mode);
}

// Every fifth call (DGROUP:0xd16 = 0) after an aim pass: entry +0x2c = seg8:0x285a(target; gun)
// [BYTES seg12:0x61d0-0x621d].
void refresh_distance(World& w, const GunWords& gw, int r) {
    if (gw.calls != 0) return;
    HazardEntry e = hazard_entry(w, r);
    const ObjectRecord& T = obj(w, e.target_pool(), e.target_rec());
    const ObjectRecord& G = gun(w, r);
    std::int16_t dx = 0, dy = 0;
    e.target_cells() = distance_cells(T.x, T.y, G.x, G.y, dx, dy);
}

// The turret's burst between fire windows [BYTES seg12:0x6223-0x6265]: a target nearer than
// 200 cells, shots left, rand() % 3 < 2 and seg12:0x6ed8 allowing: a gun shot, one shot fewer.
void burst_step(UpdateCtx& c, World& w, GunHost& h, int r) {
    HazardEntry e = hazard_entry(w, r);
    if (e.target_pool() <= -1) return;                 // `jle`
    if (!(e.target_cells() < kGunFireCells)) return;  // `jge`
    if (e.burst_count() == 0) return;
    const std::int16_t third = imod16(shell::rand_word(c.flight.rng), 3);
    if (!(third < 2)) return;
    if (!h.may_fire(c, w, r)) return;
    h.gun_shot(c, w, kHazardPool, r);  // seg13:0x1fc2(8, r)
    e.burst_count() = sub16(e.burst_count(), 1);  // [BYTES seg12:0x6265]
}

// The aim pass, in the window all gun records share (frame# DGROUP:0x1e68 after DGROUP:0x666c,
// unsigned) and with a target; otherwise the burst step [BYTES seg12:0x5f01-0x5f27].
void aim_or_burst(UpdateCtx& c, World& w, GunWords& gw, GunHost& h, int r) {
    const WaveGlobals& g = c.flight.g;
    if (hazard_entry(w, r).target_pool() <= -1 || !(w.gun_aim_frame < g.game_frames)) {
        burst_step(c, w, h, r);
        return;
    }
    w.gun_aimed = 1;  // [BYTES seg12:0x5f27]
    // Mode 5 for a moving gun further than 250 cells, else 2 [BYTES seg12:0x5f2d-0x5f4b].
    const std::int16_t mode =
        hazard_entry(w, r).target_cells() > kGunChaseCells && gun(w, r).fixed == 0 ? kAimAway : kAimToward;
    // The turn [BYTES seg12:0x5f50-0x5fc7]: seg12:0x6902 in a race with DGROUP:0x9eb5 = 0,
    // else seg12:0x67e8(gun y, gun x, target y, target x, mode, frame).
    if (w.kind == kRaceWave && w.race.phase == kRaceRuns) {
        gun(w, r).frame = h.race_aim(c, w, r, hazard_entry(w, r).target_rec(), gun(w, r).frame);
    } else {
        const HazardEntry e = hazard_entry(w, r);
        const ObjectRecord& T = obj(w, e.target_pool(), e.target_rec());
        ObjectRecord& G = gun(w, r);
        G.frame = turn_gun(G.x, G.y, T.x, T.y, mode, G.frame);
    }
    // The range: 200 cells outside a race [BYTES seg12:0x5fcb-0x6093]. In one a gun turns and fires off the screen
    // too.
    const std::int16_t range = w.kind == kRaceWave ? h.race_fire_range(c, w, r) : kGunFireCells;
    if (hazard_entry(w, r).target_cells() < range || mode == kAimAway) fire(c, w, h, r, mode, range);
    refresh_distance(w, gw, r);
}

// ---- steps 7 and 8: the draw and the collision

// src_x = frame·(size + gap) + gap with the size and gap latched at the entry, then
// seg8:0xb76(key, 3, DGROUP:0x39e8[entry +0x1e], 0) [BYTES seg12:0x6269-0x62a2].
void draw_gun(UpdateCtx& c, World& w, int r, std::int16_t size, std::int16_t gap) {
    ObjectRecord& G = gun(w, r);
    G.src_x = add16(mul16(G.frame, add16(size, gap)), gap);
    c.host.draw_sprite(gun_key(r), 3, hazard_entry(w, r).image_slot(), 0);
}

// On screen and not `collided`, or any race record: the pair finder, the response and the
// dispatch [BYTES seg12:0x62a7-0x632e].
void collide_gun(UpdateCtx& c, World& w, int r) {
    {
        const ObjectRecord& G = gun(w, r);
        if (!((G.on_screen != 0 && G.collided == 0) || w.kind == kRaceWave)) return;
    }
    c.f.collider_pool = kHazardPool;               // [BYTES seg12:0x62c8]
    c.f.collider_rec = static_cast<std::int16_t>(r);  // [BYTES seg12:0x62ce-0x62d1]
    const std::uint16_t hit = c.host.collide(gun_key(r));  // seg8:0x50aa(key)
    if (hit == 0xffffu) return;                             // `inc ax; je`
    CollideCtx x = frame_collide_ctx(c, w);
    ObjectRecord& G = gun(w, r);
    // seg8:0x546c(hit, &vx, &vy, extent + 2, mass), the push order of the other movers
    // (collide.h respond takes them from [bp+6] up) [BYTES seg12:0x62e4-0x6314].
    const std::int16_t a = respond(x, G.mass, add16(G.extent, 2), &G.vy, &G.vx, hit);
    // seg8:0x5df2(8, r, hit >> 8, hit & 0xff, a), both bytes zero-extended [BYTES seg12:0x6319-0x6329].
    dispatch(x, kHazardPool, r, hit >> 8, hit & 0xff, a);
}

}  // namespace

// ---- the state

// ---- GunHost's defaults

bool GunHost::may_fire(UpdateCtx& c, World& w, int r) {
    return ::is::world::may_fire(w, r, c.flight.rng, frame_to_screen(c));  // seg8:0x29ea (hazard_blocks.h)
}

void GunHost::gun_shot(UpdateCtx& c, World& w, int pool, int r) {
    CollideCtx x = frame_collide_ctx(c, w);
    ShotCtx sc{x, c.host.shots(), c.host.shot_host(), effect_state(w)};
    object_shot(sc, pool, r);
}

bool GunHost::launched(const World& w, int weapon) { return missile_state(w).words.word(weapon, ww::kKind) != 0; }

void GunHost::launch(UpdateCtx& c, World& w, int weapon, int pool, int rec) {
    // seg11:0x7c12(weapon, pool, rec) in push order is missile.h launch(s = rec, pool, w), as the
    // ships' seg11:0x7c12(w, 14, s) (pilot_steer.h).
    MissileCtx mc{w, c.flight.g, missile_state(w), linked_missile_host(w), c.flight.rng};
    ::is::world::launch(mc, rec, pool, weapon);
}

void GunHost::ball(World& w, int pool, int rec, int heading, int life, int kind) {
    linked_missile_host(w).pool5_shot(pool, rec, heading, life, kind);
}

void GunHost::other_weapon(World& w, int weapon, int pool, int rec) {
    MissileHost& m = linked_missile_host(w);
    switch (weapon) {
    case 1: m.ring_of_death(pool, rec); break;              // seg11:0x8a42(pool, rec)
    case 2:
    case 15: m.tether_use(pool, rec, weapon); break;        // seg11:0x947a(pool, rec, w)
    case 3: m.lightning(pool, rec); break;                  // seg11:0x9fdc(pool, rec)
    case 13: m.wildcard(pool, rec); break;                  // seg11:0x9078(pool, rec)
    case 23: m.unported("seg11:0x9daa", pool, rec); break;  // seg11:0x9daa(pool, rec)
    default: break;
    }
}

void GunHost::smoke(UpdateCtx& c, int pool, int rec, int arg) { c.host.puff(pool, rec, arg); }

// ---- seg12:0x5636

void move_gun_hazard(UpdateCtx& c, World& w, GunWords& gw, GunHost& h, int r) {
    MoverScope scope(c.host, c);
    if (r < 0 || r >= w.pools.records(kHazardPool) || r >= kPool8Max) {
        static LogOnce once;
        guard_todo(once, "a gun record outside pool 8's storage is not moved [DESIGN ADR 0016 decision 2]",
                   "seg12:0x5636");
        return;
    }
    count_call(gw);  // 1.
    // The size and gap latched at the entry for the draw [BYTES seg12:0x5662-0x566d].
    const std::int16_t gap = gun(w, r).gap;
    const std::int16_t size = gun(w, r).size;
    if (retarget_due(c, w, r)) retarget(c, w, h, r);  // 2.
    move_free_gun(c, w, r);                            // 3.
    // 4. Off screen outside a race: straight to the collision [BYTES seg12:0x57b5-0x57cb].
    if (gun(w, r).on_screen != 0 || w.kind == kRaceWave) {
        gun_smoke(c, w, h, r);  // 5.
        if (gun_spins(c, w, r)) {  // 6.
            const std::int16_t weapon = hazard_entry(w, r).weapon();
            spin_gun(gun(w, r), weapon);
            if (weapon == kFanBlows || weapon == kFanSucks) fan_effects(c, w, gw, r, gun_spin_step(weapon));
        } else {
            aim_or_burst(c, w, gw, h, r);
        }
        draw_gun(c, w, r, size, gap);  // 7.
    }
    collide_gun(c, w, r);  // 8.
}

void move_gun_hazard(UpdateCtx& c, World& w, int r) {
    GunHost h;
    move_gun_hazard(c, w, w.gun_words, h, r);
}

// ---- seg12:0x6706

std::int16_t nearest_ship(World& w, const WaveGlobals& g, int r) {
    std::int16_t best = kGunNoTarget;  // [bp-8] [BYTES seg12:0x674a]
    std::int16_t ship = -1;            // [bp-0xa] [BYTES seg12:0x674f]
    for (int j = 0; j <= g.last_ship; ++j) {  // `cmp [bp-4], [0x9316]; jle` [BYTES seg12:0x67c5-0x67cb]
        const ObjectRecord& S = obj(w, g.ship_pool, j);
        if (S.state != 0) continue;
        const ObjectRecord& G = gun(w, r);
        std::int16_t dx = 0, dy = 0;
        const std::int16_t d = distance_cells(S.x, S.y, G.x, G.y, dx, dy);  // [BYTES seg12:0x6771-0x67ac]
        if (d < best) {  // `jge` keeps the earlier ship
            best = d;
            ship = static_cast<std::int16_t>(j);
        }
    }
    if (!(best < kGunTargetCells)) return -1;  // [BYTES seg12:0x67cd-0x67d4]
    return target_key(g, ship);
}

// ---- the spin

std::int16_t gun_spin_step(std::int16_t weapon) {
    // `cwd; add ax, 2; adc dx, 0` for -1 and -3, else 1 [BYTES seg12:0x5884-0x58ae].
    return weapon == kFanBlows || weapon == kFanSucks ? add16(weapon, 2) : std::int16_t{1};
}

void spin_gun(ObjectRecord& o, std::int16_t weapon) {
    o.frame = add16(o.frame, gun_spin_step(weapon));  // [BYTES seg12:0x58be]
    if (o.frame < 0) {
        o.frame = 15;  // [BYTES seg12:0x58cd]
    } else if (o.frame > 15) {
        o.frame = 0;  // [BYTES seg12:0x58e0]
    }
}

// ---- seg12:0x67e8 and seg12:0x6902

namespace {

// One heading step from `frame` toward `bearing`, the shorter way round; a gap of 9 or more steps turns the other way. A
// bearing outside 0 ... 15 keeps `frame` [BYTES seg12:0x689d-0x68f7 seg12:0x69fb-0x6a55].
std::int16_t step_toward(std::int16_t frame, std::int16_t bearing) {
    if (bearing < 0 || bearing > 15 || bearing == frame) return frame;
    if (bearing < frame) {
        if (sub16(frame, bearing) < 9) return sub16(frame, 1);
        const std::int16_t up = add16(frame, 1);
        return up > 15 ? std::int16_t{0} : up;
    }
    if (sub16(bearing, frame) < 9) return add16(frame, 1);
    const std::int16_t down = sub16(frame, 1);
    return down < 0 ? std::int16_t{15} : down;
}

// The speed that a race's gun leads its target with, by its weapon [BYTES seg12:0x6951-0x69aa].
std::int16_t lead_speed(std::int16_t weapon) {
    switch (weapon) {
    case 1: return 300;  // the turret's gun shots
    case 4:
    case 5: return 86;  // the snowballs and the fireballs
    case 10:
    case 16: return 42;
    case 11: return 58;
    default: return 90;
    }
}

// One axis of seg12:0x67e8's delta [BYTES seg12:0x67f5-0x6872]: d = target − gun; when |d|
// (seg9:0x88ba) exceeds (cells & 0xfffe) << 2, half the world in units, the other way round
// the world: 8·cells + target − gun for d < 0, −(8·cells − target) − gun otherwise.
std::int16_t wrapped_delta(std::int16_t gun_v, std::int16_t target_v, std::int16_t cells) {
    const std::int16_t d = sub16(target_v, gun_v);
    const std::int16_t half = shl16(static_cast<std::int16_t>(cells & ~1), 2);
    if (!(abs16(d) > half)) return d;
    const std::int16_t world = shl16(cells, 3);
    if (d < 0) return sub16(add16(world, target_v), gun_v);
    return sub16(sub16(0, sub16(world, target_v)), gun_v);
}

}  // namespace

std::int16_t turn_gun(std::int16_t hazard_x, std::int16_t hazard_y, std::int16_t target_x, std::int16_t target_y,
                      std::int16_t mode, std::int16_t frame) {
    const std::int16_t dx = wrapped_delta(hazard_x, target_x, kWorldCells);  // DGROUP:0x5a0
    const std::int16_t dy = wrapped_delta(hazard_y, target_y, kWorldCells);  // DGROUP:0x5a2
    // seg8:0x19b0(dx, dy) in push order is direction16(num = dy, den = dx) [BYTES seg12:0x6875-0x689a].
    std::int16_t b = 0;
    if (mode == kAimToward) {
        b = direction16(dy, dx);
    } else if (mode == kAimAway) {
        b = direction16(sub16(0, dy), sub16(0, dx));
    } else {
        static LogOnce once;
        guard_todo(once, "seg12:0x67e8 with a mode other than 2 and 5 keeps the heading [DESIGN ADR 0016 decision 1]",
                   "seg12:0x689d");
        return frame;
    }
    return step_toward(frame, b);
}

// ---- the guns of a race's course

std::int16_t GunHost::race_target(UpdateCtx& c, World& w, int r) {
    (void)r;
    const std::int16_t leader = race_leader(w);  // seg4:0x8c80 [BYTES seg12:0x671b]
    if (leader < 0) return -1;
    if (obj(w, kPoolShips, leader).race_status != kRacing) return -1;  // [BYTES seg12:0x6727-0x6733]
    return target_key(c.flight.g, leader);
}

std::int16_t GunHost::race_aim(UpdateCtx& c, World& w, int r, int target_rec, std::int16_t frame) {
    ObjectRecord& G = gun(w, r);
    if (hazard_entry(w, r).target_cells() > kRaceLeadCells) {  // [BYTES seg12:0x691f-0x694e]
        const ObjectRecord& S = obj(w, kPoolShips, target_rec);
        return turn_gun(G.x, G.y, S.x, S.y, kAimToward, frame);
    }
    // The velocity of a shot that meets the ship, by way of the gun's own, which is put back to rest: a course's guns stand
    // still [BYTES seg12:0x69ac-0x69f7]. With the ship straight above or below the gun the original divides by 0 and the
    // gun keeps its heading here [DESIGN ADR 0016 decision 4].
    const std::int16_t speed = lead_speed(hazard_entry(w, r).weapon());
    const bool aimed = aim_at(w, frame_to_screen(c), c.view.shift, kHazardPool, r, kPoolShips, target_rec, speed);  // seg8:0x348e
    const std::int16_t bearing = direction16(G.vy, G.vx);  // seg8:0x19b0(vx, vy) in push order
    G.vx = G.vy = 0;
    return aimed ? step_toward(frame, bearing) : frame;
}

std::int16_t GunHost::race_fire_range(UpdateCtx& c, World& w, int r) {
    (void)c;
    if (w.race.phase != kRaceRuns) return 0;  // [BYTES seg12:0x5fd5-0x5fe1]
    const ObjectRecord& G = gun(w, r);
    const ObjectRecord& S = obj(w, kPoolShips, hazard_entry(w, r).target_rec());
    const std::int16_t dx = sub16(G.x, S.x), dy = sub16(G.y, S.y);
    const std::int32_t toward = add32(mul32(S.vx, dx), mul32(S.vy, dy));
    const std::int32_t closing = div32_or_zero(toward, magnitude(dx, dy));  // the ship's speed toward the gun
    return add16(lo16(div32(mul32(closing, 3), 2)), kRaceFireCells);
}

// ---- the arithmetic

std::optional<std::int16_t> gun_damage_percent(std::int16_t damage, std::int16_t max_damage) {
    const std::int16_t half = idiv16(max_damage, 2);  // `cwd; sub ax, dx; sar ax, 1`
    const std::int16_t num = mul16(damage, 100);      // `imul ax, [+0x1e], 0x64`
    if (half == 0 || (num == -32768 && half == -1)) return std::nullopt;
    const std::int16_t p = idiv16(num, half);
    return p > 100 ? std::int16_t{100} : p;  // `cmp ax, 0x64; jle`
}

std::optional<VelocityStep> fan_object_push(std::int32_t s, std::int16_t d, std::int16_t dx, std::int16_t dy,
                                            std::int16_t mass) {
    const std::int16_t dd = d < kFanObjectFloor ? kFanObjectFloor : d;  // `cmp ax, 0x46; jge`
    // (mass + 100) / 100: the 16-bit `add` and `idiv` [BYTES seg12:0x5993-0x599d].
    const std::int16_t q = idiv16(add16(mass, 100), 100);
    if (q == 0) return std::nullopt;
    // seg5:0x110(seg5:0x110(seg5:0x314(s, 2500), d), q) [BYTES seg12:0x59a0-0x59c6]
    std::int32_t f = div32_or_zero(div32_or_zero(mul32(s, kFanObjectForce), dd), q);
    if (s < 0) f = div32_or_zero(add32(f, f), 3);  // `add ax, ax; adc dx, dx`, / 3 [BYTES seg12:0x59cc-0x59e4]
    VelocityStep v;
    v.vx = lo16(div32_or_zero(mul32(dx, f), dd));  // [BYTES seg12:0x59e7-0x5a0d]
    v.vy = lo16(div32_or_zero(mul32(dy, f), dd));  // [BYTES seg12:0x5a13-0x5a31]
    return v;
}

VelocityStep fan_shot_push(std::int32_t s, std::int16_t d, std::int16_t dx, std::int16_t dy, std::int16_t level) {
    const std::int16_t dd = d < kFanShotFloor ? kFanShotFloor : d;  // `cmp ax, 0x28; jge`
    // max(150·level, 3000) + 1500, 16-bit `imul` and `add` [BYTES seg12:0x5b04-0x5b12].
    std::int16_t k = mul16(level, 150);
    if (k < 3000) k = 3000;
    k = add16(k, 1500);
    const std::int32_t f = div32_or_zero(div32_or_zero(mul32(s, k), dd), 2);  // [BYTES seg12:0x5af5-0x5b36]
    VelocityStep v;
    v.vx = lo16(div32_or_zero(mul32(dx, f), dd));  // [BYTES seg12:0x5b39-0x5b60]
    v.vy = lo16(div32_or_zero(mul32(dy, f), dd));  // [BYTES seg12:0x5b63-0x5b8e]
    return v;
}

VelocityStep fan_dust_pull(std::int32_t s, std::int16_t d, std::int16_t dx, std::int16_t dy, std::int16_t level) {
    const std::int16_t dd = d < kFanShotFloor ? kFanShotFloor : d;  // `cmp ax, 0x28; jge` [BYTES seg12:0x5dfb-0x5e03]
    const std::int16_t lv = level > 10 ? std::int16_t{10} : level;  // `cmp ax, 0xa; jle`
    // 50000·(12 − level) in 32 bits (`sub cx, ax; sbb bx, dx`): at least 100000, never 0.
    const std::int32_t scale = mul32(kFanDustScale, sub32(12, lv));
    const std::int16_t e = sub16(kFanDustReach, dd);
    const std::int32_t q = add32(div32_or_zero(mul32(e, e), scale), 1);  // [BYTES seg12:0x5e2f-0x5e49]
    const std::int32_t force = mul32(s, q);                          // [BYTES seg12:0x5e4e]
    VelocityStep v;
    v.vx = lo16(div32_or_zero(mul32(dx, force), dd));  // [BYTES seg12:0x5e59-0x5e85]
    v.vy = lo16(div32_or_zero(mul32(dy, force), dd));  // [BYTES seg12:0x5e8b-0x5eb3]
    return v;
}

std::optional<std::int16_t> gun_recoil(std::int16_t heading_word, std::int16_t mass, std::int16_t mode) {
    // Mode 5: `mov ah, byte [..]; sub al, al`, lo8(h) << 8; mode 2: `shl ax, 7` [BYTES
    // seg12:0x613b-0x6141 seg12:0x61a3-0x61aa].
    const std::int16_t n = mode == kAimAway ? shl16(heading_word, 8) : shl16(heading_word, 7);
    if (mass == 0 || (n == -32768 && mass == -1)) return std::nullopt;
    return idiv16(n, mass);  // `cwd; idiv word [+0x44]`
}

}  // namespace is::world
