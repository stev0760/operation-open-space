// The target display's texts, picture and next target (src/hud/target.h): seg3:0x1542's "Icon N"
// and seg3:0xf4's suffix, seg13:0x2206's cone, contact and nearest rules, seg13:0x5a6a /
// seg13:0x5c22 for pool 0, and seg13:0x58dc through Info::target_picture.
#include <algorithm>
#include <cstddef>
#include <map>
#include <memory>

#include "doctest.h"
#include "gfx/surface.h"
#include "hud/hud.h"
#include "hud/info.h"
#include "hud/target.h"
#include "hud_fakes.h"
#include "shell/geometry.h"
#include "world/defenders.h"
#include "world/effects.h"
#include "world/hazard_blocks.h"
#include "world/icon_mover.h"
#include "world/world.h"

using namespace is::hud;
using hudtest::Call;

TEST_CASE("hud target: seg3:0x1542's pool-0 label and seg3:0xf4's suffix") {
    // string 152 "Icon ^N": the last 2 characters go, the record index follows
    // [ORACLE wave-0001 trace LSTRCAT("Icon ","1")]
    CHECK(icon_label("Icon ^N", 1) == "Icon 1");
    CHECK(icon_label("Icon ^N", 0) == "Icon 0");
    CHECK(icon_label("Icon ^N", 7) == "Icon 7");
    CHECK(icon_label("", 2) == "2");
    CHECK(icon_suffix_id(2) == 2208);  // " (VIRUSED)" [BYTES seg3:0x298]
    CHECK(icon_suffix_id(0) == 2209);  // " (FROZEN)" [BYTES seg3:0x2ca]
    CHECK(icon_suffix_id(1) == 0);     // seg10:0xc2b's icons: no suffix
}

namespace {

struct Scene {
    std::map<std::pair<int, int>, Point> points;
    std::map<std::pair<int, int>, int> dirs, dists;
    std::map<std::pair<int, int>, bool> refused;
    std::map<int, int> in_use;
    NextTargetHost host() {
        NextTargetHost h;
        h.point = [this](int p, int r) { return points[{p, r}]; };
        // the test's direction: looked up by the (dy, dx) seg13:0x22f4 passes
        h.direction16 = [this](int num, int den) { return dirs[{num, den}]; };
        h.accept = [this](int p, int r) { return !refused[{p, r}]; };
        h.distance = [this](int p, int r) {
            auto it = dists.find({p, r});
            return it == dists.end() ? 0x7fff : it->second;
        };
        h.in_use = [this](int p) { return in_use[p]; };
        return h;
    }
};

}  // namespace

TEST_CASE("hud target: seg13:0x2206's heading cone and nearest candidate") {
    Scene s;
    s.points[{14, 0}] = {100, 100};  // the player
    s.points[{0, 1}] = {100, 50};    // dy -50, dx 0
    s.points[{0, 2}] = {150, 100};   // dy 0, dx 50
    s.points[{9, 3}] = {50, 100};    // dy 0, dx -50
    s.dirs[{-50, 0}] = 4;
    s.dirs[{0, 50}] = 6;
    s.dirs[{0, -50}] = 12;
    s.dists[{0, 1}] = 300;
    s.dists[{0, 2}] = 200;
    s.dists[{9, 3}] = 100;
    NextTargetInputs in;
    in.visible = {{14, 0}, {0, 1}, {0, 2}, {9, 3}};
    in.now = 100000;
    in.contact_time = 0;
    // heading 5: |5 - a| < 3 takes directions 4 and 6, not 12; the nearer is record 2
    in.heading = 5;
    CHECK(next_target(in, s.host()) == ((0 << 8) | 2));
    // a refused candidate is passed over
    s.refused[{0, 2}] = true;
    CHECK(next_target(in, s.host()) == ((0 << 8) | 1));
    s.refused[{0, 2}] = false;
    // heading 14 and up: h - a < 3 (signed: every a above h too) or a = 0
    in.heading = 14;
    s.dirs[{-50, 0}] = 15;
    s.dirs[{0, 50}] = 0;
    s.dirs[{0, -50}] = 11;
    CHECK(next_target(in, s.host()) == ((0 << 8) | 2));
    s.dirs[{0, -50}] = 12;  // 14 - 12 = 2 < 3: rock 3 joins and is nearest
    CHECK(next_target(in, s.host()) == ((9 << 8) | 3));
    // heading 2 and below: a - h < 3 (every a below h too) or a = 15
    in.heading = 1;
    s.dirs[{-50, 0}] = 15;  // a = 15
    s.dirs[{0, 50}] = 4;    // 4 - 1 = 3: out
    s.dirs[{0, -50}] = 9;   // out
    CHECK(next_target(in, s.host()) == ((0 << 8) | 1));
}

