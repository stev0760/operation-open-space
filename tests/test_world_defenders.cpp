// The defenders' life (src/world/defenders.h; docs/re/defenders.md sections 1, 2, 4, 5;
// work/analysis/m5/s5-defenders.md with s5-defenders-verify.md): the entry, the template
// seg10:0x69a, the launch seg8:0x9464 and its clock, the warning seg8:0x9564, on_damage
// seg8:0x95f2 and the burst seg8:0x92a0, the target change seg8:0x9028, the hit tail seg8:0x99ce,
// the owner's death, the capture's hand-over and the 1500 ms calls seg8:0x9ab8 and seg8:0x9b4e.
// The oracle numbers are oracle/digests/ships-0006.md's.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "doctest.h"
#include "shell/rng.h"
#include "world/defenders.h"
#include "world/update.h"

using namespace is::world;

namespace {

struct Sound {
    int id = 0, pool = 0, rec = 0, mode = 0;
};

class Rec : public DefenderHost {
public:
    std::vector<Sound> sounds;
    std::vector<std::vector<int>> erased;
    std::vector<std::pair<int, int>> exits;
    void sound(int id, int pool, int rec, int mode) override { sounds.push_back({id, pool, rec, mode}); }
    void erase(int x, int y, int w, int h) override { erased.push_back({x, y, w, h}); }
    void gate_exit(int pool, int rec) override { exits.emplace_back(pool, rec); }
};

// A wave with `icons` icons in play (records 0 ... icons - 1, the others gone) and `units` units
// of defenders, as the load leaves it: pool 2 templated by seg10:0x69a, no defender in play, the
// in-use count 0.
struct Wave {
    World w;
    DefenderTable t;
    Rec h;
    EffectSides sides{};
    DefenderCtx c{w, t, h};

    Wave(int icons, int units) {
        w.pools.resize(kPoolIcons, 8);
        w.pools.set_in_use(kPoolIcons, 8);  // DGROUP:0x9406 = 8 in every wave [BYTES seg9:0x24b5]
        for (int i = 0; i < 8; ++i) w.pools.rec(kPoolIcons, i).state = i < icons ? 0 : 1;
        w.pools.resize(kPoolDefenders, static_cast<std::int16_t>(units * 8));
        w.pools.set_in_use(kPoolDefenders, 0);  // [BYTES seg9:0x24c0]
        defender_entry_template(w, t);
        clear_effects(w.effects);
        c.now = 100000;
        c.sides = &sides;
    }
    const Defender& e(int k) const { return t.e[static_cast<std::size_t>(k)]; }
    ObjectRecord& o(int k) { return w.pools.rec(kPoolDefenders, k); }
    int in_use() const { return w.pools.in_use(kPoolDefenders); }
};

}  // namespace

TEST_CASE("defenders: the 0x24-byte entry at its offsets") {
    Defender d;
    d.ox = -48;
    d.oy = -240;
    d.homing = 1;
    d.state = 15;
    d.row = 1;
    d.gain = 17;
    d.owner_pool = 14;
    d.owner_rec = 3;
    d.target_pool = 12;
    d.target_rec = 1;
    d.spin_until = 0x0ac71d5fu;
    CHECK(d.word(0x00) == -48);
    CHECK(d.word(0x02) == -240);
    CHECK(d.word(0x0a) == 1);
    CHECK(d.word(0x12) == 15);
    CHECK(d.word(0x14) == 1);
    CHECK(d.word(0x16) == 17);
    CHECK(d.word(0x18) == 14);
    CHECK(d.word(0x1a) == 3);
    CHECK(d.word(0x1c) == 12);
    CHECK(d.word(0x1e) == 1);
    CHECK(static_cast<std::uint16_t>(d.word(0x20)) == 0x1d5f);
    CHECK(static_cast<std::uint16_t>(d.word(0x22)) == 0x0ac7);
    // From the base DGROUP:0x52fe (the documents' and the watch's offsets)
    CHECK(d.word_b(0) == 15);
    CHECK(d.word_b(-0x12) == -48);
    CHECK(d.word_b(-0x08) == 1);
    CHECK(d.word_b(0x0a) == 12);
    d.set_word_b(0x0e, 0x1234);
    d.set_word_b(0x10, 0x0001);
    CHECK(d.spin_until == 0x00011234u);
    d.set_word(0x0e, 100);
    CHECK(d.w0e == 100);
    CHECK(d.word(0x24) == 0);  // past the entry [DESIGN ADR 0016 decision 2]
    CHECK(d.word(0x13) == 0);
    DefenderTable t;
    t.at(40).state = 15;  // the scratch entry: the write is dropped
    CHECK(t.at(40).state == 0);
    CHECK(kDgDefenderEntries + kDefenderEntries * 0x24 == 0x576c);  // the brush table follows
}

