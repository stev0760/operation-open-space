// The pool-8 entry's named fields, the pool-8 mover seg12:0x633e and the blocks seg12:0x390e
// (src/world/hazard_blocks.h; docs/re/hazards.md 3.3, 3.6, 3.11). The numbers are worked from the
// listings [BYTES seg12:0x633e-0x649f seg12:0x390e-0x3e95] and checked against the oracle's
// hazards-0001 (blocks of a place moving at 9 per axis) and hazards-0003 (the heat byte, the
// rubble, the +3400 kill).
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "doctest.h"
#include "shell/rng.h"
#include "world/collide.h"
#include "world/fuel_balls.h"
#include "world/hazard_blocks.h"
#include "world/hazard_guns.h"
#include "world/missile.h"
#include "world/smoke.h"
#include "world/update.h"
#include "world/view.h"

using namespace is::world;

namespace {

struct Sprite {
    std::int16_t pr = 0;
    int kind = 0, slot = 0, masked = 0;
    bool operator==(const Sprite& o) const {
        return pr == o.pr && kind == o.kind && slot == o.slot && masked == o.masked;
    }
};

class BlockHost : public UpdateHost {
public:
    RecordingBlitter* out = nullptr;
    std::vector<Sprite> sprites;
    std::vector<std::array<int, 2>> puffs, posts;
    std::vector<int> brushes;
    std::vector<std::uint16_t> restored;
    std::vector<std::int16_t> collided;
    std::vector<std::array<int, 4>> sounds;
    std::uint16_t hit = 0xffffu;
    Blitter* blitter() override { return out; }
    void draw_sprite(std::int16_t pr, int kind, int slot, int masked) override {
        sprites.push_back(Sprite{pr, kind, slot, masked});
    }
    std::uint16_t collide(std::int16_t pr) override {
        collided.push_back(pr);
        return hit;
    }
    void post_hit(int rec, std::uint16_t h) override { posts.push_back({rec, h}); }
    void puff(int pool, int rec, int) override { puffs.push_back({pool, rec}); }
    std::uint16_t select_rock_brush(int b) override {
        brushes.push_back(b);
        return static_cast<std::uint16_t>(0x500 + b);
    }
    void restore_brush(std::uint16_t old) override { restored.push_back(old); }
    void sound(int id, int pool, int rec, int arg) override { sounds.push_back({id, pool, rec, arg}); }
};

// A wave with one gate (records 0 and 1, kind 3) and FIRE BLOCKs from record 2 on, as the
// placement leaves them at Size 1 [BYTES seg9:0x18a4-0x1a3f]: mass 3500, extent 272, size 34,
// gap 6, max_damage 120, heat 2, weapon 5, the class 1.
struct BlockRig {
    World w;
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyLatch keys;
    BlockHost host;
    is::shell::Rng rng;
    JoyState joy;
    JoyButtons jb;
    UpdateCtx c{FlightCtx{w.pools, w.ships, g, keys, host, rng, w.play_mode, w.race}, f, view, host, joy, jb};

    explicit BlockRig(int records = 3) {
        host.world = &w;
        g.now = 50000;
        g.size = 1;
        g.game_frames = 700;
        w.size = 1;
        w.shift = 3;
        w.detail = 3;
        w.W = 640;
        w.H = 480;
        w.icons_b = 3;
        view.play_w = 640;
        view.play_h = 480;
        view.x0l = 4000;
        view.y0l = 4000;
        w.pools.resize(kPool5, 0);
        w.pools.set_in_use(kPool5, 0);
        w.pools.resize(kPoolGatePosts, records);
        w.pools.set_in_use(kPoolGatePosts, static_cast<std::int16_t>(records));
        for (int k = 0; k < records; ++k) {
            ObjectRecord& o = rec(k);
            o.state = 0;
            o.on_screen = 0;
            hazard_entry(w, k).place() = -1;
        }
        for (int k = 0; k < 2 && k < records; ++k) {
            hazard_entry(w, k).kind() = kHazardKindGatePost;
            hazard_entry(w, k).class_id() = -1;
        }
        for (int k = 2; k < records; ++k) make_block(k);
    }
    ObjectRecord& rec(int k) { return w.pools.rec(kPoolGatePosts, k); }
    void make_block(int k) {
        ObjectRecord& o = rec(k);
        o.mass = 0xdac;
        o.extent = 272;
        o.size = 34;
        o.gap = 6;
        o.max_damage = 120;
        o.damage = 0;
        o.flame = 2;
        o.x = 5000;
        o.y = 5000;
        o.scr_x = 125;
        o.scr_y = 125;
        o.on_screen = 1;
        HazardEntry e = hazard_entry(w, k);
        e.kind() = kHazardKindBlock;
        e.class_id() = kFireBlock;
        e.weapon() = 5;
        e.ball_life() = 21;   // min((wave + 5)·3, 22) at wave 2
        e.fire_random() = 300;
        e.fire_base() = 1700;
        e.set_next_fire(g.now + 100000u);  // not due
    }
};

}  // namespace

