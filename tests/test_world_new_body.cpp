// A ship's new body, seg16:0x5f78 (src/world/new_body.h), as the repair of system 3 reaches it in
// seg16:0x3784 (src/world/purchases.h): the numbers are worked from the listing, the ship records are made up,
// and the last case takes the original's MASTER files from IS_ORIGINAL_DIR.
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "doctest.h"
#include "gfx/ship_flame.h"
#include "hud/weapons.h"
#include "roster_fakes.h"
#include "world/design_words.h"
#include "world/missile.h"
#include "world/new_body.h"
#include "world/player_sheet.h"
#include "world/purchases.h"
#include "world/roster_build.h"
#include "world/ship_entry.h"
#include "world/shots.h"
#include "world/world.h"

using namespace is::world;
namespace fmt = is::fmt;

namespace {

constexpr int kSlot0 = kShipImageSlotBase;

// Four ships: the one the player has, the one it takes, whose body has Pull-off Wings, one with a shield
// instead and one with neither.
is::assets::Ships four_ships() {
    is::assets::Ships s;
    s.bodies.records.resize(4);
    fmt::BodyRecord& wings = s.bodies.records[1];
    wings.name = "WINGS";
    wings.byte_19 = 12;  // the flame's anchor
    wings.byte_1a = 10;
    wings.strength_base = 20;
    wings.byte_1c = 6;
    wings.byte_1d = 16;
    wings.byte_1e = 4;  // the barrels
    wings.byte_1f = 6;
    wings.flags = fmt::kBodyPullOffWings;
    wings.bitmap_id = 4001;
    fmt::BodyRecord& plain = s.bodies.records[2];
    plain = wings;
    plain.name = "PLAIN";
    plain.flags = fmt::kBodyShield;
    plain.bitmap_id = 4002;
    s.bodies.records[3] = plain;
    s.bodies.records[3].name = "BARE";
    s.bodies.records[3].flags = 0;
    s.bodies.records[3].bitmap_id = 4003;
    s.ships.records.resize(4);
    s.ships.records[0].name = "OLD";
    fmt::ShipRecord& eagle = s.ships.records[1];
    eagle.name = "EAGLE";
    eagle.fuel_tank = 25;
    eagle.thruster = 8;
    eagle.armor = 40;
    eagle.team = 3;
    eagle.byte_07 = 7;
    eagle.byte_08 = 9;
    eagle.hit_sound = 0x20;
    eagle.body = 1;
    s.ships.records[2] = eagle;
    s.ships.records[2].name = "SHIELD";
    s.ships.records[2].body = 2;
    s.ships.records[2].hit_sound = 0;
    s.ships.records[3] = eagle;
    s.ships.records[3].name = "BARE";
    s.ships.records[3].body = 3;
    return s;
}

// A ship on fire at the ambulance, its left wing gone, on the program's drawing side with a renderer
// that makes a sheet of 33-pixel cells in two rows.
struct Rig {
    World w;
    Shop s;
    WeaponWords W;
    WorldPurchaseHost h{w};
    RecordingBlitter out;
    ImageSlotTable images{};
    std::string main_ship = "EAGLE";
    std::vector<SheetRequest> renders;
    std::vector<int> preloads, changed;
    std::vector<std::string> todos;
    int loads = 0;

