// GUNS (src/world/hazard_guns.h): the gun classes' routine seg12:0x5636 with its target choice
// seg12:0x6706, its turn seg12:0x67e8, its weapon use seg12:0x6dea and the FAN, against numbers
// worked from the listings (work/analysis/m5/s5-hazards.md 4.2, 4.3 with s5-hazards-verify.md
// claims 34-53; docs/re/hazards.md 3.7, 3.8, 3.11) and hazards-0003's kills [ORACLE hazards-0003].
#include <algorithm>
#include <cstdint>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include "doctest.h"
#include "shell/rng.h"
#include "world/collide.h"
#include "world/flight.h"
#include "world/hazard_blocks.h"
#include "world/hazard_classes.h"
#include "world/hazard_guns.h"
#include "world/missile.h"
#include "world/shots.h"
#include "world/sprite.h"
#include "world/update.h"
#include "world/visibility.h"

using namespace is::world;

namespace {

constexpr int kPool8 = 8;
constexpr int kFirstGun = 2;  // records 0 and 1 are the gate's posts

// The frame's UpdateHost: the pair finder's answer, the draws, the puffs, the visibility list,
// the shot slots and the window's Blitter.
class FrameHost : public UpdateHost {
public:
    FrameGlobals* f = nullptr;
    std::uint16_t answer = 0xffffu;
    std::vector<std::int16_t> collided;
    std::vector<std::pair<std::int16_t, std::int16_t>> at;  // DGROUP:0x943a / 0x943c at each call
    std::vector<std::tuple<std::int16_t, int, int, int>> drawn;
    std::vector<std::int16_t> drawn_src_x;
    std::vector<std::tuple<int, int, int>> puffs;
    VisibilityGlobals vis;
    ShotState slots;
    RecordingBlitter* blit = nullptr;
    std::uint16_t collide(std::int16_t pr) override {
        collided.push_back(pr);
        if (f) at.emplace_back(f->collider_pool, f->collider_rec);
        return answer;
    }
    void draw_sprite(std::int16_t pr, int kind, int slot, int masked) override {
        drawn.emplace_back(pr, kind, slot, masked);
        drawn_src_x.push_back(world->pools.rec(pool_of(pr), rec_of(pr)).src_x);
    }
    void puff(int pool, int rec, int arg) override { puffs.emplace_back(pool, rec, arg); }
    Blitter* blitter() override { return blit; }
    const VisibilityGlobals* visible_list() override { return &vis; }
    ShotState& shots() override { return slots; }
};

// The GunHost: the fire permission's answer and every weapon call recorded with the frame#.
class TestGunHost : public GunHost {
public:
    const WaveGlobals* g = nullptr;
    bool permit = true;
    int permits = 0;
    std::set<int> launchers{10, 11, 14, 16};
    std::vector<std::pair<std::uint32_t, int>> shots;                 // (frame#, r): seg13:0x1fc2
    std::vector<std::tuple<std::uint32_t, int, int, int>> launches;  // (frame#, weapon, pool, rec)
    std::vector<std::tuple<int, int, int, int, int>> balls;          // (pool, rec, heading, life, kind)
    std::vector<std::tuple<int, int, int>> others;
    std::vector<std::tuple<int, int, int>> smokes;
    bool may_fire(UpdateCtx&, World&, int) override {
        ++permits;
        return permit;
    }
    void gun_shot(UpdateCtx&, World&, int pool, int r) override {
        CHECK(pool == kPool8);
        shots.emplace_back(g ? g->game_frames : 0u, r);
    }
    bool launched(const World&, int weapon) override { return launchers.count(weapon) != 0; }
    void launch(UpdateCtx&, World&, int weapon, int pool, int rec) override {
        launches.emplace_back(g ? g->game_frames : 0u, weapon, pool, rec);
    }
    void ball(World&, int pool, int rec, int heading, int life, int kind) override {
        balls.emplace_back(pool, rec, heading, life, kind);
    }
    void other_weapon(World&, int weapon, int pool, int rec) override { others.emplace_back(weapon, pool, rec); }
    void smoke(UpdateCtx&, int pool, int rec, int arg) override { smokes.emplace_back(pool, rec, arg); }
};

// A wave with n gun records after the gate's two posts, the player's ship far away, the view at
// the origin with Size 1 (screen = world >> 3).
struct Rig {
    World w;
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyLatch keys;
    JoyState joy;
    JoyButtons jb;
    is::shell::Rng rng;
    FrameHost host;
    TestGunHost gh;
    GunWords gw;
    HazardClassTable table{};
    UpdateCtx c{FlightCtx{w.pools, w.ships, g, keys, host, rng, w.play_mode, w.race}, f, view, host, joy, jb};

    explicit Rig(int n = 1) {
        host.world = &w;
        host.f = &f;
        gh.g = &g;
        fill_hazard_classes(table);
        g.now = 100000;
        g.game_frames = 1000;
        g.size = 1;
        g.detail = 3;
        g.ship_pool = kPoolShips;
        g.last_ship = 0;
        w.size = 1;
        w.detail = 3;
        w.kind = 3;
        view.play_w = 640;
        view.play_h = 480;
        view.shift = 3;
        for (int p = 0; p < kPoolCount; ++p)
            if (w.pools.exists(p)) w.pools.set_in_use(p, 0);
        w.pools.set_in_use(kPoolShips, 1);
        ObjectRecord& s = w.pools.rec(kPoolShips, 0);
        s.x = 24000, s.y = 24000, s.mass = 160, s.extent = 264, s.owner_pool = -1, s.state = 0;
        w.pools.resize(kPool8, static_cast<std::int16_t>(kFirstGun + n));
        w.pools.set_in_use(kPool8, static_cast<std::int16_t>(kFirstGun + n));
        w.gun_retarget_due = 0xffffffffu;  // no re-target unless a test asks
        w.gun_aim_frame = 0xffffffffu;  // no fire window unless a test asks
        for (int k = 0; k < n; ++k) make_gun(k, kMissileLauncher, 8000 + 2000 * k, 8000);
    }
    int rec(int k) const { return kFirstGun + k; }
    ObjectRecord& G(int k) { return w.pools.rec(kPool8, rec(k)); }
    HazardEntry E(int k) { return hazard_entry(w, rec(k)); }
    // A gun record of class c as the placement leaves it (hazards.md 3.2 step 6) with the
    // image builder's side-33 geometry at Size 1 (size 34, gap 4, extent 272), on screen.
    void make_gun(int k, HazardClassId cls, int x, int y) {
        const HazardClass& row = hazard_class_row(table, cls);
        ObjectRecord& o = G(k);
        o = ObjectRecord{};
        o.x = static_cast<std::int16_t>(x), o.y = static_cast<std::int16_t>(y);
        o.state = 0, o.on_screen = 1, o.collided = 0;
        o.mass = row.mass, o.max_damage = row.max_damage, o.fixed = row.stationary;
        o.size = 34, o.gap = 4, o.src_y = 4, o.extent = 272, o.blast_size = 9, o.hit_sound = 6;
        o.owner_pool = -1;
        o.on_damage.set(kDamageGeneric);
        o.on_destroy.set(kDestroyPickup);
        HazardEntry e = E(k);
        e.kind() = kHazardKindGun;
        e.class_id() = static_cast<std::int16_t>(cls);
        e.weapon() = row.weapon;
        e.burst() = row.burst;
        e.burst_count() = 0;
        e.image_slot() = 0x1b;
        e.place() = -1;
        e.target_pool() = -1;
        e.target_rec() = 0xff;
        e.target_cells() = kGunNoTarget;
        e.set_hold_until(0);
    }
    // Ship j of the ship pool at (x, y), in play.
    ObjectRecord& ship(int j, int x, int y) {
        if (g.last_ship < j) g.last_ship = static_cast<std::int16_t>(j);
        if (w.pools.in_use(kPoolShips) <= j) w.pools.set_in_use(kPoolShips, static_cast<std::int16_t>(j + 1));
        ObjectRecord& s = w.pools.rec(kPoolShips, j);
        s.x = static_cast<std::int16_t>(x), s.y = static_cast<std::int16_t>(y), s.state = 0, s.owner_pool = -1;
        return s;
    }
    // Gun k targets ship 0 at `cells` cells straight below it.
    void target_below(int k, int cells) {
        ship(0, G(k).x, G(k).y + 8 * cells);
        HazardEntry e = E(k);
        e.target_pool() = kPoolShips;
        e.target_rec() = 0;
        e.target_cells() = static_cast<std::int16_t>(cells);
    }
    void pass(int k) { move_gun_hazard(c, w, gw, gh, rec(k)); }
    // The pool-8 mover's head and tail around the gun records (hazards.md 3.6; hazard_blocks.h):
    // the flags, the marks' count, then DGROUP:0x6988 and DGROUP:0x666c after the pass.
    void frame() {
        w.gun_retargeted = 0, w.gun_aimed = 0, w.no_fan_yet = 1;
        w.dust_mark_count = add16(idiv16(add16(g.detail, 1), 2), 2);
        for (int k = 0; k < w.pools.in_use(kPool8) - kFirstGun; ++k) {
            if (G(k).state != 0) continue;
            G(k).collided = 0;
            pass(k);
        }
        if (w.gun_retargeted != 0) w.gun_retarget_due = g.now + 1000u;
        if (w.gun_aimed != 0) w.gun_aim_frame = g.game_frames + (w.kind == 6 ? 3u : 8u);
        g.game_frames += 1;
        g.now += 28;
    }
};

// The number of rand() draws between two Rng states (at most 64).
int draws(is::shell::Rng before, const is::shell::Rng& after) {
    for (int n = 0; n <= 64; ++n) {
        if (before.state() == after.state()) return n;
        before.rand();
    }
    return -1;
}

// A state whose next draws satisfy `pred` (an Rng copy it may draw from).
template <class Pred>
std::uint32_t state_where(Pred pred) {
    for (std::uint32_t s = 1;; ++s) {
        is::shell::Rng r;
        r.set_state(s);
        if (pred(r)) return s;
    }
}

}  // namespace