TEST_CASE("defenders: an entry outside the table reads 0 and loses its writes [DESIGN ADR 0016 decision 2]") {
    DefenderTable t, u;
    for (int k = 0; k < kDefenderEntries; ++k) t.at(k).gain = static_cast<std::int16_t>(k + 1);
    const DefenderTable& ct = t;
    for (int k : {-0x7fffffff - 1, -1, kDefenderEntries, 40, 0x7fffffff}) {
        CAPTURE(k);
        Defender& d = t.at(k);
        CHECK(d.state == 0);
        d.state = 15;
        d.spin_until = 0xffffffffu;
        CHECK(u.at(k).state == 0);   // another table's
        CHECK(ct.at(k).state == 0);  // zeroed at the next access, const or not
        CHECK(ct.at(k).spin_until == 0u);
        t.at(k).owner_rec = 7;
        CHECK(t.at(k).owner_rec == 0);
    }
    t.at(-1).gain = 99;
    for (int k = 0; k < kDefenderEntries; ++k) CHECK(ct.at(k).gain == k + 1);
}

TEST_CASE("defenders: the template seg10:0x69a") {
    Wave v(3, 4);
    for (int k = 0; k < 32; ++k) {
        INFO("k " << k);
        CHECK(v.o(k).state == 1);
        CHECK(v.e(k).w10 == -1);
        CHECK(v.e(k).state == 0);
        CHECK(v.e(k).row == 0);
        CHECK(v.e(k).w08 == 0);
        CHECK(v.e(k).homing == 0);
        // 17, 13, 11, 9 by unit (ships-0006: word +4 = 0x11 for entries 0 ... 7, 0x0d from 8)
        CHECK(v.e(k).gain == (k < 8 ? 0x11 : k < 16 ? 0x0d
                                         : k < 24   ? 0x0b
                                                    : 0x09));
    }
    CHECK(defender_gain(0) == 17);
    CHECK(defender_gain(31) == 9);
    CHECK(defender_gain(32) == 0);
    // What the template leaves: the offset, owner, target and spin deadline of a reused record
    v.t.at(5).owner_pool = 14;
    v.t.at(5).target_pool = 12;
    v.t.at(5).spin_until = 1234;
    v.t.at(5).homing = 1;
    v.t.at(5).state = 15;
    defender_entry_template(v.w, v.t);
    CHECK(v.e(5).owner_pool == 14);
    CHECK(v.e(5).target_pool == 12);
    CHECK(v.e(5).spin_until == 1234u);
    CHECK(v.e(5).homing == 0);
    CHECK(v.e(5).state == 0);
}

TEST_CASE("defenders: the launch seg8:0x9464, one record per icon, i + 8m") {
    Wave v(3, 3);  // ships-0006 f3: three icons, 24 records
    launch_defenders(v.c);
    CHECK(v.in_use() == 3);  // 0 -> 3 at the first wave frame
    REQUIRE(v.h.sounds.size() == 3);
    for (int i = 0; i < 3; ++i) {
        INFO("icon " << i);
        CHECK(v.h.sounds[static_cast<std::size_t>(i)].id == 0x18);
        CHECK(v.h.sounds[static_cast<std::size_t>(i)].pool == 0);
        CHECK(v.h.sounds[static_cast<std::size_t>(i)].rec == i);
        CHECK(v.h.sounds[static_cast<std::size_t>(i)].mode == 1);
        const Defender& e = v.e(i);
        // The entry words of an idle defender (ships-0006 "The entry words")
        CHECK(e.state == 0);
        CHECK(e.row == 0);
        CHECK(e.owner_pool == 0);
        CHECK(e.owner_rec == i);
        CHECK(e.target_pool == 0);
        CHECK(e.target_rec == i);
        CHECK(e.ox == -48);
        CHECK(e.oy == -240);
        CHECK(e.w10 == -1);
        CHECK(e.w08 == 0);
        CHECK(e.gain == 0x11);
        CHECK(v.o(i).state == 0);
        CHECK(v.o(i).vx == 70);
        CHECK(v.o(i).vy == -130);
        CHECK(v.o(i).damage == 0);
    }
    for (int k = 3; k < 24; ++k) CHECK(v.o(k).state == 1);
    // +1 per icon every launch while records last: 11, then 19 (records 8, 9, 10, then 16, 17, 18)
    launch_defenders(v.c);
    CHECK(v.in_use() == 11);
    for (int k : {8, 9, 10}) CHECK(v.o(k).state == 0);
    CHECK(v.e(9).owner_rec == 1);
    CHECK(v.e(9).gain == 0x0d);
    launch_defenders(v.c);
    CHECK(v.in_use() == 19);
    for (int k : {16, 17, 18}) CHECK(v.o(k).state == 0);
    CHECK(v.h.sounds.size() == 9);
    launch_defenders(v.c);  // every icon's three records out: nothing
    CHECK(v.in_use() == 19);
    CHECK(v.h.sounds.size() == 9);
    // A record that burst comes back at the next launch (e1: object 0 state 1, then 0)
    v.o(8).state = 1;
    v.t.at(8).state = 15;
    v.t.at(8).owner_pool = 14;
    launch_defenders(v.c);
    CHECK(v.o(8).state == 0);
    CHECK(v.e(8).state == 0);
    CHECK(v.e(8).owner_pool == 0);
    CHECK(v.e(8).owner_rec == 0);
    CHECK(v.h.sounds.size() == 10);
}

