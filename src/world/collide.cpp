// Collisions (collide.h). Every site cites the listing it ports.
#include "world/collide.h"

#include "base/arith16.h"
#include "world/bounce.h"
#include "world/damage.h"
#include "world/design_words.h"
#include "world/effects.h"
#include "world/fuel_balls.h"
#include "world/guard_scratch.h"
#include "world/hazard_blocks.h"
#include "world/missile.h"
#include "world/pilot.h"
#include "world/pods.h"
#include "world/race.h"
#include "world/relations.h"
#include "world/roster_build.h"
#include "world/ship_react.h"
#include "world/tank.h"

namespace is::world {

namespace {

// The screen point of an object: (+0x00, +0x02) while `on_screen`, else seg8:0x29ea of its
// world position [BYTES seg8:0x6d83 seg8:0x6dad seg8:0x565b seg8:0x568f].
ScreenPoint screen_of(CollideCtx& x, const ObjectRecord& o) {
    if (o.on_screen != 0) return {o.scr_x, o.scr_y};
    return world_to_screen(x.view, o.x, o.y, x.g.wave_kind, x.w.race.phase, x.g.inner_demon);
}

template <typename T, std::size_t N>
T& entry(std::array<T, N>& a, int k, T& scratch) {
    if (k < 0 || k >= static_cast<int>(N)) return scratch = T{};
    return a[static_cast<std::size_t>(k)];
}

// The two words of the World and the flight globals that stand for one DGROUP word.
void set_amb_state(CollideCtx& x, std::int16_t v) {
    x.w.amb_state = v;
    x.g.amb_state = v;
}

}  // namespace

// ---- record access

namespace {
// Whether the pools hold record (pool, rec), and whether i is one of the eight ships; an index
// outside is logged once.
bool in_pools(const World& w, int pool, int rec) {
    if (pool < 0 || pool >= kPoolCount || rec < 0 || rec >= w.pools.records(pool)) {
        static LogOnce once;
        guard_todo(once, "an object record outside its pool reads a scratch record", "DGROUP:0x1df8");
        return false;
    }
    return true;
}
bool in_ship_table(int i) {
    if (i < 0 || i >= kShipCount) {
        static LogOnce once;
        guard_todo(once, "a ship record outside the eight reads a scratch record", "DGROUP:0x7090");
        return false;
    }
    return true;
}
}  // namespace

ObjectRecord& obj(World& w, int pool, int rec) {
    if (!in_pools(w, pool, rec)) return guard_scratch(w).contact_object = ObjectRecord{};
    return w.pools.rec(pool, rec);
}
const ObjectRecord& obj(const World& w, int pool, int rec) {
    static const ObjectRecord zero{};
    return in_pools(w, pool, rec) ? w.pools.rec(pool, rec) : zero;
}

ShipRecord& ship_at(World& w, int i) {
    if (!in_ship_table(i)) return guard_scratch(w).contact_ship = ShipRecord{};
    return w.ships[static_cast<std::size_t>(i)];
}
const ShipRecord& ship_at(const World& w, int i) {
    static const ShipRecord zero{};
    return in_ship_table(i) ? w.ships[static_cast<std::size_t>(i)] : zero;
}

DamageDesign design_from_world(const World& w, int n) {
    DamageDesign d;
    if (n < 0 || n >= kShipCount) return d;
    const DesignRating& r = w.design_ratings[static_cast<std::size_t>(n)];
    // The shot divisors +0x08 ... +0x0e (s/4, s/4, s/5, s/5 by lamp) that seg14:0x1b84 writes
    // [BYTES seg14:0x1cae-0x1cde], seg8:0x45e0's selector-2 row [BYTES seg8:0x4a1e]
    // (s3-contact.md D2, verified claims 5, 6).
    d.shot_div = r.shot_div;
    d.hit_div = {r.armor4a, r.armor5a, r.armor4b, r.armor5b};
    d.lamp_row = {0, 1, 2, r.special};
    // +0x2e, the hit sound SHP word +0x1f [BYTES seg14:0x1e18 seg14:0x1e1e] (D3), and +0x38, the
    // team word the roster's seg14:0x1430 writes (roster_build.h design_team) (D4).
    d.hit_sound = r.hit_sound;
    d.team = design_team(w, n);
    d.captures = r.captures;
    d.repair = r.repair;
    // Design words +0x2a (the body's unscaled cell side) and +0x3c (D) as the sheet build and the
    // ship set-up wrote them (design_words.h) [BYTES seg14:0xba9 seg14:0xd94 seg14:0x2070-0x208b]:
    // the second wing of core-0001 sets ship word +0x20 = +0x2a - 14 = 33 - 14 = 19 for the
    // TRANSFORMER [ORACLE core-0001], and core-0006 the same 19 for the SKY TALON [ORACLE
    // core-0006] (s5-sheet-verify.md claims 40, 41).
    const DesignWordSet& dw = design_words(w, n);
    d.cell_side = dw.cell_side;
    d.wing_band = dw.wing_band;
    return d;
}

// ---- the words past the in-use counts, the weapon words

std::int16_t in_use_word(const CollideCtx& x, int pool) {
    if (pool >= 0 && pool < kPoolCount) return x.w.pools.in_use(pool);
    // DGROUP:0x9406 + 2·pool for pool 21 ... 31 [BYTES DGROUP:0x9430-0x9444 seg7:0x509f-0x50ac]
    switch (pool) {
    case 21: return x.w.effect_count;  // DGROUP:0x9430
    case 22: return x.w.violence;  // DGROUP:0x9432
    case 23: return x.w.last_effect;  // DGROUP:0x9434
    case 24: return x.c.dB;        // DGROUP:0x9436
    case 25: return x.c.dA;        // DGROUP:0x9438
    case 26: return x.collider_pool;  // DGROUP:0x943a
    case 27: return x.collider_rec;  // DGROUP:0x943c
    case 28: return x.c.hit_pool;  // DGROUP:0x943e
    case 29: return x.c.hit_rec;   // DGROUP:0x9440
    case 30: return x.c.eA;        // DGROUP:0x9442 (a gun hit's B pool)
    case 31: return x.c.eB;        // DGROUP:0x9444
    default: return 0;             // [OPEN]
    }
}

// The words are the World's one mutable copy DGROUP:0x2f54, missile.h MissileState::words, which the
// program fills from hud::WeaponTable at each game's entry and seg10:0x533a writes W(w)-4 into.
std::int16_t weapon_word(const World& world, int w, int off) { return missile_state(world).words.word(w, off); }

// ---- tables

namespace {
// DGROUP:0xb0e and DGROUP:0xb38, 21 words each [BYTES DGROUP:0xb0e DGROUP:0xb38].
constexpr std::int16_t kKillPoints[kPoolCount] = {1000, 600, 1200, 900, 200, 0, 1000, 0, 3400, 500, 500,
                                                  0, 0, 5000, 0, 0, 0, 0, 0, 0, 0};
constexpr std::int16_t kKillWeight[kPoolCount] = {1, 1, 1, 2, 0, 0, 0, 0, 4, 3, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0};
}  // namespace

std::int16_t kill_points(int pool) { return pool >= 0 && pool < kPoolCount ? kKillPoints[pool] : 0; }
std::int16_t kill_weight(int pool) { return pool >= 0 && pool < kPoolCount ? kKillWeight[pool] : 0; }

// ---- seg8:0x2bbe

ScreenPoint screen_to_world(const ViewState& v, std::int16_t x, std::int16_t y, std::int16_t inner_demon) {
    if (inner_demon != 0) return {x, y};  // seg8:0x2c7d [OPEN]
    // The origin, moved into the world when negative [BYTES seg8:0x2bd6-0x2c01]
    std::int16_t x0 = v.x0, y0 = v.y0;
    if (x0 < 0) x0 = add16(x0, shl16(kWorldCells, 3));
    if (y0 < 0) y0 = add16(y0, shl16(kWorldCells, 3));
    // The pixels before the view come off first [DESIGN ADR 0006 decision 6]; then (x << s) sign-extended
    // plus the origin, 32-bit [BYTES seg8:0x2c04-0x2c32]
    const std::int16_t vx = sub16(x, view_margin(v.play_w, v.shift));
    const std::int16_t vy = sub16(y, view_margin(v.play_h, v.shift));
    const int s = v.shift & 0x1f;
    std::int32_t X = static_cast<std::int32_t>(x0) + shl16(vx, s);
    std::int32_t Y = static_cast<std::int32_t>(y0) + shl16(vy, s);
    const std::int32_t W = shl16(kWorldCells, 3);
    if (X > W) X -= W;  // signed 32-bit compare [BYTES seg8:0x2c3c-0x2c48]
    if (Y > W) Y = static_cast<std::int32_t>((static_cast<std::uint32_t>(Y) & 0xffff0000u) |
                                             (static_cast<std::uint16_t>(Y - W)));  // low word only [BYTES seg8:0x2c51-0x2c5d]
    return {lo16(X), lo16(Y)};
}

// ---- seg8:0x50aa

namespace {

// The caller's square DGROUP:0x5160 and the search box DGROUP:0x5148 round it [BYTES seg8:0x5132-0x5198 seg8:0x5224-0x5294].
void set_search_box(CollideCtx& x, const ObjectRecord& o) {
    CollideGlobals& c = x.c;
    c.square = rect16(o.scr_x, o.scr_y, add16(o.scr_x, o.size), add16(o.scr_y, o.size));
    const int sz = x.g.size & 0x1f;
    const std::int16_t h = sar16(shl16(0x46, sz), 1), q = sar16(shl16(0xf, sz), 1);
    c.box = rect16(sub16(o.scr_x, h), sub16(o.scr_y, h), add16(add16(o.scr_x, o.size), q),
                   add16(add16(o.scr_y, o.size), q));
}

// An object's screen point made anew: one off the screen has none of this frame.
void project(const CollideCtx& x, ObjectRecord& o) {
    const ScreenPoint p = world_to_screen(x.view, o.x, o.y, x.g.wave_kind, x.w.race.phase, x.g.inner_demon);
    o.scr_x = p.x;
    o.scr_y = p.y;
}

// A race's objects collide off the screen too, with the ships there: every ship 0 ... n in play and off the screen but the
// caller [BYTES seg8:0x50fc-0x5221].
std::uint16_t find_ship_off_screen(CollideCtx& x, std::int16_t pr) {
    const int pool = pool_of(pr), rec = rec_of(pr);
    ObjectRecord& o = obj(x.w, pool, rec);
    project(x, o);
    set_search_box(x, o);
    for (int i = 0; i <= x.g.last_ship && i < kShipCount; ++i) {
        ObjectRecord& S = obj(x.w, kPoolShips, i);
        if (S.on_screen != 0 || S.state != 0) continue;
        if (pool == kPoolShips && rec == i) continue;
        project(x, S);
        const std::int16_t k = pool_rec(kPoolShips, i);
        if (pair_test(x, pr, k) != 0) return static_cast<std::uint16_t>(k);
    }
    return 0xffffu;
}

}  // namespace

std::uint16_t find_pair(CollideCtx& x, std::int16_t pr) {
    const int pool = pool_of(pr), rec = rec_of(pr);  // [BYTES seg8:0x50b9-0x50c6]
    ObjectRecord& o = obj(x.w, pool, rec);
    if (o.collided == 0) {  // [BYTES seg8:0x50d7]
        if (x.g.wave_kind == kRaceWave && o.on_screen == 0 && x.w.detail > 1) return find_ship_off_screen(x, pr);  // [BYTES seg8:0x50e1-0x50f7]
        set_search_box(x, o);
        // The visibility list, pools below the caller's and the caller skipped, `collided`
        // candidates skipped [BYTES seg8:0x52a0-0x5302]
        const int n = x.vis ? x.vis->count : 0;
        for (int i = 0; i < n && i < kVisibleMax; ++i) {
            const int kp = static_cast<std::int8_t>(x.vis->pool[static_cast<std::size_t>(i)]);
            const int kr = static_cast<std::int8_t>(x.vis->rec[static_cast<std::size_t>(i)]);
            if (kp < pool) continue;
            if (kp == pool && kr == rec) continue;
            if (obj(x.w, kp, kr).collided != 0) continue;
            const std::int16_t k = pool_rec(kp, kr & 0xff);
            if (pair_test(x, pr, k) != 0) return static_cast<std::uint16_t>(k);
        }
    }
    // [BYTES seg8:0x5305-0x530c]; the seg18 path seg8:0x530f-0x545a is [OPEN].
    return 0xffffu;
}

// ---- seg8:0x6afa

int pair_test(CollideCtx& x, std::int16_t cw, std::int16_t kw) {
    World& w = x.w;
    CollideGlobals& c = x.c;
    const int kp = pool_of(kw), kr = rec_of(kw), cp = pool_of(cw), cr = rec_of(cw);  // [BYTES seg8:0x6b09-0x6b26]
    ObjectRecord& K = obj(w, kp, kr);
    ObjectRecord& C = obj(w, cp, cr);
    if (K.fixed != 0 && C.fixed != 0) return 0;  // both fixed [BYTES seg8:0x6b3b seg8:0x6b4d seg8:0x6b53]
    if (K.state != 0) return 0;                // [BYTES seg8:0x6b65]
    if (!pt_in_rect(c.box, K.scr_x, K.scr_y)) return 0;  // [BYTES seg8:0x6b7d]
    c.other = rect16(K.scr_x, K.scr_y, add16(K.scr_x, K.size), add16(K.scr_y, K.size));  // [BYTES seg8:0x6ba6]
    c.meet = Rect16{};
    if (!intersect(c.square, c.other)) return 0;  // [BYTES seg8:0x6bb7]
    // A pool-10 object and its owner [BYTES seg8:0x6bc0-0x6c09]
    if (kp == 10 && K.owner_pool == cp && K.owner_rec == cr) return 0;
    if (cp == 10 && C.owner_pool == kp && C.owner_rec == kr) return 0;
    // Byte +0x2e, unless a ship with word +0x2e = 2 [BYTES seg8:0x6c1a-0x6c64]
    if (K.vanish_state != 0 && (kp != x.g.ship_pool || ship_at(w, kr).w2e != 2)) return 0;
    if (C.vanish_state != 0 && (cp != x.g.ship_pool || ship_at(w, cr).w2e != 2)) return 0;
    // A young missile and its launcher [BYTES seg8:0x6c67-0x6cb0]
    if (kp == 6) {
        const MissileSlot& m = w.pools.missile(kr);  // DGROUP:0x66e0 (records.h)
        if (m.age < 10 && m.launcher_pool == cp && m.launcher_rec == cr) return 0;
    }
    if (cp == 6) {
        const MissileSlot& m = w.pools.missile(cr);
        if (m.age < 10 && m.launcher_pool == kp && m.launcher_rec == kr) return 0;
    }
    // The ambulance [BYTES seg8:0x6cb3-0x6cc6]
    if ((cp == 7 || kp == 7) && x.g.amb_state == 1) set_amb_state(x, 0);
    // Both collided [BYTES seg8:0x6cda seg8:0x6cfa]
    K.collided = 1;
    C.collided = K.collided;
    // The orientation, the last write winning; nothing else writes the word [DESIGN ADR 0015]
    // [BYTES seg8:0x6d0e seg8:0x6d23 seg8:0x6d3d seg8:0x6d57 seg8:0x6d5c]
    if (kp == x.g.ship_pool && kr == x.g.player) c.orientation = 1;
    if (cp == x.g.ship_pool && cr == x.g.player) c.orientation = 0;
    if (K.fixed != 0) c.orientation = 1;
    if (C.fixed != 0) c.orientation = 0;
    const ScreenPoint kpos = screen_of(x, K);
    if (c.orientation != 0) {  // K is A [BYTES seg8:0x6d65-0x6e47]
        c.Avx = K.vx;
        c.Avy = K.vy;
        c.Ax = kpos.x;
        c.Ay = kpos.y;
        c.b_pool = static_cast<std::int16_t>(cp);
        c.b_rec = static_cast<std::int16_t>(cr);
        c.a_pool = static_cast<std::int16_t>(kp);
        c.a_rec = static_cast<std::int16_t>(kr);
        if (x.g.inner_demon == 0) {
            c.eB = add16(C.extent, 2);
            c.eA = add16(K.extent, 2);
        } else {
            c.eB = C.size;
            c.eA = K.size;
        }
        c.mA = K.mass;
    } else {  // K is B [BYTES seg8:0x6e4a-0x6f29]
        c.Bvx = K.vx;
        c.Bvy = K.vy;
        c.Bx = kpos.x;
        c.By = kpos.y;
        c.b_pool = static_cast<std::int16_t>(kp);
        c.b_rec = static_cast<std::int16_t>(kr);
        c.a_pool = static_cast<std::int16_t>(cp);
        c.a_rec = static_cast<std::int16_t>(cr);
        if (x.g.inner_demon == 0) {
            c.eB = add16(K.extent, 2);
            c.eA = add16(C.extent, 2);
        } else {
            c.eB = K.size;
            c.eA = C.size;
        }
        c.mB = K.mass;
    }
    return 1;  // [BYTES seg8:0x6f2c]
}

// ---- seg8:0x546c

namespace {

// Response step 1 for one orientation: party p a pool-5 object meeting party q
// [BYTES seg8:0x548e-0x5520 seg8:0x5524-0x55b3].
bool pool5_seen(CollideCtx& x, int p_pool, int p_rec, int q_pool, int q_rec) {
    if (p_pool != x.g.pool5) return false;
    Pool5Entry scratch{};
    Pool5Entry& e = entry(x.c.pool5, p_rec, scratch);
    if (e.hit_pool == q_pool && e.hit_rec == q_rec) return true;
    if (q_pool == x.g.ship_pool) {
        const ShipRecord& s = ship_at(x.w, q_rec);
        x.h.design_sound(x.h.design(x.w, s.design_index).hit_sound, q_pool, q_rec, 1);  // seg10:0x7944
    } else {
        x.h.sound(obj(x.w, q_pool, q_rec).hit_sound, q_pool, q_rec, 1);  // seg10:0x754a
    }
    e.hit_pool = static_cast<std::int16_t>(q_pool);
    e.hit_rec = static_cast<std::int16_t>(q_rec);
    return false;
}

// Step 4, the capture pass-through: a ship with +0xea = 0, +0xe8 = 0 and Captures Icons
// meeting a capturable object of heat >= 0, in both orientations [BYTES seg8:0x56dd-0x5774
// seg8:0x5912-0x59a9].
bool capture_pass(CollideCtx& x) {
    const CollideGlobals& c = x.c;
    auto test = [&](int sp, int sr, int op, int orc) {
        if (sp != x.g.ship_pool) return false;
        const ShipRecord& s = ship_at(x.w, sr);
        if (s.shielded != 0 || s.cloaked != 0) return false;
        if (x.h.design(x.w, s.design_index).captures == 0) return false;
        const ObjectRecord& o = obj(x.w, op, orc);
        return o.capturable != 0 && static_cast<std::int8_t>(o.flame) >= 0;
    };
    return test(c.b_pool, c.b_rec, c.a_pool, c.a_rec) || test(c.a_pool, c.a_rec, c.b_pool, c.b_rec);
}

}  // namespace

std::int16_t respond(CollideCtx& x, std::int16_t mass, std::int16_t ext2, std::int16_t* vy,
                     std::int16_t* vx, std::uint16_t hit) {
    (void)ext2;  // [bp+8] is never read (core.md "Response")
    CollideGlobals& c = x.c;
    World& w = x.w;
    int res = 1;                                       // [BYTES seg8:0x547b]
    const int hp = hit >> 8, hr = hit & 0xff;          // [BYTES seg8:0x5480-0x548b]
    // 1. Shot bookkeeping, both orientations
    if (pool5_seen(x, c.a_pool, c.a_rec, c.b_pool, c.b_rec)) return -1;
    if (pool5_seen(x, c.b_pool, c.b_rec, c.a_pool, c.a_rec)) return -1;
    // 2. The ambulance's pass-through [BYTES seg8:0x55b7-0x55fa]
    if (x.g.amb_state >= 3 && x.g.amb_state <= 6) {
        if (c.b_pool == 7 && c.a_pool == x.g.ship_pool && c.a_rec == x.w.served_ship) return -1;
        if (c.a_pool == 7 && c.b_pool == x.g.ship_pool && c.b_rec == x.w.served_ship) return -1;
    }
    const bool hit_is_a = hp == c.a_pool && hr == c.a_rec;  // [BYTES seg8:0x55fd-0x560e]
    if (hit_is_a) {
        // The caller is B [BYTES seg8:0x5611-0x56d7]
        const ObjectRecord& B = obj(w, c.b_pool, c.b_rec);
        const ObjectRecord& A = obj(w, c.a_pool, c.a_rec);
        c.Bvx = B.vx;
        c.Bvy = B.vy;
        c.Avx = A.vx;
        c.Avy = A.vy;
        const ScreenPoint bp = screen_of(x, B);
        c.Bx = bp.x;
        c.By = bp.y;
        c.mB = mass;
        if (c.a_pool == 0 && c.b_pool == 2) c.mA = mul16(10, c.mA);
        if (obj(w, c.a_pool, c.a_rec).fixed != 0) c.mA = 20000;
    } else {
        // The caller is A [BYTES seg8:0x5870-0x590c]
        const ObjectRecord& B = obj(w, c.b_pool, c.b_rec);
        const ObjectRecord& A = obj(w, c.a_pool, c.a_rec);
        c.Bvx = B.vx;
        c.Bvy = B.vy;
        c.Avx = A.vx;
        c.Avy = A.vy;
        const ScreenPoint ap = screen_of(x, A);
        c.Ax = ap.x;
        c.Ay = ap.y;
        c.mA = mass;
        if (obj(w, c.a_pool, c.a_rec).fixed != 0) c.mA = 20000;
    }
    // 4. The capture pass-through
    if (capture_pass(x)) return -1;
    // 5. Units [BYTES seg8:0x5777-0x5791 seg8:0x59ac-0x59c6]
    if (x.g.inner_demon == 0) {
        const int s = w.shift & 0x1f;
        c.eA = add16(sar16(c.eA, s), 1);
        c.eB = add16(sar16(c.eB, s), 1);
    }
    // 6. Physics: the bounce, or result 1 with a pool-5 party [BYTES seg8:0x5794-0x57e0
    // seg8:0x59c9-0x5a15]
    if (c.b_pool != x.g.pool5 && c.a_pool != x.g.pool5)
        res = bounce(&c.dA, &c.dB, c.mA, c.mB, c.eA, c.eB, &c.Ay, &c.Ax, &c.By, &c.Bx, &c.Avy,
                     &c.Avx, &c.Bvy, &c.Bvx);
    if (res == 0) {
        // 7. Separating: the hit object's velocity and `collided`, no dispatch [BYTES
        // seg8:0x57e3-0x57ef seg8:0x5a18-0x5a24]
        if (hit_is_a)
            tail_a(x, 0);
        else
            tail_b(x, 0);
        return -1;
    }
    // 8. Result 1 (s1-hit-verify.md claim 29, CORRECTED: the caller takes its own slot)
    if (hit_is_a) {
        // [BYTES seg8:0x57f2-0x586d]
        *vx = c.Bvx;
        *vy = c.Bvy;
        ObjectRecord& B = obj(w, c.b_pool, c.b_rec);
        if (B.fixed == 0) {
            const ScreenPoint p = screen_to_world(x.view, c.Bx, c.By, x.g.inner_demon);
            B.x = p.x;
            B.y = p.y;
        }
        c.dA = add16(c.dA, mul16(x.rock_heat, 5));
        tail_a(x, 1);
        return c.dB;
    }
    // [BYTES seg8:0x5a27-0x5aa0]
    *vx = c.Avx;
    *vy = c.Avy;
    ObjectRecord& B = obj(w, c.b_pool, c.b_rec);
    if (B.fixed == 0) {
        const ScreenPoint p = screen_to_world(x.view, c.Bx, c.By, x.g.inner_demon);
        B.x = p.x;
        B.y = p.y;
    }
    c.dB = add16(c.dB, shl16(x.rock_heat, 2));
    tail_b(x, 1);
    return c.dA;
}

void tail_a(CollideCtx& x, int flag) {
    CollideGlobals& c = x.c;
    ObjectRecord& A = obj(x.w, c.a_pool, c.a_rec);  // [BYTES seg8:0x69a8 seg8:0x69c1 seg8:0x69d8]
    A.collided = 1;
    A.vx = c.Avx;
    A.vy = c.Avy;
    if (flag == 0) return;  // [BYTES seg8:0x69e0]
    if (A.fixed != 0) {       // [BYTES seg8:0x69ff seg8:0x6a1b]
        A.vy = 0;
        A.vx = A.vy;
    }
    dispatch(x, c.a_pool, c.a_rec, c.b_pool, c.b_rec, c.dA);  // [BYTES seg8:0x6a1f-0x6a34]
}

void tail_b(CollideCtx& x, int flag) {
    CollideGlobals& c = x.c;
    ObjectRecord& B = obj(x.w, c.b_pool, c.b_rec);  // [BYTES seg8:0x6a62 seg8:0x6a7b seg8:0x6a92]
    B.collided = 1;
    B.vx = c.Bvx;
    B.vy = c.Bvy;
    if (flag == 0) return;
    if (B.fixed != 0) {  // [BYTES seg8:0x6aae seg8:0x6ad5]
        B.vy = 0;
        B.vx = B.vy;
    }
    dispatch(x, c.b_pool, c.b_rec, c.a_pool, c.a_rec, c.dB);  // [BYTES seg8:0x6aea]
}

// ---- seg8:0x5df2

std::int16_t call_on_damage(CollideCtx& x, int pool, int rec, std::int16_t a) {
    const std::uint32_t id = obj(x.w, pool, rec).on_damage.get();
    if (id == kDamageShip) return ship_damage(x, pool, rec, a);
    if (id == kDamageRock) return rock_damage(x, pool, rec, a);
    if (id == kDamageIcon) return icon_damage(x, pool, rec, a);  // seg7:0x233c
    if (id == kDamagePool4) return tank_damage(x, pool, rec, a);  // seg12:0xdc4
    if (id == kDamagePool5) return pool5_on_damage(x, pool, rec, a);  // seg7:0x570a
    // seg16:0x85e, the ambulance's: `xor ax, ax` between the prologue and the epilogue, no
    // write (s3-contact-verify.md claim 1) [BYTES seg16:0x868].
    if (id == kDamagePool7) return 0;
    if (id == kDamagePool2) return defender_on_damage(x, pool, rec, a);  // seg8:0x95f2 (defenders.h)
    // seg7:0x2652, the generic handler of the missiles and the other generic records (missile.h
    // generic_on_damage); its far call through +0x66 is CollideHost::on_destroy.
    if (id == kDamageGeneric) {
        struct Forward final : MissileHost {
            CollideCtx& cx;
            explicit Forward(CollideCtx& xx) : cx(xx) {}
            void on_destroy(int p, int r) override { run_on_destroy(cx, p, r); }
        } f{x};
        return generic_on_damage(x.w.pools, pool, rec, a, f);
    }
    // The ship set-up does not write the ship pool's slot yet (seg14:0x2158, the set-up's
    // owner): a ship record without one takes seg8:0x45e0 [DESIGN].
    if (id == 0 && pool == x.g.ship_pool) return ship_damage(x, pool, rec, a);
    return x.h.other_damage(id, pool, rec, a);
}

void run_on_destroy(CollideCtx& x, int pool, int rec) {
    const std::uint32_t id = obj(x.w, pool, rec).on_destroy.get();
    if (id == kDestroyPickup) return pickup_destroyed(x, pool, rec);  // seg7:0x2e02
    if (id == kDestroyPool11) {                                       // seg12:0x6a60
        PodDestroyOut d;
        d.erase = [&x](int px, int py, int pw, int ph) { x.h.erase(px, py, pw, ph); };
        d.puff = [&x](int p, int r, int arg) { x.h.puff(p, r, arg); };
        d.to_screen = [&x](std::int16_t wx, std::int16_t wy) {
            return world_to_screen(x.view, wx, wy, x.g.wave_kind, x.w.race.phase, x.g.inner_demon);
        };
        return pod_destroyed(x.w, pool, rec, d);
    }
    x.h.on_destroy(pool, rec);
}

namespace {

// What the steps of dispatch share: T is the target (tp, tr), X the attacker (xp, xr).
// `ships` has no first value, so that the compiler refuses a brace initialiser that forgets it.
// NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
struct HitState {
    // Read once, at the routine's start.
    World& w;
    WaveGlobals& g;
    CollideGlobals& c;
    const int ships;
    // The hit.
    int disp = 1, big = 0, neg = 0;  // [BYTES seg8:0x5e00 seg8:0x5e05 seg8:0x5e41]
    std::int16_t mT = 0, mX = 0;     // the masses
    std::int16_t a = 0;              // the amount
    int cp = -1, cr = 0;             // the pool and the record the hit is credited to
    std::int16_t res = 0;            // the handler's result, not 0 when T is destroyed
    int kill = 0;                    // 1: the kill carried out an order
};

// 1.1 the amount rules [BYTES seg8:0x5e5f-0x5e8e]
void apply_amount_rules(CollideCtx& x, HitState& hit, int xp, int xr) {
    World& w = hit.w;
    const int ships = hit.ships;
    if (hit.a > 2000 && hit.a < 3000) {
        hit.a = sub16(hit.a, 2000);
        hit.big = 1;
        if (xp == ships && x.h.design(w, ship_at(w, xr).design_index).team == 7) hit.a = 1;
    }
}

// The OverThruster ram [BYTES seg8:0x5e9e-0x5ef0]
void report_ram(CollideCtx& x, const HitState& hit, int tp, int xp, int xr) {
    World& w = hit.w;
    WaveGlobals& g = hit.g;
    const int ships = hit.ships;
    if (ship_at(w, g.player).thrust_mult > 2 && xp == ships && xr == g.player &&
        (tp == g.rock_pool || tp == 8 || tp == 9) && !is_virused(w.play_mode)) {
        x.h.message(g.player, 7, 0, 0xd);
        x.h.crime_report(g.player, 9);
    }
}

// The credit of an owned party [BYTES seg8:0x5ef3-0x5f3b]
void credit_owner(HitState& hit, int tp, int tr, int xp, int xr) {
    World& w = hit.w;
    const int ships = hit.ships;
    hit.cp = -1;
    const ObjectRecord& X = obj(w, xp, xr);
    if (X.owner_pool == ships) {
        hit.cp = ships;
        hit.cr = X.owner_rec;
    }
    const ObjectRecord& T = obj(w, tp, tr);
    if (T.owner_pool == ships) {
        hit.cp = ships;
        hit.cr = T.owner_rec;
    }
}

// A tethered target [BYTES seg8:0x5f3e-0x5fe2] (s7-tether.md section 8, verified claims
// 57-59, Omission G): s = signed byte T+0x30, the slot of the tether holding T (a hook
// record dispatched as T reads its never-written 0, slot 0); X.mass + 100 > T.mass toggles
// the slot's swing direction +0x0e (DGROUP:0x65da + 0x20·s), which seg8:0x1e32 reads
// (tether.h tether_follow); one rand() always; a hard hit on a held ship makes the holder
// let go through seg11:0x947a(holder, 2), which passes the release's gates and pays W(2)'s
// 25 fuel even for HANDCUFFS.
void shake_tether(CollideCtx& x, const HitState& hit, int tp, int tr) {
    World& w = hit.w;
    const int ships = hit.ships;
    const int s = obj(w, tp, tr).held_slot;
    std::int16_t scratch = 0;
    std::int16_t& tw = s >= 0 && s < kLinkSlots ? w.links[static_cast<std::size_t>(s)].swing
                                                : scratch;
    if (add16(hit.mX, 100) > hit.mT) tw = tw != 0 ? 0 : 1;  // [BYTES seg8:0x5f6d-0x5f94]
    const std::int16_t r = static_cast<std::int16_t>(x.rng.rand());
    if (add16(imod16(r, 12), 30) < hit.a && hit.a != 100 && tp == ships && s >= 0 && s < kLinkSlots) {
        const LinkSlot& l = w.links[static_cast<std::size_t>(s)];
        x.h.tether_use(l.pool_b, l.rec_b, 2);
    }
}

// The credit by the attacker's pool: a shooter, a launcher, an owner, or the attacker itself; the
// FIREBALL rule and a weapon that spares the ship are here too [BYTES seg8:0x5fe5-0x60b4]
void credit_attacker(CollideCtx& x, HitState& hit, int tp, int tr, int xp, int xr) {
    World& w = hit.w;
    WaveGlobals& g = hit.g;
    CollideGlobals& c = hit.c;
    const int ships = hit.ships;
    // Pool 5, the FIREBALL rule and the shooter [BYTES seg8:0x5fe5-0x6020]
    if (xp == g.pool5) {
        if (obj(w, g.pool5, xr).mass == 0x78) {
            const std::int16_t d2 = add16(hit.a, hit.a);
            hit.a = d2 < 20 ? std::int16_t{20} : d2;
        }
        Pool5Entry scratch{};
        const Pool5Entry& e = entry(c.pool5, xr, scratch);
        hit.cp = e.shooter_pool;
        hit.cr = e.shooter_rec;
    }
    // Pool 6, the launcher [BYTES seg8:0x6023-0x6067]
    if (xp == 6) {
        const MissileSlot& m = w.pools.missile(xr);  // DGROUP:0x66e0 (records.h)
        hit.cp = m.launcher_pool;
        hit.cr = m.launcher_rec;
        if (x.h.weapon_end(w, m.weapon) == 6 && tp == ships) {
            const ShipRecord& ts = ship_at(w, tr);
            if (x.h.weapon_end(w, ship_sb(ts, pw::kWeapon0 + ts.weapon_slot)) == 6) hit.disp = 0;
        }
    }
    // Pool 10 or an owned attacker [BYTES seg8:0x606c-0x60a2]
    {
        const ObjectRecord& X = obj(w, xp, xr);
        if (xp == 10 || X.owner_pool != -1) {
            hit.cp = X.owner_pool;
            hit.cr = X.owner_rec;
        }
    }
    if (hit.cp == -1) {  // [BYTES seg8:0x60a5-0x60b4]
        hit.cp = xp;
        hit.cr = xr;
    }
}

// The credited ship's goal stamp, and the ships that hunt the same target
// [BYTES seg8:0x60fe seg8:0x6102 seg8:0x6106]
void stir_hunters(CollideCtx& x, const HitState& hit, int tp, int tr) {
    World& w = hit.w;
    WaveGlobals& g = hit.g;
    ShipRecord& cs = ship_at(w, hit.cr);
    // The goal stamp, dword +0xa4 (DGROUP:0x7134) = now [BYTES seg8:0x60fe seg8:0x6102
    // seg8:0x6106] (+0xa4, not +0x144, whose high byte +0x147 is
    // `held_by_ambulance`).
    if (cs.goal_act == 1 && cs.goal_pool == tp && cs.goal_rec == tr) cs.goal_since.set(g.now);
    for (int j = 0; j <= w.last_ship; ++j) {
        if (j == hit.cr) continue;
        const ShipRecord& js = ship_at(w, j);
        if (js.alive != 0 && js.goal_pool == tp && js.goal_rec == tr && js.goal_act == 1)
            attitude_change(w, attitude_out(x), j, hit.cr, 5, 10, 0, -1);  // seg13:0x2714
    }
}

// 1.2 the credit bookkeeping [BYTES seg8:0x60b7-0x6303] (core.md "Hit dispatcher",
// Credit bookkeeping, C008-C015); `ships` is DGROUP:0x9324, not the literal 14.
void book_credit(CollideCtx& x, const HitState& hit, int tp, int tr, int xp) {
    World& w = hit.w;
    WaveGlobals& g = hit.g;
    CollideGlobals& c = hit.c;
    const int ships = hit.ships;
    if (hit.cp == ships) stir_hunters(x, hit, tp, tr);
    if ((tp == ships || tp == 0) && c.hit_alerts != 0) {
        // Entry cr is read only for cp = 2 [BYTES seg8:0x6159-0x619b]
        if (hit.cp == ships || (hit.cp == 2 && !(defender_table(w).at(hit.cr).owner_pool == tp &&
                                                 defender_table(w).at(hit.cr).owner_rec == tr))) {
            // [BYTES seg8:0x619b-0x61d4] (defenders.h defenders_on_attacker)
            defenders_on_attacker(w, defender_table(w), tp, tr, hit.cp, hit.cr,
                                  [&x](int k, int s, int p, int r) { x.h.defender_target_change(x.w, k, s, p, r); });
            if (hit.cp == ships && tp == ships) {
                if (!(xp == ships && hit.big == 0)) attack_reaction(x, tr, hit.cr, hit.a, 1);  // seg4:0x5e8e
                const ShipRecord& ts = ship_at(w, tr);
                if (hit.cr == g.player && ts.goal_act == 4 && ts.goal_rec == hit.cr) w.violence = add16(w.violence, hit.a);
                fight_record(w, contact_words(w), hit.cr, tr, hit.a);  // seg4:0x7d36
            }
            if (hit.cp == ships && hit.cr == g.player && xp != 10 && tp != ships) x.h.push_hit(tp, tr);
        }
    }
    if (hit.cp == ships && hit.cr == g.player && !(tp == ships && tr == g.player)) {
        c.hit_pool = static_cast<std::int16_t>(tp);
        c.hit_rec = static_cast<std::int16_t>(tr);
        c.hit_time = g.now;
        if (xp != ships && tp == ships) w.violence = add16(w.violence, idiv16(hit.a, 2));
        if (xp != ships && (tp == g.rock_pool || tp == 8)) w.violence = add16(w.violence, idiv16(hit.a, 4));
        if (xp != ships && tp == 0 && obj(w, 0, tr).capturable == 1) w.violence = add16(w.violence, idiv16(hit.a, 3));
    }
}

// 1.3 the gates: the pairs whose hit does no damage, with the exception of a big hit credited to
// pool 9; a hit on a defender takes the amount's opposite sign, and a hook attaches (hook_meets)
// [BYTES seg8:0x6303-0x6425]
void apply_gates(CollideCtx& x, HitState& hit, int tp, int tr, int xp, int xr) {
    World& w = hit.w;
    CollideGlobals& c = hit.c;
    const int ships = hit.ships;
    const ObjectRecord& T = obj(w, tp, tr);
    if (T.capturable != 0) {
        if (xp == 2) hit.disp = 0;
        if (xp == ships) {
            const ShipRecord& xs = ship_at(w, xr);
            if (xs.shield_step < 6 && x.h.design(w, xs.design_index).captures != 0 && xs.cloaked == 0 &&
                static_cast<std::int8_t>(T.flame) >= 0 && hit.neg == 0 && hit.big == 0)
                hit.disp = 0;
        }
        if (hit.big != 0 && hit.cp == 9) hit.disp = 1;
    }
    std::int16_t scratch = 0;
    if (tp == 11 && xp == ships && entry(c.pod_ship, tr, scratch) == xr &&
        ship_at(w, xr).alive == 0)
        hit.disp = 0;
    if (tp == ships && ship_at(w, tr).alive == 0 && xp == 11 &&
        entry(c.pod_ship, xr, scratch) == tr)
        hit.disp = 0;
    if (tp == 2) {
        const Defender& d = defender_table(w).at(tr);  // DGROUP:0x5304 / 0x5306 + 0x24·tr
        if ((d.owner_pool == xp && d.owner_rec == xr) || xp == 2) hit.disp = 0;
        hit.a = sub16(0, hit.a);
    }
    hit.res = 0;
    if (xp == 10) {
        // A hook as the attacker: seg12:0x3498(T pool, T rec, X rec), the attach of
        // tether.h hook_meets through the host, and no damage handler [BYTES seg8:0x640e-0x6425]
        // (s7-tether-verify.md Omission B).
        x.h.hook_meets(tp, tr, xr);
        hit.disp = 0;
    }
}

// The orders and the hunts the kill settles for the credited ship [BYTES seg8:0x6500-0x66e8]
void settle_orders(CollideCtx& x, HitState& hit, int tp, int tr, int xp) {
    World& w = hit.w;
    WaveGlobals& g = hit.g;
    CollideGlobals& c = hit.c;
    const int ships = hit.ships;
    ShipRecord& cs = ship_at(w, hit.cr);
    if (xp != 10 && cs.goal_pool == tp && cs.goal_rec == tr && cs.goal_act == 1) {  // [BYTES seg8:0x6500-0x655e]
        if (tp == 0 && obj(w, 0, tr).capturable == 1) x.h.crime_report(hit.cr, 1);
        if (tp == 8 && hazard_entry(w, tr).weapon() == 0x10) x.h.crime_report(hit.cr, 6);
    }
    bool done = false;
    if (cs.order >= 2 && cs.order <= 4 && cs.order_by != hit.cr && cs.order_pool == tp && c.hit_alerts != 0) {
        // [BYTES seg8:0x6561-0x661d] (C018); the texts of codes 0x75 ... 0x77 (strings
        // 1409 ... 1412, sound 0x3b) are the message display's (core.md Messages,
        // Ship-credited codes, C021; src/hud/messages.cpp).
        done = true;
        bool said = false;
        if (tp == 9) {
            x.h.message(hit.cr, ships, cs.order_by, 0x75);
            attitude_change(w, attitude_out(x), cs.order_by, hit.cr, 15, 40, 0, 6);  // seg13:0x2714
            said = true;
        } else if (cs.order_rec == tr) {
            x.h.message(hit.cr, ships, cs.order_by, 0x76);
            attitude_change(w, attitude_out(x), cs.order_by, hit.cr, 50, 90, 0, 6);
            said = true;
        }
        if (said) {
            if (player_flies(w.play_mode) || (hit.cr != g.player && w.player_game == 0)) cs.order = 0;
            hit.kill = 1;
        }
    }
    if (!done) {
        if (cs.order == 1 && tp == ships) {  // [BYTES seg8:0x661f-0x6680]
            const ShipRecord& ts = ship_at(w, tr);
            if (ts.goal_pool == ships && ts.goal_rec == cs.order_by && ts.goal_act == 1) {
                x.h.message(hit.cr, ships, cs.order_by, 0x77);
                attitude_change(w, attitude_out(x), cs.order_by, hit.cr, 60, 120, 0, 8);
                hit.kill = 1;
            }
        } else {  // [BYTES seg8:0x6683-0x66e8]
            for (int j = 0; j <= w.last_ship; ++j) {
                if (j == hit.cr) continue;
                const ShipRecord& js = ship_at(w, j);
                if (js.alive != 0 && js.goal_pool == tp && js.goal_rec == tr && js.goal_act == 1) {
                    attitude_change(w, attitude_out(x), j, hit.cr, 30, 50, 0, 6);
                    x.h.message(hit.cr, ships, j, 0x77);
                }
            }
        }
    }
}

// 1.5 the target destroyed: scores, orders, messages and the death of a ship
// [BYTES seg8:0x64bd-0x686a]
void book_destroyed(CollideCtx& x, HitState& hit, int tp, int tr, int xp, bool by_player) {
    World& w = hit.w;
    WaveGlobals& g = hit.g;
    const int ships = hit.ships;
    if (!by_player && !(tp == ships && tr == g.player)) assist_score(x, tp, tr, hit.a, hit.res);  // seg8:0x7ce0
    if (hit.cp == ships) settle_orders(x, hit, tp, tr, xp);
    // A gun of a race's course leaves the map [BYTES seg8:0x66ea-0x674a]
    if (tp == 8 && w.kind == kRaceWave && is_course_gun(w, tr)) x.h.course_gun_gone(tr);
    // A virused icon, a virus [BYTES seg8:0x674f-0x67c3]
    if (tp == 0 && obj(w, 0, tr).capturable == 2 && by_player) {
        x.h.message(hit.cr, 7, 0, 0x5e);
        w.score = add32u(w.score, 3000);
    }
    if (tp == 9 && by_player) {
        w.score = add32u(w.score, 1000);
        if (hit.kill == 0) x.h.message(g.player, 7, 0, 0x5b);
    }
    x.h.recount_in_use(tp, tr);  // [BYTES seg8:0x67cc]
    if (hit.cp == ships && tp == ships) {  // a ship kill [BYTES seg8:0x67d4-0x6835] (C024)
        if (hit.cr == g.player) w.violence = add16(w.violence, 200);
        attitude_change(w, attitude_out(x), tr, hit.cr, -50, -150, 1, -1);  // seg13:0x2714
        // seg13:0x2e60(j, cr, 4) in declaration order [BYTES seg8:0x6827 seg13:0x2f2c];
        // seg13:0x2688 and seg13:0x2e60 are relations.h's.
        for (int j = 0; j < w.last_ship; ++j)
            if (relation(w, j, tr) > 0) grudge_note(w, j, hit.cr, 4);
    }
    if (tp == ships) ship_killed(x, tr, hit.cp, hit.cr, hit.kill);  // seg4:0x7636 [BYTES seg8:0x684b]
    ship_at(w, g.player).refresh_at.set(g.now - 1u);   // [BYTES seg8:0x6853-0x686a]
}

// The tumble and the lock-out of a ship hit (s1-hit-verify.md 22, CORRECTED) [BYTES seg8:0x68a5
// seg8:0x68b8 seg8:0x68bf seg8:0x68cb-0x68e9 seg8:0x68f0-0x6950]
void tumble_ship(const HitState& hit, ShipRecord& ts, int tp, int tr, int xp, int xr) {
    World& w = hit.w;
    WaveGlobals& g = hit.g;
    CollideGlobals& c = hit.c;
    ts.tumbling = 1;
    ObjectRecord& T = obj(w, tp, tr);
    if (T.angle == 0) T.angle = 1;
    std::int16_t L = 0;
    if (hit.big != 0) {
        L = mul16(hit.a, 25);
        if (L < 900) L = 900;
    } else if (xp == 8 && hazard_entry(w, xr).weapon() == kFanSucks) {
        L = mul16(hit.a, 6);
        if (L < 300) L = 300;
    } else {
        L = mul16(hit.a, 12);
        if (L < 600) L = 600;
        // The seg18 mode scales L: (int16)(L·(signed byte DGROUP:0xa198 + 3)) / 6 when
        // DGROUP:0x90f4 = 1, else (int16)(L·(byte DGROUP:0xa198 + 3)) / 12, 16-bit
        // `imul` and `cwd` [BYTES seg8:0x691e-0x694e] (s1-hit-verify.md 22, CORRECTED);
        // DGROUP:0x90f4 is the game state, DGROUP:0xa198's writer is the seg18 mode's
        // [OPEN M6].
        if (g.inner_demon != 0) {
            if (c.screen_state == 1)
                L = idiv16(mul16(L, add16(static_cast<std::int8_t>(c.ba198), 3)), 6);
            else
                L = idiv16(mul16(L, add16(static_cast<std::int16_t>(c.ba198), 3)), 12);
        }
    }
    ts.lockout.set(add32u(g.now, L));
}

}  // namespace

std::int16_t dispatch(CollideCtx& x, int tp, int tr, int xp, int xr, std::int16_t a) {
    World& w = x.w;
    WaveGlobals& g = x.g;
    CollideGlobals& c = x.c;
    const int ships = g.ship_pool;
    HitState hit{w, g, c, ships};
    hit.mT = obj(w, tp, tr).mass;                       // [BYTES seg8:0x5e18]
    hit.mX = xp == 0x1f ? std::int16_t{20000} : obj(w, xp, xr).mass;  // [BYTES seg8:0x5e1f-0x5e3e]
    hit.a = a;
    if (hit.a < -1) {  // [BYTES seg8:0x5e46-0x5e51]
        hit.neg = 1;
        hit.a = sub16(0, hit.a);
    }
    if (xp > ships) {
        // seg18 attackers go straight to the handler [BYTES seg8:0x5e54-0x5e5c seg8:0x642c],
        // past the -1 test of seg8:0x5e93: a separating response's -1 (not negated: `cmp -1;
        // jge` at seg8:0x5e46) reaches the handler as the amount [BYTES seg8:0x5e46 seg8:0x5e4a];
        // the credit rec [bp-0x12] is never written on this path (s1-hit-verify.md 3): the port
        // passes 0 [OPEN].
        hit.cp = xp;
    } else {
        apply_amount_rules(x, hit, xp, xr);
        if (hit.a == -1) return 0;  // [BYTES seg8:0x5e93-0x5e9b]
        report_ram(x, hit, tp, xp, xr);
        credit_owner(hit, tp, tr, xp, xr);
        if (obj(w, tp, tr).owner_pool != -1) shake_tether(x, hit, tp, tr);
        credit_attacker(x, hit, tp, tr, xp, xr);
        if (hit.cp == 9 || hit.cp == 2 || hit.cp == ships) book_credit(x, hit, tp, tr, xp);
        apply_gates(x, hit, tp, tr, xp, xr);
    }
    // 1.4 the handler [BYTES seg8:0x6432-0x64ba]
    if (hit.disp != 0) {
        if (tp != ships) x.h.sound(obj(w, tp, tr).hit_sound, tp, tr, 1);  // [BYTES seg8:0x643b-0x645d]
        hit.res = call_on_damage(x, tp, tr, hit.a);                       // [BYTES seg8:0x647c seg8:0x6483]
        const bool by_player = hit.cp == ships && hit.cr == g.player;
        if (by_player && !(tp == ships && tr == g.player)) kill_score(x, tp, tr, hit.a, hit.res);  // [BYTES seg8:0x6486-0x64ae]
        if (hit.res != 0) book_destroyed(x, hit, tp, tr, xp, by_player);
    }
    // 1.6 the tail [BYTES seg8:0x686e-0x697f]
    defender_hit_tail(x, tp, tr, hit.cp, hit.cr, hit.res);
    if (tp == ships) {
        ShipRecord& ts = ship_at(w, tr);
        if (hit.disp != 0 && ts.alive != 0) tumble_ship(hit, ts, tp, tr, xp, xr);
    } else if (tp == 8) {
        // [BYTES seg8:0x6952-0x697b]
        // The hold dword entry +0x04 (hazard_blocks.h HazardEntry::hold_until); a record past the
        // 80 entries writes the World's scratch entry [DESIGN ADR 0016 decision 2].
        hazard_entry(w, tr).set_hold_until(add32u(g.now, mul16(hit.a, hit.big != 0 ? 200 : 140)));
    }
    return hit.res;  // [BYTES seg8:0x697f]
}

// ---- seg8:0x7be8

void kill_score(CollideCtx& x, int pool, int rec, std::int16_t a, std::int16_t res) {
    World& w = x.w;
    const int ships = x.g.ship_pool;
    if (pool == ships && rec == x.g.player) return;  // [BYTES seg8:0x7bf3-0x7c03]
    auto rating = [&]() { return static_cast<std::int32_t>(w.rating); };
    if (res != 0) {
        const std::int16_t P = kill_points(pool);
        std::int32_t r = static_cast<std::int32_t>(static_cast<std::uint32_t>(rating()) + static_cast<std::uint32_t>(static_cast<std::int32_t>(P)));
        if (r > 500000) r = 500000;  // [BYTES seg8:0x7c22-0x7c34]
        w.rating = static_cast<std::uint32_t>(r);
        w.score = add32u(w.score, P);  // [BYTES seg8:0x7c3b]
        if (pool == ships) w.rating = add32u(w.rating, add16(ship_at(w, rec).kill_value, ship_at(w, rec).kill_value));
        if (pool == 8 && obj(w, 8, rec).fixed != 0) w.rating = add32u(w.rating, P);  // [BYTES seg8:0x7c6d seg8:0x7c79]
        return;
    }
    const std::int16_t v = mul16(kill_weight(pool), a);  // [BYTES seg8:0x7c84 seg8:0x7c88]
    w.rating = add32u(w.rating, v);
    if (pool == 8 && obj(w, 8, rec).mass > 2000) w.rating = add32u(w.rating, add16(v, v));  // [BYTES seg8:0x7ca2 seg8:0x7caa]
    if (pool == ships) w.rating = add32u(w.rating, idiv16(ship_at(w, rec).kill_value, 8));  // [BYTES seg8:0x7cc2 seg8:0x7ccc]
}

// ---- seg8:0x99ce

void defender_hit_tail(CollideCtx& x, int tp, int tr, int cp, int cr, std::int16_t res) {
    (void)res;  // the fifth argument is not read
    // The icon's bytes +0x0a / +0x0b and the first idle defender owned by T turned on the
    // attacker (defenders.h defender_hit_tail) [BYTES seg8:0x99ce-0x9ab6]
    defender_hit_tail(x.w, defender_table(x.w), tp, tr, cp, cr,
                      [&x](int k, int s, int p, int r) { x.h.defender_target_change(x.w, k, s, p, r); });
}

// ---- seg8:0x9028

void CollideHost::defender_target_change(World& w, int k, int s, int pool, int rec) {
    ::is::world::defender_target_change(defender_table(w), k, s, pool, rec);  // [BYTES seg8:0x9028-0x90f1]
}

}  // namespace is::world