// ---- the small pieces

TEST_CASE("guns: the spin step is weapon + 2 for the FAN, else 1; the heading wraps 0 ... 15 [BYTES seg12:0x5884-0x58e0]") {
    CHECK(gun_spin_step(kFanBlows) == 1);
    CHECK(gun_spin_step(kFanSucks) == -1);
    CHECK(gun_spin_step(11) == 1);
    CHECK(gun_spin_step(1) == 1);
    CHECK(gun_spin_step(0) == 1);
    ObjectRecord o{};
    o.frame = 15;
    spin_gun(o, 11);
    CHECK(o.frame == 0);
    spin_gun(o, kFanSucks);
    CHECK(o.frame == 15);
    spin_gun(o, kFanSucks);
    CHECK(o.frame == 14);
    o.frame = 7;
    spin_gun(o, kFanBlows);
    CHECK(o.frame == 8);
}

TEST_CASE("guns: seg12:0x67e8 steps one heading the short way, 9 or more the other way [BYTES seg12:0x6875-0x68f7]") {
    // direction16(num = dy, den = dx): up 0, right 4, down 8, left 12 (flight.cpp).
    const std::int16_t gx = 8000, gy = 8000;
    auto turn = [&](int tx, int ty, int mode, int frame) {
        return turn_gun(gx, gy, static_cast<std::int16_t>(tx), static_cast<std::int16_t>(ty),
                        static_cast<std::int16_t>(mode), static_cast<std::int16_t>(frame));
    };
    // Target above: bearing 0.
    CHECK(turn(8000, 7000, kAimToward, 0) == 0);
    CHECK(turn(8000, 7000, kAimToward, 4) == 3);   // 4 - 0 < 9: back
    CHECK(turn(8000, 7000, kAimToward, 8) == 7);
    CHECK(turn(8000, 7000, kAimToward, 9) == 10);  // a gap of 9: forward
    CHECK(turn(8000, 7000, kAimToward, 15) == 0);  // forward past 15 wraps to 0
    // Target below: bearing 8.
    CHECK(turn(8000, 9000, kAimToward, 0) == 1);
    CHECK(turn(8000, 9000, kAimToward, 15) == 14);
    // Target left: bearing 12.
    CHECK(turn(7000, 8000, kAimToward, 4) == 5);   // 12 - 4 = 8 < 9
    CHECK(turn(7000, 8000, kAimToward, 3) == 2);   // 12 - 3 = 9: back
    CHECK(turn(7000, 8000, kAimToward, 0) == 15);  // back below 0 wraps to 15
    CHECK(turn(7000, 8000, kAimToward, 12) == 12);
    // Mode 5 aims at the opposite bearing: a target to the right is aimed from the left.
    CHECK(turn(9000, 8000, kAimAway, 12) == 12);
    CHECK(turn(9000, 8000, kAimToward, 12) == 11);  // bearing 4: 12 - 4 = 8 < 9
    // Another mode keeps the frame (no caller passes one) [DESIGN ADR 0016 decision 1].
    CHECK(turn(9000, 8000, 3, 6) == 6);
}

TEST_CASE("guns: seg12:0x67e8 takes dx and dy across the world's half size [BYTES seg12:0x67f5-0x6872]") {
    // A gun at x = 100 and a target at x = 25500: dx = 25400 > (3200 & ~1) << 2 = 12800, so dx =
    // -(25600 - 25500) - 100 = -200: the target lies to the left (bearing 12), not the right.
    CHECK(turn_gun(100, 8000, 25500, 8000, kAimToward, 4) == 5);
    CHECK(turn_gun(100, 8000, 12900, 8000, kAimToward, 4) == 4);  // 12800: no wrap, right
    CHECK(turn_gun(25500, 8000, 100, 8000, kAimToward, 12) == 11);  // 8·3200 + 100 - 25500 = 200: right
    // The same on y: a target at y = 25500 above a gun at y = 100 (bearing 0).
    CHECK(turn_gun(8000, 100, 8000, 25500, kAimToward, 1) == 0);
}

TEST_CASE("guns: seg12:0x6706 takes the nearest ship 0 ... DGROUP:0x9316 in state 0 under 700 cells [BYTES seg12:0x674a-0x67da]") {
    Rig r(1);
    r.make_gun(0, kMissileLauncher, 8000, 8000);
    r.ship(0, 8000 + 8 * 300, 8000);
    r.ship(1, 8000 + 8 * 200, 8000).state = 1;  // out of play
    r.ship(2, 8000, 8000 + 8 * 300);            // as near as ship 0: the earlier one stays
    CHECK(nearest_ship(r.w, r.g, r.rec(0)) == pool_rec(kPoolShips, 0));
    r.ship(2, 8000, 8000 - 8 * 250);
    CHECK(nearest_ship(r.w, r.g, r.rec(0)) == pool_rec(kPoolShips, 2));
    // Any ship, the player's included (ship 0), and the last index DGROUP:0x9316 itself.
    r.g.last_ship = 3;
    r.ship(3, 8000 + 8 * 10, 8000);
    CHECK(nearest_ship(r.w, r.g, r.rec(0)) == pool_rec(kPoolShips, 3));
    r.g.last_ship = 2;
    CHECK(nearest_ship(r.w, r.g, r.rec(0)) == pool_rec(kPoolShips, 2));
    // 700 cells is too far, 699 is not.
    for (int j = 0; j <= 3; ++j) r.w.pools.rec(kPoolShips, j).state = 1;
    r.g.last_ship = 0;
    r.ship(0, 8000 + 8 * 700, 8000);
    CHECK(nearest_ship(r.w, r.g, r.rec(0)) == -1);
    r.ship(0, 8000 + 8 * 699, 8000);
    CHECK(nearest_ship(r.w, r.g, r.rec(0)) == pool_rec(kPoolShips, 0));
}

