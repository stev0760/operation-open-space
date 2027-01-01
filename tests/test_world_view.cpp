// The view (src/world/view.h; docs/re/world.md "View"): the origin of seg8:0x0 at 1024 x 768
// (W = 1024, H = 683, Size 1), the pinned player, the activity rectangles near the world's
// edges and the torus wrap of seg8:0x29ea.
#include <cstddef>
#include <cstdint>

#include "doctest.h"
#include "world/collide.h"
#include "world/view.h"
#include "world/world.h"

using namespace is::world;

namespace {

ViewState view_at(std::int16_t px, std::int16_t py) {
    ViewState v;
    v.play_w = 1024;
    v.play_h = 683;
    v.shift = 3;
    ViewInputs in;
    in.player_x = px;
    in.player_y = py;
    recentre(v, in);
    return v;
}

}  // namespace

TEST_CASE("view: the origin keeps the player at the centre") {
    const ViewState v = view_at(12800, 12800);
    // Ww = 1024 << 3 = 8192, Hw = 683 << 3 = 5464
    CHECK(v.x0 == 12800 - 4096);
    CHECK(v.y0 == 12800 - 2732);
    CHECK(v.x1 == v.x0 + 8192);
    CHECK(v.y1 == v.y0 + 5464);
    CHECK(v.x0l == v.x0);
    CHECK(v.y0l == v.y0);
    const ScreenPoint p = world_to_screen(v, 12800, 12800, 0, 0, 0);
    CHECK(p.x == 512);  // (12800 - 8704) >> 3
    CHECK(p.y == 341);  // 2732 >> 3
    // One activity rectangle, the view grown by 600 units
    CHECK(v.active_count == 1);
    CHECK(v.active[0] == ViewRect{8104, 9468, 17496, 16132});
}

TEST_CASE("view: the pinned player follows the play area at once, before the view does [BYTES seg7:0x11e0-0x11fc]") {
    World w;
    w.player = 1;
    w.pools.resize(kPoolShips, 2);
    w.pools.set_in_use(kPoolShips, 2);
    w.W = 1024;
    w.H = 664;  // the menu bar has just taken 19 rows
    pin_player(w);
    CHECK(w.ship_object(1).scr_x == 512);
    CHECK(w.ship_object(1).scr_y == 332);
    CHECK(w.ship_object(0).scr_x == 0);
    w.H = 683;
    pin_player(w);
    CHECK(w.ship_object(1).scr_y == 341);
    w.player = 5;  // no such record: nothing is written
    w.W = 640;
    pin_player(w);
    CHECK(w.ship_object(1).scr_x == 512);
}

TEST_CASE("view: world to screen wraps across the torus") {
    // The player near the right edge sees an object near x = 0 to its right.
    const ViewState v = view_at(25000, 12800);
    CHECK(v.x0 == 20904);
    ScreenPoint p = world_to_screen(v, 100, 12800, 0, 0, 0);
    CHECK(p.x == (25600 + 100 - 20904) >> 3);  // 599
    // Unwrapped in a kind-6 wave before DGROUP:0x9eb5 = 1: (100 - 20904) >> 3 rounds down
    p = world_to_screen(v, 100, 12800, 6, 0, 0);
    CHECK(p.x == -2601);
    p = world_to_screen(v, 100, 12800, 6, 1, 0);
    CHECK(p.x == 599);
    // The player near the top sees an object near y = 25600 above it.
    const ViewState w = view_at(12800, 500);
    CHECK(w.y0 == 500 - 2732);
    p = world_to_screen(w, 12800, 25500, 0, 0, 0);
    CHECK(p.y == (25500 - 25600 - (500 - 2732)) >> 3);  // 266
    CHECK(p.x == 512);
}