TEST_CASE("hazard entry: the named fields are the side table's words [BYTES seg9:0x1672 DGROUP:0x3d50]") {
    World w;
    HazardEntry e = hazard_entry(w, 7);
    e.weapon() = -3;
    e.kind() = kHazardKindGun;
    e.class_id() = kFan;
    e.place() = 2;
    e.angle() = 2880;
    e.image_slot() = 0x17;
    e.set_next_fire(0x12345678u);
    e.set_hold_until(0x9abcdef0u);
    const Pool8Entry& raw = w.pool8[7];
    CHECK(raw.at(0x0a) == -3);
    CHECK(raw.at(0x1c) == 2);
    CHECK(raw.at(0x30) == 9);
    CHECK(raw.at(0x32) == 2);
    CHECK(raw.at(0x2e) == 2880);
    CHECK(raw.at(0x1e) == 0x17);
    CHECK(static_cast<std::uint16_t>(raw.at(0x00)) == 0x5678u);
    CHECK(static_cast<std::uint16_t>(raw.at(0x02)) == 0x1234u);
    CHECK(static_cast<std::uint16_t>(raw.at(0x04)) == 0xdef0u);
    CHECK(static_cast<std::uint16_t>(raw.at(0x06)) == 0x9abcu);
    CHECK(e.next_fire() == 0x12345678u);
    CHECK(e.hold_until() == 0x9abcdef0u);
    const World& cw = w;
    const HazardEntryView v = hazard_entry(cw, 7);
    CHECK(v.weapon() == -3);
    CHECK(v.next_fire() == 0x12345678u);
    CHECK(HazardEntryLayout::kPlace + 2 == HazardEntryLayout::kSize);
    // Outside the 80 entries: a zeroed scratch entry whose writes are lost [DESIGN ADR 0016
    // decision 2].
    HazardEntry past = hazard_entry(w, 80);
    past.weapon() = 9;
    CHECK(hazard_entry(w, 80).weapon() == 0);
    CHECK(hazard_entry(cw, -1).kind() == 0);
}

TEST_CASE("pool-8 mover: the head's marks count, toggle and oscillator [BYTES seg12:0x634b-0x6399]") {
    BlockRig r(2);
    // (Detail + 1)/2 + 2 marks: 2, 3, 3, 4 for Detail 0 ... 3.
    const std::array<std::int16_t, 4> marks = {2, 3, 3, 4};
    for (std::int16_t d = 0; d < 4; ++d) {
        r.w.detail = d;
        move_hazard_pool(r.c, r.w);
        CHECK(r.w.dust_mark_count == marks[static_cast<std::size_t>(d)]);
    }
    // DGROUP:0xd08 starts at 2 with step 1 (the image) and turns after passing 4 or 2: it reaches
    // 5 and 1 for one call each.
    BlockRig o(2);
    std::vector<std::int16_t> seen;
    for (int k = 0; k < 9; ++k) {
        move_hazard_pool(o.c, o.w);
        seen.push_back(o.w.block_brush);
    }
    CHECK(seen == std::vector<std::int16_t>{3, 4, 5, 4, 3, 2, 1, 2, 3});
    // The 0/1 toggle DGROUP:0x1c32 and the pass flags.
    CHECK(o.w.places_toggle == 1);
    move_hazard_pool(o.c, o.w);
    CHECK(o.w.places_toggle == 0);
    CHECK(o.w.no_fan_yet == 1);
    CHECK(o.w.gun_aimed == 0);
    CHECK(o.w.gun_retargeted == 0);
}

TEST_CASE("pool-8 mover: the dispatch by kind and state [BYTES seg12:0x639c-0x6406]") {
    BlockRig r(6);
    // Two gun records (kind 2) off screen, the second destroyed; record 5 has no kind.
    for (int k = 3; k < 5; ++k) {
        hazard_entry(r.w, k).kind() = kHazardKindGun;
        hazard_entry(r.w, k).target_pool() = -1;
        r.rec(k).fixed = 1;
        r.rec(k).max_damage = 100;
        r.rec(k).on_screen = 0;
    }
    r.rec(4).state = 1;
    hazard_entry(r.w, 5).kind() = 0;
    for (int k = 0; k < 6; ++k) r.rec(k).collided = 7;
    move_hazard_pool(r.c, r.w);
    // The live gun ran seg12:0x5636 once (its call counter DGROUP:0xd16) and re-targeted
    // (DGROUP:0x6988 was 0); the block (kind 1, record 2) drew itself.
    CHECK(r.w.gun_words.calls == 1);
    CHECK(r.w.gun_retargeted == 1);
    REQUIRE(r.host.sprites.size() == 1);
    CHECK(r.host.sprites[0] == Sprite{pool_rec(8, 2), 3, 1, 0});
    // `collided` is cleared for every live record, not for the dead one.
    CHECK(r.rec(0).collided == 0);
    CHECK(r.rec(1).collided == 0);
    CHECK(r.rec(2).collided == 0);
    CHECK(r.rec(3).collided == 0);
    CHECK(r.rec(4).collided == 7);
    CHECK(r.rec(5).collided == 0);
}