TEST_CASE("defenders: no launch for a gone icon, in Demon's Gate or after F9") {
    Wave v(3, 1);
    v.w.pools.rec(kPoolIcons, 1).state = 1;  // icon 1 captured
    launch_defenders(v.c);
    CHECK(v.o(0).state == 0);
    CHECK(v.o(1).state == 1);
    CHECK(v.o(2).state == 0);
    CHECK(v.in_use() == 3);  // the last in play + 1
    Wave g(3, 1);
    g.c.defender_launches = 0;  // F9: DGROUP:0x1048 = 0 (ships-0006 g1)
    launch_defenders(g.c);
    CHECK(g.in_use() == 0);
    CHECK(g.h.sounds.empty());
    Wave d(3, 1);
    d.c.demons_gate = 1;
    launch_defenders(d.c);
    CHECK(d.in_use() == 0);
}

TEST_CASE("defenders: the placement's rewrite past the block launches nothing there") {
    // The load sized pool 2 for one unit; the rewrite raised DGROUP:0x92f0 to 16 (defenders.md
    // 1.2): records 8 ... 15 lie outside the block [DESIGN ADR 0016 decision 2].
    int icons = 1;
    SUBCASE("one icon") { icons = 1; }
    SUBCASE("two icons") { icons = 2; }
    Wave v(icons, 1);
    v.w.pools.set_allocated(kPoolDefenders, 16);
    launch_defenders(v.c);
    for (int i = 0; i < icons; ++i) CHECK(v.o(i).state == 0);
    CHECK(v.in_use() == icons);
    launch_defenders(v.c);
    CHECK(v.in_use() == icons);
    CHECK(v.w.pools.records(kPoolDefenders) == 8);
    CHECK(v.h.sounds.size() == static_cast<std::size_t>(icons));
    // The recount goes by the records there are: record 7 in play, then none.
    v.o(7).state = 0;
    launch_defenders(v.c);
    CHECK(v.in_use() == 8);
    for (int k = 0; k < 8; ++k) v.o(k).state = 1;
    v.w.pools.rec(kPoolIcons, 0).state = v.w.pools.rec(kPoolIcons, 1).state = 1;  // no icon launches
    launch_defenders(v.c);
    CHECK(v.in_use() == 0);
}

TEST_CASE("defenders: a wave loaded without defenders gets none from the placement's rewrite") {
    // The load made no unit, and the rewrite raised DGROUP:0x92f0 (defenders.md 1.2). The block has its
    // least size, one record that no template fills: zeroed, or left from the wave before [BYTES
    // seg9:0x2600-0x2619].
    int icons = 1, raised = 8;
    SUBCASE("one icon, one unit") {}
    SUBCASE("two icons, one unit") { icons = 2; }
    SUBCASE("one icon, two units") { raised = 16; }
    SUBCASE("three icons, one unit") { icons = 3; }
    for (const std::int16_t state : {std::int16_t{0}, std::int16_t{1}}) {
        CAPTURE(state);  // 0: as one in play; 1: of the wave before, not in play, so launchable
        Wave v(icons, 0);
        REQUIRE(v.w.pools.records(kPoolDefenders) == 1);
        v.o(0).state = state;
        v.o(0).damage = 77;
        v.t.at(0).state = 15;
        v.w.pools.set_allocated(kPoolDefenders, static_cast<std::int16_t>(raised));
        for (int n = 0; n < 2; ++n) {
            launch_defenders(v.c);
            CHECK(v.in_use() == 0);
            CHECK(v.o(0).state == state);
            CHECK(v.o(0).damage == 77);
            CHECK(v.t.at(0).state == 15);
            CHECK(v.h.sounds.empty());
        }
    }
}