TEST_CASE("view: activity rectangles split at the world's edges") {
    // Near the left edge, middle height: two rectangles, the right one across the wrap.
    ViewState v = view_at(1000, 12800);
    CHECK(v.active_count == 2);
    CHECK(v.active[0] == ViewRect{-600, 9468, 600 + 1000 + 4096, 16132});
    CHECK(v.active[1] == ViewRect{25600 - 4096 - 600 + 1000, 9468, 26200, 16132});
    // Near the left edge and the top: four.
    v = view_at(1000, 1000);
    CHECK(v.active_count == 4);
    CHECK(v.active[0].left == -600);
    CHECK(v.active[0].top == -600);
    CHECK(v.active[2].top == 25600 - 2732 - 600 + 1000);
    CHECK(v.active[3].bottom == 26200);
    // Near the right edge and the bottom: four.
    v = view_at(25000, 25000);
    CHECK(v.active_count == 4);
    CHECK(v.active[0] == ViewRect{25000 - 4096 - 600, 25000 - 2732 - 600, 26200, 26200});
    CHECK(v.active[2].top == -600);
    CHECK(v.active[2].bottom == 2732 - 25600 + 25000 + 600);
    // Near the top only: two, one above the wrap.
    v = view_at(12800, 1000);
    CHECK(v.active_count == 2);
    CHECK(v.active[0] == ViewRect{12800 - 4096 - 600, -600, 12800 - 4096 - 600 + 1200 + 8192,
                                  600 + 1000 - 2732 + 5464});
    CHECK(v.active[1].top == 25600 - 2732 - 600 + 1000);
    // A race before the start: one rectangle round the view.
    ViewInputs in;
    in.player_x = 1000;
    in.player_y = 1000;
    in.wave_kind = 6;
    v.play_w = 1024;
    v.play_h = 683;
    recentre(v, in);
    CHECK(v.active_count == 1);
    CHECK(v.active[0].left == v.x0 - 600);
}

TEST_CASE("view: a race's one box holds the ship on every screen [DESIGN ADR 0006 decision 6]") {
    // The far end of the box, x0 + the view's width + 600, passes 32767 for a ship beyond x = 19367 in a view of 1600
    // pixels at Size 0, and for y likewise: the Lazy Loop's walls stand at 22000 and the Speedway's at 24000.
    struct Row {
        int w = 0, h = 0, shift = 0, x = 0, y = 0;
        ViewRect box;
    };
    const auto box = [](const Row& r) {
        ViewState v;
        v.play_w = static_cast<std::int16_t>(r.w);
        v.play_h = static_cast<std::int16_t>(r.h);
        v.shift = static_cast<std::int16_t>(r.shift);
        ViewInputs in;
        in.player_x = static_cast<std::int16_t>(r.x);
        in.player_y = static_cast<std::int16_t>(r.y);
        in.wave_kind = kRaceWave;
        recentre(v, in);
        REQUIRE(v.active_count == 1);
        return v.active[0];
    };
    for (const Row& r : {
             Row{1920, 995, 4, 22000, 6000, {8600, -2560, 32767, 14560}},   // 22000 + 12800 + 600 = 35400
             Row{1080, 1835, 4, 6000, 22000, {-3240, 8600, 15240, 32767}},  // the same of y
             Row{1920, 1835, 4, 24000, 24000, {10600, 10600, 32767, 32767}},
             Row{1600, 995, 4, 19367, 6000, {5967, -2560, 32767, 14560}},  // the last ship whose sum fits
             Row{1024, 683, 4, 22000, 6000, {13208, -64, 30792, 12064}},   // the recordings' screen, in 16 bits
             Row{3840, 995, 3, 22000, 6000, {8600, 1420, 32767, 10580}},
         }) {
        CAPTURE(r.w);
        CAPTURE(r.x);
        CAPTURE(r.y);
        const ViewRect at = box(r);
        CHECK(at == r.box);
        CHECK(at.left <= r.x);
        CHECK(at.right > r.x);
        CHECK(at.top <= r.y);
        CHECK(at.bottom > r.y);
    }
}

