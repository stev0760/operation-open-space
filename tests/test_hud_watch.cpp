// The Ship Watch's key, title and painter and the All Ships rows (src/hud/watch.h),
// against the listings of seg13:0x563c, seg13:0x57ac, seg13:0x50b0 and seg13:0x6450
// and the panels of ships-0005 ("FUZZY ONES - ALLY +28", "TEAMMATE - ALLY +29").
#include "doctest.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "hud_fakes.h"
#include "hud/watch.h"

using namespace is::hud;
using hudtest::Call;
using hudtest::RecordingCanvas;

namespace {

struct WHost final : WatchHost {
    bool win = false;
    int tp = -1, tr = 0;  // the player's target
    std::vector<DefenderWords> defs;
    std::map<std::pair<int, int>, int> states;
    std::vector<int> visible = {1, 2};  // ships that pass seg3:0x0
    Mark m;
    int nexts = 0, creates = 0, paints = 0, destroys = 0;
    std::string title;
    std::uint32_t clock = 1000;
    std::map<int, int> teams = {{0, 0}, {1, 0}, {2, 2}};
    std::map<int, int> views = {{1, 290}, {2, 280}, {0, 0}};
    std::string l1, l2;
    int activities = 0;
    std::vector<int> next_pool = {14};  // seg3:0x45a(6)'s results
    std::vector<int> next_rec = {2};

    bool window() const override { return win; }
    int last_ship() const override { return 2; }
    int player_target_pool() const override { return tp; }
    int player_target_rec() const override { return tr; }
    int defenders() const override { return static_cast<int>(defs.size()); }
    DefenderWords defender(int k) const override { return defs[static_cast<std::size_t>(k)]; }
    int object_state(int p, int r) const override {
        auto it = states.find({p, r});
        return it == states.end() ? 0 : it->second;
    }
    bool target_ok(int p, int r) const override {
        if (p != 14) return p == 2;
        for (int v : visible)
            if (v == r) return true;
        return false;
    }
    Mark& mark() override { return m; }
    void next_mark() override {
        const std::size_t k = static_cast<std::size_t>(nexts) % next_pool.size();
        m.pool = next_pool[k];
        m.rec = next_rec[k];
        ++nexts;
    }
    void post_create() override { ++creates; }
    void post_paint() override { ++paints; }
    void set_title(const std::string& t) override { title = t; }
    void destroy() override {
        ++destroys;
        win = false;
    }
    std::uint32_t now() const override { return clock; }
    int attitude(int a, int) const override { return views.at(a); }
    int team(int s) const override { return teams.at(s); }
    std::string team_name(int t) override { return t == 2 ? "FUZZY ONES" : "OTHERS"; }
    std::string attitude_words(int v) override { return "ALLY +" + std::to_string(v / 10); }
    std::string lang(int id) override {
        if (id == 2041) return "REALITY CHECK";
        if (id == 2042) return "TEAMMATE";
        if (id == 2531) return "%D %D";
        return {};
    }
    void activity(int, int r) override {
        ++activities;
        l1 = r == 2 ? "I'M APPROACHING FUEL TANK" : "I'M ATTACKING ROCK.";
        l2 = "THERE'S NOTHING BETTER TO DO.";
    }
    const std::string& line1() const override { return l1; }
    const std::string& line2() const override { return l2; }
    std::string name(int, int p, int r, int) override {
        if (p == 14) return r == 1 ? "GOLDEN VIPER" : "PLATYPUS";
        return "DEFENDER";
    }
    std::string pilot_name(int s) override { return s == 1 ? "FUZZY 19" : "pilot"; }
    std::shared_ptr<int> slot = std::make_shared<int>(0), lent;  // the image slot's sheet and the canvas's share
    int cells = 0, cells_drawn = 0;
    CellMotion motion;
    int rand() override { return 100; }
    bool cell(int, int, CellInputs& in) override {
        in = CellInputs{};
        in.motion = motion;
        in.ship_anim = 1;
        lent = slot;
        ++cells;
        return true;
    }
    void cell_drawn() override {
        lent.reset();
        ++cells_drawn;
    }
    int client_width() const override { return 280; }
};

std::vector<Call> texts(const RecordingCanvas& c) {
    std::vector<Call> v;
    for (const Call& k : c.calls)
        if (k.op == Call::kText) v.push_back(k);
    return v;
}

}  // namespace

TEST_CASE("seg13:0x563c W without a window: the mark, the next ship, the create") {
    WHost h;
    h.m.pool = 3;
    const int r = watch_key(h, false, false);
    CHECK(r == 1);
    // (ship pool, 0) and the origin (2, 2), then seg3:0x45a(6) since no ship is targeted.
    CHECK(h.nexts == 1);
    CHECK(h.m.pool == 14);
    CHECK(h.m.rec == 2);
    CHECK(h.m.ox == 2);
    CHECK(h.m.oy == 2);
    CHECK(h.creates == 1);
    CHECK(h.paints == 0);
}