namespace {

class PassHost : public UpdateHost {  // no World: the pass's own DGROUP copies
public:
    Wave* v = nullptr;
    FrameGlobals* f = nullptr;
    int launches = 0;
    void launch_defenders() override {
        ++launches;
        ::is::world::launch_defenders(v->c);
    }
    void launch_warning() override { ::is::world::launch_warning(v->c, f->launch_warned); }
};

}  // namespace

TEST_CASE("defenders: the 10 s clock of the wave pass seg7:0x886-0x8d0") {
    Wave v(3, 3);
    ShipTable ships{};
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyLatch keys;
    PassHost host;
    host.v = &v;
    host.f = &f;
    is::shell::Rng rng;
    JoyState joy;
    JoyButtons jb;
    v.w.pools.rec(kPoolShips, 0).state = 1;  // no fire poll
    UpdateCtx c{FlightCtx{v.w.pools, ships, g, keys, host, rng, v.w.play_mode, v.w.race}, f, view, host, joy, jb};
    const std::uint32_t placed = 1000000;
    f.defender_launch_due = placed + 10000;  // the placement [BYTES seg9:0x693c-0x6946]
    f.defenders_allocated = v.w.pools.allocated(kPoolDefenders);
    // The briefing lasted 15 s: the first wave pass launches one defender per icon
    std::uint32_t t = placed + 15000;
    auto pass = [&](std::uint32_t now) {
        g.now = now;
        v.c.now = now;
        wave_pass(c, false);
    };
    pass(t);
    CHECK(v.in_use() == 3);
    CHECK(f.defender_launch_due == t + 10000);
    // Passes every 20 ms: the next launch 10 000 ms later, and the next
    for (std::uint32_t s = 20; s < 10000; s += 20) pass(t + s);
    CHECK(host.launches == 1);
    CHECK(v.in_use() == 3);
    pass(t + 10000);
    CHECK(host.launches == 2);
    CHECK(v.in_use() == 11);
    for (std::uint32_t s = 10020; s <= 20000; s += 20) pass(t + s);
    CHECK(host.launches == 3);
    CHECK(v.in_use() == 19);
    // No warning so far: the records below the in-use count were all in play
    for (const Sound& s : v.h.sounds) CHECK(s.id == 0x18);
    // Record 9 (icon 1) bursts; icon 1 on screen: the warning 500 ms before the next launch,
    // once (ships-0006 e1: DGROUP:0x914e = 1 for 0.5 s before the relaunch)
    v.o(9).state = 1;
    v.w.pools.rec(kPoolIcons, 1).on_screen = 1;
    const std::uint32_t due = f.defender_launch_due;
    std::size_t before = v.h.sounds.size();
    pass(due - 520);
    CHECK(v.h.sounds.size() == before);
    pass(due - 500);
    REQUIRE(v.h.sounds.size() == before + 1);
    CHECK(v.h.sounds.back().id == 0x17);
    CHECK(v.h.sounds.back().rec == 1);
    CHECK(f.launch_warned == 1);
    pass(due - 480);
    CHECK(v.h.sounds.size() == before + 1);
    pass(due);
    CHECK(f.launch_warned == 0);
    CHECK(v.o(9).state == 0);  // relaunched
    CHECK(v.h.sounds.back().id == 0x18);
    // F9 (ships-0006 g1): no record is launched afterwards
    f.defender_launches = 0;
    v.c.defender_launches = 0;
    v.o(0).state = 1;
    before = v.h.sounds.size();
    const int n = host.launches;
    for (std::uint32_t s = 0; s <= 30000; s += 100) pass(due + 20 + s);
    CHECK(host.launches == n);
    CHECK(v.o(0).state == 1);
    CHECK(v.h.sounds.size() == before);
}

TEST_CASE("defenders: the warning needs an on-screen icon with a dead record below the in-use count") {
    Wave v(3, 2);
    launch_defenders(v.c);
    launch_defenders(v.c);
    CHECK(v.in_use() == 11);
    std::int16_t launch_warned = 0;
    v.w.pools.rec(kPoolIcons, 2).on_screen = 1;
    launch_warning(v.c, launch_warned);  // all in play
    CHECK(launch_warned == 0);
    v.o(1).state = 1;            // icon 1's record, icon 1 off screen
    launch_warning(v.c, launch_warned);
    CHECK(launch_warned == 0);
    v.o(10).state = 1;           // icon 2's second record
    launch_warning(v.c, launch_warned);
    CHECK(launch_warned == 1);
    REQUIRE(v.h.sounds.size() == 7);
    CHECK(v.h.sounds.back().id == 0x17);
    CHECK(v.h.sounds.back().pool == 0);
    CHECK(v.h.sounds.back().rec == 2);
    // The first launch of a wave gets none: the in-use count is 0
    Wave f(3, 1);
    f.w.pools.rec(kPoolIcons, 0).on_screen = 1;
    std::int16_t x = 0;
    launch_warning(f.c, x);
    CHECK(x == 0);
}