TEST_CASE("guns: the damage percentage min(lo16(100·damage)/(max/2), 100) [BYTES seg12:0x57ce-0x57f7]") {
    CHECK(gun_damage_percent(0, 100) == 0);
    CHECK(gun_damage_percent(31, 100) == 62);
    CHECK(gun_damage_percent(30, 100) == 60);
    CHECK(gun_damage_percent(51, 100) == 100);  // 102 capped
    CHECK(gun_damage_percent(13, 51) == 52);    // 51 / 2 = 25, 1300 / 25 = 52
    CHECK(gun_damage_percent(400, 100) == -510);  // lo16(40000) = -25536, / 50
    CHECK_FALSE(gun_damage_percent(5, 1).has_value());  // 1 / 2 = 0: a divide trap
}

TEST_CASE("guns: the FAN's push on an object, worked from seg12:0x5972-0x5a37") {
    // s = 1, d = 100, (dx, dy) = (60, -80), mass 160: q = 260 / 100 = 2, f = (2500 / 100) / 2 = 12,
    // v = (720 / 100, -960 / 100) = (7, -9).
    auto v = fan_object_push(1, 100, 60, -80, 160);
    REQUIRE(v);
    CHECK(v->vx == 7);
    CHECK(v->vy == -9);
    // s = -1: f = -25 / 2 = -12, then (2·-12) / 3 = -8: v = (-480 / 100, 640 / 100) = (-4, 6).
    v = fan_object_push(-1, 100, 60, -80, 160);
    REQUIRE(v);
    CHECK(v->vx == -4);
    CHECK(v->vy == 6);
    // d below 70 counts as 70: mass 0, q = 1, f = 2500 / 70 = 35, vx = 30·35 / 70 = 15.
    v = fan_object_push(1, 30, 30, 0, 0);
    REQUIRE(v);
    CHECK(v->vx == 15);
    CHECK(v->vy == 0);
    // A heavy object: mass 8000, q = 81, f = 25 / 81 = 0.
    v = fan_object_push(1, 100, 60, -80, 8000);
    REQUIRE(v);
    CHECK(v->vx == 0);
    // mass + 100 in -99 ... 99 divides by zero in the original [DESIGN ADR 0016 decision 4].
    CHECK_FALSE(fan_object_push(1, 100, 60, -80, -150).has_value());
}

TEST_CASE("guns: the FAN's push on a shot and its pull on a mark, worked from seg12:0x5aea-0x5b8e and seg12:0x5dfb-0x5ebc") {
    // A shot: level 0, k = 3000 + 1500, f = (4500 / 100) / 2 = 22, vx = 50·22 / 100 = 11.
    VelocityStep v = fan_shot_push(1, 100, 50, 0, 0);
    CHECK(v.vx == 11);
    CHECK(v.vy == 0);
    CHECK(fan_shot_push(-1, 100, 50, 0, 0).vx == -11);
    // Level 30: 150·30 = 4500 > 3000, k = 6000, f = 30, vx = 15.
    CHECK(fan_shot_push(1, 100, 50, 0, 30).vx == 15);
    // d below 40 counts as 40: f = (4500 / 40) / 2 = 56, vx = 10·56 / 40 = 14.
    CHECK(fan_shot_push(1, 10, 10, 0, 0).vx == 14);
    // A mark: level 0, (1000 - 100)^2 / (50000·12) = 1, F = 2, vx = 100·2 / 100 = 2.
    v = fan_dust_pull(1, 100, 100, -50, 0);
    CHECK(v.vx == 2);
    CHECK(v.vy == -1);
    // Level 10 (and above, capped): 810000 / 100000 = 8, F = 9.
    CHECK(fan_dust_pull(1, 100, 100, 0, 10).vx == 9);
    CHECK(fan_dust_pull(1, 100, 100, 0, 20).vx == 9);
    CHECK(fan_dust_pull(-1, 100, 100, 0, 10).vx == -9);
    // At 999 cells F = 1.
    CHECK(fan_dust_pull(1, 999, 999, 0, 0).vx == 1);
}

TEST_CASE("guns: the recoil (lo8(h) << 8) / mass in mode 5, (h << 7) / mass in mode 2 [BYTES seg12:0x6124-0x61cc]") {
    CHECK(gun_recoil(-16, 1000, kAimAway) == -4);   // -4096 / 1000
    CHECK(gun_recoil(-16, 1000, kAimToward) == -2);  // -2048 / 1000
    CHECK(gun_recoil(6, 1000, kAimAway) == 1);      // 1536 / 1000
    CHECK(gun_recoil(6, 1000, kAimToward) == 0);    // 768 / 1000
    CHECK(gun_recoil(16, 250, kAimToward) == 8);    // 2048 / 250
    CHECK_FALSE(gun_recoil(6, 0, kAimToward).has_value());  // a divide trap [DESIGN ADR 0016 decision 4]
}

// ---- the routine

TEST_CASE("guns: the call counter DGROUP:0xd16 runs 0 ... 4 over every gun call [BYTES seg12:0x5645-0x5650]") {
    Rig r(2);
    std::vector<std::int16_t> seen;
    for (int i = 0; i < 6; ++i) {
        r.pass(i % 2);
        seen.push_back(r.gw.calls);
    }
    CHECK(seen == std::vector<std::int16_t>{1, 2, 3, 4, 0, 1});
}

TEST_CASE("guns: the re-target on the clock: the nearest ship, its distance, DGROUP:0x949a [BYTES seg12:0x5685-0x5787]") {
    Rig r(1);
    r.G(0).on_screen = 0;  // the re-target needs no screen
    r.ship(0, r.G(0).x + 8 * 120, r.G(0).y);
    r.w.gun_retarget_due = r.g.now - 1;
    const is::shell::Rng before = r.rng;
    r.pass(0);
    CHECK(r.w.gun_retargeted == 1);
    CHECK(r.E(0).target_pool() == kPoolShips);
    CHECK(r.E(0).target_rec() == 0);
    CHECK(r.E(0).target_cells() == 120);
    CHECK(r.E(0).burst_count() == 0);
    CHECK(draws(before, r.rng) == 0);  // an unflagged gun: no burst roll
    // The clock equal to now is not due; a live target keeps everything.
    r.w.gun_retargeted = 0;
    r.w.gun_retarget_due = r.g.now;
    r.E(0).target_cells() = 33;
    r.pass(0);
    CHECK(r.w.gun_retargeted == 0);
    CHECK(r.E(0).target_cells() == 33);
    // The target out of play re-targets at once: no ship left, +0x26 = -1, +0x28 = 0xff, 20000.
    r.w.pools.rec(kPoolShips, 0).state = 1;
    r.pass(0);
    CHECK(r.w.gun_retargeted == 1);
    CHECK(r.E(0).target_pool() == -1);
    CHECK(r.E(0).target_rec() == 0xff);
    CHECK(r.E(0).target_cells() == kGunNoTarget);
    // No target and the clock not due: nothing.
    r.w.gun_retargeted = 0;
    r.pass(0);
    CHECK(r.w.gun_retargeted == 0);
}

TEST_CASE("guns: the turret's burst roll at a re-target: rand() % 3 = 0 gives rand() % 4 + 3, else the count stays [BYTES seg12:0x5753-0x5787]") {
    Rig r(1);
    r.make_gun(0, kGunTurret, 8000, 8000);
    r.G(0).on_screen = 0;
    r.ship(0, 8000, 8000 + 8 * 100);
    r.w.gun_retarget_due = 0;
    r.E(0).burst_count() = 2;
    r.rng.set_state(state_where([](is::shell::Rng& g) { return g.rand() % 3 != 0; }));
    is::shell::Rng before = r.rng;
    r.pass(0);
    CHECK(draws(before, r.rng) == 1);
    CHECK(r.E(0).burst_count() == 2);
    r.rng.set_state(state_where([](is::shell::Rng& g) {
        if (g.rand() % 3 != 0) return false;
        return g.rand() % 4 == 1;
    }));
    before = r.rng;
    r.pass(0);
    CHECK(draws(before, r.rng) == 2);
    CHECK(r.E(0).burst_count() == 4);
}