TEST_CASE("pool-8 mover: the tail's deadlines and the marks' erase [BYTES seg12:0x6408-0x649f]") {
    BlockRig r(3);
    RecordingBlitter out;
    r.host.out = &out;
    DustMarks& m = r.w.gun_words.marks;
    m[0].scr_x = 100, m[0].scr_y = 50, m[0].age = 3, m[0].life = 90;   // 0 != age < life: blacked
    m[1].scr_x = 200, m[1].scr_y = 60, m[1].age = 0, m[1].life = 90;   // age 0: no
    m[2].scr_x = 300, m[2].scr_y = 70, m[2].age = 90, m[2].life = 90;  // age = life: no
    m[3].scr_x = 400, m[3].scr_y = 80, m[3].age = -5, m[3].life = 9;   // negative, below life: blacked
    m[4].scr_x = 500, m[4].scr_y = 90, m[4].age = 1, m[4].life = 9;    // past DGROUP:0x94a0 = 4
    // No FAN ran and no gun re-targeted or aimed: the erase runs, the deadlines stay.
    move_hazard_pool(r.c, r.w);
    std::vector<BlitCall> pats;
    for (const BlitCall& k : out.calls)
        if (k.op == BlitCall::kPatBlt) pats.push_back(k);
    REQUIRE(pats.size() == 2);
    CHECK(pats[0].x == 100);
    CHECK(pats[0].y == 50);
    CHECK(pats[0].w == 2);  // (2 << Size) >> 1 at Size 1
    CHECK(pats[0].h == 2);
    CHECK(pats[0].rop == kBlackness);
    CHECK(pats[1].x == 400);
    CHECK(r.w.gun_retarget_due == 0u);
    CHECK(r.w.gun_aim_frame == 0u);
    // A fixed gun on screen with ship 0 300 cells away: it re-targets and aims (out of its fire
    // range of 200 cells), so the tail sets both deadlines.
    BlockRig g(4);
    hazard_entry(g.w, 3).kind() = kHazardKindGun;
    hazard_entry(g.w, 3).class_id() = kMissileLauncher;
    hazard_entry(g.w, 3).weapon() = 0;
    ObjectRecord& gun = g.rec(3);
    gun.fixed = 1;
    gun.max_damage = 100;
    gun.on_screen = 1;
    gun.x = 5000;
    gun.y = 5000;
    gun.size = 34;
    gun.gap = 4;
    g.w.last_ship = 0;
    g.w.pools.set_in_use(kPoolShips, 1);
    g.w.pools.rec(kPoolShips, 0).x = 5000 + 8 * 300;
    g.w.pools.rec(kPoolShips, 0).y = 5000;
    move_hazard_pool(g.c, g.w);
    CHECK(hazard_entry(g.w, 3).target_pool() == kPoolShips);
    CHECK(g.w.gun_retargeted == 1);
    CHECK(g.w.gun_aimed == 1);
    CHECK(g.w.gun_retarget_due == 51000u);  // now + 1000
    CHECK(g.w.gun_aim_frame == 708u);  // frame# + 8
    // In a race the window is frame# + 3; the re-target waits for its clock.
    g.w.kind = 6;
    g.g.game_frames = 720;
    move_hazard_pool(g.c, g.w);
    CHECK(g.w.gun_aim_frame == 723u);
    CHECK(g.w.gun_retarget_due == 51000u);
}

TEST_CASE("pool-8 mover: a gate's pair runs once and its second post is skipped [BYTES seg12:0x63b5-0x63cd]") {
    BlockRig r(2);
    r.rec(0).on_screen = 1;
    r.rec(1).on_screen = 1;
    r.rec(0).extent = r.rec(1).extent = 272;
    r.rec(0).size = r.rec(1).size = 34;
    r.rec(0).gap = r.rec(1).gap = 6;
    r.rec(0).flame = r.rec(1).flame = 2;
    r.w.gate[0].width = 1200;
    r.w.gate[0].min_width = 80;
    move_hazard_pool(r.c, r.w);
    // seg12:0x1776(0) draws both posts (kind 1) once.
    REQUIRE(r.host.sprites.size() == 2);
    CHECK(r.host.sprites[0].pr == pool_rec(8, 0));
    CHECK(r.host.sprites[1].pr == pool_rec(8, 1));
    CHECK(r.host.sprites[0].kind == 1);
}