TEST_CASE("defenders: on_damage seg8:0x95f2 and the burst seg8:0x92a0") {
    Wave v(3, 1);
    launch_defenders(v.c);
    v.w.score_level = 0;  // strength lo16((0 + 26)·5) = 130
    v.w.score = 900;
    ObjectRecord& o = v.o(1);
    o.scr_x = 400;
    o.scr_y = 300;
    o.x = 5000;
    o.y = 6000;
    o.size = 14;
    // The dispatcher hands a pool-2 target a <= 0
    CHECK(defender_on_damage(v.c, 2, 1, -30) == 0);
    CHECK(o.damage == 30);
    CHECK(v.t.reverse_at == 100500u);
    CHECK(v.e(1).row == 0);
    CHECK(v.e(1).spin_until == 100350u);
    v.c.now = 100100;
    CHECK(defender_on_damage(v.c, 2, 1, -60) == 0);
    CHECK(o.damage == 90);
    CHECK(v.e(1).row == 1);  // damage > 80: the damaged row
    CHECK(v.t.reverse_at == 100600u);
    CHECK(defender_on_damage(v.c, 2, 1, -40) == 0);  // 130 is not above 130
    CHECK(o.state == 0);
    v.t.at(1).state = 15;
    CHECK(defender_on_damage(v.c, 2, 1, -1) == 1);
    CHECK(o.state == 1);
    CHECK(v.w.score == 1300u);  // + 400 whoever the killer
    REQUIRE(!v.h.sounds.empty());
    CHECK(v.h.sounds.back().id == 0x16);
    CHECK(v.h.sounds.back().pool == 2);
    CHECK(v.h.sounds.back().rec == 1);
    REQUIRE(v.h.erased.size() == 1);
    CHECK(v.h.erased[0] == std::vector<int>{399, 299, 16, 16});
    const EffectEntry& E = v.w.effects[0];
    CHECK(E.frame == 1);
    CHECK(E.end == 14);
    CHECK(E.type == 7);
    CHECK(E.side == 2);
    CHECK(E.brush == 15);  // the entry's state
    CHECK(E.step == 1);    // index 0, Detail 3
    CHECK(E.pool == 2);
    CHECK(E.rec == 1);
    CHECK(v.sides.point[0].x == 5000);
    CHECK(v.sides.point[0].y == 6000);
    CHECK(v.sides.centre[0].x == 400);
    CHECK(v.sides.centre[0].y == 300);
    CHECK(v.w.effect_count == 1);
    CHECK(v.w.last_effect == 0);
    // A positive amount is raised to 60 (no dispatcher path passes one)
    Wave p(3, 1);
    launch_defenders(p.c);
    defender_on_damage(p.c, 2, 0, 10);
    CHECK(p.o(0).damage == 60);
    defender_on_damage(p.c, 2, 0, 0);
    CHECK(p.o(0).damage == 60);
    // The strength at level 5 (ORACLE0R): lo16(31·5) = 155
    p.w.score_level = 5;
    p.o(2).damage = 155;
    CHECK(defender_on_damage(p.c, 2, 2, 0) == 0);
    CHECK(defender_on_damage(p.c, 2, 2, -1) == 1);
}

