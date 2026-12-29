// The defender and the virus outside the play area (src/hud/defender_draw.h: seg13:0x5c22 cases 2
// and 9, seg3:0xf4's texts) and the menu refresh (src/hud/defender_menu.h). The play area's draw
// is tests/test_world_defender_mover.cpp's.
#include <array>
#include <cstdint>
#include <vector>

#include "doctest.h"
#include "hud/defender_draw.h"
#include "hud/defender_menu.h"
#include "world/records.h"
#include "world/sprite.h"

using namespace is;
using namespace is::world;

// ---- seg2:0x170e, the menu refresh (src/hud/defender_menu.h) [BYTES seg2:0x170e-0x1908]

TEST_CASE("defender menu: seg2:0x18b8's flag") {
    using hud::kMenuEnabled;
    using hud::kMenuGrayed;
    CHECK(hud::menu_flag(1, 1, 1) == kMenuEnabled);
    CHECK(hud::menu_flag(3, 1, 1) == kMenuEnabled);
    CHECK(hud::menu_flag(-1, 1, 1) == kMenuEnabled);  // any non-zero word
    CHECK(hud::menu_flag(0, 1, 1) == kMenuGrayed);
    CHECK(hud::menu_flag(1, 0, 1) == kMenuGrayed);  // DGROUP:0x95bc = 0
    for (int s : {0, 4, 5}) CHECK(hud::menu_flag(1, 1, s) == kMenuGrayed);
    for (int s : {1, 2, 3, 6, 7, 8, 9}) CHECK(hud::menu_flag(1, 1, s) == kMenuEnabled);
}

TEST_CASE("defender menu: the count stops at the first entry owned by (14, player)") {
    std::vector<hud::DefenderOwner> e(8);
    int reads = 0;
    const auto owner = [&](int k) {
        ++reads;
        return e[static_cast<std::size_t>(k)];
    };
    CHECK(hud::player_defender_count(8, 0, owner) == 0);
    e[2] = hud::DefenderOwner{14, 1};  // another ship's
    e[3] = hud::DefenderOwner{0, 0};   // an icon's
    CHECK(hud::player_defender_count(8, 0, owner) == 0);
    e[4] = hud::DefenderOwner{14, 0};
    e[6] = hud::DefenderOwner{14, 0};
    reads = 0;
    CHECK(hud::player_defender_count(8, 0, owner) == 1);
    CHECK(reads == 5);  // k = 0 ... 4
    CHECK(hud::player_defender_count(4, 0, owner) == 0);  // k < DGROUP:0x940a only
    CHECK(hud::player_defender_count(8, 1, owner) == 1);  // entry 2 is ship 1's
    // The literal 14: a ship pool of 20 (the seg18 layout) is not matched.
    e.assign(8, hud::DefenderOwner{20, 0});
    CHECK(hud::player_defender_count(8, 0, owner) == 0);
}

TEST_CASE("defender menu: seg2:0x170e's calls in Action mode and in Command mode") {
    using hud::kMenuAllItems;
    using hud::kMenuEnabled;
    using hud::kMenuGrayed;
    using hud::MenuStep;
    hud::MenuRefreshWords w;
    w.play_mode = is::world::PlayMode::kAction;
    w.all_ships = 2;
    w.defenders = 1;
    w.icons_left = 3;
    w.player_game = 1;
    w.screen_state = 1;
    std::vector<MenuStep> p = hud::menu_refresh_plan(w);
    const std::vector<MenuStep> action = {
        {1, kMenuAllItems, kMenuEnabled}, {3, 1, kMenuEnabled}, {3, 2, kMenuEnabled}, {2, kMenuAllItems, kMenuEnabled}, {3, 3, kMenuEnabled}, {0, 0, kMenuEnabled}, {0, 3, kMenuEnabled}};
    CHECK(p == action);
    CHECK(hud::defenders_menu_flag(w) == kMenuEnabled);
    // No defender owned: the Defenders submenu greyed.
    w.defenders = 0;
    p = hud::menu_refresh_plan(w);
    CHECK(p[3] == MenuStep{2, kMenuAllItems, kMenuGrayed});
    CHECK(hud::defenders_menu_flag(w) == kMenuGrayed);
    // Command mode (PlayMode 1, menu 102): every position one later.
    w.play_mode = is::world::PlayMode::kCommand;
    w.defenders = 1;
    p = hud::menu_refresh_plan(w);
    CHECK(p[0] == MenuStep{2, kMenuAllItems, kMenuEnabled});
    CHECK(p[3] == MenuStep{3, kMenuAllItems, kMenuEnabled});
    CHECK(p[4] == MenuStep{4, 3, kMenuEnabled});
    CHECK(p[5] == MenuStep{0, 0, kMenuEnabled});
}