TEST_CASE("hud target: seg13:0x2206's last contact, fallback and none") {
    Scene s;
    s.points[{14, 0}] = {0, 0};
    s.points[{0, 1}] = {0, -10};
    s.points[{0, 2}] = {0, -20};
    s.dirs[{-10, 0}] = 0;
    s.dirs[{-20, 0}] = 0;
    s.dists[{0, 1}] = 10;
    s.dists[{0, 2}] = 20;
    NextTargetInputs in;
    in.heading = 0;
    in.visible = {{0, 1}, {0, 2}};
    in.contact_pool = 0;
    in.contact_rec = 2;
    in.contact_time = 1000;
    in.now = 1000 + 4999;  // within 5000 ms: the contact wins over the nearer one
    CHECK(next_target(in, s.host()) == 2);
    in.now = 1000 + 5000;  // jae: 5000 is too late
    CHECK(next_target(in, s.host()) == 1);
    // no candidate in the cone: the nearest accepted object of pools 0 ... DGROUP:0x9324,
    // not the player
    in.visible.clear();
    s.in_use[0] = 3;
    s.in_use[14] = 1;
    s.dists[{0, 0}] = 30;
    s.dists[{14, 0}] = 0;  // the player itself is skipped (seg13:0x241c)
    CHECK(next_target(in, s.host()) == 1);
    // none: pool 0xff, the record byte the port fixes at 0xff [DESIGN]
    s.refused[{0, 0}] = s.refused[{0, 1}] = s.refused[{0, 2}] = true;
    CHECK(next_target(in, s.host()) == -1);
}

TEST_CASE("hud target: seg13:0x229e skips only a pool equal to DGROUP:0x9324 and 0x9646") {
    Scene s;
    s.points[{14, 0}] = {0, 0};
    s.points[{14, 1}] = {0, -10};
    s.dirs[{-10, 0}] = 0;
    s.dists[{14, 1}] = 10;
    NextTargetInputs in;
    in.heading = 0;
    in.visible = {{14, 1}};
    in.player = 0;
    CHECK(next_target(in, s.host()) == ((14 << 8) | 1));
    in.player = 14;  // the quirk: ship pool 14 and player 14 skip every pool-14 entry
    s.dists[{14, 1}] = 0x7fff;
    s.in_use[14] = 2;
    s.dists[{14, 0}] = 50;
    CHECK(next_target(in, s.host()) == ((14 << 8) | 0));  // the fallback: record 0 is not 14
}

TEST_CASE("hud target: the packed record byte is sign-extended (cbw)") {
    Scene s;
    s.points[{14, 0}] = {0, 0};
    NextTargetInputs in;
    in.visible.clear();
    s.in_use[3] = 0x81;
    for (int r = 0; r < 0x81; ++r) s.refused[{3, r}] = r != 0x80;
    s.dists[{3, 0x80}] = 5;
    // al = 0x80, cbw -> ah = 0xff, or with ch = 3: 0xff80
    CHECK(next_target(in, s.host()) == static_cast<std::int16_t>(0xff80));
}