TEST_CASE("blocks: off screen a FIRE BLOCK does nothing [BYTES seg12:0x391d-0x393e seg12:0x3d6b-0x3d89]") {
    BlockRig r;
    r.rec(2).on_screen = 0;
    r.rec(2).flame = static_cast<std::uint8_t>(-3);
    hazard_entry(r.w, 2).set_next_fire(0);
    const std::uint32_t before = r.rng.state();
    move_block(r.c, r.w, 2);
    CHECK(r.rng.state() == before);  // no steam, smoke or fire draw
    CHECK(r.host.sprites.empty());
    CHECK(r.host.collided.empty());
    CHECK(static_cast<std::int8_t>(r.rec(2).flame) == -3);
}

TEST_CASE("blocks: a race's flag waves through four cells, two frames each [BYTES seg12:0x3945-0x394c seg12:0x3b72-0x3bba]") {
    BlockRig r;
    hazard_entry(r.w, 2).class_id() = kCourseFlag;
    hazard_entry(r.w, 2).weapon() = 0;
    ObjectRecord& o = r.rec(2);
    o.size = 14, o.gap = 4, o.src_y = 4;
    const std::array<int, 16> cells = {0, 0, 1, 1, 2, 2, 3, 3, 3, 3, 2, 2, 1, 1, 0, 0};
    for (int k = 0; k < 16; ++k) {
        r.g.game_frames = 0x10000u + static_cast<std::uint32_t>(k);
        move_block(r.c, r.w, 2);
        INFO("frame " << k);
        CHECK(o.src_x == 18 * cells[static_cast<std::size_t>(k)] + 4);
        CHECK(o.src_y == 4);
    }
    REQUIRE(r.host.sprites.size() == 16);
    CHECK(r.host.sprites[0] == Sprite{0x802, 3, 0x1e, 0});
    // Off the screen the cell goes on and nothing is drawn.
    o.on_screen = 0;
    r.g.game_frames = 6;
    move_block(r.c, r.w, 2);
    CHECK(o.src_x == 58);
    CHECK(r.host.sprites.size() == 16);
}

TEST_CASE("blocks: a wall post draws from a slot nothing fills, and neither race class heats or steams [BYTES seg12:0x3951-0x396c seg12:0x3bcc-0x3c0b]") {
    BlockRig r;
    hazard_entry(r.w, 2).class_id() = kWall;
    hazard_entry(r.w, 2).weapon() = 0;
    ObjectRecord& o = r.rec(2);
    o.size = 20, o.gap = 4, o.frame = 2;
    o.flame = static_cast<std::uint8_t>(-3);
    const std::uint32_t before = r.rng.state();
    move_block(r.c, r.w, 2);
    CHECK(o.src_x == 52);
    CHECK(o.src_y == 4);
    REQUIRE(r.host.sprites.size() == 1);
    CHECK(r.host.sprites[0] == Sprite{0x802, 3, 0x1f, 0});
    CHECK(static_cast<std::int8_t>(o.flame) == -3);
    o.flame = 9;
    move_block(r.c, r.w, 2);
    CHECK(o.flame == 9);
    CHECK(r.host.brushes.empty());
    CHECK(r.rng.state() == before);
    // Damaged past 30 percent it draws for its smoke as any block does.
    o.damage = 50;
    move_block(r.c, r.w, 2);
    CHECK(r.rng.state() != before);
}

TEST_CASE("blocks: a race's flag finds its pair off the screen too with Detail above 1, a wall post does not [BYTES seg12:0x3d6b-0x3d9c]") {
    BlockRig r;
    hazard_entry(r.w, 2).weapon() = 0;
    const auto tests = [&r](HazardClassId cls, int on_screen, int detail) {
        hazard_entry(r.w, 2).class_id() = static_cast<std::int16_t>(cls);
        r.rec(2).on_screen = static_cast<std::int16_t>(on_screen);
        r.w.detail = static_cast<std::int16_t>(detail);
        r.host.collided.clear();
        move_block(r.c, r.w, 2);
        return r.host.collided.size();
    };
    CHECK(tests(kCourseFlag, 1, 1) == 1);
    CHECK(tests(kWall, 1, 1) == 1);
    CHECK(tests(kCourseFlag, 0, 1) == 0);
    CHECK(tests(kCourseFlag, 0, 2) == 1);
    CHECK(tests(kWall, 0, 3) == 0);
    CHECK(tests(kFireBlock, 0, 3) == 0);
}