TEST_CASE("defender menu: a virused player or the demo greys everything, submenu m included") {
    using hud::kMenuAllItems;
    using hud::kMenuGrayed;
    using hud::MenuStep;
    hud::MenuRefreshWords w;
    w.play_mode = is::world::PlayMode::kVirusedAction;  // virused in Action mode
    w.defenders = 1;
    w.all_ships = 1;
    w.icons_left = 1;
    w.player_game = 0;
    const std::vector<MenuStep> p = hud::menu_refresh_plan(w);
    REQUIRE(p.size() == 8);
    for (const MenuStep& s : p) CHECK(s.flags == kMenuGrayed);
    CHECK(p[7] == MenuStep{1, kMenuAllItems, kMenuGrayed});  // m = 1 while PlayMode != 0
    // Menu off (INI Menu=0): nothing.
    w.menu_on = 0;
    CHECK(hud::menu_refresh_plan(w).empty());
}

// ---- seg13:0x5c22 cases 2 and 9, seg3:0xf4's pool-2 and pool-9 texts

TEST_CASE("defender picture: seg13:0x5c22 case 2 at Size 1, MERGECOPY from slot 0") {
    hud::CellInputs in;
    in.pool = 2;
    in.rec = 4;
    in.x = 2;
    in.y = 2;
    in.scale = 0;
    in.obj.extent = 104;  // seg10:0xb94's pool-2 extent
    in.obj.size = 14;
    in.obj.gap = 2;
    in.obj.src_y = 18;  // the damaged row the mover wrote
    in.obj_frame = 6;     // heading 6
    const hud::PoolPicture p = hud::plan_pool_picture(in, 15, 2);
    REQUIRE(p.picture);
    CHECK(p.slot == 0);
    CHECK(p.rop == kMergeCopy);
    CHECK(p.brush == 17);  // DGROUP:0x576c[15 + 2]
    // a = 104 >> 3 = 13, off = (43 - 13) / 2 = 15.
    CHECK(p.dx == 17);
    CHECK(p.dy == 17);
    CHECK(p.dw == 13);
    CHECK(p.dh == 13);
    CHECK(p.sx == 6 * 16 + 2);
    CHECK(p.sy == 18);
    CHECK(p.sw == 14);
    CHECK(p.sh == 14);
    // The IS_ICON-style half scale (scale 1): (off + x) >> 1, a >> 1.
    in.scale = 1;
    const hud::PoolPicture q = hud::plan_pool_picture(in, 0, 0);
    CHECK(q.dx == 8);
    CHECK(q.dw == 6);
    CHECK(q.brush == 0);
    // An index past the table selects no brush.
    CHECK(hud::plan_pool_picture(in, 20, 0).brush == -1);
}

TEST_CASE("virus picture: seg13:0x5c22 case 9 at Size 1, SRCCOPY from slot 0x16") {
    hud::CellInputs in;
    in.pool = 9;
    in.x = 2;
    in.y = 2;
    in.obj.extent = 296;  // seg10:0x1207
    in.obj.size = 38;
    in.obj.gap = 4;
    in.obj.src_y = 4;
    in.obj_frame = 8;  // the frame +0x28, angle / 100
    const hud::PoolPicture p = hud::plan_pool_picture(in, 0, 0);
    REQUIRE(p.picture);
    CHECK(p.slot == 0x16);
    CHECK(p.rop == kSrcCopy);
    CHECK(p.brush == -1);
    // a = 296 >> 3 = 37, off = (43 - 37) / 2 = 3.
    CHECK(p.dx == 5);
    CHECK(p.dy == 5);
    CHECK(p.dw == 37);
    CHECK(p.sx == 8 * 42 + 4);
    CHECK(p.sy == 4);
    CHECK(p.sw == 38);
    // Another pool: no picture here.
    in.pool = 3;
    CHECK_FALSE(hud::plan_pool_picture(in, 0, 0).picture);
}

