// What the watch windows IS_WATCH and IS_SMART (watch_win32.cpp) keep for the program's whole run,
// and the classes it is made of: a window's canvas and surface, and the painters' host. Win32 only.
#pragma once

#ifdef _WIN32
#include "hud/watch.h"

#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include "app/app.h"
#include "formats/bytes.h"
#include "gfx/gfx.h"
#include "gfx/gfx_win32.h"
#include "gfx/launch_ship_win32.h"
#include "gfx/present_win32.h"
#include "gfx/surface_win32.h"
#include "hud/activity.h"
#include "hud/canvas.h"
#include "hud/side_window_win32.h"
#include "platform/handles_win32.h"

namespace is::hud {

// ---- the window's canvas: hud::Canvas on one 8-bit image (Img::kScreen) and the source images
class ImageCanvas final : public Canvas {
public:
    gfx::ImagePtr screen;
    std::array<gfx::ImagePtr, static_cast<std::size_t>(Img::kCount)> src{};

    HDC dc(Img i) const {
        if (i == Img::kScreen) return screen ? gfx::surface_dc(*screen) : nullptr;
        const auto& p = src[static_cast<std::size_t>(i)];
        return p ? gfx::surface_dc(*p) : nullptr;
    }
    bool has(Img i) const override { return dc(i) != nullptr; }
    int width(Img i) const override {
        const auto& p = i == Img::kScreen ? screen : src[static_cast<std::size_t>(i)];
        return p ? p->width() : 0;
    }
    int height(Img i) const override {
        const auto& p = i == Img::kScreen ? screen : src[static_cast<std::size_t>(i)];
        return p ? p->height() : 0;
    }
    void create(Img, int, int) override {}
    // The brush of a call, made for it (empty for any other kind of brush).
    platform::UniqueBrush brush(const Brush& b) const {
        if (b.kind == Brush::Kind::kSolid && app::g.gfx)
            return platform::UniqueBrush(CreateSolidBrush(gfx::dc_colour(*app::g.gfx, b.colour)));
        if (b.kind == Brush::Kind::kChecker) return gfx::make_checker_brush();
        return {};
    }
    void pat_blt(Img d, int x, int y, int cx, int cy, std::uint32_t rop, const Brush& b) override {
        HDC h = dc(d);
        if (!h) return;
        const platform::UniqueBrush br = brush(b);
        const platform::SelectGuard selected(h, br.get());
        PatBlt(h, x, y, cx, cy, rop);
    }
    void bit_blt(Img d, int x, int y, int cx, int cy, Img s, int sx, int sy, std::uint32_t rop,
                 const Brush&) override {
        HDC a = dc(d), b = dc(s);
        if (a && b) BitBlt(a, x, y, cx, cy, b, sx, sy, rop);
    }
    void lines(Img d, const Pen& pen, const Point* p, int n) override {
        HDC h = dc(d);
        if (!h || n < 1 || !app::g.gfx) return;
        const COLORREF c = pen.is_stock ? (pen.stock == kWhitePen ? RGB(255, 255, 255) : RGB(0, 0, 0)) : pen.colour;
        const platform::UniquePen hp(CreatePen(PS_SOLID, 1, gfx::dc_colour(*app::g.gfx, c)));
        const platform::SelectGuard selected(h, hp.get());
        MoveToEx(h, p[0].x, p[0].y, nullptr);
        for (int i = 1; i < n; ++i) LineTo(h, p[i].x, p[i].y);
    }
    void rectangle(Img, const Pen&, const Brush&, int, int, int, int) override {}
    void set_pixel(Img d, int x, int y, Colour c) override {
        if (HDC h = dc(d); h && app::g.gfx) SetPixel(h, x, y, gfx::dc_colour(*app::g.gfx, c));
    }
    bool is_black(Img d, int x, int y) const override {
        HDC h = dc(d);
        return h && GetPixel(h, x, y) == RGB(0, 0, 0);
    }
    void stretch_blt(Img d, int x, int y, int cx, int cy, Img s, int sx, int sy, int sw, int sh,
                     std::uint32_t rop, const Brush& br = Brush::none()) override {
        HDC a = dc(d), b = dc(s);
        if (!a || !b) return;
        const platform::UniqueBrush hb = brush(br);
        // seg13:0x5cc6's SelectObject (pool 2); put back at the end, seg13:0x60e6-0x60f2.
        const platform::SelectGuard selected(a, hb.get());
        const int mode = SetStretchBltMode(a, COLORONCOLOR);  // seg13:0x5c98
        StretchBlt(a, x, y, cx, cy, b, sx, sy, sw, sh, rop);
        SetStretchBltMode(a, mode);
    }
    void frame(Img, int, int, int, int, int) override {}
    void font_text(int, int, Colour, int, int, const std::string&) override {}
    // TextOut in the HUD font DGROUP:0x90fe with SetTextAlign(0) and SetBkColor(0) on a DC whose
    // background mode stays OPAQUE [BYTES seg13:0x5251-0x5277]: black cells over the black strip
    // the painter has just blacked, so the port draws transparent [DESIGN].
    void text_out(Img d, int x, int y, unsigned align, Colour c, const std::string& text) override {
        HDC h = dc(d);
        if (!h || text.empty() || !app::g.gfx) return;
        // The DC's state comes back at the end, the borrowed font with it.
        const platform::SaveDcGuard saved(h);
        if (app::g.font) SelectObject(h, app::g.font.get());  // the program's font (app.h), borrowed
        SetBkMode(h, TRANSPARENT);
        SetTextAlign(h, align);
        SetTextColor(h, gfx::dc_colour(*app::g.gfx, c));
        const std::u16string u = fmt::cp1252_to_utf16(text);
        TextOutW(h, x, y, reinterpret_cast<const wchar_t*>(u.c_str()), static_cast<int>(u.size()));
    }
    void set_view(int, int, int, int) override {}
    void clear_view() override {}
};

// One window's canvas and the presenter that converts it onto the window. The canvas has the
// window's inside in game pixels, and the presenter draws each of them at the main window's
// factor (ADR 0006 decision 5).
struct WatchSurface {
    ImageCanvas canvas;
    std::unique_ptr<gfx::Presenter> presenter;
    int factor = 0;  // the factor the window was last sized at; 0 before the first

