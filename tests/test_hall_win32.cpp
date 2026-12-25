// seg15:0x28b2, the dead ship's marks (src/hall/hall_gdi.h dead_ship_marks), on memory DCs: the
// thousand rand() draws in the original's order, the marks inside the square, the zero divisor.
// And the ship HallGdi draws: the one its ShipLook gives at each jet, from the game's own bodies
// (IS_ORIGINAL_DIR; skipped without it).
#ifdef _WIN32
#include <windows.h>

#include <doctest.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "assets/asset_store.h"
#include "gfx/gfx_win32.h"
#include "gfx/launch_ship.h"
#include "gfx/ship_flame.h"
#include "hall/hall_gdi.h"
#include "platform/handles_win32.h"
#include "shell/rng.h"

using namespace is;

namespace {
// A memory DC with its own (monochrome) bitmap, white.
struct Dc {
    platform::BitmapDc image;
    Dc(int w, int h) {
        platform::UniqueDc dc(CreateCompatibleDC(nullptr));
        platform::UniqueBitmap bm(CreateCompatibleBitmap(dc.get(), w, h));
        image = platform::BitmapDc(std::move(dc), std::move(bm));
        RECT r{0, 0, w, h};
        FillRect(image.dc(), &r, static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
    }
    HDC dc() const { return image.dc(); }
};

std::filesystem::path original() {
    const char* v = std::getenv("IS_ORIGINAL_DIR");
    return v && *v && std::filesystem::is_directory(v) ? std::filesystem::path(v) : std::filesystem::path();
}

// A ship of MASTER.SHP on a cell of 33 pixels, as the visit gives the player's.
gfx::VisitShipArt look_of(const assets::AssetStore& store, const std::string& name) {
    const assets::Ships ships = store.ships(original());
    const fmt::ShipRecord* r = ships.find(name);
    REQUIRE(r != nullptr);
    const fmt::BodyRecord* b = ships.body(*r);
    REQUIRE(b != nullptr);
    gfx::VisitShipArt v;
    v.body = store.sprite(b->bitmap_id);
    v.id = b->bitmap_id;
    v.a = r->byte_07;
    v.b = r->byte_08;
    v.fy = b->byte_19;
    v.band = b->byte_1a;
    v.size = 33;
    v.gap = 6;
    v.flame = store.sprite(gfx::kFlameGraphic);
    return v;
}

// A Hall's screen on a surface of its own, with the ship it is to draw.
struct HallScreen {
    gfx::Gfx g;
    std::optional<gfx::VisitShipArt> look;
    int asked = 0;
    std::vector<std::string> todos;
    hall::HallGdi hall;

    HallScreen(const assets::AssetStore& store, std::optional<gfx::VisitShipArt> ship)
        : g(&store), look(std::move(ship)),
          hall([this] { return &g; },
               [this] {
                   ++asked;
                   return look;
               },
               [this](const std::string& what, const char*) { todos.push_back(what); }) {
        g.set_client_size(1024, 768, 1);
        g.palette_create();
    }
    HallScreen(const HallScreen&) = delete;
    HallScreen& operator=(const HallScreen&) = delete;

