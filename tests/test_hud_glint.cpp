// The glint of an object's cell (src/hud/glint.h; docs/re/world.md "Object pictures", 3), against
// numbers worked from the listing of seg13:0x5460 and seg13:0x54da, and its pixel in the target
// display. How often it draws a number is held against the original's own log by the first frames of
// test_world_chain.cpp.
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "doctest.h"
#include "hud/glint.h"
#include "hud/info.h"
#include "hud_fakes.h"

using namespace is::hud;
using hudtest::Call;

namespace {

// A window that is black but for the pixels set and those of `picture`.
struct Window final : CellPixels {
    std::map<std::pair<int, int>, Colour> pixels;
    std::set<std::pair<int, int>> picture;
    bool black(int x, int y) const override { return picture.count({x, y}) == 0; }
    void set(int x, int y, Colour c) override { pixels[{x, y}] = c; }
};

// rand()'s next values, and how many were taken.
struct Draws {
    std::vector<int> values;
    std::size_t taken = 0;
    int operator()() { return values.at(taken++); }
};

CellMotion moving(int vx, int vy) {
    CellMotion m;
    m.vx = static_cast<std::int16_t>(vx);
    m.vy = static_cast<std::int16_t>(vy);
    return m;
}

constexpr Colour kCyan = 0x00FFFF00;

}  // namespace

TEST_CASE("glint: a quarter of the velocity back, and in again at the other side [BYTES seg13:0x552d-0x55d5]") {
    Glint g;
    Window w;
    Draws draws{{50, 7, 60, 90}};
    const auto rand = [&draws] { return draws(); };
    // From (0, 0) with v (-22, -9): x 0 + 6 (-22 sar 2 = -6), y 0 + 3 (-9 sar 2 = -3). No side is left
    // and the colour is still black.
    move_glint(g, moving(-22, -9), {2, 17, 0}, w, rand);
    CHECK(g.x == 6);
    CHECK(g.y == 3);
    CHECK(draws.taken == 0);
    CHECK(g.lit);
    CHECK(w.pixels.at({8, 20}) == 0);
    // v (28, 4): x 6 - 7 = -1, so x = 43 and y = 50 % 43 = 7.
    move_glint(g, moving(28, 4), {2, 17, 0}, w, rand);
    CHECK(g.x == 43);
    CHECK(g.y == 7);
    CHECK(draws.taken == 1);
    CHECK(w.pixels.at({45, 24}) == kCyan);
    // v (-4, 0): x 43 + 1 = 44 is past the last place, so x = 0 and y = 7 % 43.
    move_glint(g, moving(-4, 0), {2, 17, 0}, w, rand);
    CHECK(g.x == 0);
    CHECK(g.y == 7);
    CHECK(draws.taken == 2);
    // v (4, 0) with a first draw of 60: x = 43, y = 60 % 43 = 17, inside. Then v (0, -108): y 17 + 27 =
    // 44, so y = 0 and x = 90 % 43 = 4.
    move_glint(g, moving(4, 0), {2, 17, 0}, w, rand);
    CHECK(g.y == 17);
    move_glint(g, moving(0, -108), {2, 17, 0}, w, rand);
    CHECK(g.y == 0);
    CHECK(g.x == 4);
    CHECK(draws.taken == 4);
}

TEST_CASE("glint: past two sides at once it draws once, because the first draw puts the other place inside [BYTES seg13:0x5588 seg13:0x55a4]") {
    Glint g;
    g.x = 1;
    g.y = 1;
    Window w;
    // v (40, 40): both places are -9. x is tested first, and y = 85 % 43 = 42 before its own test.
    Draws once{{85, 3}};
    move_glint(g, moving(40, 40), {}, w, [&once] { return once(); });
    CHECK(g.x == 43);
    CHECK(g.y == 42);
    CHECK(once.taken == 1);
}

TEST_CASE("glint: an object at rest keeps it; the view's shake moves it [BYTES seg13:0x54ee-0x5511 seg13:0x5547-0x555e]") {
    Glint g;
    g.x = 10;
    g.y = 20;
    g.lit = true;
    g.colour = kCyan;
    Window w;
    Draws none;  // a draw would throw
    const auto no_draw = [&none] { return none(); };
    erase_glint(g, moving(0, 0), {}, w);
    move_glint(g, moving(0, 0), {}, w, no_draw);
    CHECK(w.pixels.empty());
    CHECK(g.lit);
    CellMotion shaken = moving(0, 0);
    shaken.shake = 1;
    shaken.shake_x = 13;   // sar 2 = 3
    shaken.shake_y = -13;  // sar 2 = -4
    erase_glint(g, shaken, {}, w);
    CHECK(w.pixels.at({10, 20}) == 0);
    CHECK_FALSE(g.lit);
    move_glint(g, shaken, {}, w, no_draw);
    CHECK(g.x == 13);
    CHECK(g.y == 16);
    CHECK(w.pixels.at({13, 16}) == kCyan);
}