    Rig() {
        const is::hud::WeaponTable t(0);
        for (int k = 0; k < kWeaponTableBlocks; ++k) W.block(k) = t.block(k);
        w.size = 1;
        w.wave = 3;
        w.player = 0;
        w.player_game = 1;
        w.last_ship = 1;
        w.roles.ships = kPoolShips;
        w.pools.resize(kPoolShips, kShipCount);
        w.roster.resize(3);
        for (int i = 0; i < 2; ++i) {
            ShipRecord& S = w.ship(i);
            S.design_index = static_cast<std::int16_t>(i);
            S.roster_index = static_cast<std::int16_t>(i + 1);
            S.sprite_slot = static_cast<std::int16_t>(i);
            S.wing1 = 1;
            S.guns = 2;
            S.slots = 1;
            S.fuel = -6;
            w.design_names[static_cast<std::size_t>(i)] = "OLD";
            w.design_ratings[static_cast<std::size_t>(i)].team = 5;
            w.design_ratings[static_cast<std::size_t>(i)].special = 3;
        }
        w.roster[1].fuel40 = 20;
        w.roster[2].fuel40 = 200;  // an unsigned byte to the original's `mul`
        set_wave_blitter(w, &out);
        images[kSlot0] = 0x700;
        images[kSlot0 + 1] = 0x701;
        SpriteLinks& l = sprite_links(w);
        l.images = [this] { return &images; };
        l.render = [this](const SheetRequest& q, SheetPixels& px) {
            renders.push_back(q);
            const SheetGeometry g = sheet_geometry(66, 33, q.gap_word, q.mode, q.scale);
            px.w = g.w;
            px.h = g.h;
            px.index.assign(static_cast<std::size_t>(g.w) * static_cast<std::size_t>(g.h), 9);
            px.source_height = 33;
            return true;
        };
        h.on_load_ships = [this] {
            ++loads;
            return std::make_unique<is::assets::Ships>(four_ships());
        };
        h.on_ini_main_ship = [this] { return main_ship; };
        h.on_design_name = [this](int n) { return w.design_names[static_cast<std::size_t>(n)]; };
        h.on_now = [] { return std::uint32_t{123456}; };
        h.on_preload_sound = [this](int id) { preloads.push_back(id); };
        h.on_body_changed = [this](int ship) { changed.push_back(ship); };
        h.on_game_state = [] { return 6; };
        h.todo_log = [this](const std::string& what, const char*) { todos.push_back(what); };
    }
    void buy_body(int ship) {
        s.new_body = 1;
        PurchaseCtx c{w, s, W, h, true, 0, 0};
        apply_purchases(c, ship, 0);
    }
};

}  // namespace

TEST_CASE("new body: the player takes INI MainShip's ship, its roster record's fuel and two wings") {
    Rig r;
    r.buy_body(0);
    ShipRecord& S = r.w.ship(0);
    const ObjectRecord& o = r.w.ship_object(0);
    CHECK(r.w.roster[1].shp == 1);  // word +0x00 [BYTES seg16:0x5fb0]
    CHECK(r.w.design_names[0] == "EAGLE");
    CHECK(r.w.design_ratings[0].tank == 1000);  // 40 x 25
    CHECK(S.fuel == 800);                       // 40 x roster byte +0x1c, not the tank [BYTES seg16:0x5fdc-0x5fe6]
    CHECK(S.wing0 == 1);
    CHECK(S.wing1 == 1);
    CHECK(S.alive == 1);
    for (int k = 0; k < 4; ++k) CHECK(S.roster_word(k) == 100);
    CHECK(r.w.design_ratings[0].team == 5);  // the ship's own team, not the body's 3
    CHECK(S.guns == 2);                      // the player keeps them after wave 1 [BYTES seg14:0x21fa-0x2214]
    CHECK(S.lockout.get() == 123456u);
    CHECK(o.hit_sound == 0x20);
    CHECK(o.mass == r.w.design_ratings[0].mass);
    CHECK(o.mass > 0);
    CHECK(r.preloads == std::vector<int>{0x20});
    CHECK(r.changed == std::vector<int>{0});
    CHECK(r.loads == 1);
    CHECK(r.s.new_body == 0);  // seg16:0x3784's end
}