TEST_CASE("blocks: the heat byte's picture and brush [BYTES seg12:0x396e-0x3a0f seg12:0x3c4c-0x3c83]") {
    struct Case {
        std::int8_t heat = 0;
        std::int16_t osc = 0;
        int brush = 0;
    };
    // n = heat - DGROUP:0xd08 above 4, heat + DGROUP:0xd08 - 2 for 3 and 4, at least 1.
    const std::array<Case, 8> cases = {{{3, 2, 3}, {3, 4, 5}, {4, 3, 5}, {5, 2, 3}, {5, 4, 1}, {5, 5, 1}, {9, 2, 7}, {6, 1, 5}}};
    for (const Case& k : cases) {
        BlockRig r;
        r.w.block_brush = k.osc;
        r.rec(2).flame = static_cast<std::uint8_t>(k.heat);
        r.rec(2).cool_at.set(r.g.now + 10);  // not yet cooling
        move_block(r.c, r.w, 2);
        CHECK(r.host.brushes == std::vector<int>{k.brush});
        REQUIRE(r.host.sprites.size() == 1);
        // The posts' monochrome sheet (slot 2), masked, then the old brush goes back.
        CHECK(r.host.sprites[0] == Sprite{pool_rec(8, 2), 3, 2, 1});
        CHECK(r.host.restored == std::vector<std::uint16_t>{static_cast<std::uint16_t>(0x500 + k.brush)});
        CHECK(static_cast<std::int8_t>(r.rec(2).flame) == k.heat);
    }
    // Heat 2: the colour sheet (slot 1), unmasked, no brush, no draw from rand().
    BlockRig c;
    const std::uint32_t before = c.rng.state();
    move_block(c.c, c.w, 2);
    CHECK(c.host.brushes.empty());
    CHECK(c.host.restored.empty());
    CHECK(c.host.sprites == std::vector<Sprite>{{pool_rec(8, 2), 3, 1, 0}});
    CHECK(c.rng.state() == before);
}

TEST_CASE("blocks: a hot block cools by 1 every 3 s [BYTES seg12:0x39dd-0x3a06] [ORACLE hazards-0003]") {
    BlockRig r;
    ObjectRecord& o = r.rec(2);
    o.flame = 5;
    o.cool_at.set(r.g.now - 1);
    // A frame every 28 ms for 10 s: the heat steps 5 -> 4 at once, then every 3000 ms (the
    // oracle: "fell by 1 every 3.0 s") until it is cold at 2.
    std::vector<std::uint32_t> steps;
    std::int8_t last = 5;
    for (int t = 0; t < 360; ++t) {
        move_block(r.c, r.w, 2);
        const std::int8_t h = static_cast<std::int8_t>(o.flame);
        if (h != last) steps.push_back(r.g.now);
        last = h;
        r.g.now += 28;
    }
    CHECK(steps == std::vector<std::uint32_t>{50000u, 53024u, 56048u});
    CHECK(static_cast<std::int8_t>(o.flame) == 2);
    // Cold, the timer no longer matters.
    CHECK(o.cool_at.get() == 59048u);
}

TEST_CASE("blocks: a quenched block steams and warms by 1 a frame [BYTES seg12:0x3a28-0x3a5f]") {
    BlockRig r;
    r.rec(2).flame = static_cast<std::uint8_t>(-15);  // a hot block quenched: -5h
    is::shell::Rng mirror = r.rng;
    int puffs = 0;
    for (int k = 0; k < 15; ++k) {
        move_block(r.c, r.w, 2);
        if (mirror.rand() % 7 == 2) ++puffs;
        CHECK(static_cast<std::int8_t>(r.rec(2).flame) == -15 + k + 1);
    }
    CHECK(static_cast<int>(r.host.puffs.size()) == puffs);
    for (const auto& p : r.host.puffs) CHECK(p == std::array<int, 2>{8, 2});
    CHECK(r.rng.state() == mirror.state());  // one draw a frame while below 0
    // At 0 it draws no more.
    const std::uint32_t before = r.rng.state();
    move_block(r.c, r.w, 2);
    CHECK(r.rng.state() == before);
}