TEST_CASE("defender and virus target texts: seg3:0xf4") {
    // An icon's defender: "Defender" and "Icon 2" (string 152 less its "^N").
    hud::TargetLines t = hud::defender_target_lines("Defender^N", "", 0, 2, "Icon ^N", "SKY TALON");
    CHECK(t.target_name == "Defender");
    CHECK(t.target_affiliation == "Icon 2");
    CHECK(t.target_title.empty());
    // A ship's defender: the owner ship's design name [ORACLE ships-0006] "Defender / SKY TALON".
    t = hud::defender_target_lines("Defender^N", "", 14, 0, "Icon ^N", "SKY TALON");
    CHECK(t.target_name == "Defender");
    CHECK(t.target_affiliation == "SKY TALON");
    // A virus [ORACLE hazards-0001]: "Virus".
    t = hud::virus_target_lines("Virus^N");
    CHECK(t.target_name == "Virus");
    CHECK(t.target_affiliation.empty());
    CHECK(t.target_title.empty());
}

#ifdef _WIN32
#include <windows.h>

#include <cstdlib>
#include <filesystem>

#include "assets/asset_store.h"
#include "gfx/def_sheet.h"
#include "gfx/surface_win32.h"
#include "png_decode.h"

// seg13:0x5c22 case 2 against the oracle: ships-0006 run f3 shot g-c0040 shows the player's
// defender in the target display as "Defender / SKY TALON" in brush 18 (state 15 + DGROUP:0xb6a 3,
// RGB(255, 96, 0)). The picture is the heading-9 cell's 14 x 14 window (gutter 2, cell 14)
// stretched to 13 x 13 at (x + 15, y + 15) of the mark's origin (149, 705) with COLORONCOLOR, as
// GDI under Wine shrinks it (source column 6 and row 7 dropped) [ORACLE ships-0006].
TEST_CASE("defender picture golden: the target display's 13 x 13 defender, GDI's stretch against the oracle") {
    namespace fs = std::filesystem;
    const char* v = std::getenv("IS_ORIGINAL_DIR");
    if (!v || !*v || !fs::is_directory(v)) {
        MESSAGE("skipped: IS_ORIGINAL_DIR not available");
        return;
    }
    fs::path base = v;
    if (!base.has_filename()) base = base.parent_path();
    const fs::path shot = base.parent_path().parent_path() / "oracle" / "ships-0006" / "f3" / "g-c0040.png";
    if (!fs::exists(shot)) {
        MESSAGE("skipped: work/oracle/ships-0006 not available");
        return;
    }
    is::assets::AssetStore store(v);
    const is::gfx::DefSheetPixels p = is::gfx::def_sheet_pixels(store.bitmap("DEF", is::assets::kGraphicsDll));
    REQUIRE(p.w == 259);
    is::gfx::Surface sheet = is::gfx::Surface::index8(p.w, p.h);
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) sheet.pixels()[static_cast<std::size_t>(y) * sheet.stride() + x] = p.at(x, y);
    is::gfx::Surface out = is::gfx::Surface::index8(13, 13);
    PatBlt(is::gfx::surface_dc(out), 0, 0, 13, 13, WHITENESS);
    SetStretchBltMode(is::gfx::surface_dc(out), COLORONCOLOR);  // [BYTES seg13:0x5c93-0x5c98]
    hud::CellInputs in;
    in.pool = 2;
    in.x = 149;
    in.y = 705;
    in.obj.extent = 104;
    in.obj.size = 14;
    in.obj.gap = 2;
    in.obj.src_y = 2;
    in.obj_frame = 9;
    const hud::PoolPicture q = hud::plan_pool_picture(in, 15, 3);
    REQUIRE(q.dx == 164);
    REQUIRE(q.dy == 720);
    CHECK(q.brush == 18);
    StretchBlt(is::gfx::surface_dc(out), 0, 0, q.dw, q.dh, is::gfx::surface_dc(sheet), q.sx, q.sy, q.sw, q.sh, SRCCOPY);
    out.flush();
    const pngtest::Image im = pngtest::read(shot.string());
    int match = 0;
    for (int y = 0; y < 13; ++y)
        for (int x = 0; x < 13; ++x) {
            const bool lit = im.at(q.dx + x, q.dy + y) == 0xff6000u;  // brush 18, COLORREF 0x0060ff
            const bool on = out.at(x, y) == is::gfx::kDefWhite;
            match += lit == on ? 1 : 0;
        }
    CHECK(match == 169);
}
#endif