TEST_CASE("seg13:0x563c the player's ship target is watched at once") {
    WHost h;
    h.tp = 14;
    h.tr = 1;
    CHECK(watch_key(h, false, false) == 1);
    CHECK(h.nexts == 0);
    CHECK(h.m.rec == 1);
    // A second W with the window up moves on, posts the paint and sets the title.
    h.win = true;
    CHECK(watch_key(h, false, false) == 1);
    CHECK(h.nexts == 1);
    CHECK(h.paints == 1);
    CHECK(h.title == "Platypus - Pilot");
}

TEST_CASE("seg13:0x563c Ctrl closes, Ctrl+Alt watches yourself, Alt the first defender") {
    WHost h;
    h.win = true;
    CHECK(watch_key(h, true, false) == 0);
    CHECK(h.destroys == 1);
    CHECK_FALSE(h.win);
    // Ctrl without a window opens like W.
    CHECK(watch_key(h, true, false) == 1);
    CHECK(h.creates == 1);
    // Ctrl+Alt: (ship pool, P).
    h.win = true;
    CHECK(watch_key(h, true, true) == 1);
    CHECK(h.m.pool == 14);
    CHECK(h.m.rec == 0);
    CHECK(h.title == "Platypus - Pilot");
    // Alt: the first defender owned by (ship pool, P) whose pool-2 object is in play.
    DefenderWords d;
    d.owner_pool = 14;
    d.owner_rec = 0;
    h.defs = {DefenderWords{}, d, d};
    h.states[{2, 1}] = 1;  // out of play
    CHECK(watch_key(h, false, true) == 1);
    CHECK(h.m.pool == 2);
    CHECK(h.m.rec == 2);
    // The next mark leaving the ship pool and pool 2 returns 0.
    h.next_pool = {3};
    h.next_rec = {0};
    h.tp = 3;
    h.win = true;
    CHECK(watch_key(h, false, false) == 0);
}

TEST_CASE("seg13:0x57ac the title cased by seg11:0x3fd4 mode 2") {
    WHost h;
    h.m.pool = 14;
    h.m.rec = 1;
    CHECK(watch_title(h) == "Golden Viper - Fuzzy 19");
    h.m.pool = 2;
    CHECK(watch_title(h) == "Defender");
}

TEST_CASE("seg13:0x50b0 the panel's texts and colours") {
    WHost h;
    h.win = true;
    h.m.pool = 14;
    h.m.rec = 2;
    RecordingCanvas c;
    WatchState ws;
    watch_paint(h, ws, c, 1);
    CHECK(h.activities == 1);
    CHECK(ws.text_due == 1500);
    // The strip PatBlt(0x30, 0, right, 0x30, BLACKNESS) and the three lines.
    bool strip = false;
    for (const Call& k : c.calls)
        if (k.op == Call::kPat && k.x == 0x30 && k.y == 0 && k.w == 280 && k.h == 0x30 && k.rop == kBlackness) strip = true;
    CHECK(strip);
    auto t = texts(c);
    REQUIRE(t.size() == 3);
    CHECK(t[0].text == "FUZZY ONES - ALLY +28");  // ships-0005 b1
    CHECK(t[0].x == 0x30);
    CHECK(t[0].y == 0);
    CHECK(t[0].colour == 0x02FFB900);  // v > 80
    CHECK(t[1].text == "I'M APPROACHING FUEL TANK");
    CHECK(t[1].y == 0x10);
    CHECK(t[1].colour == 0x0000FFFF);
    CHECK(t[2].y == 0x1e);
    // Within 500 ms the text is not rebuilt and nothing is drawn but the cell.
    c.calls.clear();
    h.clock = 1400;
    watch_paint(h, ws, c, 2);
    CHECK(h.activities == 1);
    CHECK(texts(c).empty());
    // After 500 ms it is rebuilt; unchanged lines draw nothing.
    h.clock = 1600;
    watch_paint(h, ws, c, 2);
    CHECK(h.activities == 2);
    CHECK(texts(c).empty());
    CHECK(ws.text_due == 2100);
    // The teammate: "TEAMMATE - ALLY +29"; the player: "REALITY CHECK" without the attitude.
    h.m.rec = 1;
    h.l1.clear();
    c.calls.clear();
    watch_paint(h, ws, c, 1);
    t = texts(c);
    REQUIRE(t.size() == 3);
    CHECK(t[0].text == "TEAMMATE - ALLY +29");
    h.m.rec = 0;
    h.l1.clear();
    c.calls.clear();
    watch_paint(h, ws, c, 1);
    t = texts(c);
    REQUIRE(t.size() == 3);
    CHECK(t[0].text == "REALITY CHECK");
    CHECK(t[0].colour == 0x02AAAAAA);
}