TEST_CASE("glint: it shows only where the cell is black, and at the scale of the cell [BYTES seg13:0x54a4-0x54b9 seg13:0x55de-0x5634]") {
    Glint g;
    g.x = 10;
    g.y = 21;
    g.colour = kCyan;
    Window w;
    w.picture.insert({(12 + 2) >> 1, (21 + 48) >> 1});
    const auto rand = [] { return 0; };
    move_glint(g, moving(-8, 0), {2, 48, 1}, w, rand);  // to x 12, on the picture
    CHECK_FALSE(g.lit);
    CHECK(w.pixels.empty());
    erase_glint(g, moving(-8, 0), {2, 48, 1}, w);  // nothing to take away
    CHECK(w.pixels.empty());
    move_glint(g, moving(-8, 0), {2, 48, 1}, w, rand);  // to x 14
    CHECK(g.lit);
    CHECK(w.pixels.at({8, 34}) == kCyan);
    erase_glint(g, moving(-8, 0), {2, 48, 1}, w);
    CHECK(w.pixels.at({8, 34}) == 0);
}

TEST_CASE("glint: the target display moves it on every third picture, the old pixel first black [BYTES seg13:0x5b2f seg13:0x5c14]") {
    hudtest::RecordingCanvas canvas;
    canvas.black = true;
    hudtest::FakeHost host;  // its rand() gives 100
    CellInputs in;
    in.obj.extent = 256;
    in.motion = moving(40, 0);
    host.cells_[{0, 1}] = in;
    Info info(canvas, host);
    const is::shell::PlayArea a = is::shell::play_area_from_size(1024, 768, 1024, 768);
    const is::shell::HudValues v = is::shell::hud_values(1024, false);
    info.layout(is::shell::hud_layout(a, is::shell::hud_inputs(v)), v);
    info.set_mode(kModeTarget);
    Mark& m = info.mark(0);
    m.pool = 0;
    m.rec = 1;
    m.ox = 5;
    m.oy = 6;
    for (int k = 0; k < 3; ++k) info.target_picture_now(0);
    std::vector<Call> set = canvas.of(Call::kPixel);
    REQUIRE(set.size() == 1u);
    CHECK(set[0].x == 5 + 43);
    CHECK(set[0].y == 6 + 14);  // 100 % 43
    CHECK(set[0].colour == kCyan);
    for (int k = 0; k < 3; ++k) info.target_picture_now(0);
    set = canvas.of(Call::kPixel);
    REQUIRE(set.size() == 3u);
    CHECK(set[1].x == 48);
    CHECK(set[1].colour == 0);
    CHECK(set[2].x == 5 + 33);
    CHECK(set[2].y == 20);
    // The flagged picture has none.
    info.target_picture_now(1);
    CHECK(canvas.of(Call::kPixel).size() == 3u);
}

TEST_CASE("glint: a scale shifts by its low five bits [BYTES seg13:0x54ac-0x54b9 seg13:0x55de-0x55fe]") {
    // INI VScale and SScale come without a bound; the processor takes cl & 0x1f, so 33 and -31 are 1.
    for (const int scale : {1, 33, -31}) {
        CAPTURE(scale);
        Glint g;
        g.x = 10;
        g.y = 21;
        g.colour = kCyan;
        Window w;
        move_glint(g, moving(-8, 0), {2, 48, scale}, w, [] { return 0; });  // to x 12
        REQUIRE(w.pixels.size() == 1u);
        CHECK(w.pixels.at({(12 + 2) >> 1, (21 + 48) >> 1}) == kCyan);
        erase_glint(g, moving(-8, 0), {2, 48, scale}, w);
        CHECK(w.pixels.size() == 1u);
        CHECK(w.pixels.at({7, 34}) == 0);
    }
}

TEST_CASE("glint: the old pixel goes before the picture is drawn, the new one comes after it [BYTES seg13:0x5b2f seg13:0x5bf8 seg13:0x5c14]") {
    hudtest::RecordingCanvas canvas;
    canvas.black = true;
    canvas.sizes[Img::kIconStrip] = {400, 44};
    hudtest::FakeHost host;
    CellInputs in;
    in.obj.extent = 256;
    in.icon.effect_countdown = 1;  // a burning icon is drawn at every call
    in.motion = moving(40, 0);
    host.cells_[{0, 1}] = in;
    Info info(canvas, host);
    const is::shell::PlayArea a = is::shell::play_area_from_size(1024, 768, 1024, 768);
    const is::shell::HudValues v = is::shell::hud_values(1024, false);
    info.layout(is::shell::hud_layout(a, is::shell::hud_inputs(v)), v);
    info.set_mode(kModeTarget);
    info.mark(0).pool = 0;
    info.mark(0).rec = 1;
    for (int k = 0; k < 5; ++k) info.target_picture_now(0);
    canvas.calls.clear();
    info.target_picture_now(0);
    std::vector<Call::Op> order;
    for (const Call& c : canvas.calls)
        if (c.op == Call::kPixel || c.op == Call::kStretch) order.push_back(c.op);
    CHECK(order == std::vector<Call::Op>{Call::kPixel, Call::kStretch, Call::kPixel});
}