TEST_CASE("view: 16-bit origins") {
    // Size 0 (s = 4): Ww = 1024 << 4 = 16384, Hw = 683 << 4 = 10928, all in 16 bits.
    ViewState v;
    v.play_w = 1024;
    v.play_h = 683;
    v.shift = 4;
    ViewInputs in;
    in.player_x = 25000;
    in.player_y = 25000;
    recentre(v, in);
    CHECK(v.x0 == 25000 - 8192);
    CHECK(v.x1 == static_cast<std::int16_t>(25000 - 8192 + 16384));  // 33192 wraps
    CHECK(v.x1 < 0);
}

// ---- a play area larger than the world (ADR 0006 decision 6)

namespace {

// A play area of w x h at the view shift s with the ship at (px, py).
ViewState view_in(int w, int h, int s, int px, int py) {
    ViewState v;
    v.play_w = static_cast<std::int16_t>(w);
    v.play_h = static_cast<std::int16_t>(h);
    v.shift = static_cast<std::int16_t>(s);
    ViewInputs in;
    in.player_x = static_cast<std::int16_t>(px);
    in.player_y = static_cast<std::int16_t>(py);
    recentre(v, in);
    return v;
}

ScreenPoint to_screen(const ViewState& v, int x, int y) {
    return world_to_screen(v, static_cast<std::int16_t>(x), static_cast<std::int16_t>(y), 1, 0, 0);
}

bool in_an_activity_rect(const ViewState& v, int x, int y) {
    for (std::size_t k = 0; k < static_cast<std::size_t>(v.active_count); ++k) {
        const ViewRect& r = v.active[k];
        if (x >= r.left && x < r.right && y >= r.top && y < r.bottom) return true;
    }
    return false;
}

// Whether `back` is the coordinate `v` to within the pixel of the shift s, in the world.
bool same_pixel(int back, int v, int s) {
    if (back < 0 || back > kWorldUnits) return false;
    const int off = (v - back + 2 * kWorldUnits) % kWorldUnits;
    return off < (1 << s);
}

struct Tally {
    int off_the_view = 0, not_flagged = 0, not_given_back = 0;
};

// Every point of the line through the ship along x (or y) but the one half a world after the ship, which is the
// same place as the view's first pixel.
void sweep(const ViewState& v, int px, int py, bool along_x, Tally& t) {
    const std::int16_t play = along_x ? v.play_w : v.play_h;
    const int first = view_margin(play, v.shift), end = first + view_span(play, v.shift);
    const int ship = along_x ? px : py;
    for (int u = 0; u < kWorldUnits; u += 16) {
        if (u == ship + kWorldUnits / 2) continue;
        const int x = along_x ? u : px, y = along_x ? py : u;
        const ScreenPoint p = to_screen(v, x, y);
        const int at = along_x ? p.x : p.y;
        if (at < first || at >= end) ++t.off_the_view;
        if (!in_an_activity_rect(v, x, y)) ++t.not_flagged;
        const ScreenPoint back = screen_to_world(v, p.x, p.y, 0);
        if (!same_pixel(along_x ? back.x : back.y, u, v.shift)) ++t.not_given_back;
    }
}

}  // namespace

TEST_CASE("view: the span and the margin at each Size") {
    struct Row {
        int play = 0, shift = 0, span = 0, margin = 0;
    };
    // The world is 25600 units: 1600, 3200 and 6400 pixels at the shifts 4, 3 and 2.
    for (const Row& r : {Row{1024, 4, 1024, 0}, Row{1600, 4, 1600, 0}, Row{1601, 4, 1600, 0}, Row{1720, 4, 1600, 60},
                         Row{1920, 4, 1600, 160}, Row{2048, 4, 1600, 224}, Row{3840, 3, 3200, 320},
                         Row{3840, 2, 3840, 0}, Row{7680, 2, 6400, 640}, Row{0, 4, 0, 0}, Row{-85, 4, -85, 0}}) {
        CAPTURE(r.play);
        CAPTURE(r.shift);
        CHECK(view_span(static_cast<std::int16_t>(r.play), static_cast<std::int16_t>(r.shift)) == r.span);
        CHECK(view_margin(static_cast<std::int16_t>(r.play), static_cast<std::int16_t>(r.shift)) == r.margin);
    }
}