TEST_CASE("new body: the sheet, the sizes and the muzzle tables are the new body's") {
    Rig r;
    r.w.ship_object(0).size = 21;
    r.buy_body(0);
    const ShipRecord& S = r.w.ship(0);
    const ObjectRecord& o = r.w.ship_object(0);
    // seg10:0x552: the old picture goes first [BYTES seg16:0x5f90].
    REQUIRE_FALSE(r.out.deleted.empty());
    CHECK(r.out.deleted[0] == 0x700);
    REQUIRE(r.renders.size() == 1);
    CHECK(r.renders[0].graphic_id == 4001);
    CHECK(r.renders[0].colour_a == 7);
    CHECK(r.renders[0].colour_b == 9);
    CHECK(r.renders[0].slot == kSlot0);
    CHECK(r.images[kSlot0] != kDcNone);
    CHECK(o.src_dc == static_cast<std::int16_t>(r.images[kSlot0]));  // [BYTES seg16:0x612c-0x613f]
    CHECK(r.w.roster[1].size == 33);
    CHECK(r.w.roster[1].gap == 5);
    CHECK(o.size == 33);     // (33 << 1) sar 1 [BYTES seg16:0x6037-0x604d]
    CHECK(o.gap == 5);       // [BYTES seg16:0x6060-0x606b]
    CHECK(o.extent == 264);  // 33 << 3 [BYTES seg16:0x60c2-0x60c8]
    CHECK(S.anim_last == 1);  // (81 - 5) / (33 + 5) - 1 [BYTES seg16:0x60b0-0x60d6]
    const DesignWordSet& d = design_words(r.w, 0);
    CHECK(d.cell_side == 33);
    CHECK(d.front_muzzle_radius == 16);  // 33 / 2 [BYTES seg16:0x60da-0x60eb]
    CHECK(d.rear_muzzle_radius == 16);
    CHECK(d.flame_radius == 0);  // 4 - (-12) - 16 [BYTES seg16:0x60ef-0x60ff]
    // The ship files are loaded here, unlike at a wing repair, so seg14:0x11a8 writes the barrels.
    CHECK(d.barrel0_x == 4 - 16 - 1);
    CHECK(d.barrel0_y == 6 - 16);
    ShotState expected;
    fill_muzzles(expected, 0, design_words_from_world(r.w, 0));
    for (int k = 0; k < 64; ++k) {
        CHECK(shot_state(r.w).mx(0, k) == expected.mx(0, k));
        CHECK(shot_state(r.w).my(0, k) == expected.my(0, k));
    }
}

TEST_CASE("new body: the flame strip is made from the new sheet [BYTES seg16:0x6106]") {
    Rig r;
    r.h.on_flame_headings = [](int, is::gfx::FlameHeadings& f) {
        f.f = 9;
        f.width = 16 * 9;
        f.height = 2 * 9;
        f.px.assign(static_cast<std::size_t>(f.width) * static_cast<std::size_t>(f.height), 3);
        return true;
    };
    REQUIRE_FALSE(flame_strip(r.w).ok());
    r.buy_body(0);
    CHECK(flame_strip(r.w).ok());
    CHECK(flame_strip(r.w).f == 9);
}

TEST_CASE("new body: at Size 0 an odd side takes one more pixel and the gap 4") {
    Rig r;
    r.w.size = 0;
    r.buy_body(0);
    const ObjectRecord& o = r.w.ship_object(0);
    CHECK(o.size == 17);     // (34 << 0) sar 1 [BYTES seg16:0x601e-0x604d]
    CHECK(o.gap == 2);       // 4 sar 1
    CHECK(o.extent == 272);  // 34 << 3
    CHECK(design_words(r.w, 0).cell_side == 33);            // the side itself [BYTES seg16:0x6012]
    CHECK(design_words(r.w, 0).front_muzzle_radius == 17);  // 34 / 2
}

TEST_CASE("new body: a body without Pull-off Wings has both wing bytes on as well") {
    Rig r;
    r.main_ship = "SHIELD";
    r.w.design_ratings[0].pull_off_wings = 6;
    r.buy_body(0);
    CHECK(r.w.roster[1].shp == 2);
    CHECK(r.w.ship(0).wing0 == 1);  // seg14:0x1b84 cleared them [BYTES seg14:0x1dfb-0x1dff seg16:0x5fec-0x5ff0]
    CHECK(r.w.ship(0).wing1 == 1);
    CHECK(r.w.ship(0).has_shield == 1);
    CHECK(r.w.design_ratings[0].special == 5);
    CHECK(r.w.ship(0).has_pull_off_wings == 1);  // the design record keeps the earlier body's byte +0xa3
    CHECK(r.preloads == std::vector<int>{5});    // the shield's sound; no hit sound of its own
}

TEST_CASE("new body: a body without a fourth system has its sheet made as well") {
    // The wing repair skips such a design while the slot holds a sheet [BYTES seg16:0x3493-0x34a7]; a new
    // body frees the slot first.
    Rig r;
    r.main_ship = "BARE";
    r.buy_body(0);
    CHECK(r.w.design_ratings[0].special == -1);
    REQUIRE(r.renders.size() == 1);
    CHECK(r.renders[0].graphic_id == 4003);
    CHECK(r.w.ship_object(0).src_dc == static_cast<std::int16_t>(r.images[kSlot0]));
}