TEST_CASE("guns: off screen outside a race a gun neither turns, smokes, fires nor draws, and finds no pair [BYTES seg12:0x57b5-0x57cb seg12:0x62a7-0x62c6]") {
    Rig r(1);
    r.G(0).on_screen = 0;
    r.G(0).damage = 90;  // past half: would spin
    r.G(0).frame = 3;
    r.target_below(0, 100);
    r.w.gun_aim_frame = 0;
    const is::shell::Rng before = r.rng;
    r.pass(0);
    CHECK(r.G(0).frame == 3);
    CHECK(r.host.drawn.empty());
    CHECK(r.host.collided.empty());
    CHECK(draws(before, r.rng) == 0);
    // In a race the same gun goes on.
    r.w.kind = 6;
    r.pass(0);
    CHECK(r.G(0).frame == 4);
    CHECK(r.host.drawn.size() == 1);
    CHECK(r.host.collided.size() == 1);
}

TEST_CASE("guns: a course's gun aims at the ship furthest on, however far, and rests once it has finished [BYTES seg12:0x6714-0x6747]") {
    Rig r(1);
    r.w.kind = r.g.wave_kind = 6;
    r.w.race.flags = 8;
    r.w.race.laps = 5;
    r.ship(0, 8100, 8000);
    r.ship(1, 20000, 20000);  // further than the 700 cells of other waves
    r.w.last_ship = 1;
    for (int i = 0; i < 2; ++i) r.w.ships[static_cast<std::size_t>(i)].alive = 1;
    r.w.ships[0].laps = 1, r.w.ships[0].checkpoint = 2;
    r.w.ships[1].laps = 1, r.w.ships[1].checkpoint = 3;
    GunHost h;
    CHECK(h.race_target(r.c, r.w, r.rec(0)) == 0x0e01);
    r.w.pools.rec(kPoolShips, 1).race_status = kFinished;
    CHECK(h.race_target(r.c, r.w, r.rec(0)) == -1);  // idle, though the other ship still races
    r.w.pools.rec(kPoolShips, 0).state = 1, r.w.pools.rec(kPoolShips, 1).state = 1;
    CHECK(h.race_target(r.c, r.w, r.rec(0)) == -1);
}

TEST_CASE("guns: a course's gun leads its target within 400 cells, by its weapon's speed [BYTES seg12:0x6902-0x6a5e]") {
    Rig r(1);
    r.w.kind = r.g.wave_kind = 6;
    r.make_gun(0, kDoughnutLauncher, 5000, 5000);
    ObjectRecord& s = r.ship(0, 6000, 5000);
    s.extent = 264, s.vx = 0, s.vy = 50;
    GunHost h;
    const auto aim = [&](int weapon, int cells, int frame) {
        r.E(0).weapon() = static_cast<std::int16_t>(weapon);
        r.E(0).target_cells() = static_cast<std::int16_t>(cells);
        return h.race_aim(r.c, r.w, r.rec(0), 0, static_cast<std::int16_t>(frame));
    };
    // To the middle of the ship: (1132, 132), at 1141. Weapon 11, 58 units: vx = (58·1141)/1132 = 58,
    // vy = 50 + (132·58)/1141 = 56, heading 6, so one step on from 4.
    CHECK(aim(11, 400, 4) == 5);
    CHECK(aim(11, 400, 6) == 6);
    CHECK(aim(11, 400, 14) == 13);  // 8 steps down
    CHECK(aim(11, 400, 15) == 0);   // 9 steps: up, over 15
    CHECK(aim(11, 400, 7) == 6);
    // Weapon 1, 300 units: vx = 302, vy = 50 + 34 = 84, heading 5; weapon 10, 42: vx = 42, vy = 54, 6; none of the list,
    // 90: vx = 90, vy = 60, 6; 4, 86: vx = 86, vy = 59, 6.
    CHECK(aim(1, 100, 4) == 5);
    CHECK(aim(1, 100, 5) == 5);
    CHECK(aim(1, 100, 6) == 5);
    CHECK(aim(10, 100, 6) == 6);
    CHECK(aim(4, 100, 6) == 6);
    CHECK(aim(2, 100, 6) == 6);
    // Each weapon's speed V by a ship that crosses faster, so that the next speed gives another heading: vx =
    // (V·1141)/1132, vy = the ship's + (132·V)/1141, and 100·vy/vx against the bounds 19, 65, 154 and 500.
    struct Lead {
        int across = 0, weapon = 0, heading = 0;
    };
    for (const Lead& k : {Lead{127, 1, 5}, Lead{127, 4, 7}, Lead{127, 5, 7}, Lead{127, 2, 6}, Lead{127, 14, 6},  // 300, 86, 86, 90, 90
                          Lead{100, 11, 7}, Lead{100, 4, 6}, Lead{100, 5, 6},                                   // 58, 86, 86
                          Lead{210, 10, 8}, Lead{210, 16, 8}, Lead{210, 11, 7}}) {                              // 42, 42, 58
        CAPTURE(k.across);
        CAPTURE(k.weapon);
        s.vy = static_cast<std::int16_t>(k.across);
        CHECK(aim(k.weapon, 100, k.heading) == k.heading);
    }
    s.vy = 50;
    // Further off it turns to where the ship is: straight to the right, 4.
    CHECK(aim(11, 401, 4) == 4);
    CHECK(aim(11, 401, 6) == 5);
    // The gun's own velocity carried the aim and is put back to rest.
    CHECK(r.G(0).vx == 0);
    CHECK(r.G(0).vy == 0);
    // The ship's middle straight above: the original divides by 0, the gun keeps its heading.
    s.extent = 272, s.x = 5000 - 136, s.y = 3000;
    CHECK(aim(11, 100, 9) == 9);
}

TEST_CASE("guns: a course's gun shoots further at a ship that comes nearer, and not at all while no race runs [BYTES seg12:0x5fd5-0x608c]") {
    Rig r(1);
    r.w.kind = r.g.wave_kind = 6;
    r.target_below(0, 0);
    ObjectRecord& s = r.ship(0, 9000, 8000);
    GunHost h;
    const auto range = [&](int vx, int vy) {
        s.vx = static_cast<std::int16_t>(vx), s.vy = static_cast<std::int16_t>(vy);
        return h.race_fire_range(r.c, r.w, r.rec(0));
    };
    CHECK(range(0, 0) == 300);
    CHECK(range(-40, 0) == 360);
    CHECK(range(40, 0) == 240);
    CHECK(range(-25, 0) == 337);  // 75/2 = 37
    CHECK(range(25, 0) == 263);
    CHECK(range(0, 90) == 300);
    r.w.race.phase = kRaceNotShown;
    CHECK(range(-40, 0) == 0);
    r.w.race.phase = kRaceOver;
    CHECK(range(-40, 0) == 0);
}

TEST_CASE("guns: a GUN TURRET's burst asks for no race: it fires in the line-up too [BYTES seg12:0x6223-0x6265]") {
    Rig r(1);
    r.w.kind = r.g.wave_kind = 6;
    r.w.race.phase = kRaceNotShown;
    r.make_gun(0, kGunTurret, 8000, 8000);
    r.target_below(0, 150);
    r.E(0).burst_count() = 5;
    for (int k = 0; k < 40 && r.gh.shots.size() < 2; ++k) r.pass(0);
    CHECK(r.gh.shots.size() == 2);
    CHECK(r.E(0).burst_count() == 3);
    // Its aimed fire holds: the range is 0.
    r.w.gun_aim_frame = 0;
    r.E(0).burst_count() = 0;
    for (int k = 0; k < 40; ++k) r.pass(0);
    CHECK(r.gh.shots.size() == 2);
    CHECK(r.gh.launches.empty());
}