TEST_CASE("hud target: seg13:0x5a6a / seg13:0x5c22 for a pool-0 icon") {
    CellInputs in;
    in.x = 2;
    in.y = 17;  // mark 0's origin (seg11:0x2ce6)
    in.pool = 0;
    in.rec = 1;
    in.flag = 1;
    in.obj.extent = 256;
    in.obj.src_y = 6;
    int glint = 2;
    CellPlan p = plan_cell(in, glint);
    CHECK(glint == 0);  // a flag resets the counter
    CHECK(!p.glint);    // and suppresses the glint
    CHECK(p.clear);
    CHECK(p.clear_x == 2);
    CHECK(p.clear_y == 17);
    CHECK(p.clear_size == 45);
    REQUIRE(p.picture);
    CHECK(p.slot == 13);  // the icon strip DGROUP:0x3a02
    CHECK(p.sx == 38 * 1 + 6);
    CHECK(p.sy == 6);
    CHECK(p.sw == 32);
    CHECK(p.sh == 32);
    // (43 - 32) / 2 = 5 into the 43-pixel cell
    CHECK(p.dx == 7);
    CHECK(p.dy == 22);
    CHECK(p.dw == 32);
    CHECK(p.dh == 32);
    // the column's half scale (VScale 1)
    in.x = 0;
    in.y = 46 * 2 + 4;
    in.rec = 2;
    in.scale = 1;
    p = plan_cell(in, glint);
    CHECK(p.clear_x == 0);
    CHECK(p.clear_y == 48);
    CHECK(p.clear_size == 22);
    CHECK(p.dx == 2);
    CHECK(p.dy == (5 + 96) >> 1);
    CHECK(p.dw == 16);
    CHECK(p.sx == 38 * 2 + 6);
    // a captured icon's own image: slot rec + 14 at (flame_frame / 2 - 1)·38 + 6
    in.icon.flame_frame = 6;
    p = plan_cell(in, glint);
    CHECK(p.slot == 16);
    CHECK(p.sx == 2 * 38 + 6);
}

TEST_CASE("hud target: seg13:0x5a6a's unflagged calls and glint counter") {
    CellInputs in;
    in.pool = 0;
    in.obj.extent = 256;
    in.flag = 0;
    int glint = 0;
    // 0, 1, 2, 0: the glint runs on every third call
    CellPlan p = plan_cell(in, glint);
    CHECK(glint == 1);
    CHECK(!p.glint);
    p = plan_cell(in, glint);
    CHECK(glint == 2);
    p = plan_cell(in, glint);
    CHECK(glint == 0);
    CHECK(p.glint);
    CHECK(!p.clear);
    // an icon with DGROUP:0x57a8 = 0 and +0x51 = 0 is skipped unflagged
    CHECK(!p.picture);
    in.icon.effect_countdown = 1;
    p = plan_cell(in, glint);
    CHECK(p.picture);
    // Detail < 2 and a dead object have no glint
    glint = 2;
    in.detail = 1;
    CHECK(!plan_cell(in, glint).glint);
    // the ship pool is never drawn unflagged; seg13:0x371c != 0 takes graphic 500
    in.pool = 14;
    CHECK(!plan_cell(in, glint).picture);
    in.pool = 0;
    in.flag = 1;
    in.kind = 1;
    p = plan_cell(in, glint);
    CHECK(p.special);
    CHECK(!p.picture);
    // seg13:0x5de0-0x5e62: graphic 500's 41 x 41 at ((x + 1) >> s, (y + 1) >> s), (41 >> s)
    // square, from (0, 0) (world.md "Object pictures", Gate centres)
    in.x = 2;
    in.y = 17;
    p = plan_cell(in, glint);
    CHECK(p.dx == 3);
    CHECK(p.dy == 18);
    CHECK(p.dw == 41);
    CHECK(p.dh == 41);
    CHECK(p.sx == 0);
    CHECK(p.sy == 0);
    CHECK(p.sw == 41);
    CHECK(p.sh == 41);
    in.scale = 1;
    p = plan_cell(in, glint);
    CHECK(p.dx == 1);
    CHECK(p.dy == 9);
    CHECK(p.dw == 20);
    CHECK(p.sw == 41);
    in.scale = 0;
    in.x = in.y = 0;
    // a dead icon with +0x51 = 0 draws nothing; with DGROUP:0x57c1 the sub-cells
    in.kind = 0;
    in.obj.state = 1;
    p = plan_cell(in, glint);
    CHECK(!p.picture);
    CHECK(!p.sub_cells);
    in.icon.shattered = 1;
    CHECK(plan_cell(in, glint).sub_cells);
}