TEST_CASE("new body: a dead computer ship comes back in its own body") {
    Rig r;
    r.w.design_names[1] = "EAGLE";
    r.s.alive = 0;  // DGROUP:0x9e5b, the served ship at the pickup
    PurchaseCtx c{r.w, r.s, r.W, r.h, true, 0, 0};
    apply_purchases(c, 1, 0);  // seg16:0x3b18 sets the flag [BYTES seg16:0x3b7f-0x3b8c]
    const ShipRecord& S = r.w.ship(1);
    CHECK(r.w.roster[2].shp == 1);
    CHECK(r.w.roster[1].shp == 0);  // the player's is as it was
    CHECK(S.fuel == 8000);
    CHECK(S.wing0 == 1);
    CHECK(S.wing1 == 1);
    CHECK(S.guns == 1);  // another ship's guns start again [BYTES seg14:0x2209-0x220e]
    CHECK(S.barrels == 1);
    CHECK(S.engine_health == 100);
    REQUIRE(r.renders.size() == 1);
    CHECK(r.renders[0].slot == kSlot0 + 1);
    CHECK(r.changed == std::vector<int>{1});
}

TEST_CASE("new body: a MainShip that no record names reads a zero record [DESIGN ADR 0016]") {
    Rig r;
    r.main_ship = "NOBODY";
    CHECK(r.h.body_index("EAGLE") == 0);  // no files, no search
    r.buy_body(0);
    CHECK(r.w.roster[1].shp == 4);  // DGROUP:0x95aa itself [BYTES seg16:0x35a2-0x35c6]
    CHECK(r.w.design_names[0].empty());
    CHECK(r.w.design_ratings[0].tank == 0);
    CHECK(r.w.ship(0).fuel == 800);
    CHECK(r.w.ship(0).wing0 == 1);
}

TEST_CASE("new body: a ship without a roster record keeps the one it has [DESIGN ADR 0016]") {
    Rig r;
    r.w.ship(0).roster_index = -1;
    r.w.ship_object(0).size = 21;
    r.buy_body(0);
    CHECK(r.w.design_names[0] == "OLD");
    CHECK(r.images[kSlot0] == 0x700);
    CHECK(r.w.ship_object(0).size == 21);
    CHECK(r.w.ship(0).fuel == -6);
    CHECK(r.w.ship(0).engine_health == 100);  // the repair goes on
}

TEST_CASE("new body: without the ship files or the drawing side the run goes on") {
    Rig r;
    r.h.on_load_ships = [] { return std::unique_ptr<is::assets::Ships>(); };
    r.buy_body(0);
    CHECK(r.w.design_names[0] == "OLD");
    CHECK(r.changed.empty());
    CHECK(r.todos.size() == 1);
    Rig q;
    set_wave_blitter(q.w, nullptr);
    q.buy_body(0);
    CHECK(q.w.design_names[0] == "EAGLE");
    CHECK(q.w.ship(0).fuel == 800);
    CHECK(q.w.ship(0).wing0 == 1);
    CHECK(q.images[kSlot0] == 0x700);
    CHECK(q.renders.empty());
}

TEST_CASE("new body: the original's TRANSFORMER, as the Limited edition's ambulance gives it") {
    is::test::FakeHost files;
    if (!is::test::load_master(files)) return;
    Rig r;
    r.main_ship = "TRANSFORMER";
    r.h.on_load_ships = [&files] {
        auto s = std::make_unique<is::assets::Ships>();
        s->ships = files.shp;
        s->bodies = files.bod;
        return s;
    };
    r.w.roster[1].fuel40 = 33;  // a full tank at the last wave end
    r.buy_body(0);
    CHECK(files.shp.records[static_cast<std::size_t>(r.w.roster[1].shp)].name == "TRANSFORMER");
    CHECK(r.w.design_ratings[0].tank == 1320);
    CHECK(r.w.ship(0).fuel == 1320);
    CHECK(r.w.design_ratings[0].special == 3);
    CHECK(design_words(r.w, 0).barrel0_x == -13);  // (-13, -10, 12, -10) for its body at side 33
    CHECK(design_words(r.w, 0).barrel0_y == -10);
    CHECK(design_words(r.w, 0).barrel1_x == 12);
    CHECK(r.renders[0].graphic_id == 60);
}