TEST_CASE("guns: a moving gun brakes and moves one step, a stationary one stays [BYTES seg12:0x578d-0x57b0]") {
    Rig r(1);
    r.make_gun(0, kFlameThrower, 8000, 8000);  // MOVING
    CHECK(r.G(0).fixed == 0);
    r.G(0).vx = 20, r.G(0).vy = -12;  // |vx| + |vy| = 32 >= 30: each axis one unit toward 0
    r.pass(0);
    CHECK(r.G(0).vx == 19);
    CHECK(r.G(0).vy == -11);
    CHECK(r.G(0).x == 8019);
    CHECK(r.G(0).y == 7989);
    r.make_gun(0, kMissileLauncher, 8000, 8000);  // STATIONARY
    r.G(0).vx = 20;
    r.pass(0);
    CHECK(r.G(0).x == 8000);
    CHECK(r.G(0).vx == 20);
}

TEST_CASE("guns: the smoke above 60 %: rand() % 200 below it, rand() % 20 = 3, seg7:0x5b68(8, r, 1) [BYTES seg12:0x57ce-0x5838]") {
    Rig r(1);
    r.G(0).damage = 31;  // 62 % (and past half? 31 < 50: no spin)
    r.rng.set_state(state_where([](is::shell::Rng& g) {
        if (!(g.rand() % 200 < 62)) return false;
        return g.rand() % 20 == 3;
    }));
    is::shell::Rng before = r.rng;
    r.pass(0);
    CHECK(r.gh.smokes == std::vector<std::tuple<int, int, int>>{{kPool8, r.rec(0), 1}});
    CHECK(draws(before, r.rng) == 2);
    // 60 % draws nothing.
    r.gh.smokes.clear();
    r.G(0).damage = 30;
    before = r.rng;
    r.pass(0);
    CHECK(r.gh.smokes.empty());
    CHECK(draws(before, r.rng) == 0);
}

TEST_CASE("guns: damaged past half or held, a gun turns +1 a call and never fires (s6-images-verify.md 35) [BYTES seg12:0x583b-0x58f8]") {
    Rig r(1);
    r.target_below(0, 100);
    r.w.gun_aim_frame = 0;  // the window open
    r.G(0).frame = 14;
    r.G(0).damage = 51;  // 100 / 2 = 50 < 51
    r.rng.set_state(state_where([](is::shell::Rng& g) {
        // no smoke at 100 %: the second draw must not be 3
        g.rand();
        return g.rand() % 20 != 3;
    }));
    r.pass(0);
    CHECK(r.G(0).frame == 15);
    r.pass(0);
    CHECK(r.G(0).frame == 0);
    CHECK(r.w.gun_aimed == 0);
    CHECK(r.gh.launches.empty());
    // At exactly half the gun aims (and sets the window's flag).
    r.G(0).damage = 50;
    r.pass(0);
    CHECK(r.w.gun_aimed == 1);
    // A hold after now spins; a hold equal to now does not.
    r.G(0).damage = 0;
    r.w.gun_aimed = 0;
    r.E(0).set_hold_until(r.g.now + 1);
    const std::int16_t f0 = r.G(0).frame;
    r.pass(0);
    CHECK(r.G(0).frame == (f0 + 1) % 16);
    CHECK(r.w.gun_aimed == 0);
    r.E(0).set_hold_until(r.g.now);
    r.pass(0);
    CHECK(r.w.gun_aimed == 1);
}

TEST_CASE("guns: the aim needs a target and frame# after DGROUP:0x666c (unsigned, strict) [BYTES seg12:0x5f01-0x5f27]") {
    Rig r(1);
    r.target_below(0, 300);  // out of range: no draws in the aim pass
    r.w.gun_aim_frame = r.g.game_frames;
    r.pass(0);
    CHECK(r.w.gun_aimed == 0);
    r.w.gun_aim_frame = r.g.game_frames - 1;
    r.pass(0);
    CHECK(r.w.gun_aimed == 1);
    r.w.gun_aimed = 0;
    r.E(0).target_pool() = -1;
    r.pass(0);
    CHECK(r.w.gun_aimed == 0);
}

TEST_CASE("guns: a stationary gun turns towards its target one heading per aim pass [BYTES seg12:0x5f7e-0x5fc7] [ORACLE hazards-0003]") {
    Rig r(1);
    r.target_below(0, 300);  // bearing 8
    r.G(0).frame = 4;
    r.w.gun_aim_frame = 0;
    std::vector<std::int16_t> frames;
    for (int i = 0; i < 6; ++i) {
        r.frame();
        frames.push_back(r.G(0).frame);
    }
    // The window opens one frame in nine: frame#s 1000, 1009, ... (gun_aim_frame = frame# + 8).
    CHECK(frames == std::vector<std::int16_t>{5, 5, 5, 5, 5, 5});
    for (int i = 0; i < 30; ++i) r.frame();
    CHECK(r.G(0).frame == 8);
}

TEST_CASE("guns: fire only inside 200 cells in mode 2, two rand() per aim pass, the permission, life 200/16 [BYTES seg12:0x608e-0x61cc]") {
    Rig r(1);
    r.make_gun(0, kFlameThrower, 8000, 8000);
    r.G(0).fixed = 1;  // held still: mode 2 whatever the distance
    r.target_below(0, 200);
    r.G(0).frame = 8;
    r.w.gun_aim_frame = 0;
    // A favourable draw pair: odd coin (ignored, weapon 5), then rand() & 3 = 0.
    const std::uint32_t good = state_where([](is::shell::Rng& g) {
        g.rand();
        return (g.rand() & 3) == 0;
    });
    r.rng.set_state(good);
    is::shell::Rng before = r.rng;
    r.pass(0);
    CHECK(draws(before, r.rng) == 0);  // at 200 cells: no shot, no draw
    CHECK(r.gh.balls.empty());
    r.target_below(0, 199);
    r.rng.set_state(good);
    before = r.rng;
    const std::int16_t vy = r.G(0).vy;
    r.pass(0);
    CHECK(draws(before, r.rng) == 2);
    REQUIRE(r.gh.balls.size() == 1);
    CHECK(r.gh.balls[0] == std::make_tuple(kPool8, r.rec(0), 8, 12, 5));
    CHECK(r.gh.permits == 1);
    // The recoil of heading 8 (0, 16): vy -= (16 << 7) / 250 = 8.
    CHECK(r.G(0).vy == vy - 8);
    // The permission refused: no shot, no recoil, the draws spent.
    r.gh.permit = false;
    r.rng.set_state(good);
    before = r.rng;
    r.pass(0);
    CHECK(draws(before, r.rng) == 2);
    CHECK(r.gh.balls.size() == 1);
}

TEST_CASE("guns: a moving gun beyond 250 cells aims away and fires at once with life 16 and the recoil (lo8(h) << 8) / mass [BYTES seg12:0x5f2d-0x5f4b seg12:0x610c-0x615d]") {
    Rig r(1);
    r.make_gun(0, kSnowBlower, 8000, 8000);  // MOVING, weapon 4
    r.target_below(0, 260);                   // bearing 8, so mode 5 aims at 0
    r.G(0).frame = 1;
    r.w.gun_aim_frame = 0;
    r.rng.set_state(state_where([](is::shell::Rng& g) {
        g.rand();
        return (g.rand() & 3) == 0;
    }));
    r.gh.permit = false;  // mode 5 does not ask
    r.pass(0);
    CHECK(r.G(0).frame == 0);
    REQUIRE(r.gh.balls.size() == 1);
    CHECK(r.gh.balls[0] == std::make_tuple(kPool8, r.rec(0), 0, 16, 4));
    CHECK(r.gh.permits == 0);
    // Heading 0 is (0, -16): vy -= (0xf0 << 8) / 400 = -4096 / 400 = -10, after the brake and the
    // step (vy 0).
    CHECK(r.G(0).vy == 10);
}