TEST_CASE("defenders: the burst's effect entry") {
    // Entry 0 busy with a fireball (type 5): it moves to the first free entry of 4 ... 44, its
    // step staying the target's own; the burst takes entry 0.
    Wave v(3, 1);
    launch_defenders(v.c);
    v.w.detail = 0;
    EffectEntry& e0 = v.w.effects[0];
    e0 = EffectEntry{3, 10, 7, 14, 2, 5, 0, 0, Dword{}};
    e0.start.set(0x12345678u);
    v.sides.centre[0] = {11, 12};
    v.sides.point[0] = {13, 14};
    v.w.effects[4].frame = 2;  // busy
    v.w.effects[5].step = 9;   // free, with an old step
    v.w.last_effect = 2;
    defender_burst(v.c, 2, 0);
    const EffectEntry& m = v.w.effects[5];
    CHECK(m.frame == 3);
    CHECK(m.end == 10);
    CHECK(m.step == 9);
    CHECK(m.pool == 14);
    CHECK(m.rec == 2);
    CHECK(m.type == 5);
    CHECK(m.start.get() == 0x12345678u);
    CHECK(v.sides.centre[5].x == 11);
    CHECK(v.sides.point[5].y == 14);
    CHECK(v.w.last_effect == 5);
    CHECK(v.w.effects[0].type == 7);
    CHECK(v.w.effects[0].step == 1);  // 0 is not above Detail 0
    CHECK(v.w.effect_count == 1);
    // Entries 0 ... 3 all hold piece effects: no entry, the score and the blank still come
    Wave f(3, 1);
    launch_defenders(f.c);
    for (int k = 0; k < 4; ++k) {
        f.w.effects[static_cast<std::size_t>(k)].frame = 2;
        f.w.effects[static_cast<std::size_t>(k)].type = 6;
    }
    f.w.score = 0;
    defender_burst(f.c, 2, 1);
    CHECK(f.w.score == 400u);
    CHECK(f.w.effect_count == 0);
    CHECK(f.h.erased.size() == 1);
    // Entry 0 a piece effect, entry 1 free: entry 1, step 2 above Detail 0
    Wave s(3, 1);
    launch_defenders(s.c);
    s.w.detail = 0;
    s.w.effects[0].frame = 2;
    s.w.effects[0].type = 7;
    defender_burst(s.c, 2, 2);
    CHECK(s.w.effects[1].type == 7);
    CHECK(s.w.effects[1].step == 2);
    CHECK(s.w.last_effect == 1);
    // No free entry in 4 ... 44: the busy entry 0 is overwritten
    Wave o(3, 1);
    launch_defenders(o.c);
    for (auto& x : o.w.effects) x.frame = 3;
    o.w.effects[0].type = 1;
    defender_burst(o.c, 2, 0);
    CHECK(o.w.effects[0].type == 7);
    CHECK(o.w.effects[0].frame == 1);
    for (int k = 4; k < kEffectCount; ++k) CHECK(o.w.effects[static_cast<std::size_t>(k)].type == 0);
}

TEST_CASE("defenders: the target change seg8:0x9028") {
    DefenderTable t;
    Defender& e = t.at(0);
    // Alt+E on a ship-owned defender in state 5: state 15, target the gate (12, 1), homing 0
    // (ships-0006 f3: word +0 5 -> 0x0f, (+0x0a, +0x0c) = (12, 1))
    e.owner_pool = 14;
    e.owner_rec = 0;
    e.state = 5;
    e.homing = 1;
    defender_target_change(t, 0, 15, 12, 1);
    CHECK(e.state == 15);
    CHECK(e.target_pool == 12);
    CHECK(e.target_rec == 1);
    CHECK(e.homing == 0);
    // A ship-owned defender in state 15 changes nothing
    defender_target_change(t, 0, 10, 0, 3);
    CHECK(e.target_pool == 12);
    // Not at its own owner ship, not at its owner
    e.state = 5;
    defender_target_change(t, 0, 10, 14, 0);
    CHECK(e.state == 5);
    Defender& f = t.at(1);
    f.owner_pool = 0;
    f.owner_rec = 2;
    defender_target_change(t, 1, 10, 0, 2);
    CHECK(f.state == 0);
    // Not at a defender of the same owner
    Defender& g = t.at(2);
    g.owner_pool = 0;
    g.owner_rec = 2;
    defender_target_change(t, 1, 10, 2, 2);
    CHECK(f.state == 0);
    // 5: row 0, state max(state, 5)
    f.row = 1;
    f.state = 10;
    defender_target_change(t, 1, 5, 14, 3);
    CHECK(f.row == 0);
    CHECK(f.state == 10);
    CHECK(f.target_pool == 14);
    CHECK(f.target_rec == 3);
    // 10 keeps a higher state and the homing flag
    f.state = 15;
    f.homing = 1;
    defender_target_change(t, 1, 10, 14, 4);
    CHECK(f.state == 15);
    CHECK(f.homing == 1);
    CHECK(f.target_rec == 4);
}