namespace {
struct Rig {
    hudtest::RecordingCanvas cv;
    hudtest::FakeHost h;
    Info info{cv, h};
    Rig() {
        const is::shell::PlayArea a = is::shell::play_area_from_size(1024, 768, 1024, 768);
        const is::shell::HudValues v = is::shell::hud_values(1024, false);
        info.layout(is::shell::hud_layout(a, is::shell::hud_inputs(v)), v);
        info.set_mode(kModeTarget);
    }
};
}  // namespace

// The exit gate as the target (pool 12, the gate's middle record 1): its picture, graphic 500,
// at mark 0's origin + 1, and its name, string 585 less "^N" (capture.md item 1: the oracle's
// "Exit Gate" with the EXIT picture, core-0002 shatter/icon-c2610).
TEST_CASE("hud target: an exit gate target shows graphic 500 and \"Exit Gate\"") {
    CHECK(gate_label("Exit Gate^N") == "Exit Gate");
    CHECK(kStringExitGate == 585);
    Rig r;
    CellInputs gate;
    gate.kind = 2;  // seg13:0x371c: 2 for an odd pool-12 record
    r.h.cells_[{12, 1}] = gate;
    r.h.gate_ = true;
    r.info.mark(0).pool = 12;
    r.info.mark(0).rec = 1;
    r.info.paint(kInfoTarget);
    const auto st = r.cv.of(Call::kStretch);
    REQUIRE(st.size() == 1u);
    CHECK(st[0].src == Img::kGatePicture);
    CHECK(st[0].x == 3);  // mark 0's origin (2, 17) + 1
    CHECK(st[0].y == 18);
    CHECK(st[0].w == 41);
    CHECK(st[0].sx == 0);
    CHECK(st[0].rop == kSrcCopy);
    // no picture when graphic 500 cannot be loaded
    Rig q;
    q.h.cells_[{12, 1}] = gate;
    q.info.mark(0).pool = 12;
    q.info.mark(0).rec = 1;
    q.info.paint(kInfoTarget);
    CHECK(q.cv.of(Call::kStretch).empty());
}

TEST_CASE("hud target: seg13:0x58dc on the target display") {
    Rig r;
    r.info.mark(0).pool = 0;
    r.info.mark(0).rec = 1;
    r.info.paint(kInfoTarget);
    const auto st = r.cv.of(Call::kStretch);
    REQUIRE(st.size() == 1u);
    CHECK(st[0].src == Img::kIconStrip);
    CHECK(st[0].x == 7);   // mark 0's origin (2, 17) + 5
    CHECK(st[0].y == 22);
    CHECK(st[0].w == 32);
    CHECK(st[0].sx == 44);
    CHECK(st[0].rop == kSrcCopy);
    // the 45 x 45 black cell precedes it, over the mark's frame
    bool cleared = false;
    for (const Call& c : r.cv.of(Call::kPat))
        if (c.x == 2 && c.y == 17 && c.w == 45 && c.rop == kBlackness) cleared = true;
    CHECK(cleared);
    // game mode 6 shows no picture in mode 2
    r.cv.calls.clear();
    r.h.game_mode_ = 6;
    r.info.paint(kInfoTarget);
    CHECK(r.cv.of(Call::kStretch).empty());
}

TEST_CASE("hud target: seg13:0x58dc returns the message display to the target display") {
    Rig r;
    r.info.set_mode(kModeMessage);
    r.info.mark(1).pool = 9;
    r.info.mark(1).rec = 4;
    r.h.not_ok[{9, 4}] = true;  // the sender is gone
    r.info.flush();
    r.info.target_picture_now();
    CHECK(r.info.mode() == kModeTarget);
    CHECK(r.info.dirty(kInfoTarget));
    // pools 7 and 12 are exempt
    r.info.set_mode(kModeMessage);
    r.info.mark(1).pool = 7;
    r.h.not_ok[{7, 4}] = true;
    r.info.flush();
    r.info.target_picture_now();
    CHECK(r.info.mode() == kModeMessage);
}