TEST_CASE("blocks: the cell, cell 3 as rubble [BYTES seg12:0x3c11-0x3c48] [ORACLE hazards-0003]") {
    BlockRig r;
    move_block(r.c, r.w, 2);
    CHECK(r.rec(2).src_x == 86);  // 2·34 + 3·6: cell 2 of the posts' sheet
    // Past max_damage 120 (hazards-0003: damage 142, `state` 0 for 170 s): cell 3.
    r.rec(2).damage = 142;
    move_block(r.c, r.w, 2);
    CHECK(r.rec(2).src_x == 126);
    CHECK(r.rec(2).state == 0);
    // At max_damage exactly it is still cell 2.
    r.rec(2).damage = 120;
    move_block(r.c, r.w, 2);
    CHECK(r.rec(2).src_x == 86);
}

TEST_CASE("blocks: the sparks of a damaged block [BYTES seg12:0x3a64-0x3b64]") {
    // p = min(lo16(100·damage)/60, 100): damage 18 gives 30, which makes no draw.
    BlockRig q;
    q.rec(2).damage = 18;
    const std::uint32_t before = q.rng.state();
    move_block(q.c, q.w, 2);
    CHECK(q.rng.state() == before);
    // Past max_damage the percentage is 0: no draw either.
    q.rec(2).damage = 121;
    move_block(q.c, q.w, 2);
    CHECK(q.rng.state() == before);
    // Damage 60: p = 100. Find a stream whose draws give a spark: rand() % 200 < 100, rand() % 25
    // < 2, then the side rand() % 4.
    BlockRig r;
    r.rec(2).damage = 60;
    std::uint32_t seed = 1;
    int side = -1;
    for (; seed < 100000; ++seed) {
        is::shell::Rng m;
        m.set_state(seed);
        if (m.rand() % 200 >= 100) continue;
        if (m.rand() % 25 >= 2) continue;
        side = m.rand() % 4;
        break;
    }
    REQUIRE(side >= 0);
    r.rng.set_state(seed);
    for (auto& s : r.w.smoke) s.counter = -1;
    move_block(r.c, r.w, 2);
    // Detail 3 takes the first free record with no draw; the corner beside the block's side:
    // ((17·h)/14 - 5)·8 + 136 per axis, velocity 2·h.
    const std::array<std::array<std::int16_t, 2>, 4> h = {{{0, -16}, {16, 0}, {0, 16}, {-16, 0}}};
    const auto off = [](std::int16_t v) {
        return static_cast<std::int16_t>((static_cast<std::int16_t>((17 * v) / 14) - 5) * 8 + 136);
    };
    const SmokeRecord& s = r.w.smoke[0];
    CHECK(s.counter == 0);
    CHECK(s.x == 5000 + off(h[static_cast<std::size_t>(side)][0]));
    CHECK(s.y == 5000 + off(h[static_cast<std::size_t>(side)][1]));
    CHECK(s.vx == 2 * h[static_cast<std::size_t>(side)][0]);
    CHECK(s.vy == 2 * h[static_cast<std::size_t>(side)][1]);
    CHECK(r.w.smoke_count == 1);
    // The upward side worked out: (17·0/14 - 5)·8 + 136 = 96, (17·-16/14 - 5)·8 + 136 = -56.
    CHECK(off(0) == 96);
    CHECK(off(-16) == -56);
}

TEST_CASE("blocks: the fire, a FIREBALL in one of four headings [BYTES seg12:0x3c88-0x3d5c]") {
    BlockRig r;
    HazardEntry e = hazard_entry(r.w, 2);
    // Not due: no draw.
    std::uint32_t before = r.rng.state();
    move_block(r.c, r.w, 2);
    CHECK(r.rng.state() == before);
    CHECK(r.w.pools.in_use(kPool5) == 0);
    // Due (the timer below now, unsigned), outside a place: the heading, the timer, the ball.
    e.set_next_fire(r.g.now - 1);
    is::shell::Rng m = r.rng;
    const int q = m.rand() % 4;
    const int jitter = m.rand() % 300;
    move_block(r.c, r.w, 2);
    CHECK(r.rec(2).frame == 4 * q);
    CHECK(e.next_fire() == r.g.now + static_cast<std::uint32_t>(jitter + 1700));
    CHECK(r.rng.state() == m.state());
    REQUIRE(r.w.pools.in_use(kPool5) == 1);
    const ObjectRecord& b = r.w.pools.rec(kPool5, 0);
    CHECK(b.mass == 0x78);  // a FIREBALL
    CHECK(b.vx == 6 * heading_dx(4 * q));
    CHECK(b.vy == 6 * heading_dy(4 * q));
    CHECK(r.host.collide_globals().pool5[0].life == 21);
    // The ball's sound is FIRE1 0x19 on pool 5 (life 21 is not above 25).
    REQUIRE(!r.host.sounds.empty());
    CHECK(r.host.sounds.back() == std::array<int, 4>{0x19, 5, 0, 1});
    // A SNOW BLOCK fires a SNOWBALL.
    BlockRig s;
    hazard_entry(s.w, 2).weapon() = 4;
    hazard_entry(s.w, 2).set_next_fire(0);
    s.g.now = 1;
    move_block(s.c, s.w, 2);
    REQUIRE(s.w.pools.in_use(kPool5) == 1);
    CHECK(s.w.pools.rec(kPool5, 0).mass == 0xc8);
}