TEST_CASE("guns: the weapon use: the launcher for launched weapons, the balls, the other cases [BYTES seg12:0x6dea-0x6ed6]") {
    Rig r(1);
    r.target_below(0, 100);
    r.G(0).frame = 8;
    const std::uint32_t good = state_where([](is::shell::Rng& g) {
        g.rand();
        return (g.rand() & 3) == 0;
    });
    auto shoot = [&](std::int16_t weapon) {
        r.E(0).weapon() = weapon;
        r.w.gun_aim_frame = 0;
        r.rng.set_state(good);
        r.pass(0);
    };
    shoot(11);  // MISSILE LAUNCHER: DUMB MISSILES
    REQUIRE(r.gh.launches.size() == 1);
    CHECK(std::get<1>(r.gh.launches[0]) == 11);
    CHECK(std::get<2>(r.gh.launches[0]) == kPool8);
    CHECK(std::get<3>(r.gh.launches[0]) == r.rec(0));
    shoot(16);  // DOUGHNUT LAUNCHER
    shoot(10);  // MINE LAYER
    shoot(14);  // BATTERY LAUNCHER
    CHECK(r.gh.launches.size() == 4);
    shoot(2);
    shoot(23);
    CHECK(r.gh.others == std::vector<std::tuple<int, int, int>>{{2, kPool8, r.rec(0)}, {23, kPool8, r.rec(0)}});
    shoot(7);  // no case: nothing
    CHECK(r.gh.launches.size() == 4);
    CHECK(r.gh.others.size() == 2);
    CHECK(r.gh.balls.empty());
}

TEST_CASE("guns: the GUN TURRET never shoots in an aim pass; its burst shoots between the windows [BYTES seg12:0x60ad-0x6109 seg12:0x6223-0x6265]") {
    Rig r(1);
    r.make_gun(0, kGunTurret, 8000, 8000);
    r.target_below(0, 100);
    r.G(0).frame = 8;
    r.E(0).burst_count() = 3;
    // An aim pass: rand() & 3 = 0 (and rand() % 3 since the count is set): no shot of any kind.
    r.w.gun_aim_frame = 0;
    r.rng.set_state(state_where([](is::shell::Rng& g) { return (g.rand() & 3) == 0; }));
    is::shell::Rng before = r.rng;
    r.pass(0);
    CHECK(draws(before, r.rng) == 1);  // flagged: no coin; & 3 = 0 needs no % 3
    CHECK(r.gh.shots.empty());
    CHECK(r.gh.launches.empty());
    CHECK(r.gh.others.empty());
    r.rng.set_state(state_where([](is::shell::Rng& g) { return (g.rand() & 3) != 0; }));
    before = r.rng;
    r.pass(0);
    CHECK(draws(before, r.rng) == 2);
    CHECK(r.gh.shots.empty());
    // Between windows: rand() % 3 < 2 and the permission: a gun shot, one fewer.
    r.w.gun_aim_frame = 0xffffffffu;
    r.rng.set_state(state_where([](is::shell::Rng& g) { return g.rand() % 3 < 2; }));
    r.pass(0);
    CHECK(r.gh.shots.size() == 1);
    CHECK(r.E(0).burst_count() == 2);
    CHECK(r.gh.permits == 1);
    r.rng.set_state(state_where([](is::shell::Rng& g) { return g.rand() % 3 == 2; }));
    r.pass(0);
    CHECK(r.gh.shots.size() == 1);
    CHECK(r.gh.permits == 1);  // no permission asked after the refusing draw
    // 200 cells or no shots left: no draw.
    r.target_below(0, 200);
    before = r.rng;
    r.pass(0);
    CHECK(draws(before, r.rng) == 0);
    r.target_below(0, 100);
    r.E(0).burst_count() = 0;
    before = r.rng;
    r.pass(0);
    CHECK(draws(before, r.rng) == 0);
}

TEST_CASE("guns: no two aim-pass shots of a wave's guns in frames fewer than 8 apart, all inside the range [BYTES seg12:0x5f0c-0x5f27 seg12:0x6475-0x649f]") {
    Rig r(4);
    // Four missile launchers, two in range of the ship and two out of it.
    r.make_gun(0, kMissileLauncher, 8000, 8000);
    r.make_gun(1, kDoughnutLauncher, 8000 + 8 * 60, 8000);
    r.make_gun(2, kMissileLauncher, 8000, 8000 + 8 * 600);
    r.make_gun(3, kFlameThrower, 8000 + 8 * 40, 8000 - 8 * 20);
    r.G(1).fixed = 1;
    r.G(3).fixed = 1;
    r.ship(0, 8000 + 8 * 20, 8000 + 8 * 120);
    r.w.gun_retarget_due = 0;
    r.w.gun_aim_frame = 0;
    r.rng.srand(1234);
    std::vector<std::uint32_t> fired;
    for (int i = 0; i < 2000; ++i) {
        const std::size_t before = r.gh.launches.size() + r.gh.balls.size();
        r.frame();
        if (r.gh.launches.size() + r.gh.balls.size() != before) fired.push_back(r.g.game_frames - 1);
    }
    REQUIRE(fired.size() > 10);
    for (std::size_t i = 1; i < fired.size(); ++i) CHECK(fired[i] - fired[i - 1] >= 8);
    // The far launcher (about 480 cells: a target for seg12:0x6706, which reaches 700, but
    // beyond the 200-cell fire range of a stationary gun) never fired.
    for (const auto& l : r.gh.launches) CHECK(std::get<3>(l) != r.rec(2));
}

TEST_CASE("guns: the draw: src_x = frame·(size + gap) + gap with the size and gap at entry, seg8:0xb76(0x800 | r, 3, slot, 0) [BYTES seg12:0x5662-0x566d seg12:0x6269-0x62a2]") {
    Rig r(1);
    r.G(0).frame = 5;
    r.E(0).image_slot() = 0x1a;
    r.pass(0);
    REQUIRE(r.host.drawn.size() == 1);
    CHECK(r.host.drawn[0] == std::make_tuple(pool_rec(kPool8, r.rec(0)), 3, 0x1a, 0));
    CHECK(r.host.drawn_src_x[0] == 5 * 38 + 4);
    // The turret's geometry at Size 0: size 13, gap 2: 15f + 2.
    r.G(0).size = 13, r.G(0).gap = 2;
    r.pass(0);
    CHECK(r.host.drawn_src_x[1] == 5 * 15 + 2);
}

TEST_CASE("guns: the pair test on screen and not collided, the gun as caller [BYTES seg12:0x62a7-0x632e]") {
    Rig r(1);
    r.G(0).collided = 1;
    r.pass(0);
    CHECK(r.host.collided.empty());
    r.G(0).collided = 0;
    r.pass(0);
    REQUIRE(r.host.collided == std::vector<std::int16_t>{pool_rec(kPool8, r.rec(0))});
    CHECK(r.host.at[0] == std::make_pair(std::int16_t{8}, static_cast<std::int16_t>(r.rec(0))));
}

// ---- the FAN

TEST_CASE("guns: an on-screen FAN turns one cell a frame, +1 blowing and -1 sucking, whatever its damage or hold [BYTES seg12:0x5884-0x58e0] [ORACLE hazards-0003]") {
    Rig r(1);
    r.make_gun(0, kFan, 8000, 8000);
    CHECK(r.E(0).weapon() == kFanBlows);
    r.G(0).frame = 13;
    std::vector<std::int16_t> frames;
    for (int i = 0; i < 4; ++i) {
        r.frame();
        frames.push_back(r.G(0).frame);
    }
    CHECK(frames == std::vector<std::int16_t>{14, 15, 0, 1});
    r.E(0).weapon() = kFanSucks;
    r.E(0).set_hold_until(r.g.now + 5000);
    r.G(0).damage = 59;
    frames.clear();
    for (int i = 0; i < 3; ++i) {
        r.frame();
        frames.push_back(r.G(0).frame);
    }
    CHECK(frames == std::vector<std::int16_t>{0, 15, 14});
    // Off screen it stays.
    r.G(0).on_screen = 0;
    r.frame();
    CHECK(r.G(0).frame == 14);
    CHECK(r.gh.launches.empty());
    CHECK(r.gh.balls.empty());
}