TEST_CASE("hud target: a ship's sheet lent for the picture does not outlive its slot") {
    // The image slot holds the sheet; the host lends the canvas a share of it, as the program's
    // cell() does with world::slot_image.
    struct LendingHost final : hudtest::FakeHost {
        explicit LendingHost(hudtest::RecordingCanvas& c) : cv(c) {}
        hudtest::RecordingCanvas& cv;
        std::shared_ptr<int> slot = std::make_shared<int>(0);
        mutable std::shared_ptr<int> lent;
        std::size_t drawn_before_return = 0;
        bool cell(int p, int r, CellInputs& out) const override {
            lent = slot;
            return FakeHost::cell(p, r, out);
        }
        void cell_drawn() override {
            drawn_before_return = cv.of(Call::kStretch).size();
            lent.reset();
        }
    };
    hudtest::RecordingCanvas cv;
    LendingHost h(cv);
    CellInputs in;
    in.ship_pool = 14;
    in.obj.extent = 256;
    in.ship_slot = 1;
    h.cells_[{14, 1}] = in;
    Info info(cv, h);
    const is::shell::PlayArea a = is::shell::play_area_from_size(1024, 768, 1024, 768);
    const is::shell::HudValues v = is::shell::hud_values(1024, false);
    info.layout(is::shell::hud_layout(a, is::shell::hud_inputs(v)), v);
    info.set_mode(kModeMessage);  // "MESSAGE from" ship 1, as after its capture (message 0x6f)
    info.mark(1).pool = 14;
    info.mark(1).rec = 1;
    cv.calls.clear();
    info.target_picture_now();
    const auto stretches = cv.of(Call::kStretch);
    REQUIRE(stretches.size() == 1);
    CHECK(stretches[0].src == Img::kShipSprite);
    CHECK(h.drawn_before_return == 1);  // taken back after the draw, not before
    // The next wave's set-up deletes the slot's image: no other share keeps it alive.
    const std::weak_ptr<int> image = h.slot;
    h.slot.reset();
    CHECK(image.expired());
}

TEST_CASE("hud target: seg13:0x5c22's ship pool, slot +0x50 + 0x28 and the cloak") {
    CellInputs in;
    in.x = 2;
    in.y = 17;
    in.pool = 14;
    in.ship_pool = 14;
    in.rec = 2;
    in.flag = 1;
    in.obj.extent = 256;  // a = 256 >> 3 = 32
    in.obj.src_y = 6;
    in.ship_slot = 2;
    int glint = 0;
    CellPlan p = plan_cell(in, glint);
    REQUIRE(p.picture);
    CHECK(p.ship);
    CHECK(!p.other_pool);
    CHECK(!p.cloak);
    CHECK(p.slot == 0x2a);  // +0x50 + 0x28 [BYTES seg13:0x5ce2-0x5ce9]
    CHECK(p.sx == 6);       // the gap while DGROUP:0x131c = 0 [BYTES seg13:0x5c5f-0x5c71]
    CHECK(p.sy == 6);
    CHECK(p.sw == 32);
    CHECK(p.dx == 7);  // (43 - 32) / 2 + 2
    CHECK(p.dy == 22);
    CHECK(p.dw == 32);
    // DGROUP:0x131c != 0: column +0x28 of the sheet; a cloaked ship gets the checkerboard
    in.ship_anim = 1;
    in.obj_frame = 3;
    in.cloaked = 1;
    p = plan_cell(in, glint);
    CHECK(p.sx == 3 * 38 + 6);  // [BYTES seg13:0x5c73-0x5c8d]
    CHECK(p.cloak);             // [bp-0x14] = 1 [BYTES seg13:0x5cec-0x5cf5]
    CHECK(CellPlan::kCloakRop == 0x00A000C9u);
    // an unflagged call draws no ship [BYTES seg13:0x5b35-0x5bdd]
    in.flag = 0;
    p = plan_cell(in, glint);
    CHECK(!p.picture);
}