TEST_CASE("the watch windows give back the images lent for their cells") {
    WHost h;
    h.win = true;
    h.m.pool = 14;
    h.m.rec = 1;
    RecordingCanvas c;
    WatchState ws;
    watch_paint(h, ws, c, 1);
    CHECK(h.cells == 1);
    CHECK(h.cells_drawn == 1);
    ws.rows = 2;  // ships 1 and 2 pass seg3:0x0
    CHECK(smart_rows(h, ws, &c, 1, -1) == 0);
    CHECK(h.cells == 3);
    CHECK(h.cells_drawn == 3);
    const std::weak_ptr<int> image = h.slot;  // the slot's delete at the next set-up frees the image
    h.slot.reset();
    CHECK(image.expired());
}

TEST_CASE("seg13:0x50b0 a watched ship that is gone moves the watch on") {
    WHost h;
    h.win = true;
    h.m.pool = 14;
    h.m.rec = 2;
    h.visible = {1};
    h.next_pool = {14};
    h.next_rec = {1};
    RecordingCanvas c;
    WatchState ws;
    watch_paint(h, ws, c, 2);
    CHECK(h.nexts == 1);
    CHECK(h.paints == 1);
    CHECK(h.destroys == 0);
    // Nothing left to watch: the window closes.
    h.visible.clear();
    h.next_pool = {3};
    h.next_rec = {0};
    h.m.pool = 14;
    h.m.rec = 2;
    watch_paint(h, ws, c, 2);
    CHECK(h.destroys == 1);
}

TEST_CASE("seg13:0x6450 the All Ships rows") {
    WHost h;
    WatchState ws;
    RecordingCanvas c;
    // The first call finds 2 rows where there were 0: a resize, nothing drawn.
    CHECK(smart_rows(h, ws, &c, 1, -1) == 2);
    CHECK(ws.rows == 2);
    CHECK(ws.row[0].rec == 1);
    CHECK(ws.row[1].rec == 2);
    CHECK(ws.row[1].y == 46 + 2);
    CHECK(smart_rows(h, ws, &c, 1, -1) == 0);
    // No ship left: close.
    h.visible.clear();
    CHECK(smart_rows(h, ws, &c, 1, -1) == 1);
    CHECK(ws.rows == 0);
    // The window's size [BYTES seg13:0x628d-0x62e1].
    CHECK(smart_width(0) == 50);
    CHECK(smart_width(1) == 25);
    CHECK(smart_height(18, 2, 0) == 18 + 92 + 6);
    CHECK(smart_height(18, 2, 1) == 18 + 46 + 3);
}

TEST_CASE("the small windows' inside is the original's under its own frame, on any system [DESIGN ADR 0006 decisions 5 and 7]") {
    // The original's outer sizes less the 4-pixel frame on each side: the column's 40-pixel cells
    // at x 2 and the watch's three text lines fit exactly.
    CHECK(classic_inside(50) == 42);
    CHECK(classic_inside(kWatchOuter) == 46);
    CHECK(column_inside_width(0) == 42);
    CHECK(column_inside_width(1) == 17);
    CHECK(column_inside_height(2, 0) == 92 + 6 - 8);
    CHECK(column_inside_height(2, 1) == 46 + 3 - 8);
    CHECK(classic_inside(3) == 1);  // never nothing
    // The frame of the original's systems gives back the original's outer size: 4 + 4 in the
    // width, and with a 19-pixel caption SM_CYCAPTION + 54 in the height.
    CHECK(outer_extent(classic_inside(50), 1, 8) == 50);
    CHECK(outer_extent(classic_inside(kWatchOuter), 1, 19 + 8) == 19 + 54);
    // A frame of 8 pixels on each side with a 23-pixel caption keeps the same inside, where the
    // original's own outer size would leave 38 pixels of the 46.
    CHECK(outer_extent(46, 1, 23 + 16) == 85);
    CHECK((23 + 54) - (23 + 16) == 38);
    // At the factor 2 every game pixel is two across, and the frame is the system's.
    CHECK(outer_extent(42, 2, 16) == 100);
    CHECK(outer_extent(46, 2, 23 + 16) == 131);
    CHECK(outer_extent(46, 0, 8) == 54);  // a factor below 1 counts as 1
    // The game pixels in a client; a client wider than asked for keeps its whole pixels.
    CHECK(inside_extent(84, 2) == 42);
    CHECK(inside_extent(85, 2) == 42);
    CHECK(inside_extent(54, 1) == 54);
    CHECK(inside_extent(0, 2) == 1);
    CHECK(inside_extent(10, 0) == 10);
}