    std::vector<int> pixels() {
        g.surface().flush();
        std::vector<int> out;
        for (int y = 0; y < g.logical_height(); ++y)
            for (int x = 0; x < g.logical_width(); ++x) out.push_back(g.surface().at(x, y));
        return out;
    }
    // seg15:0x1a42 with the ship of now.
    void jet() {
        shell::Rng rng;
        hall.jet_frames(false, rng);
    }
    // The jet's first step on black (seg15:0x3caa).
    std::vector<int> first_step() {
        g.blacken();
        hall.incoming(1, 100, 500, 768);
        return pixels();
    }
    // The ship without its flame on black (seg15:0x1eac, seg15:0x796).
    std::vector<int> ship() {
        hall.two_frames();
        g.blacken();
        hall.ship_frame(100, 100, 132);
        return pixels();
    }
};

bool black(const std::vector<int>& pixels) {
    return std::all_of(pixels.begin(), pixels.end(), [](int p) { return p == 0; });
}
}  // namespace

TEST_CASE("hall: seg15:0x28b2 draws 1000 rand() and marks both squares") {
    const int k = 2, sz = 30;  // a 60 x 60 square
    Dc q(k * sz, k * sz), q2(k * sz, k * sz);
    shell::Rng rng;
    rng.srand(1234);
    shell::Rng ref;
    ref.srand(1234);
    // The first mark as the listing computes it: x = rand() % 57 + 3, y = rand() % 44.
    const int x0 = ref.rand() % (k * sz - 3) + 3;
    const int y0 = ref.rand() % ((sz - 8) * k);
    for (int i = 2; i < 1000; ++i) ref.rand();
    CHECK(hall::dead_ship_marks(q.dc(), q2.dc(), k, sz, rng, {}) == 1000);
    CHECK(rng.state() == ref.state());
    CHECK(x0 >= 3);
    CHECK(y0 < 44);
    // Nothing below row (sz - 8)·k + 5 is touched.
    int dark = 0, below = 0, differ = 0;
    for (int y = 0; y < k * sz; ++y)
        for (int x = 0; x < k * sz; ++x) {
            const bool d = GetPixel(q.dc(), x, y) != RGB(255, 255, 255);
            if (d) ++dark;
            if (d && y >= (sz - 8) * k + 6) ++below;
            if (GetPixel(q.dc(), x, y) != GetPixel(q2.dc(), x, y)) ++differ;
        }
    CHECK(dark > 0);
    CHECK(below == 0);
    CHECK(differ == 0);
}

TEST_CASE("hall: seg15:0x28b2 with a zero divisor draws nothing") {
    Dc q(16, 16), q2(16, 16);
    shell::Rng rng;
    rng.srand(5);
    const std::uint32_t s0 = rng.state();
    CHECK(hall::dead_ship_marks(q.dc(), q2.dc(), 2, 8, rng, {}) == 0);  // (sz - 8)·k = 0
    CHECK(rng.state() == s0);
}

TEST_CASE("hall: each screen draws the ship it is given, and asks for it at each jet") {
    if (original().empty()) {
        MESSAGE("skipped: IS_ORIGINAL_DIR not available");
        return;
    }
    const assets::AssetStore store(original());
    HallScreen a(store, look_of(store, "TRANSFORMER")), b(store, look_of(store, "SKY TALON"));
    CHECK(a.asked == 0);
    a.jet();
    b.jet();
    CHECK(a.asked == 1);
    CHECK(b.asked == 1);
    const std::vector<int> ship_a = a.ship(), ship_b = b.ship();
    CHECK_FALSE(black(ship_a));
    CHECK_FALSE(black(ship_b));
    CHECK(ship_a != ship_b);
    CHECK(a.ship() == ship_a);
    CHECK(a.asked == 1);  // the frames are cut from the jet's ship

    // Another ship at the next jet: the screen draws what the slot gives then.
    a.look = b.look;
    a.jet();
    CHECK(a.asked == 2);
    CHECK(a.ship() == ship_b);

    // `Detail` DGROUP:0x9208 of the look sizes the jet's frames.
    a.look->detail = 0;
    a.jet();
    b.jet();
    CHECK(a.first_step() != b.first_step());
    a.look->detail = b.look->detail;
    a.jet();
    b.jet();
    CHECK(a.first_step() == b.first_step());

    // A dead ship's marks are the screen's own part (dead_ship_marks): the ship builder is not asked.
    a.todos.clear();
    a.look->dead = true;
    a.jet();
    CHECK_FALSE(a.todos.empty());
    CHECK(std::none_of(a.todos.begin(), a.todos.end(),
                       [](const std::string& t) { return t.find("seg15:0x28b2") != std::string::npos; }));
}

TEST_CASE("hall: a screen without a ship draws none, and lets go of the last one") {
    if (original().empty()) {
        MESSAGE("skipped: IS_ORIGINAL_DIR not available");
        return;
    }
    const assets::AssetStore store(original());
    HallScreen s(store, std::nullopt);
    s.jet();
    CHECK(s.asked == 1);
    CHECK(s.hall.incoming(1, 100, 500, 768) == 1);  // no frames: the descent is over at once
    CHECK(black(s.ship()));

    s.look = look_of(store, "TRANSFORMER");
    s.jet();
    CHECK(s.hall.incoming(1, 100, 500, 768) == 0);
    CHECK_FALSE(black(s.ship()));
    s.look.reset();
    s.jet();
    CHECK(s.hall.incoming(1, 100, 500, 768) == 1);
    CHECK(black(s.ship()));

    // A screen made without a source of ships.
    hall::HallGdi none([&s] { return &s.g; }, {}, {});
    shell::Rng rng;
    none.jet_frames(false, rng);
    CHECK(none.incoming(1, 100, 500, 768) == 1);
}
#endif