TEST_CASE("guns: the FAN blows a visible free object away and sucks it in; fixed records and far ones stay [BYTES seg12:0x58fb-0x5a87]") {
    Rig r(1);
    r.make_gun(0, kFan, 8000, 8000);
    r.w.dust_mark_count = 0;
    ObjectRecord& s = r.ship(0, 8000 + 8 * 60, 8000 - 8 * 80);  // d = 100, (dx, dy) = (60, -80)
    s.mass = 160, s.fixed = 0, s.vx = 0, s.vy = 0;
    r.host.vis.count = 2;
    r.host.vis.pool[0] = kPoolShips, r.host.vis.rec[0] = 0;
    r.host.vis.pool[1] = kPool8, r.host.vis.rec[1] = static_cast<std::uint8_t>(r.rec(0));  // the FAN, fixed
    r.pass(0);
    CHECK(s.vx == 7);
    CHECK(s.vy == -9);
    r.E(0).weapon() = kFanSucks;
    s.vx = 0, s.vy = 0;
    r.pass(0);
    CHECK(s.vx == -4);
    CHECK(s.vy == 6);
    CHECK(r.G(0).vx == 0);
    s.x = static_cast<std::int16_t>(8000 + 8 * 400), s.y = 8000;  // 400 cells: out of reach
    s.vx = 0;
    r.pass(0);
    CHECK(s.vx == 0);
}

TEST_CASE("guns: the FAN pushes live gun shots and turns their near-miss skip off [BYTES seg12:0x5a8a-0x5bb1]") {
    Rig r(1);
    r.make_gun(0, kFan, 8000, 8000);
    r.w.dust_mark_count = 0;
    ShotState& S = r.host.slots;
    S.gun_slots = 3, S.defender_slots = 2;
    for (int j = 0; j < 5; ++j) S.word(j, shot::kAge) = -1;
    S.word(1, shot::kAge) = 5, S.word(1, shot::kLife) = 20;
    S.word(1, shot::kWorldX) = 8000 + 8 * 50, S.word(1, shot::kWorldY) = 8000 + 8 * 100;  // d = 111
    S.word(2, shot::kAge) = 20, S.word(2, shot::kLife) = 20;  // spent
    S.word(2, shot::kWorldX) = 8000 + 8 * 50, S.word(2, shot::kWorldY) = 8000;
    r.pass(0);
    // d = (50^2 + 100^2)^(1/2) by one Newton step: e = 125, (12500 / 125 + 125) / 2 = 112;
    // f = (4500 / 112) / 2 = 20; v = (50·20 / 112, 100·20 / 112) = (8, 17).
    CHECK(S.word(1, shot::kVx) == 8);
    CHECK(S.word(1, shot::kVy) == 17);
    CHECK(S.word(1, shot::kNoSkip) == 1);
    CHECK(S.word(2, shot::kVx) == 0);
    CHECK(S.word(2, shot::kNoSkip) == 0);
}

TEST_CASE("guns: the dust marks: the reseed's draws, the first FAN moves and draws them, DGROUP:0x949e cleared [BYTES seg12:0x5bb4-0x5ef8]") {
    Rig r(2);
    r.make_gun(0, kFan, 8000, 8000);
    r.make_gun(1, kFan, 9000, 8000);
    RecordingBlitter blit;
    r.host.blit = &blit;
    r.w.dust_mark_count = 2;
    r.w.no_fan_yet = 1;
    // The first pass reseeds both marks: six or seven draws each, no move, no draw.
    is::shell::Rng before = r.rng;
    r.pass(0);
    const int n = draws(before, r.rng);
    CHECK(n >= 12);
    CHECK(n <= 14);
    CHECK(r.w.no_fan_yet == 0);
    for (const DustMark& m : r.gw.marks) {
        if (&m - r.gw.marks.data() >= 2) {
            CHECK(m.age == 0);
            continue;
        }
        CHECK(m.age == 1);
        CHECK(m.life >= 90);
        CHECK(m.life <= 238);
        CHECK(m.vx >= -6);
        CHECK(m.vx <= 5);
    }
    CHECK(blit.calls.empty());
    // Mark 0 on screen, mark 1 by the FAN: the first FAN of the next pass ages, moves and draws.
    DustMark& m0 = r.gw.marks[0];
    m0.x = 800, m0.y = 800, m0.vx = 3, m0.vy = -2, m0.age = 5, m0.life = 100, m0.scr_x = 7, m0.scr_y = 9;
    DustMark& m1 = r.gw.marks[1];
    m1.x = 8000 + 8 * 100, m1.y = 8000, m1.vx = 0, m1.vy = 0, m1.age = 5, m1.life = 100;
    r.w.no_fan_yet = 1;
    before = r.rng;
    r.pass(0);
    CHECK(draws(before, r.rng) == 0);
    CHECK(m0.age == 6);
    CHECK(m0.x == 803);
    CHECK(m0.y == 798);
    // Mark 1 at 100 cells, blown away: F = 2, vx = 100·2 / 100 = 2, then moved.
    CHECK(m1.vx == 2);
    CHECK(m1.x == 8000 + 8 * 100 + 2);
    // The old square blacked, the new one painted in brush DGROUP:0x3b60 + 2·(6 % 5).
    REQUIRE(blit.calls.size() >= 4);
    CHECK(blit.calls[0] == pat_blt_call(kDcWindow, 7, 9, 2, 2, kBlackness));
    CHECK(m0.scr_x == 100);
    CHECK(m0.scr_y == 99);
    CHECK(blit.calls[1].op == BlitCall::kSelectBrush);
    CHECK(blit.calls[1].brush == wave_graphics(r.w).star[11]);
    CHECK(blit.calls[2] == pat_blt_call(kDcWindow, 100, 99, 2, 2, kPatCopy));
    CHECK(blit.calls[3].op == BlitCall::kSelectBrush);
    CHECK(r.w.no_fan_yet == 0);
    // The second FAN of the same pass pulls but neither moves nor draws.
    blit.calls.clear();
    r.pass(1);
    CHECK(m0.age == 6);
    CHECK(m0.x == 803);
    CHECK(blit.calls.empty());
}

TEST_CASE("guns: a dust mark is reborn in the part of the play area that shows the world") {
    // 1920 x 995 at Size 0, the ship at x 20000: the world stands in the columns 160 ... 1759.
    Rig r(1);
    r.make_gun(0, kFan, 8000, 8000);
    r.w.dust_mark_count = 5;
    r.view.play_w = 1920;
    r.view.play_h = 995;
    r.view.shift = 4;
    ViewInputs in;
    in.player_x = 20000;
    in.player_y = 12800;
    recentre(r.view, in);
    int seen = 0;
    for (int pass = 0; pass < 100; ++pass) {
        r.w.no_fan_yet = 1;
        is::shell::Rng rng = r.rng;
        for (DustMark& m : r.gw.marks) m.age = 0;
        r.pass(0);
        // The first mark takes the first two draws: rand() % 1600 from the view's left edge, rand() % 995.
        const int column = 160 + rng.rand() % 1600, row = rng.rand() % 995;
        const DustMark& m = r.gw.marks[0];
        CHECK(m.x == screen_to_world(r.view, static_cast<std::int16_t>(column), static_cast<std::int16_t>(row), 0).x);
        for (int k = 0; k < 5; ++k) {
            const DustMark& mark = r.gw.marks[static_cast<std::size_t>(k)];
            const ScreenPoint p = world_to_screen(r.view, mark.x, mark.y, 1, 0, 0);
            if (mark.x >= 0 && p.x >= 160 && p.x < 1760 && p.y >= 0 && p.y < 995) ++seen;
        }
    }
    CHECK(seen == 500);
}