TEST_CASE("hud target: the objects without a glint [BYTES seg13:0x5ad8-0x5b14]") {
    // The third unflagged call of an object that has one.
    const auto glints = [](const CellInputs& in) {
        int count = 2;
        return plan_cell(in, count).glint;
    };
    CellInputs in;
    in.pool = in.ship_pool;
    in.ship_anim = 1;
    CHECK(glints(in));
    in.ship_anim = 0;  // INI ShipAnim 0: no ship's cell
    CHECK_FALSE(glints(in));
    in.pool = 0;  // and every other pool's as before
    CHECK(glints(in));
    in.obj.state = 1;  // a dead object
    CHECK_FALSE(glints(in));
    in.obj.state = 0;
    in.pool = 2;  // a defender
    CHECK_FALSE(glints(in));
    in.pool = 9;
    CHECK(glints(in));
}

TEST_CASE("hud target: a scale shifts by its low five bits [BYTES seg13:0x5ab0-0x5ad3 seg13:0x60ba-0x60e1]") {
    // INI VScale and SScale come without a bound; the processor takes cl & 0x1f.
    CellInputs in;
    in.x = 3;
    in.y = 50;
    in.flag = 1;
    in.obj.extent = 256;
    in.obj.size = 32;
    in.obj.gap = 6;
    const auto plan = [&in](int pool, int scale) {
        in.pool = pool;
        in.scale = scale;
        int count = 0;
        return plan_cell(in, count);
    };
    const int gate_kind = 1;
    for (const int pool : {0, 7, 8, 9, 14, 12}) {
        CAPTURE(pool);
        in.kind = pool == 12 ? gate_kind : 0;
        const CellPlan half = plan(pool, 1);
        CHECK(half.clear_size == 22);
        for (const int scale : {33, -31, 0x101}) {
            CAPTURE(scale);
            const CellPlan p = plan(pool, scale);
            CHECK(p.clear_x == half.clear_x);
            CHECK(p.clear_y == half.clear_y);
            CHECK(p.clear_size == half.clear_size);
            CHECK(p.dx == half.dx);
            CHECK(p.dy == half.dy);
            CHECK(p.dw == half.dw);
            CHECK(p.dh == half.dh);
        }
        CHECK(plan(pool, 32).clear_size == 45);  // cl & 0x1f = 0
        CHECK(plan(pool, -1).clear_size == 0);   // a shift by 31
    }
}

namespace {

// A World with an icon that moves, a ship, a defender, a gun hazard and the logo's pool, each with words of
// its own.
struct CellWorld {
    is::world::World w;
    CellView view;
    CellWorld() {
        using namespace is::world;
        w.pools.resize(kPoolIcons, 8);
        w.pools.resize(kPoolFragments, 6);
        w.pools.resize(kPoolDefenders, 8);
        w.pools.resize(kPool7, 1);
        w.pools.resize(kPoolGatePosts, 4);
        w.pools.resize(kPool9, 1);
        w.pools.resize(kPoolShips, 3);
        w.detail = 2;
        view.shake = 5;
        view.shake_x = -9;
        view.shake_y = 12;
        view.ship_anim = 1;
    }
    is::world::ObjectRecord& moving(int pool, int rec) {
        is::world::ObjectRecord& o = w.pools.rec(pool, rec);
        o.vx = 40;
        o.vy = -7;
        o.state = 0;
        o.extent = 256;
        o.size = 32;
        o.gap = 6;
        o.src_y = 44;
        o.frame = 3;
        o.race_status = 2;
        return o;
    }
};

}  // namespace