    bool ensure(HWND hwnd) {
        if (!app::g.gfx || !hwnd) return false;
        // The main window's factor changed (it was restored or maximised): the same inside again.
        if (factor != 0 && factor != side_factor() && canvas.screen)
            side_fit(hwnd, canvas.screen->width(), canvas.screen->height());
        factor = side_factor();
        const SIZE inside = side_inside(hwnd);
        if (!canvas.screen || canvas.screen->width() != inside.cx || canvas.screen->height() != inside.cy) {
            canvas.screen = app::g.gfx->create_image(inside.cx, inside.cy);  // black
        }
        return canvas.screen != nullptr;
    }
    void present(HWND hwnd, HDC dc, bool force) {
        if (!canvas.screen || !app::g.gfx) return;
        if (!presenter) presenter = std::make_unique<gfx::Presenter>();
        RECT rc{};
        GetClientRect(hwnd, &rc);
        presenter->present(dc, rc.right, rc.bottom, side_factor(), *canvas.screen, app::g.gfx->palettes().device(),
                           app::g.gfx->palettes().generation(), force);
    }
};

// The painters' host over the World, the HUD and the two windows; the bodies are in watch_win32.cpp.
class ProgramWatchHost final : public WatchHost {
public:
    ImageCanvas* canvas = nullptr;  // the canvas the cell's images go to

    bool window() const override;
    int ship_pool() const override;
    int player() const override;
    int last_ship() const override;
    int player_target_pool() const override;
    int player_target_rec() const override;
    int defenders() const override;
    DefenderWords defender(int k) const override;
    int object_state(int p, int r) const override;
    bool target_ok(int p, int r) const override;
    Mark& mark() override;
    void next_mark() override;
    void post_create() override;
    void post_paint() override;
    void set_title(const std::string& t) override;
    void destroy() override;
    std::uint32_t now() const override;
    int attitude(int a, int b) const override;
    int team(int s) const override;
    std::string team_name(int team) override;
    std::string attitude_words(int v) override;
    std::string lang(int id) override;
    bool monochrome() const override;
    void activity(int a, int r) override;
    void defender_activity(int r) override;
    const std::string& line1() const override;
    const std::string& line2() const override;
    void clear_lines() override;
    std::string name(int caps, int pool, int rec, int mode) override;
    std::string pilot_name(int s) override;
    bool cell(int p, int r, CellInputs& out) override;
    bool fragment(int k) override;
    int rand() override { return app::g.rng.rand(); }
    void cell_drawn() override;
    int client_width() const override;

private:
    static TargetValidity validity();
};

std::unique_ptr<ActivityHost> make_activity_host();  // the texts' host (watch_win32.cpp)
// seg3:0x1d0a(a, ship, mode) for the command line (modes 0 and 1): the text it leaves in
// DGROUP:0x8630 (watch_win32.cpp).
std::string command_line_activity(int a, int ship, int mode);

// HudModule::watch. No constructor written by hand (module_win32.h).
struct WatchWindows {
    WatchLinks links;
    // The DGROUP words of the two windows.
    HWND watch = nullptr;            // DGROUP:0x95fc
    HWND smart = nullptr;            // DGROUP:0x95fe
    HMENU smart_sys_menu = nullptr;  // IS_SMART's system menu (GetSystemMenu): the window's
    WatchState state;
    ActivityState text;  // DGROUP:0x8694 / 0x86d0 and the other text buffers
    Mark mark_fallback;  // the watch mark before the HUD exists [DESIGN]
    // DGROUP:0x1ddc ... 0x1de2 (WatchLeft, WatchTop, WatchRight, the bottom CopyRect stores) and
    // DGROUP:0x1dec / 0x1dee (SmLeft, SmTop), read from the INI at first use [BYTES seg6:0x1c2-0x2a4].
    RECT watch_rect{};
    int smart_left = 0, smart_top = 0;
    bool keys_read = false;
    WatchKeys keys;
    bool watch_registered = false, smart_registered = false;
    WatchSurface watch_surface, smart_surface;
    std::unique_ptr<ActivityHost> activity_host = make_activity_host();
    ProgramWatchHost host;
};
WatchWindows& watch_windows_state();

}  // namespace is::hud
#endif