TEST_CASE("defenders: a hit on the icon turns its first defender on the attacker") {
    // ships-0006 j1: the player's missile hits icon 2: its defender goes to state 15 with the
    // target (14, 0); the other icons' defenders keep state 0.
    Wave v(3, 2);
    launch_defenders(v.c);
    launch_defenders(v.c);  // icon 2 holds records 2 and 10
    // The dispatcher's block: every defender of T to 10 on the attacker
    defenders_on_attacker(v.w, v.t, 0, 2, 14, 0);
    CHECK(v.e(2).state == 10);
    CHECK(v.e(10).state == 10);
    CHECK(v.e(2).target_pool == 14);
    CHECK(v.e(2).target_rec == 0);
    CHECK(v.e(0).state == 0);
    // The tail seg8:0x99ce: the first one only goes to 15
    defender_hit_tail(v.w, v.t, 0, 2, 14, 0);
    CHECK(v.e(2).state == 15);
    CHECK(v.e(10).state == 10);
    CHECK(v.w.icons[2].killer_pool == 14);
    CHECK(v.w.icons[2].killer_rec == 0);
    defender_hit_tail(v.w, v.t, 0, 2, 14, 0);
    CHECK(v.e(10).state == 15);
    CHECK(v.e(10).target_pool == 14);
    // Credited to a pool other than 14 or 2: no change (the icon keeps pool 9's credit bytes)
    defender_hit_tail(v.w, v.t, 0, 1, 9, 4);
    CHECK(v.e(1).state == 0);
    CHECK(v.w.icons[1].killer_pool == 9);
    // Credited to a hunting defender of another owner (pool 2): turns on that defender
    v.t.at(2).state = 15;
    defender_hit_tail(v.w, v.t, 0, 0, 2, 2);
    CHECK(v.e(0).state == 15);
    CHECK(v.e(0).target_pool == 2);
    CHECK(v.e(0).target_rec == 2);
    // ... but not when that defender is not hunting
    v.t.at(9).state = 10;
    defender_hit_tail(v.w, v.t, 0, 1, 2, 9);
    CHECK(v.e(1).state == 0);
    // Through the caller's seg8:0x9028 (the dispatcher's host): the calls, the table untouched
    Wave h(2, 1);
    launch_defenders(h.c);
    std::vector<std::vector<int>> calls;
    const TargetChange rec = [&](int k, int s, int tp, int tr) { calls.push_back({k, s, tp, tr}); };
    defenders_on_attacker(h.w, h.t, 0, 1, 14, 0, rec);
    defender_hit_tail(h.w, h.t, 0, 1, 14, 0, rec);
    REQUIRE(calls.size() == 2);
    CHECK(calls[0] == std::vector<int>{1, 10, 14, 0});
    CHECK(calls[1] == std::vector<int>{1, 15, 14, 0});
    CHECK(h.e(1).state == 0);
}

TEST_CASE("defenders: the capture hands over, the 1500 ms tick sets state 5") {
    // ships-0006 f3 / e1: a capture by the player: owner (14, 0), then word +0 = 5
    Wave v(3, 1);
    launch_defenders(v.c);
    v.w.ships[0].goal_act = 0;
    v.w.ships[2].goal_act = 1;  // ship 2 goes for something
    v.w.ships[2].goal_pool = 0;
    v.w.ships[2].goal_rec = 0;
    CHECK(defenders_hand_over(v.w, v.t, 1, 14, 0) == 1);
    CHECK(v.e(1).owner_pool == 14);
    CHECK(v.e(1).owner_rec == 0);
    CHECK(v.e(1).state == 0);
    CHECK(v.e(1).target_pool == 0);
    CHECK(v.e(1).target_rec == 1);
    CHECK(v.e(1).ox == -48);
    ship_defenders_tick(v.w, v.t);
    CHECK(v.e(1).state == 5);
    CHECK(v.e(0).state == 0);  // icon-owned: untouched
    // A computer ship's capture (d1: (14, 2), then 5 or its goal)
    CHECK(defenders_hand_over(v.w, v.t, 2, 14, 2) == 1);
    v.w.ships[2].goal_rec = 0;
    ship_defenders_tick(v.w, v.t);
    CHECK(v.e(2).state == 10);  // +0x38 = 1: seg8:0x9028(k, 10, +0x32, +0x34)
    CHECK(v.e(2).target_pool == 0);
    CHECK(v.e(2).target_rec == 0);
    // A record not in play is not handed over
    v.o(0).state = 1;
    CHECK(defenders_hand_over(v.w, v.t, 0, 14, 0) == 0);
    CHECK(v.e(0).owner_pool == 0);
    // Not in state 15
    v.t.at(1).state = 15;
    ship_defenders_tick(v.w, v.t);
    CHECK(v.e(1).state == 15);
}

TEST_CASE("defenders: the owner ship's death picks the entries it owns") {
    Wave v(3, 1);
    launch_defenders(v.c);
    defenders_hand_over(v.w, v.t, 0, 14, 2);
    v.t.at(0).state = 5;
    // Entry 1 is aimed at ship 2 but owned by its icon: untouched
    v.t.at(1).target_pool = 14;
    v.t.at(1).target_rec = 2;
    defenders_owner_died(v.w, v.t, 14, 2, DeathCredit{true, 14, 0});  // a shot of the player's
    CHECK(v.e(0).state == 15);
    CHECK(v.e(0).target_pool == 14);
    CHECK(v.e(0).target_rec == 0);
    CHECK(v.e(1).state == 0);
    CHECK(v.e(1).target_rec == 2);
    // Another DGROUP:0x943a: state 15 with the target kept, the homing flag kept
    Wave w(3, 1);
    launch_defenders(w.c);
    defenders_hand_over(w.w, w.t, 0, 14, 3);
    w.t.at(0).homing = 1;
    defenders_owner_died(w.w, w.t, 14, 3, DeathCredit{});
    CHECK(w.e(0).state == 15);
    CHECK(w.e(0).target_pool == 0);
    CHECK(w.e(0).target_rec == 0);
    CHECK(w.e(0).homing == 1);
}

