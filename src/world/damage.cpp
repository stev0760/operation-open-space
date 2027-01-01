// Damage (damage.h). Every site cites the listing it ports.
#include "world/damage.h"

#include "base/arith16.h"
#include "world/design_words.h"
#include "world/guard_scratch.h"
#include "world/pilot.h"
#include "world/ship_react.h"

namespace is::world {

namespace {

// The roster byte +0x34 + k of ship s's roster record (0 without one in the World) [DESIGN].
std::int16_t roster_byte(const World& w, const ShipRecord& s, int k) {
    if (s.roster_index < 0 || s.roster_index >= static_cast<int>(w.roster.size())) return 0;
    return w.roster[static_cast<std::size_t>(s.roster_index)].powerup[static_cast<std::size_t>(2 + k)];
}

// The system words +0x26 ... +0x2c. ADR 0014 decision 6: a repaired system can stand at 101;
// no routine of this file indexes a table with a system word (seg8:0x45e0 subtracts and
// compares, seg11:0x1d7c adds below 0x52), so none needs the 101 guard [DESIGN ADR 0014
// decision 6].

}  // namespace

// ---- seg8:0x45e0

namespace {

// What the steps of ship_damage share: the damage as it is scaled, and the attacker.
// `ships` has no first value, so that the compiler refuses a brace initialiser that forgets it.
// NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
struct ShipHit {
    // Read once, at the routine's start.
    World& w;
    WaveGlobals& g;
    CollideGlobals& c;
    const int ships;
    // The hit.
    std::int16_t d = 0;               // the damage
    std::int16_t avx = 0, avy = 0;    // the attacker's velocity
    std::int16_t ax = 0, ay = 0;      // the attacker's position
    std::int16_t akind = 0;           // 2 for a shot, else the attacker's size
};

// 2. A dead ship explodes early [BYTES seg8:0x461b-0x467c]
void hit_dead_ship(CollideCtx& x, const ShipHit& hit, int ship, const ShipRecord& S) {
    WaveGlobals& g = hit.g;
    CollideGlobals& c = hit.c;
    const int ships = hit.ships;
    if (!(x.collider_pool == ships && x.collider_rec == ship) && x.collider_pool != 11) {
        if (S.lockout.get() - 5500u < g.now) x.h.destroy(ships, ship);  // seg12:0x274a
    }
    if (g.inner_demon != 0) {
        c.left_mode = 6;
        x.h.seg18_633c();
    }
}

// 3. Scales the damage; the player's by the complexity, and it costs him rating
// [BYTES seg8:0x468a-0x4793]
void scale_damage(ShipHit& hit, int ship) {
    World& w = hit.w;
    WaveGlobals& g = hit.g;
    CollideGlobals& c = hit.c;
    hit.d = idiv16(mul16(hit.d, 7), 8);
    if (ship == g.player) {
        // [BYTES seg8:0x46a5-0x46b7], then the rating loss [BYTES seg8:0x46ba-0x4774]
        hit.d = idiv16(mul16(add16(w.complex_class, 6), hit.d), 8);
        std::int32_t r = static_cast<std::int32_t>(w.rating);
        const std::int32_t m = r > 35000 ? 35000 : r;
        if (w.player_game == 0) {
            r = static_cast<std::int32_t>(add32u(static_cast<std::uint32_t>(r), div32(mul32(m, hit.d), -4000)));
            if (r > 200000) r = static_cast<std::int32_t>(add32u(static_cast<std::uint32_t>(r), div32(mul32(r, hit.d), -6000)));
        } else {
            r = static_cast<std::int32_t>(add32u(static_cast<std::uint32_t>(r), div32(mul32(m, hit.d), -9000)));
        }
        w.rating = static_cast<std::uint32_t>(r);
    } else if (w.handover.demons_gate != 0 && ship == 1) {
        c.w8e30 = g.now + 20000u;  // [BYTES seg8:0x4776-0x4793]
    }
}

// 4. Reads the attacker DGROUP:0x943a / 0x943c; a shot's owner is answered by the ship it hit
// [BYTES seg8:0x4797-0x488c]
void read_attacker(CollideCtx& x, ShipHit& hit, int ship) {
    World& w = hit.w;
    WaveGlobals& g = hit.g;
    CollideGlobals& c = hit.c;
    const int ships = hit.ships;
    if (x.collider_pool == 0x1e) {
        const ShotSlotView sh = x.h.shot(w, x.collider_rec);
        hit.avx = sh.vx, hit.avy = sh.vy, hit.ax = sh.x, hit.ay = sh.y;
        hit.akind = 2;
        // seg4:0x5e8e(damaged ship [bp+8], owner, d, 1): the damaged ship first, pushed from AX =
        // [bp+8] (s3-contact-verify.md claim 4) [BYTES seg8:0x47d1-0x47e4].
        if (sh.owner_pool == ships && sh.owner_rec != ship) attack_reaction(x, ship, sh.owner_rec, hit.d, 1);
        if (sh.owner_pool == ships && sh.owner_rec == g.player && player_flies(w.play_mode) && ship != g.player) {
            c.hit_pool = static_cast<std::int16_t>(ships);
            c.hit_rec = static_cast<std::int16_t>(ship);
            c.hit_time = g.now;
        }
    } else {
        const ObjectRecord& X = obj(w, x.collider_pool, x.collider_rec);
        hit.avx = X.vx, hit.avy = X.vy, hit.ax = X.x, hit.ay = X.y;
        hit.akind = X.size;  // [bp-0xc]: the attacker's +0x22, which the shot rules test for 2
        hit.d = idiv16(mul16(hit.d, 3), 4);
        if (g.wave_kind == kRaceWave && x.collider_pool == 0xe) hit.d = idiv16(hit.d, 2);
    }
}

// 6. The side of the ship the hit came from turns it left or right [BYTES seg8:0x48c1-0x4948]
void turn_from_hit(const ShipHit& hit, ObjectRecord& O) {
    const std::int16_t p10 = sub16(hit.avx, mul16(O.vx, 10));
    const std::int16_t pe = sub16(mul16(O.vy, 10), hit.avy);
    const std::int16_t hs = idiv16(O.size, 2), ha = idiv16(hit.akind, 2);
    const std::int16_t p14 = add16(sub16(sub16(ha, hs), O.x), hit.ax);
    const std::int16_t p12 = sub16(add16(ha, sub16(O.y, hs)), hit.ay);
    const std::int32_t cross = static_cast<std::int32_t>(static_cast<std::uint32_t>(static_cast<std::int32_t>(p12) * p10) -
                                                         static_cast<std::uint32_t>(static_cast<std::int32_t>(p14) * pe));
    O.angle = cross > 0 ? std::int16_t{1} : std::int16_t{-1};
}

// 8. The mode factor: what a shielded, a cloaked and a plain ship take of the damage
// [BYTES seg8:0x4968-0x49b8]
void store_mode_damage(const ShipHit& hit, const ShipRecord& S, ObjectRecord& O) {
    std::int16_t v = 0;
    if (S.shielded != 0) {
        v = idiv16(shl16(hit.d, 2), 3);
        if (v < 1) v = 1;
    } else if (S.cloaked != 0) {
        v = mul16(hit.d, 3);
        if (v < 2) v = 2;
    } else {
        v = add16(hit.d, hit.d);
        if (v < 1) v = 1;
    }
    O.damage = v;
}

// 10. The four systems lose their shares of the damage [BYTES seg8:0x49e4-0x4b1c]
void damage_systems(const ShipHit& hit, ShipRecord& S, const ObjectRecord& O, const DamageDesign& D) {
    World& w = hit.w;
    for (int k = 0; k < 4; ++k) {
        std::int16_t q = 0;
        if (hit.akind == 2) {
            q = div16_or_zero(O.damage, D.shot_div[static_cast<std::size_t>(k)]);
            if (S.roster_index != -1)
                q = idiv16(mul16(q, sub16(10, roster_byte(w, S, k))), 10);
        } else {
            q = div16_or_zero(O.damage, D.hit_div[static_cast<std::size_t>(k)]);
            if (S.roster_index != -1)
                q = idiv16(mul16(q, sub16(20, mul16(3, roster_byte(w, S, k)))), 20);
        }
        if (q < 1) q = 1;
        S.roster_word(k) = sub16(S.roster_word(k), q);
    }
    for (int k = 0; k < 4; ++k)
        if (S.roster_word(k) < 0) S.roster_word(k) = 0;
}

// 11. The wings: both go with the special system, one when it is weak [BYTES seg8:0x4b1e-0x4c61]
void damage_wings(CollideCtx& x, const ShipHit& hit, int ship, ShipRecord& S, const ObjectRecord& O, const DamageDesign& D) {
    World& w = hit.w;
    const int ships = hit.ships;
    const bool wing_ship = D.lamp_row[3] == 3;
    const std::uint8_t wing0 = S.wing0;
    const std::uint8_t wing1 = S.wing1;
    if (S.special_health == 0 && wing_ship) {
        if (wing1 != 0 || wing0 != 0) {
            S.shield_step = 0;
            S.shielded = 0;
            if (S.wing1 != 0) tear_wing(x, ship, 1);
            if (S.wing0 != 0) tear_wing(x, ship, 0);
            S.w20 = sub16(D.cell_side, 14);
            S.w22 = 7;
            if (S.barrels > 1) S.barrels = 1;
            S.barrel0_alive = 1;
        }
    } else if (S.special_health < 50 && wing_ship && wing0 != 0 && wing1 != 0) {
        S.shield_step = 0;
        S.shielded = 0;
        if (O.angle == 1) {
            tear_wing(x, ship, 1);
            if (S.barrels == 2) {
                S.barrel0_alive = 1;
                S.barrel1_alive = 0;
            }
        } else {
            tear_wing(x, ship, 0);
            if (S.barrels == 2) {
                S.barrel1_alive = 1;
                S.barrel0_alive = 0;
            }
        }
        obj(w, ships, ship).angle = 0;
    }
}

// 13. Death: the ship goes, and its defenders turn on the killer [BYTES seg8:0x4c95-0x4d41]
void destroy_ship(CollideCtx& x, const ShipHit& hit, int ship) {
    const int ships = hit.ships;
    x.h.ship_destroyed(ships, ship);  // seg16:0x8e4
    // The defenders owned by the ship go to state 15 on the killer (defenders.h
    // defenders_owner_died) [BYTES seg8:0x4cd1-0x4d3c]
    DeathCredit credit;  // [BYTES seg8:0x4cd8-0x4cf4 seg8:0x4d1f-0x4d38]
    if (x.collider_pool == 0x1e) {
        const ShotSlotView sh = x.h.shot(x.w, x.collider_rec);  // +0x7a / +0x7c
        credit = DeathCredit{true, sh.owner_pool, sh.owner_rec};
    } else if (x.collider_pool == 6) {
        const MissileSlot& m = x.w.pools.missile(x.collider_rec);  // DGROUP:0x66e8 / 0x66ea (records.h)
        credit = DeathCredit{true, m.launcher_pool, m.launcher_rec};
    }
    defenders_owner_died(x.w, defender_table(x.w), ships, ship, credit);
}

}  // namespace

std::int16_t ship_damage(CollideCtx& x, int pool, int ship, std::int16_t d) {
    (void)pool;  // the routine reads the ship pool DGROUP:0x9324, not [bp+6]
    World& w = x.w;
    WaveGlobals& g = x.g;
    CollideGlobals& c = x.c;
    const int ships = g.ship_pool;
    ShipHit hit{w, g, c, ships};
    hit.d = d;
    ShipRecord& S = ship_at(w, ship);
    // 1. No damage [BYTES seg8:0x45f4-0x4614]
    if (S.held_by_ambulance == 1 && g.inner_demon == 0) return 0;
    if (ship == g.player && c.god_mode != 0) return 0;
    if (S.alive == 0) {
        hit_dead_ship(x, hit, ship, S);
        return 0;
    }
    const int n = S.design_index;  // [BYTES seg8:0x4683]
    const DamageDesign D = x.h.design(w, n);
    scale_damage(hit, ship);
    read_attacker(x, hit, ship);
    ObjectRecord& O = obj(w, ships, ship);
    // 5. The last hit [BYTES seg8:0x48aa-0x48bd]
    set_ship_d(S, pw::kGuessX, static_cast<std::uint16_t>(O.x) | (static_cast<std::uint32_t>(static_cast<std::uint16_t>(O.y)) << 16));
    S.guess_time.set(g.now);
    turn_from_hit(hit, O);
    // 7. The bounce sound [BYTES seg8:0x494e-0x4960]
    if (c.bounce_sound != 0) x.h.sound(7, ships, ship, 1);
    store_mode_damage(hit, S, O);
    // 9. The design's hit sound through seg10:0x7944 [BYTES seg8:0x49bc-0x49dc]. The ship set-up
    // writes SHP +0x1f into both the design word and object +0x42 [BYTES seg14:0x1e2d
    // seg14:0x20d3]; with no design word in the World the port reads the object's [DESIGN].
    if (c.bounce_sound == 0) x.h.design_sound(D.hit_sound != 0 ? D.hit_sound : O.hit_sound, ships, ship, 1);
    damage_systems(hit, S, O, D);
    damage_wings(x, hit, ship, S, O, D);
    // 12. The thruster out [BYTES seg8:0x4c67-0x4c8f]
    if (S.thruster_health == 0 && D.lamp_row[2] == 2 && S.thrusting != 0) {
        S.thrusting = 0;
        x.h.flame_off(ship);  // seg13:0x6716
    }
    if (S.engine_health < 1 && !(x.collider_pool == ships && x.collider_rec == ship) && x.collider_pool != 11) {
        destroy_ship(x, hit, ship);
        return 1;
    }
    // 14. Otherwise [BYTES seg8:0x4d43-0x4d52]
    c.bounce_sound = 0;
    rate_ship(w, ship);  // seg13:0x33d6
    return 0;
}

// ---- seg8:0x2cd8

int wing_tear_head(World& w, ShipRecord& S, int side, std::uint32_t now, std::int16_t shp_loaded, int size_level) {
    S.refresh_at.set(now - 10000u);  // [BYTES seg8:0x2cee-0x2d05]
    // [bp-4], ordinal 15's side: 1 when wing +0xac goes (s5-sheet-verify.md claim 1) [BYTES
    // seg8:0x2cea seg8:0x2d09-0x2d1e].
    int cut = 0;
    if (side == 0) {
        S.wing0 = 0;                 // [BYTES seg8:0x2d0e]
        cut = 1;                     // [BYTES seg8:0x2d12]
    } else {
        S.wing1 = 0;                 // [BYTES seg8:0x2d1e]
    }
    // The design recompute while the MASTER.SHP block DGROUP:0x95a6 is not loaded (always in a
    // wave): D again from the body byte, the value seg14:0x1b84 stored outside seg18 mode
    // (s5-sheet-verify.md claims 4, 5) [BYTES seg8:0x2d23-0x2d91].
    if (shp_loaded == 0) design_band_recompute(w, S.design_index, size_level);
    return cut;
}

void tear_wing(CollideCtx& x, int ship, int side) {
    World& w = x.w;
    ShipRecord& S = ship_at(w, ship);
    const int cut = wing_tear_head(w, S, side, x.g.now, x.c.shp_loaded, x.g.size);
    const bool make_debris = w.restored == 0;  // DGROUP:0x92e4 [BYTES seg8:0x2d96]
    (void)side;
    if (make_debris) wing_taunts(x, ship);  // [BYTES seg8:0x2d96-0x2e5b] (ship_react.h)
    // The picture: the debris entry with ordinal 15's flag set, or the cut alone; sound 0x6a
    // only after a debris entry [BYTES seg8:0x2e5d seg8:0x33c2 seg8:0x33cd seg8:0x343d-0x3482]
    // (s5-sheet-verify.md claims 2, 10).
    if (x.h.wing_picture(ship, cut, make_debris)) x.h.sound(0x6a, x.g.ship_pool, ship, 1);
}

// ---- seg7:0x5090

std::int16_t rock_damage(CollideCtx& x, int pool, int rec, std::int16_t d) {
    World& w = x.w;
    WaveGlobals& g = x.g;
    const CollideGlobals& c = x.c;
    // The guard on the last collision's B party (s1-hit-verify.md 25, CORRECTED): the word
    // DGROUP:0x9406 + 2·B pool, for a gun hit (B = (30, j)) the collision word eA DGROUP:0x9442
    // (s2-gun.md 6.1, claim 58) [BYTES seg7:0x509f-0x50b0]
    const std::int16_t in_use = in_use_word(x, c.b_pool);
    if (in_use < c.b_rec) return 0;
    const int rocks = g.rock_pool;
    if (pool != rocks || d <= 1) {  // [BYTES seg7:0x50b3-0x50c1 seg7:0x563d-0x5652]
        ObjectRecord& r = obj(w, pool, rec);
        r.damage = add16(r.damage, d);
        return 0;
    }
    d = idiv16(mul16(d, 3), 2);  // [BYTES seg7:0x50c5-0x50ce]
    const std::int16_t old_heat = static_cast<std::int8_t>(obj(w, pool, rec).flame);
    // The heat, unless B is a pool-5 object of mass 200 [BYTES seg7:0x50e7-0x5131]
    if (!(c.b_pool == g.pool5 && obj(w, c.b_pool, c.b_rec).mass == 0xc8)) {
        ObjectRecord& r = obj(w, pool, rec);
        std::int16_t hv = add16(idiv16(d, 4), static_cast<std::int8_t>(r.flame));
        if (hv > 9) hv = 9;
        r.flame = static_cast<std::uint8_t>(hv);
    }
    {
        ObjectRecord& r = obj(w, pool, rec);
        r.cool_at.set(g.now + 3000u);           // [BYTES seg7:0x5135-0x5154]
        r.damage = add16(r.damage, d);      // [BYTES seg7:0x5163]
        if (r.damage <= r.max_damage || !(old_heat > 6 || g.inner_demon != 0)) {  // [BYTES seg7:0x5171-0x5184]
            r.damage = add16(r.damage, d);  // [BYTES seg7:0x564e]
            return 0;
        }
        if (r.mass == 0x15e) {  // a small rock [BYTES seg7:0x5196-0x51b7]
            x.h.destroy(pool, rec);   // seg12:0x274a
            x.h.recount_in_use(pool, -1);  // seg7:0x2080
            return 1;
        }
        // A big rock splits [BYTES seg7:0x51bd-0x5219]
        obj(w, rocks, rec).state = 1;
        x.h.erase(r.scr_x, r.scr_y, r.size, r.size);
        x.h.sound(0x45, rocks, rec, 1);
    }
    const int sz = g.size & 0x1f;
    int n = 0;  // [bp-0xa]
    for (int k = 0; k < 3; ++k) {  // [BYTES seg7:0x5297-0x52b3]
        for (int j = 0; j < 0x7e; ++j) {
            if (w.pools.allocated(rocks) <= j) {
                // A new record like the template [BYTES seg7:0x52c6-0x542f]
                w.pools.grow_to(rocks, static_cast<std::int16_t>(j));
                ObjectRecord& t = obj(w, rocks, j);
                t.blast_size = g.inner_demon != 0 ? 5 : 9;
                t.hit_sound = 8;
                t.radar_brush = 4;
                t.radar_color.set(0x00c0c0c0);
                t.on_damage.set(kDamageRock);
                t.capturable = 0;
                t.fixed = 0;
                t.owner_pool = -1;
                t.gap = sar16(shl16(5, sz), 1);
                t.src_y = t.gap;
                t.vanish_state = 0;
                t.state = 1;
                w.pools.set_in_use(rocks, static_cast<std::int16_t>(j + 1));
            }
            ObjectRecord& s = obj(w, rocks, j);
            if (s.state == 0) continue;  // [BYTES seg7:0x5444]
            // The small rock (s1-death.md 5) [BYTES seg7:0x544d-0x5611]
            ++n;
            s.mass = 0x15e;
            s.size = sar16(shl16(0x16, sz), 1);
            s.extent = 0xa8;
            s.vanish_state = 0;
            s.gap = sar16(shl16(4, sz), 1);
            s.src_y = s.gap;
            if (g.size == 0 && g.inner_demon != 0) s.size = idiv16(add16(s.size, s.size), 3);
            if (g.size == 2 && w.small_rocks_aliased != 0) s.gap = 4, s.src_y = 4;
            if (g.size == 1 && (w.small_rocks_aliased != 0 || g.inner_demon != 0)) s.gap = 2, s.src_y = 2;
            if (g.size == 0 && (w.small_rocks_aliased != 0 || g.inner_demon != 0)) s.gap = 1, s.src_y = 1;
            s.radar_draw.set(kRadarSmall);
            s.max_damage = g.inner_demon != 0 ? 100 : 300;
            s.damage = 0;
            s.flame = 9;
            // The offsets 8·(0, -10), 8·(15, 12), 8·(-15, 13) from the parent record as it stands
            // after the previous small rock, which may have landed in it (core.md Rocks, C079)
            // [BYTES seg7:0x5616-0x5632 seg7:0x521b-0x5280]
            static constexpr std::int16_t kOff[3][2] = {{0, -10}, {15, 12}, {-15, 13}};
            const int o = n <= 3 ? n - 1 : 2;
            const ObjectRecord& parent = obj(w, pool, rec);
            const std::int16_t px = parent.x, py = parent.y;
            ObjectRecord& s2 = obj(w, rocks, j);
            s2.x = add16(shl16(kOff[o][0], 3), px);
            s2.y = add16(shl16(kOff[o][1], 3), py);
            s2.state = 0;
            break;
        }
    }
    return 1;  // [BYTES seg7:0x51b7]
}

// ---- seg7:0x233c, seg7:0x26c4, seg7:0x2768

namespace {
IconRecord& icon_at(World& w, int rec) { return icon_or_scratch(w, rec, guard_scratch(w).damage_icon); }
}  // namespace

std::int16_t icon_damage(CollideCtx& x, int pool, int rec, std::int16_t d) {
    (void)pool;  // the routine reads pool 0 (DGROUP:0x1df8) [BYTES seg7:0x2360]
    World& w = x.w;
    const IconRecord& ic = icon_at(w, rec);
    ObjectRecord& O = obj(w, 0, rec);
    const auto heat = [&]() { return static_cast<std::int8_t>(O.flame); };
    // [BYTES seg7:0x234b-0x2372]
    if (ic.effect_countdown == 0 && heat() != -100 && heat() != -2) {
        std::int16_t v = add16(mul16(d, 3), O.damage);  // [BYTES seg7:0x2375-0x2386]
        if (v > 0xd3) v = 0xd3;
        O.damage = v;
        w.dir().set_word(nav::kDirIconDamage + 2 * static_cast<std::size_t>(rec), O.damage);  // [BYTES seg7:0x2390-0x23a5]
        std::int16_t gap = O.gap, side = O.size;  // [bp-6], [bp-4] [BYTES seg7:0x23b0-0x23bb]
        if (O.damage > 0 && heat() >= 0) {        // [BYTES seg7:0x23be-0x23ca]
            CrackPlan p;
            p.rec = rec;
            p.scaled = d != 0;  // seg10:0x6308(-1, -1, bitmap) [BYTES seg7:0x23f7]
            if (d == 0) gap = 6, side = 0x20;  // [BYTES seg7:0x2404]
            p.gap = gap;
            p.side = side;
            p.frame = idiv16(O.damage, 0x46);  // [BYTES seg7:0x2420-0x242a]
            p.dest_x = add16(mul16(add16(gap, side), static_cast<std::int16_t>(rec)), gap);  // [BYTES seg7:0x2433-0x243c]
            p.dest_y = gap;
            p.src_merge_x = mul16(add16(p.frame, 3), side);  // [BYTES seg7:0x244e-0x2455]
            p.src_and_x = mul16(p.frame, side);              // [BYTES seg7:0x2479-0x247c]
            x.h.icon_crack(p);
            if (d != 0 && ic.flame_frame == 0) x.h.sound(0x12, 0, rec, 1);  // [BYTES seg7:0x24a6-0x24c0]
        }
        // [BYTES seg7:0x24c8-0x24f8]
        if (d != 0 && (O.damage > 0xd0 || heat() < 0)) {
            icon_shatter(x, rec);
            return 1;
        }
    }
    x.h.refresh_object(0, rec);  // seg7:0x65aa(0, rec) [BYTES seg7:0x24fa-0x2506]
    return 0;
}

void icon_shatter(CollideCtx& x, int rec) {
    World& w = x.w;
    {
        ObjectRecord& O = obj(w, 0, rec);
        O.damage = -1;  // [BYTES seg7:0x26d8]
        w.dir().set_word(nav::kDirIconDamage + 2 * static_cast<std::size_t>(rec), O.damage);  // [BYTES seg7:0x26e5-0x26f7]
    }
    x.h.sound(0x1f, 0, rec, 1);  // [BYTES seg7:0x26fc-0x2705]
    icon_fragments(x, rec);      // [BYTES seg7:0x2711]
    obj(w, 0, rec).state = 1;    // [BYTES seg7:0x2719]
    x.h.refresh_object(0, rec);  // seg7:0x65aa(0, rec) [BYTES seg7:0x2725]
    const ObjectRecord& O = obj(w, 0, rec);
    const std::int16_t side = sprite_side(0x20, x.g.size & 0x1f);  // [BYTES seg7:0x273c-0x2745]
    x.h.erase(O.scr_x, O.scr_y, side, side);  // PatBlt BLACKNESS [BYTES seg7:0x274d]
    x.h.icon_gone(rec, 0);                    // seg7:0x5ae8(rec, 0) [BYTES seg7:0x2758]
}

void icon_fragments(CollideCtx& x, int rec) {
    World& w = x.w;
    const int sz = x.g.size & 0x1f;
    const std::int16_t piece = sprite_side(0x14, sz);  // [bp-0xa] local_c
    const std::int16_t gap = sprite_side(6, sz);       // local_12 = local_e
    const std::int16_t cell = sprite_side(0x20, sz);   // local_10
    icon_at(w, rec).shattered = 1;  // DGROUP:0x57c1 + 0x23·rec [BYTES seg7:0x2799]
    std::array<int, 4> r4{};
    for (int k = 0; k < 4; ++k) {
        int r = 0;
        bool found = false;
        // The first pool-1 record of `state` != 0 is reused [BYTES seg7:0x27b1-0x2840]
        for (; r < w.pools.allocated(1); ++r) {
            ObjectRecord& f = obj(w, 1, r);
            if (f.state != 0) {
                f.state = 0;
                f.damage = 0;
                found = true;
                break;
            }
        }
        if (!found) {
            // Appended: the allocated count r + 1, GlobalReAlloc(GMEM 0x42), the fields of
            // s2-gun-verify.md 60 [BYTES seg7:0x2842-0x2938]
            w.pools.grow_to(1, static_cast<std::int16_t>(r));
            ObjectRecord& f = obj(w, 1, r);
            f.size = piece;
            f.extent = 0xa0;
            f.gap = gap;
            f.mass = 0x3c;
            f.hit_sound = 0x12;
            f.radar_color.set(0x00808000);
            f.max_damage = 0xe;
            f.state = 1;
            f.on_destroy.set(kDestroyPickup);   // seg7:0x2e02
            f.radar_draw.set(kRadarSmall);      // seg11:0x3914
            f.on_damage.set(kDamageGeneric);    // seg7:0x2652
            f.capturable = 0;
            f.damage = 0;
            f.state = 0;
            f.owner_pool = -1;
            f.src_y = f.gap;
            f.vanish_state = 0;
        }
        // The bitmap DGROUP:0x4e94 + 2r and the maps [BYTES seg7:0x29ce-0x2a20 seg7:0x2c84-0x2cb4]
        x.h.fragment_bitmap(r, add16(add16(gap, gap), piece));
        if (r >= 0 && r < static_cast<int>(w.fragment_icon.size()))
            w.fragment_icon[static_cast<std::size_t>(r)] = static_cast<std::int16_t>(rec);  // DGROUP:0x6038
        if (rec >= 0 && rec < kIconRecords)  // DGROUP:0x57c3 + 0x23·rec + k
            w.icons[static_cast<std::size_t>(rec)].fragment[static_cast<std::size_t>(k)] = static_cast<std::uint8_t>(r);
        r4[static_cast<std::size_t>(k)] = r;
        if (w.pools.in_use(1) <= r) w.pools.set_in_use(1, static_cast<std::int16_t>(r + 1));  // [BYTES seg7:0x2cb6]
    }
    // The pictures [BYTES seg7:0x2a20-0x2c82]
    FragmentPlan p;
    p.icon = rec;
    p.rec = r4;
    p.side = add16(add16(gap, gap), piece);
    p.piece_at = gap;
    p.piece = piece;
    p.quad_at = add16(sprite_side(2, sz), gap);
    p.quad = sub16(piece, sprite_side(4, sz));
    const std::int16_t base = mul16(add16(gap, cell), static_cast<std::int16_t>(rec));
    const std::int16_t three = sprite_side(3, sz);
    p.src_x = {add16(add16(base, three), gap), add16(add16(base, idiv16(cell, 2)), gap),
               add16(add16(base, three), gap), add16(add16(base, gap), piece)};
    p.src_y = {add16(three, gap), add16(three, gap), add16(gap, piece), add16(gap, piece)};
    x.h.fragment_pictures(p);
    // Positions and velocities [BYTES seg7:0x2cc0-0x2df4]
    static constexpr std::int16_t kDx[4] = {0, 176, 0, 176}, kDy[4] = {0, 0, 176, 176};
    static constexpr std::int16_t kVx[4] = {-10, 20, -10, 10}, kVy[4] = {-10, -10, 20, 10};
    for (int k = 0; k < 4; ++k) {
        const ObjectRecord I = obj(w, 0, rec);
        ObjectRecord& f = obj(w, 1, r4[static_cast<std::size_t>(k)]);
        f.x = add16(I.x, kDx[k]);
        f.y = add16(I.y, kDy[k]);
        f.vx = add16(I.vx, kVx[k]);
        f.vy = add16(I.vy, kVy[k]);
    }
}

// ---- seg11:0x1d7c

void auto_repair(World& w, RepairState& r, CollideHost& h) {
    if (r.due >= w.frames) return;  // [BYTES seg11:0x1d8a-0x1d97]
    r.due = w.frames + 180u;        // [BYTES seg11:0x1d9b-0x1da4]
    for (int i = 0; i <= w.last_ship && i < kShipCount; ++i) {
        std::int16_t& cd = r.countdown[static_cast<std::size_t>(i)];
        if (cd <= 0) {  // the reload [BYTES seg11:0x1e75-0x1e97]
            std::int16_t v = add16(idiv16(obj(w, w.roles.ships, i).mass, -75), 9);
            if (v < 1) v = 1;
            cd = v;
            continue;
        }
        ShipRecord& S = w.ships[static_cast<std::size_t>(i)];
        const DamageDesign D = h.design(w, S.design_index);
        // [BYTES seg11:0x1eb2-0x1ee5]
        if (D.repair != 0 && (i == w.player || w.inner_demon == 0) && S.fuel > 0x5a) {
            for (int k = 0; k < 4; ++k) {  // [BYTES seg11:0x1db0-0x1e41]
                if (D.lamp_row[static_cast<std::size_t>(k)] == -1) continue;
                std::int16_t& hv = S.roster_word(k);
                if (hv >= 0x52) continue;
                if (k == 3 && (hv == 0 || hv == 0x32)) continue;
                hv = add16(hv, (i == w.player && k != 3) ? 2 : 1);
                if (w.kind == kRaceWave) hv = add16(hv, 1);
                S.fuel = sub16(S.fuel, 2);
            }
        }
        // The gun's extra interval [BYTES seg11:0x1e44-0x1e66]
        std::int16_t t = shl16(sub16(0x4b, S.gun_health), 2);
        if (t < 0x1b) t = 0x1b;
        S.gun_interval.set(static_cast<std::uint32_t>(static_cast<std::int32_t>(idiv16(t, 0x1b))));
        cd = sub16(cd, 1);  // [BYTES seg11:0x1e6f]
    }
}

}  // namespace is::world