TEST_CASE("blocks: no fire with weapon 0, as rubble, or at the timer itself [BYTES seg12:0x3c93-0x3cc7]") {
    BlockRig r;
    HazardEntry e = hazard_entry(r.w, 2);
    e.set_next_fire(r.g.now);  // equal: not below now
    std::uint32_t before = r.rng.state();
    move_block(r.c, r.w, 2);
    CHECK(r.rng.state() == before);
    e.set_next_fire(0);
    e.weapon() = 0;
    move_block(r.c, r.w, 2);
    CHECK(r.rng.state() == before);
    e.weapon() = 5;
    r.rec(2).damage = 121;  // damage < max_damage is needed; past it no smoke either
    move_block(r.c, r.w, 2);
    CHECK(r.rng.state() == before);
    r.rec(2).damage = 120;  // at max_damage: the smoke's draws (p = 100), no heading, no ball
    is::shell::Rng m = r.rng;
    if (m.rand() % 200 < 100) {
        const int chance = m.rand() % 25;
        if (chance < 2) (void)m.rand();
    }
    move_block(r.c, r.w, 2);
    CHECK(r.rng.state() == m.state());
    CHECK(r.w.pools.in_use(kPool5) == 0);
}

TEST_CASE("blocks: a refused shot keeps the timer and draws a heading every frame [BYTES seg12:0x3ce6-0x3cf0]") {
    BlockRig r;
    HazardEntry e = hazard_entry(r.w, 2);
    e.set_next_fire(1);
    // A type-2 place (members never fire towards the centre) whose centre lies 800 units away
    // in the direction of the heading the block will draw.
    is::shell::Rng m = r.rng;
    const int q = m.rand() % 4;
    const std::int16_t cx = static_cast<std::int16_t>(5000 + 50 * heading_dx(4 * q));
    const std::int16_t cy = static_cast<std::int16_t>(5000 + 50 * heading_dy(4 * q));
    SpecialPlace& p = r.w.places[0];
    p.first = 2;
    p.end = 3;
    p.radius = 800;
    p.icon = 0;
    p.type = 2;
    p.x = cx;
    p.y = cy;
    r.w.place_count = 1;
    e.place() = 0;
    const ScreenPoint sp = world_to_screen(r.view, 5000, 5000, 0, 0, 0);
    r.rec(2).scr_x = sp.x;
    r.rec(2).scr_y = sp.y;
    move_block(r.c, r.w, 2);
    CHECK(r.rec(2).frame == 4 * q);
    CHECK(e.next_fire() == 1u);  // kept
    CHECK(r.w.pools.in_use(kPool5) == 0);
    CHECK(r.rng.state() == m.state());  // the heading's draw only
}

TEST_CASE("blocks: the collision and its heat rules [BYTES seg12:0x3d5f-0x3e8a]") {
    BlockRig r;
    r.host.hit = 0x0e03;  // ship 3
    move_block(r.c, r.w, 2);
    CHECK(r.host.collided == std::vector<std::int16_t>{pool_rec(8, 2)});
    CHECK(r.f.collider_pool == 8);
    CHECK(r.f.collider_rec == 2);
    CHECK(r.host.posts == std::vector<std::array<int, 2>>{{2, 0x0e03}});
    // Already collided this pass: no test.
    r.host.collided.clear();
    r.rec(2).collided = 1;
    move_block(r.c, r.w, 2);
    CHECK(r.host.collided.empty());
    // A pool-5 partner (which the pair search never returns in the game): a FIREBALL heats by 1,
    // at most 9, with the cool timer now + 3000; a SNOWBALL turns heat h > 0 into -5h.
    BlockRig b;
    b.w.pools.resize(kPool5, 2);
    b.w.pools.rec(kPool5, 1).mass = 0x78;
    b.host.hit = 0x0501;
    b.rec(2).flame = 9;
    b.rec(2).cool_at.set(b.g.now + 10);
    move_block(b.c, b.w, 2);
    CHECK(static_cast<std::int8_t>(b.rec(2).flame) == 9);
    CHECK(b.rec(2).cool_at.get() == b.g.now + 3000u);
    b.rec(2).flame = 1;
    move_block(b.c, b.w, 2);
    CHECK(static_cast<std::int8_t>(b.rec(2).flame) == 2);
    b.w.pools.rec(kPool5, 1).mass = 0xc8;
    b.rec(2).flame = 3;
    b.rec(2).cool_at.set(b.g.now + 10);
    move_block(b.c, b.w, 2);
    CHECK(static_cast<std::int8_t>(b.rec(2).flame) == -15);
    CHECK(b.host.posts.size() == 3);
}