TEST_CASE("the watched ship's cell has a glint, at the mark's origin [BYTES seg13:0x5b05-0x5b2f seg13:0x5c14]") {
    WHost h;
    WatchState ws;
    RecordingCanvas c;
    c.black = true;
    h.win = true;
    h.m.pool = 14;
    h.m.rec = 1;
    h.m.ox = h.m.oy = 2;
    h.motion.vx = 40;  // to the right, so the glint leaves the cell at the left on its first move
    watch_paint(h, ws, c, 0);
    watch_paint(h, ws, c, 0);
    CHECK(c.of(Call::kPixel).empty());
    watch_paint(h, ws, c, 0);  // every third call
    const std::vector<Call> lit = c.of(Call::kPixel);
    REQUIRE(lit.size() == 1u);
    CHECK(lit[0].x == 2 + 43);
    CHECK(lit[0].y == 2 + 100 % 43);
    CHECK(lit[0].colour == 0x00FFFF00);
}

TEST_CASE("seg13:0x6450 each row of All Ships has a glint of its own, at its mark's origin [BYTES seg13:0x64c6-0x64d6 seg13:0x6550-0x6571]") {
    WHost h;
    WatchState ws;
    RecordingCanvas c;
    c.black = true;
    h.motion.vx = 40;  // to the right, so a glint leaves its cell at the left on its first move
    REQUIRE(smart_rows(h, ws, &c, 0, -1) == 2);
    // The game draws the rows with a flag alone, the whole window with 1 and one ship's row with 1 or 2, and a
    // flagged cell has no glint [BYTES seg13:0x6324 seg7:0x65de seg13:0x68ac].
    for (int k = 0; k < 4; ++k) {
        REQUIRE(smart_rows(h, ws, &c, 1, -1) == 0);
        REQUIRE(smart_rows(h, ws, &c, 2, 1) == 0);
    }
    CHECK(c.of(Call::kPixel).empty());
    // A call without a flag, as the routine would take it.
    REQUIRE(smart_rows(h, ws, &c, 0, -1) == 0);
    REQUIRE(smart_rows(h, ws, &c, 0, -1) == 0);
    CHECK(c.of(Call::kPixel).empty());
    REQUIRE(smart_rows(h, ws, &c, 0, -1) == 0);  // every third frame
    const std::vector<Call> lit = c.of(Call::kPixel);
    REQUIRE(lit.size() == 2u);
    for (int k = 0; k < 2; ++k) {
        CAPTURE(k);
        CHECK(lit[static_cast<std::size_t>(k)].x == 2 + 43);
        CHECK(lit[static_cast<std::size_t>(k)].y == 46 * k + 2 + 100 % 43);
    }
    // The turned cell of one ship (flag 2) starts its row's count again and leaves the other's.
    c.calls.clear();
    for (int turn = 0; turn < 3; ++turn) {
        REQUIRE(smart_rows(h, ws, &c, 2, 2) == 0);
        REQUIRE(smart_rows(h, ws, &c, 0, -1) == 0);
    }
    for (const Call& p : c.of(Call::kPixel)) CHECK(p.y < 46);  // the first row's alone
}

TEST_CASE("All Ships at a scale that no list offers draws by its low five bits [BYTES seg13:0x628d-0x62a6]") {
    CHECK(smart_width(33) == 25);  // INI SScale, without a bound
    CHECK(smart_width(32) == 50);
    CHECK(smart_width(-1) == 0);
    WHost h;
    WatchState half, odd;
    half.half = 1;
    odd.half = 33;
    RecordingCanvas c, d;
    for (int n = 0; n < 2; ++n) {
        (void)smart_rows(h, half, &c, 1, -1);  // the first call counts the rows
        (void)smart_rows(h, odd, &d, 1, -1);
    }
    REQUIRE(c.calls.size() == d.calls.size());
    REQUIRE_FALSE(c.calls.empty());
    for (std::size_t k = 0; k < c.calls.size(); ++k) {
        CAPTURE(k);
        CHECK(c.calls[k].x == d.calls[k].x);
        CHECK(c.calls[k].y == d.calls[k].y);
    }
}

TEST_CASE(
    "the watch windows close with the game: at the champions, at its end and at the title [BYTES seg6:0x5d9c "
    "seg9:0xd79 seg7:0xf4]") {
    for (int state = 0; state < is::shell::kStateCount; ++state) {
        CAPTURE(state);
        CHECK(closes_watch_windows(state) == (state == 5 || state == 4 || state == 0));
    }
}