TEST_CASE("guns: a mark leaving the screen gets age 0; the x wrap is 8·DGROUP:0x5a0 [BYTES seg12:0x5c62-0x5c84 seg12:0x5ed8-0x5ef5]") {
    Rig r(1);
    r.make_gun(0, kFan, 8000, 8000);
    RecordingBlitter blit;
    r.host.blit = &blit;
    r.w.dust_mark_count = 1;
    r.w.no_fan_yet = 1;
    DustMark& m = r.gw.marks[0];
    m.x = 25598, m.y = 100, m.vx = 5, m.vy = 0, m.age = 3, m.life = 100;
    r.pass(0);
    CHECK(m.x == 0);           // 25603 > 25600: 0
    CHECK(m.age == 4);         // on screen at (0, 12)
    m.x = 640 * 8 + 8, m.vx = 0;  // screen x 641 > W
    r.w.no_fan_yet = 1;
    r.pass(0);
    CHECK(m.age == 0);
}

// ---- hits and kills (collide.h dispatch, missile.h generic_on_damage, effects.h pickup_destroyed)

namespace {

using Sound = std::tuple<int, int, int, int>;

class KillCalls : public CollideHost {
public:
    std::vector<Sound> sounds;
    void sound(int id, int pool, int rec, int mode) override { sounds.emplace_back(id, pool, rec, mode); }
};

struct KillRig {
    World w;
    WaveGlobals g;
    CollideGlobals c;
    KillCalls h;
    ViewState view;
    VisibilityGlobals vis;
    is::shell::Rng rng;
    HazardClassTable table{};
    std::int16_t collider_pool = kPoolShips, collider_rec = 0, rock_heat = 0;
    CollideCtx x{w, g, c, h, view, &vis, rng, collider_pool, collider_rec, rock_heat};
    KillRig() {
        fill_hazard_classes(table);
        w.size = 1;
        w.player = 0;
        w.last_ship = 0;
        w.player_game = 1;
        w.roster.assign(1, RosterRecord{});
        g.now = 100000;
        w.pools.set_in_use(kPoolShips, 1);
        w.pools.resize(kPool8, 6);
        w.pools.set_in_use(kPool8, 6);
        ShipRecord& s = w.ships[0];
        s.alive = 1;
        s.roster_index = 0;
        ObjectRecord& p = w.pools.rec(kPoolShips, 0);
        p.size = 33, p.extent = 264, p.mass = 160, p.owner_pool = -1, p.on_damage.set(kDamageShip);
    }
    ObjectRecord& gun(int rec, HazardClassId cls) {
        const HazardClass& row = hazard_class_row(table, cls);
        ObjectRecord& o = w.pools.rec(kPool8, rec);
        o = ObjectRecord{};
        o.mass = row.mass, o.max_damage = row.max_damage, o.fixed = row.stationary;
        o.size = 34, o.gap = 4, o.extent = 272, o.blast_size = 9, o.hit_sound = 6, o.owner_pool = -1;
        o.on_damage.set(kDamageGeneric);
        o.on_destroy.set(kDestroyPickup);
        HazardEntry e = hazard_entry(w, rec);
        e.kind() = kHazardKindGun;
        e.class_id() = static_cast<std::int16_t>(cls);
        e.weapon() = row.weapon;
        e.image_slot() = 0x1b;
        return o;
    }
};

}  // namespace

TEST_CASE("guns: hazards-0003's three missile-launcher kills: state 1 at a damage of 103, +3400 score each, +6800 rating for a stationary gun [BYTES seg7:0x2652 seg8:0x7c11-0x7c79] [ORACLE hazards-0003]") {
    KillRig r;
    // Launcher 19 of m1: four hits of +2, thirty of +3, one of +2 to exactly 100, which is not above
    // max_damage: 35 hits, none of them a kill, each holding the gun 140 ms per point.
    ObjectRecord& o = r.gun(2, kMissileLauncher);
    CHECK(o.max_damage == 100);
    r.w.score = 4900;
    std::vector<std::int16_t> steps(4, 2);
    steps.insert(steps.end(), 30, 3);
    steps.push_back(2);
    for (std::int16_t a : steps) {
        CHECK(dispatch(r.x, kPool8, 2, kPoolShips, 0, a) == 0);
        CHECK(o.state == 0);
        CHECK(hazard_entry(r.w, 2).hold_until() == r.g.now + 140u * static_cast<std::uint32_t>(a));  // [BYTES seg8:0x6952-0x697b]
    }
    CHECK(o.damage == 100);
    CHECK(r.w.score == 4900u);
    // The three deaths of m1: 4900 -> 8300, 10300 -> 13700, 13700 -> 17100.
    const std::uint32_t before[3] = {4900, 10300, 13700};
    for (int k = 0; k < 3; ++k) {
        const int rec = 2 + k;
        if (k > 0) r.gun(rec, kMissileLauncher).damage = 100;
        r.w.score = before[k];
        const std::uint32_t rating = r.w.rating;
        CHECK(dispatch(r.x, kPool8, rec, kPoolShips, 0, 3) == 1);
        const ObjectRecord& d = r.w.pools.rec(kPool8, rec);
        CHECK(d.damage == 103);
        CHECK(d.state == 1);
        CHECK(r.w.score == before[k] + 3400u);
        CHECK(r.w.rating == rating + 6800u);  // P[8] and P[8] again for a `fixed` record
        // The break-up's FLANGE at the gun [BYTES seg7:0x2e5c-0x2e79].
        CHECK(std::find(r.h.sounds.begin(), r.h.sounds.end(), Sound{0x1a, kPool8, rec, 1}) != r.h.sounds.end());
    }
    // Destroyed: a further hit is refused by seg7:0x2652 past max_damage.
    const std::uint32_t score = r.w.score;
    CHECK(dispatch(r.x, kPool8, 2, kPoolShips, 0, 3) == 0);
    CHECK(r.w.score == score);
}

TEST_CASE("guns: hazards-0003's ram kill of a doughnut launcher (66 -> 112, +3400) and a launcher's death by another with no score step [BYTES seg8:0x7c11-0x7c3b] [ORACLE hazards-0003]") {
    KillRig r;
    ObjectRecord& o = r.gun(5, kDoughnutLauncher);
    CHECK(o.fixed == 0);  // MOVING
    o.damage = 66;
    r.w.score = 900;
    const std::uint32_t rating = r.w.rating;
    CHECK(dispatch(r.x, kPool8, 5, kPoolShips, 0, 46) == 1);
    CHECK(o.damage == 112);
    CHECK(o.state == 1);
    CHECK(r.w.score == 4300u);
    CHECK(r.w.rating == rating + 3400u);  // no `fixed` bonus
    // g2's launchers 2 ... 4 collide with each other (steps of +36): a death at 120 credits pool 8,
    // not the player.
    ObjectRecord& a = r.gun(3, kDoughnutLauncher);
    r.gun(4, kDoughnutLauncher);
    a.damage = 84;
    CHECK(dispatch(r.x, kPool8, 3, kPool8, 4, 36) == 1);
    CHECK(a.damage == 120);
    CHECK(a.state == 1);
    CHECK(r.w.score == 4300u);
    // A hit that does not kill: W[8]·a = 4a on the rating, nothing on the score.
    r.gun(2, kMissileLauncher);
    const std::uint32_t rating2 = r.w.rating;
    CHECK(dispatch(r.x, kPool8, 2, kPoolShips, 0, 5) == 0);
    CHECK(r.w.rating == rating2 + 20u);
    CHECK(r.w.score == 4300u);
}

TEST_CASE("guns: a hit holds the gun 140 ms per point: it spins until the hold passes, then aims [BYTES seg8:0x6952-0x697b seg12:0x5856-0x586d]") {
    Rig r(1);
    r.target_below(0, 100);
    r.G(0).frame = 8;
    r.w.gun_aim_frame = 0;
    // The dispatcher's hold of a hit of 3.
    r.E(0).set_hold_until(r.g.now + 140u * 3u);
    r.g.now += 419;
    r.pass(0);
    CHECK(r.G(0).frame == 9);
    CHECK(r.w.gun_aimed == 0);
    r.g.now += 1;
    r.pass(0);
    CHECK(r.w.gun_aimed == 1);
    CHECK(r.G(0).frame == 8);  // back towards bearing 8
}