TEST_CASE("view: up to the world's size the projection is the original's [BYTES seg8:0x2a17-0x2b4f]") {
    struct Row {
        int w = 0, h = 0, px = 0, py = 0, x = 0, y = 0, sx = 0, sy = 0;
    };
    for (const Row& r : {
             // W = 1024, the ship in the middle: X0 = 12800 - 8192 = 4608, Y0 = 12800 - (683 << 3) = 7336
             Row{1024, 683, 12800, 12800, 4608, 7336, 0, 0},
             Row{1024, 683, 12800, 12800, 4607, 7335, -1, -1},
             Row{1024, 683, 12800, 12800, 20992, 18264, 1024, 683},
             Row{1024, 683, 12800, 12800, 25600, 12800, 1312, 341},  // 12800 from the middle: not wrapped
             Row{1024, 683, 12800, 12800, 0, 12800, -288, 341},
             // X0 = 20000 - 8192 = 11808: x = 0 is 20000 left of the middle, (25600 - 11808) >> 4
             Row{1024, 683, 20000, 12800, 0, 12800, 862, 341},
             // W = 1600, the world's width: X0 = 20000 - 12800 = 7200; the points at both of its edges
             Row{1600, 995, 20000, 12800, 7200, 12800, 0, 497},
             Row{1600, 995, 20000, 12800, 7199, 12800, 1599, 497},
             Row{1600, 995, 20000, 12800, 25600, 12800, 1150, 497},
             Row{1600, 995, 20000, 12800, 0, 12800, 1150, 497},
             // H = 1600: Y0 = 5000 - 12800 = -7800
             Row{1080, 1600, 12800, 5000, 12800, 17799, 540, 1599},
             Row{1080, 1600, 12800, 5000, 12800, 17801, 540, 0},
         }) {
        CAPTURE(r.w);
        CAPTURE(r.x);
        CAPTURE(r.y);
        const ScreenPoint p = to_screen(view_in(r.w, r.h, 4, r.px, r.py), r.x, r.y);
        CHECK(p.x == r.sx);
        CHECK(p.y == r.sy);
    }
}

TEST_CASE("view: every object of the world is in a view that shows it whole") {
    struct Area {
        int w = 0, h = 0, s = 0;
    };
    for (const Area& a : {Area{1600, 995, 4}, Area{1707, 995, 4}, Area{1920, 995, 4}, Area{2560, 995, 4},
                          Area{3840, 995, 4}, Area{1080, 1835, 4}, Area{3840, 995, 3}}) {
        CAPTURE(a.w);
        CAPTURE(a.s);
        Tally t;
        for (int at = 0; at < kWorldUnits; at += 200) {
            if ((a.w << a.s) >= kWorldUnits) sweep(view_in(a.w, a.h, a.s, at, 12800), at, 12800, true, t);
            if ((a.h << a.s) >= kWorldUnits) sweep(view_in(a.w, a.h, a.s, 12800, at), 12800, at, false, t);
        }
        CHECK(t.off_the_view == 0);
        CHECK(t.not_flagged == 0);
        CHECK(t.not_given_back == 0);
    }
}

TEST_CASE("view: a point beside the ship is drawn beside it on every width") {
    for (const int w : {1024, 1601, 1707, 1920, 2048, 2560, 3840})
        for (const int px : {100, 12800, 25000}) {
            CAPTURE(w);
            CAPTURE(px);
            const ScreenPoint p = to_screen(view_in(w, 995, 4, px, 12800), px + 160, 12800);
            CHECK(p.x == w / 2 + 10);  // 160 units at 16 a pixel, from the pinned ship at (W / 2, H / 2)
            CHECK(p.y == 497);
        }
}