TEST_CASE("defenders: the gate exit seg8:0x9ab8") {
    Wave v(3, 1);
    launch_defenders(v.c);
    v.w.pools.resize(kPoolGateCentres, 2);
    v.w.pools.rec(kPoolGateCentres, 0).x = 8000;
    v.w.pools.rec(kPoolGateCentres, 0).y = 8000;
    v.w.pools.rec(kPoolGateCentres, 1).x = 20000;
    v.w.pools.rec(kPoolGateCentres, 1).y = 20000;
    for (int k = 0; k < 3; ++k) {
        v.t.at(k).target_pool = 12;
        v.t.at(k).target_rec = 1;  // record 1 / 2 = 0
    }
    v.o(0).x = 8000 + 169 * 8;  // 169 cells: below 170
    v.o(0).y = 8000;
    v.o(1).x = 8000 + 170 * 8;  // 170: not
    v.o(1).y = 8000;
    v.o(2).x = 8000;
    v.o(2).y = 8000;
    v.o(2).on_screen = 1;  // on screen: the gate's own test takes it
    defenders_gate_check(v.c);
    REQUIRE(v.h.exits.size() == 1);
    CHECK(v.h.exits[0] == std::make_pair(2, 0));
    // Target (12, 3): pool-12 record 1
    v.h.exits.clear();
    v.t.at(1).target_rec = 3;
    v.o(1).x = 20000;
    v.o(1).y = 20000;
    defenders_gate_check(v.c);
    REQUIRE(v.h.exits.size() == 2);
    CHECK(v.h.exits[1] == std::make_pair(2, 1));
}

namespace {

class AdapterHost : public UpdateHost {
public:
    std::vector<Sound> sounds;
    void sound(int id, int pool, int rec, int mode) override { sounds.push_back({id, pool, rec, mode}); }
};

class CollideRec : public CollideHost {
public:
    std::vector<Sound> sounds;
    std::vector<std::vector<int>> erased;
    void sound(int id, int pool, int rec, int mode) override { sounds.push_back({id, pool, rec, mode}); }
    void erase(int x, int y, int w, int h) override { erased.push_back({x, y, w, h}); }
};

}  // namespace

TEST_CASE("defenders: the program's calls through the pass and the dispatcher") {
    Wave v(2, 1);
    ShipTable ships{};
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyLatch keys;
    AdapterHost host;
    host.world = &v.w;
    is::shell::Rng rng;
    JoyState joy;
    JoyButtons jb;
    UpdateCtx u{FlightCtx{v.w.pools, ships, g, keys, host, rng, v.w.play_mode, v.w.race}, f, view, host, joy, jb};
    g.now = 5000;
    launch_defenders(u);
    CHECK(v.in_use() == 2);
    CHECK(defender_table(v.w).at(1).owner_rec == 1);
    REQUIRE(host.sounds.size() == 2);
    CHECK(host.sounds[1].id == 0x18);
    v.o(1).state = 1;
    v.w.pools.rec(kPoolIcons, 1).on_screen = 1;
    launch_warning(u);
    CHECK(f.launch_warned == 1);
    CHECK(host.sounds.back().id == 0x17);
    f.defender_launches = 0;  // F9
    launch_defenders(u);
    CHECK(v.o(1).state == 1);
    // pool 2's on_damage through the collision context
    CollideGlobals cg;
    CollideRec ch;
    std::int16_t a = 0, b = 0, d = 0;
    CollideCtx x{v.w, g, cg, ch, view, nullptr, rng, a, b, d};
    g.now = 7000;
    v.w.score_level = 0;
    v.o(0).size = 14;
    CHECK(defender_on_damage(x, 2, 0, -140) == 1);
    CHECK(v.o(0).state == 1);
    CHECK(defender_table(v.w).reverse_at == 7500u);
    CHECK(defender_table(v.w).at(0).spin_until == 7350u);
    REQUIRE(ch.sounds.size() == 1);
    CHECK(ch.sounds[0].id == 0x16);
    CHECK(ch.erased.size() == 1);
}
