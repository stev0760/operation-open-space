// GDI (Wine in CTest), with the original's files (IS_ORIGINAL_DIR): the command line drawn at 1024 x
// 768 and compared pixel by pixel with the frames of strategy-0001 (work/oracle/strategy-0001), one
// frame for each text the runs show. Nothing else draws in the line's rectangle in Command mode, so
// the whole rectangle has to match.
#ifdef _WIN32
#include <windows.h>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "assets/asset_store.h"
#include "doctest.h"
#include "gfx/gfx_win32.h"
#include "hud/command_line.h"
#include "hud/gdi_canvas.h"
#include "png_decode.h"
#include "shell/geometry.h"
#include "world/world.h"

using namespace is::hud;

namespace {

struct Frame {
    const char* shot = nullptr;
    const char* text = nullptr;
};

// The pixels of `box` that differ between the surface and the frame.
int differing(const is::gfx::Gfx& g, const pngtest::Image& frame, const is::shell::Box& box) {
    int n = 0;
    for (int y = box.y; y < box.y + box.cy; ++y)
        for (int x = box.x; x < box.x + box.cx; ++x) {
            const auto& c = g.palettes().device()[g.surface().at(x, y)];
            const std::uint32_t rgb = (static_cast<std::uint32_t>(c.r) << 16) | (static_cast<std::uint32_t>(c.g) << 8) | c.b;
            if (rgb != frame.at(x, y)) ++n;
        }
    return n;
}

}  // namespace

TEST_CASE("hud command line win32: golden: the line of strategy-0001's frames [ORACLE strategy-0001]") {
    const char* dir = std::getenv("IS_ORIGINAL_DIR");
    if (!dir || !*dir || !std::filesystem::is_directory(dir)) {
        MESSAGE("IS_ORIGINAL_DIR not set: skipped");
        return;
    }
    std::filesystem::path base = dir;
    if (!base.has_filename()) base = base.parent_path();
    const std::filesystem::path frames = base.parent_path().parent_path() / "oracle" / "strategy-0001";
    if (!std::filesystem::is_directory(frames)) {
        MESSAGE("work/oracle/strategy-0001 not found: skipped");
        return;
    }
    is::assets::AssetStore store(dir);
    is::gfx::Gfx g(&store);
    g.set_client_size(1024, 768, 1);
    g.palette_create();
    g.palette_scheme(8, 0);
    GdiCanvas canvas(g, [] { return static_cast<HFONT>(nullptr); });
    const is::shell::Box line =
        is::shell::clip_rect(is::shell::play_area_from_size(1024, 768, 1024, 768), true, true).text_line;
    const auto lang = [&store](int id) { return store.find_string(static_cast<std::uint16_t>(id)).value_or(""); };
    is::world::World w;
    w.play_mode = is::world::PlayMode::kCommand;
    // clang-format off
    const std::vector<Frame> shown = {
        {"n4/n-wave.png", "You Are Drifting Aimlessly."},
        {"nf12/f-1-b-2.png", "You Are Drifting Aimlessly."},
        {"kn/k-q-1.png", "You Are Awaiting The Ambulance."},
        {"kn/k-q-2.png", "You Are Getting Serviced."},
        {"nn/k-g-1.png", "You Are Capturing A FUEL TANK."},
        {"nr/k-a-2.png", "You Are Attacking A GATE BLOCK."},
        {"nreq/r-w-15.png", "You Are Just Wandering."},
        {"nt/k-c-2.png", "You Are Capturing ICON 2 (CHARLIE.EXE)."},
        {"nexit/e-1.png", "You Are Leaving The Wave."},
        {"ni/k-a-2.png", "You Are Attacking ICON 1 (BRAVO.EXE)."},
        {"ny/k-c-1.png", "You Are Capturing ICON 0 (ALPHA.EXE)."},
        {"nf12/f-1-b-1.png", "You Are Approaching ROCK."},
        {"nn/k-a-2.png", "You Are Attacking ICON 0 (ALPHA.EXE)."},
        {"nreq/r-d-2.png", "You Are Defending THE GOLDEN VIPER."},
    };
    // clang-format on
    // The texts follow one another on one surface, so each draw has to black the one before it.
    g.blacken();
    for (const Frame& f : shown) {
        CAPTURE(f.shot);
        if (!std::filesystem::exists(frames / f.shot)) {
            MESSAGE(f.shot, " not found: skipped");
            continue;
        }
        w.command_line = f.text;
        w.command_line_changed = 1;
        draw_command_line(w, canvas, line, lang);
        g.surface().flush();
        const pngtest::Image frame = pngtest::read((frames / f.shot).string());
        REQUIRE(frame.w == 1024);
        REQUIRE(frame.h == 768);
        CHECK(differing(g, frame, line) == 0);
    }
}
#endif