TEST_CASE("hud target: the inputs of an object's cell from the World and the view [BYTES seg13:0x5a6a-0x5c90]") {
    using namespace is::world;
    CellWorld c;
    c.moving(kPoolIcons, 3);
    IconRecord& icon = c.w.icons[3];
    icon.effect_countdown = 11;
    icon.flame_frame = 4;
    icon.shattered = 1;
    icon.fragment = {5, 2, 0xff, 200};  // 0xff: none; 200: -56, `cbw`
    c.w.pools.rec(kPoolFragments, 0).size = 14;
    c.w.pools.rec(kPoolFragments, 0).gap = 2;
    c.w.pools.rec(kPoolFragments, 2).state = 1;
    c.w.pools.rec(kPoolFragments, 5).state = 0;
    c.w.fragment_icon[2] = 7;
    c.w.fragment_icon[5] = 3;
    const auto in = cell_inputs(c.w, c.view, kPoolIcons, 3);
    REQUIRE(in);
    CHECK(in->pool == 0);
    CHECK(in->rec == 3);
    CHECK(in->kind == 0);
    CHECK(in->ship_pool == 14);
    CHECK(in->detail == 2);
    CHECK(in->obj.extent == 256);
    CHECK(in->obj.size == 32);
    CHECK(in->obj.gap == 6);
    CHECK(in->obj.src_y == 44);
    CHECK(in->obj.race_status == 2);
    // The object's velocity and the view's shake, which both move the glint.
    CHECK(in->motion.vx == 40);
    CHECK(in->motion.vy == -7);
    CHECK(in->motion.shake == 5);
    CHECK(in->motion.shake_x == -9);
    CHECK(in->motion.shake_y == 12);
    CHECK(in->icon.effect_countdown == 11);
    CHECK(in->icon.flame_frame == 4);
    CHECK(in->icon.shattered == 1);
    CHECK(in->frag_size == 14);
    CHECK(in->frag_gap == 2);
    const int index[4] = {5, 2, -1, -56}, state[4] = {0, 1, 1, 1}, parent[4] = {3, 7, -1, -1};
    for (int i = 0; i < 4; ++i) {
        CAPTURE(i);
        CHECK(in->frags[i].index == index[i]);
        CHECK(in->frags[i].state == state[i]);
        CHECK(in->frags[i].parent == parent[i]);
    }

    c.moving(kPoolShips, 2);
    c.w.ship(2).sprite_slot = 6;
    c.w.ship(2).cloaked = 1;
    c.view.ship_anim = 0;
    const auto ship = cell_inputs(c.w, c.view, kPoolShips, 2);
    REQUIRE(ship);
    CHECK(ship->ship_slot == 6);
    CHECK(ship->cloaked == 1);
    CHECK(ship->obj_frame == 3);
    CHECK(ship->ship_anim == 0);
    CHECK(ship->motion.vx == 40);

    c.moving(kPoolDefenders, 7);
    defender_table(c.w).at(7).state = 15;
    effect_state(c.w).colour_offset = 4;
    const auto defender = cell_inputs(c.w, c.view, kPoolDefenders, 7);
    REQUIRE(defender);
    CHECK(defender->def_state == 15);
    CHECK(defender->colour_offset == 4);
    CHECK(defender->obj_frame == 3);

    c.moving(kPoolGatePosts, 2);
    hazard_entry(c.w, 2).image_slot() = 0x18;
    const auto hazard = cell_inputs(c.w, c.view, kPoolGatePosts, 2);
    REQUIRE(hazard);
    CHECK(hazard->hazard_slot == 0x18);

    c.w.pools.rec(kPool7, 0).src_x = 90;
    const auto ambulance = cell_inputs(c.w, c.view, kPool7, 0);
    REQUIRE(ambulance);
    CHECK(ambulance->pool7_src_x == 90);

    // A record that the pools do not hold has no cell.
    CHECK_FALSE(cell_inputs(c.w, c.view, kPoolIcons, 8));
    CHECK_FALSE(cell_inputs(c.w, c.view, kPoolIcons, -1));
    CHECK_FALSE(cell_inputs(c.w, c.view, -1, 0));
    CHECK_FALSE(cell_inputs(c.w, c.view, kPoolCount, 0));
}