TEST_CASE("blocks: rubble takes no damage and a kill scores 3400 [BYTES seg7:0x2678-0x2686 seg8:0x7c0f-0x7c79] [ORACLE hazards-0003]") {
    BlockRig r;
    ObjectRecord& o = r.rec(2);
    struct NoDestroy final : MissileHost {
        int destroyed = 0;
        void on_destroy(int, int) override { ++destroyed; }
    } h;
    // Damage steps up to max_damage 120, the step past it destroys, rubble takes no more.
    CHECK(generic_on_damage(r.w.pools, 8, 2, 100, h) == 0);
    CHECK(generic_on_damage(r.w.pools, 8, 2, 20, h) == 0);
    CHECK(o.damage == 120);
    CHECK(generic_on_damage(r.w.pools, 8, 2, 22, h) == 1);
    CHECK(h.destroyed == 1);
    CHECK(o.damage == 142);
    CHECK(generic_on_damage(r.w.pools, 8, 2, 30, h) == 0);
    CHECK(o.damage == 142);
    // The kill: P[8] = 3400 to the score and the rating, 3400 more rating for a `fixed` record.
    CollideCtx x = frame_collide_ctx(r.c, r.w);
    r.w.score = 1000;
    r.w.rating = 5000;
    o.fixed = 1;
    kill_score(x, 8, 2, 22, 1);
    CHECK(r.w.score == 4400u);
    CHECK(r.w.rating == 11800u);
    o.fixed = 0;
    kill_score(x, 8, 2, 22, 1);
    CHECK(r.w.score == 7800u);
    CHECK(r.w.rating == 15200u);
    // A hit: W[8] = 4 per point, three times that for a `mass` above 2000 (a block).
    kill_score(x, 8, 2, 10, 0);
    CHECK(r.w.rating == 15320u);
    o.mass = 2000;
    kill_score(x, 8, 2, 10, 0);
    CHECK(r.w.rating == 15360u);
}

TEST_CASE("pool-8 mover: a place's blocks move at 9 per axis [BYTES seg12:0x6359-0x6361 seg12:0x7006] [ORACLE hazards-0001]") {
    // A ring of radius 1922 turning at rate 3: the formation mover (every second pass) gives a
    // member at 0 degrees (0, 9) and one at 90 degrees (-9, 0): ((128·1922)·3)/82000 = 9.
    BlockRig r(4);
    SpecialPlace& p = r.w.places[0];
    p.first = 2;
    p.end = 4;
    p.radius = 1922;
    p.type = 0;
    p.x = 12000;
    p.y = 12000;
    p.rate = 3;
    r.w.place_count = 1;
    hazard_entry(r.w, 2).angle() = -3;   // 0 after the step
    hazard_entry(r.w, 3).angle() = 717;  // 720 after the step
    for (int k = 2; k < 4; ++k) {
        hazard_entry(r.w, k).place() = 0;
        r.rec(k).on_screen = 0;
    }
    move_hazard_pool(r.c, r.w);
    CHECK(r.rec(2).vx == 0);
    CHECK(r.rec(2).vy == 9);
    CHECK(r.rec(2).x == 12000 + 1922);
    CHECK(r.rec(2).y == 12000);
    CHECK(r.rec(3).vx == -9);
    CHECK(r.rec(3).vy == 0);
    // The next pass skips the formation mover: the angle word stays.
    move_hazard_pool(r.c, r.w);
    CHECK(hazard_entry(r.w, 2).angle() == 0);
    move_hazard_pool(r.c, r.w);
    CHECK(hazard_entry(r.w, 2).angle() == 3);
}

TEST_CASE("hazard names: a gate post, a block and a gun class by the record's kind [BYTES seg3:0x1817-0x183f seg3:0x1870-0x1899]") {
    HazardClassTable classes{};
    classes[4].name_id = 0x171;
    CHECK(hazard_name_id(kHazardKindGatePost, 0, classes) == 362);  // "Gate Block"
    CHECK(hazard_name_id(kHazardKindGatePost, 4, classes) == 362);  // whatever its class word holds
    CHECK(hazard_name_id(kHazardKindBlock, 4, classes) == 363);     // "Hazard Block"
    CHECK(hazard_name_id(kHazardKindGun, 4, classes) == 0x171);
    CHECK(hazard_name_id(0, 4, classes) == -1);
    CHECK(hazard_name_id(4, 4, classes) == -1);
}