TEST_CASE(
    "hud target: an icon's cell is cut from the strip at the World's Size, slot 13 [BYTES seg13:0x5d5b-0x5d77 "
    "seg13:0x60c8-0x60e1]") {
    using namespace is::world;
    CellWorld c;
    const int icons = c.w.pools.records(kPoolIcons);
    REQUIRE(icons == 8);
    for (const int size : {0, 1, 2}) {
        CAPTURE(size);
        // Slot 13 as the briefing entry rescales it, and a slot's number as the width of its image elsewhere.
        set_slot_images(c.w, [&](int slot) {
            const int w = slot == kIconStripSlot ? ((38 * icons + 6) << size) >> 1 : slot;
            const int h = slot == kIconStripSlot ? (44 << size) >> 1 : 1;
            return std::make_shared<is::gfx::Surface>(is::gfx::Surface::index8(w, h));
        });
        ObjectRecord& last = c.w.pools.rec(kPoolIcons, icons - 1);
        last.size = static_cast<std::int16_t>((32 << size) >> 1);
        last.gap = last.src_y = static_cast<std::int16_t>((6 << size) >> 1);
        std::map<Img, std::shared_ptr<is::gfx::Surface>> lent;
        const auto lend = [&lent](Img source, const std::shared_ptr<is::gfx::Surface>& image) { lent[source] = image; };
        auto in = cell_inputs(c.w, c.view, kPoolIcons, icons - 1);
        REQUIRE(in);
        in->flag = 1;
        int glint = 0;
        const CellPlan p = plan_cell(*in, glint);
        REQUIRE(p.picture);
        REQUIRE(p.slot == kIconStripSlot);
        lend_cell_images(c.w, *in, lend);
        REQUIRE(lent[Img::kIconStrip]);
        // The last icon's picture ends one gap before the strip's end, so the source is the whole picture.
        CHECK(p.sx + p.sw + last.gap == lent[Img::kIconStrip]->width());
        CHECK(p.sy + p.sh + last.gap == lent[Img::kIconStrip]->height());
        CHECK(lent[Img::kIconOwn]->width() == kIconOwnSlot + icons - 1);
    }
}

TEST_CASE("hud target: the images lent for the cells of the other pools, by their slots") {
    using namespace is::world;
    CellWorld c;
    set_slot_images(c.w, [](int slot) { return std::make_shared<is::gfx::Surface>(is::gfx::Surface::index8(slot + 1, 1)); });
    const auto lent = [&c](int pool, int rec) {
        std::map<Img, int> slots;
        const auto in = cell_inputs(c.w, c.view, pool, rec);
        REQUIRE(in);
        lend_cell_images(c.w, *in, [&slots](Img source, const std::shared_ptr<is::gfx::Surface>& image) {
            REQUIRE(image);
            slots[source] = image->width() - 1;
        });
        return slots;
    };
    using Slots = std::map<Img, int>;
    c.w.ship(2).sprite_slot = 6;
    hazard_entry(c.w, 2).image_slot() = 0x18;
    CHECK(lent(kPoolShips, 2) == Slots{{Img::kShipSprite, 0x2e}});
    CHECK(lent(kPoolGatePosts, 2) == Slots{{Img::kHazardSheet, 0x18}});
    CHECK(lent(kPoolDefenders, 7) == Slots{{Img::kDefSheet, 0}});
    CHECK(lent(kPool7, 0) == Slots{{Img::kLogoStrip, 5}});
    CHECK(lent(kPool9, 0) == Slots{{Img::kVirusCells, 0x16}});
    // Every image that is lent is taken back after the picture.
    for (const Img source : {Img::kIconStrip, Img::kIconOwn, Img::kShipSprite, Img::kHazardSheet, Img::kDefSheet,
                             Img::kLogoStrip, Img::kVirusCells})
        CHECK(std::find(kLentImages.begin(), kLentImages.end(), source) != kLentImages.end());
}

TEST_CASE("hud target: a row of the icon column, its cell and its mark [BYTES seg7:0x6525-0x652c seg7:0x6454-0x645f]") {
    CellWorld c;
    c.moving(is::world::kPoolIcons, 2);
    const auto row = icon_row(c.w, c.view, 2, 0, 33);
    REQUIRE(row);
    CHECK(row->in.x == 0);
    CHECK(row->in.y == 96);  // 46 * 2 + 4
    CHECK(row->in.rec == 2);
    CHECK(row->in.flag == 0);
    CHECK(row->in.scale == 33);
    CHECK(row->in.motion.vx == 40);
    CHECK(row->in.motion.shake == 5);
    // The glint goes by the mark and not by the cell's place.
    CHECK(row->glint.ox == 2);
    CHECK(row->glint.oy == 94);
    CHECK(row->glint.scale == 33);
    CHECK_FALSE(icon_row(c.w, c.view, -1, 0, 0));
    CHECK_FALSE(icon_row(c.w, c.view, 8, 0, 0));
    c.w.pools.resize(is::world::kPoolIcons, 2);
    CHECK_FALSE(icon_row(c.w, c.view, 2, 0, 0));
}
