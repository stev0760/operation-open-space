// The IS_ICON column window (icon_column_win32.h). Win32 only: the host build compiles this file
// empty.
//
// The column draws into its own 8-bit index image with the GDI calls of seg7:0x64ac and
// seg13:0x5c22 (the strip DGROUP:0x3a02 is an index image too, ADR 0007 decision 2), and the
// image is converted through the game palette onto the window, as the main surface is (ADR
// 0007 decision 3) [DESIGN]. The image has the inside the original's window has under its own
// frame, and the window shows it at the main window's factor under whatever frame this system
// draws (ADR 0006 decisions 5 and 7, side_window_win32.h).
#ifdef _WIN32
#include "hud/icon_column_win32.h"
#include "hud/wave_win32.h"

#include <memory>
#include <optional>
#include <string>

#include "app/app.h"
#include "gfx/gfx_win32.h"
#include "gfx/present_win32.h"
#include "gfx/surface_win32.h"
#include "hud/cell_view_win32.h"
#include "hud/focus_win32.h"
#include "hud/icon_column_state_win32.h"
#include "hud/side_window_win32.h"
#include "hud/target.h"
#include "hud/watch.h"
#include "platform/handles_win32.h"
#include "shell/game_state.h"
#include "world/hooks.h"
#include "world/world.h"

namespace is::hud {

namespace {

using app::g;

constexpr const wchar_t* kClass = L"IS_ICON";  // DGROUP:0x52d / DGROUP:0xb99
constexpr UINT kScaleItem = 0xf0;               // the appended "1/2x Scale" item

int vscale() { return g.keys.vscale; }  // DGROUP:0xb6e

void read_position() {
    IconColumn& column = icon_column();
    if (column.position_read) return;
    column.position_read = true;
    // seg6:0x205-0x245: IconLeft (screen width - 48) and IconTop (0) [BYTES seg6:0x205
    // seg6:0x245]; the 48 are game pixels, so that the column stands at the screen's edge at
    // every factor (ADR 0006 decision 7).
    column.left = g.screen_cx - 48 * side_factor();
    column.top = 0;
    if (g.ini) {
        column.left = g.ini->get_int(settings::kGameSection, "IconLeft", column.left);
        column.top = g.ini->get_int(settings::kGameSection, "IconTop", 0);
    }
}

// seg7:0x63b6(menu, item, check, text): the "1/2x Scale" check.
void check_scale() {
    if (!icon_column().sys_menu) return;
    ModifyMenuW(icon_column().sys_menu, kScaleItem,
                MF_BYCOMMAND | MF_STRING | (vscale() ? MF_CHECKED : MF_UNCHECKED), kScaleItem, L"1/2x Scale");
}

// The pixels of the column's image for its glints.
class DcPixels final : public CellPixels {
public:
    explicit DcPixels(HDC dc) : dc_(dc) {}
    bool black(int x, int y) const override { return GetPixel(dc_, x, y) == RGB(0, 0, 0); }
    void set(int x, int y, Colour c) override {
        if (g.gfx) SetPixel(dc_, x, y, gfx::dc_colour(*g.gfx, c));
    }

private:
    HDC dc_ = nullptr;  // borrowed from the image
};

// One cell: seg13:0x5a6a(hdc, 0, 46i + 4, 0, i, i + 3, flag, VScale) on the column's image.
void draw_row(HDC dc, int i, int flag) {
    const std::optional<IconRow> row = icon_row(world::current(), program_cell_view(), i, flag, vscale());
    if (!row) return;
    const CellInputs& in = row->in;
    const GlintPlace& glint_at = row->glint;
    Glint& glint = icon_column().glint[static_cast<std::size_t>(i)];
    const CellPlan p = plan_cell(in, glint.count);
    DcPixels pixels(dc);
    if (p.clear) PatBlt(dc, p.clear_x, p.clear_y, p.clear_size, p.clear_size, BLACKNESS);
    if (p.glint) erase_glint(glint, in.motion, glint_at, pixels);  // [BYTES seg13:0x5b2f]
    if (p.picture) {
        // The icon strip, slot 13 at the World's Size, or a burning icon's own image, slot 14 + i
        // (hud/icon_images.h) [BYTES seg13:0x5d5b-0x5d9b].
        if (const gfx::ImagePtr image = world::slot_image(world::current(), p.slot)) {
            SetStretchBltMode(dc, COLORONCOLOR);  // seg13:0x5c98
            StretchBlt(dc, p.dx, p.dy, p.dw, p.dh, gfx::surface_dc(*image), p.sx, p.sy, p.sw, p.sh, SRCCOPY);
        }
    }
    // A shattered icon's four quarters [BYTES seg13:0x5f49-0x6057].
    if (p.sub_cells) {
        for (const CellPlan::SubCell& q : p.subs) {
            if (!q.draw) {
                PatBlt(dc, q.x, q.y, q.side, q.side, BLACKNESS);  // seg13:0x604b
            } else if (gfx::ImagePtr f = fragment_image(q.frag)) {
                SetStretchBltMode(dc, COLORONCOLOR);
                StretchBlt(dc, q.x, q.y, q.side, q.side, gfx::surface_dc(*f), p.frag_sx, p.frag_sx, p.frag_size, p.frag_size,
                           SRCCOPY);  // seg13:0x5ffe
            }
        }
    }
    if (p.glint) move_glint(glint, in.motion, glint_at, pixels, [] { return g.rng.rand(); });  // [BYTES seg13:0x5c14]
}

// Converts the image onto the window (ADR 0007 decision 3).
void present(HDC wdc) {
    IconColumn& column = icon_column();
    if (!column.image || !g.gfx) return;
    if (!column.presenter) column.presenter = std::make_unique<gfx::Presenter>();
    RECT rc{};
    GetClientRect(column.window, &rc);
    column.presenter->present(wdc, rc.right, rc.bottom, side_factor(), *column.image, g.gfx->palettes().device(),
                              g.gfx->palettes().generation(), true);
}

// The column's inside for the rows it has: the original's 50 >> VScale by SM_CYCAPTION + 46 rows
// + 6, or 23 rows + 3 [BYTES seg7:0x62d5-0x6329], under the original's frame (watch.h).
SIZE column_inside() {
    return SIZE{column_inside_width(vscale()), column_inside_height(world::current().icons_c, vscale())};
}

bool ensure_image() {
    IconColumn& column = icon_column();
    if (!g.gfx || !column.window) return false;
    // The main window's factor changed (it was restored or maximised): the same inside again.
    if (column.factor != 0 && column.factor != side_factor()) {
        const SIZE inside = column_inside();
        side_fit(column.window, inside.cx, inside.cy);
    }
    column.factor = side_factor();
    const SIZE inside = side_inside(column.window);
    if (!column.image || column.image->width() != inside.cx || column.image->height() != inside.cy)
        column.image = g.gfx->create_image(inside.cx, inside.cy);
    return column.image != nullptr;
}

// seg7:0x64ac(hdc, flag, row) on the image: every row for row = -1. Returns 0 when the wave
// has no icon column (DGROUP:0x91fc = 0) [BYTES seg7:0x64b9-0x65a3].
int paint_rows(int flag, int row) {
    if (!icon_column().window) return 1;  // seg7:0x64b9-0x64c3
    if (ensure_image()) {
        HDC dc = gfx::surface_dc(*icon_column().image);
        if (row == -1) {
            for (int i = 0; i < world::current().icons_c; ++i) draw_row(dc, i, flag);  // seg7:0x6500-0x653a
        } else {
            draw_row(dc, row, flag);  // seg7:0x653c-0x6561
        }
    }
    return world::current().icons_b != 0 ? 1 : 0;  // seg7:0x658e
}

LRESULT CALLBACK handle_column(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    app::paint_follows(hwnd, msg, wp, lp);
    switch (msg) {
    case WM_CREATE:  // seg7:0x61bf-0x6210
        icon_column().window = hwnd;
        icon_column().sys_menu = GetSystemMenu(hwnd, FALSE);
        AppendMenuW(icon_column().sys_menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(icon_column().sys_menu, MF_STRING, kScaleItem, L"1/2x Scale");  // DGROUP:0xb80
        check_scale();
        DrawMenuBar(hwnd);
        return 0;
    case WM_MOVE: {  // seg7:0x62a1-0x62d3
        IconColumn& column = icon_column();
        RECT r{};
        GetWindowRect(hwnd, &r);
        if (r.left != column.left || r.top != column.top) {
            // CopyRect into DGROUP:0x1de4 and DGROUP:0x8fee = 1; seg6:0x33e writes IconLeft and
            // IconTop back at exit (shell::write_window_keys).
            column.left = r.left;
            column.top = r.top;
            g.keys.icon_left = column.left;
            g.keys.icon_top = column.top;
            g.keys.icon_dirty = true;
        }
        // seg7:0x6273: SetActiveWindow(main). The main window's reactivation runs the emulated
        // WM_QUERYNEWPALETTE (ADR 0007 decision 5) [BYTES seg7:0x6273 seg2:0x5cb].
        reactivate_main();
        return 0;
    }
    case WM_SETFOCUS:  // seg7:0x6298: DGROUP:0x8f68 = 1
        g.running = true;
        return 0;
    case WM_PAINT: {  // seg7:0x632b-0x6392
        InvalidateRect(hwnd, nullptr, TRUE);
        int more = 1;
        {
            // EndPaint at the block's end, before the window may go.
            const platform::PaintDc paint(hwnd);
            if (!app::begins_paint(hwnd)) {
                if (ensure_image()) present(paint.get());
            } else if (ensure_image()) {
                const gfx::Surface& image = *icon_column().image;
                PatBlt(gfx::surface_dc(image), 0, 0, image.width(), image.height(), BLACKNESS);  // seg7:0x6365
                more = paint_rows(1, -1);                                      // seg7:0x6372
                present(paint.get());
            }
        }
        if (more == 0) icon_column_destroy();  // seg7:0x638f
        return 0;
    }
    case WM_ERASEBKGND:  // the class brush BLACK_BRUSH; the paint covers the client [DESIGN]
        return 1;
    case WM_CLOSE:  // seg7:0x6394-0x63a4
        icon_column_destroy();
        return 0;
    case WM_GETMINMAXINFO: {  // seg7:0x62d5-0x6329: a fixed size
        auto* mm = reinterpret_cast<MINMAXINFO*>(lp);
        const SIZE inside = column_inside();
        const SIZE fixed = side_outer(hwnd, inside.cx, inside.cy);
        mm->ptMinTrackSize.x = mm->ptMaxTrackSize.x = fixed.cx;
        mm->ptMinTrackSize.y = mm->ptMaxTrackSize.y = fixed.cy;
        return 0;
    }
    case WM_SYSCOMMAND:  // seg7:0x6213-0x627f
        if ((wp & 0xfff0) == kScaleItem) {
            g.keys.vscale = g.keys.vscale < 1 ? 1 : 0;  // seg7:0x622a-0x6233: DGROUP:0xb6e
            check_scale();
            RECT r{};
            GetWindowRect(hwnd, &r);
            MoveWindow(hwnd, r.left, r.top, r.right - r.left, r.bottom - r.top, TRUE);
            reactivate_main();  // seg7:0x6273
            return 0;
        }
        if ((wp & 0xfff0) == SC_CLOSE) g.keys.icon_wnd = 0;  // seg7:0x627f: DGROUP:0x8f72 = 0
        return DefWindowProcW(hwnd, msg, wp, lp);
    case WM_DESTROY:
        if (icon_column().window == hwnd) icon_column().window = nullptr;
        icon_column().sys_menu = nullptr;
        return 0;
    default: break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK column_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    return app::guarded_proc(handle_column, hwnd, msg, wp, lp);
}

}  // namespace

// seg7:0x641a [BYTES seg7:0x6427-0x649f].
void icon_column_create() {
    IconColumn& column = icon_column();
    if (column.window || world::current().icons_b == 0 || !g.main) {  // seg7:0x6427-0x643a (DGROUP:0xa7c: the HUD's)
        if (!column.window) app::log("hud: seg7:0x641a: no icon column (DGROUP:0x91fc " +
                                     std::to_string(world::current().icons_b) +
                                     (column.window ? ", it exists" : "") + ")");
        reactivate_main();
        return;
    }
    register_icon_column(g.instance);
    // seg7:0x643c-0x646c writes the rows' marks {2, 46i + 2, i, 0} (origin, record, pool 0), which
    // target.h icon_row works out for each drawing, and nothing of their glints [DESIGN].
    read_position();
    // CreateWindow("IS_ICON", "", 0x10CC0000, IconLeft, IconTop, 50, 150, main, 0) [BYTES
    // seg7:0x646e-0x6496]: visible, captioned, a system menu and a sizing frame; an owned
    // top-level window. Its activation takes it from main, and seg7:0x649b gives it back
    // [BYTES seg7:0x649b]. WM_GETMINMAXINFO holds it at the size of its rows: that size at once,
    // then by the frame the window got (ADR 0006 decision 7).
    const SIZE inside = column_inside();
    const SIZE outer = side_outer(nullptr, inside.cx, inside.cy);
    HWND h = CreateWindowExW(0, kClass, L"", kSideStyle, column.left, column.top, outer.cx, outer.cy, g.main, nullptr,
                             g.instance, nullptr);
    if (h) side_fit(h, inside.cx, inside.cy);
    app::log(h ? "hud: seg7:0x641a: IS_ICON at (" + std::to_string(column.left) + ", " + std::to_string(column.top) +
                     "), " + std::to_string(world::current().icons_c) + " rows"
               : "hud: seg7:0x641a: CreateWindow(IS_ICON) failed, error " + std::to_string(GetLastError()));
    reactivate_main();  // seg7:0x649b
    // On the original's Windows the visible window's creation activated it and this call gave
    // the activation back to main. On a 256-colour display that reactivation brought
    // WM_QUERYNEWPALETTE, whose handler erased the client; the Wine oracle shows that erase
    // at every activation (wave-0001 shots 05-12, the bare display), the real machine does not
    // (win98-0001, the full display from the wave start), and the port draws nothing on an
    // activation (ADR 0007 decision 5, ADR 0013 decision 3) [ORACLE win98-0001] [ORACLE
    // wave-0001] [DESIGN]. The status display seg11:0x3cc2 drew before the post stands.
}

void register_icon_column(HINSTANCE instance) {
    if (icon_column().registered) return;
    // The program registers the seven classes at start-up with DefWindowProc for the windows
    // that come later (src/app/main.cpp register_classes); the column registers IS_ICON again
    // with its procedure, as src/nav does for IS_NAV [DESIGN].
    UnregisterClassW(kClass, instance);
    // seg6:0x152b-0x1579: style 3, seg7:0x6184, LoadIcon("GAME"), no cursor, BLACK_BRUSH.
    WNDCLASSW wc{};
    wc.style = CS_VREDRAW | CS_HREDRAW;
    wc.lpfnWndProc = column_proc;
    wc.hInstance = instance;
    wc.hIcon = g.icon.get();  // the program's icon (app.h), borrowed by the class
    wc.hCursor = nullptr;
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = kClass;
    icon_column().registered = RegisterClassW(&wc) != 0;
    if (!icon_column().registered) app::log("hud: RegisterClass(IS_ICON) failed, error " + std::to_string(GetLastError()));
}

void icon_column_row(int rec) {
    if (!icon_column().window) return;
    // seg7:0x64ac(0, 1, rec): GetDC(DGROUP:0x9458), the row, ReleaseDC; DGROUP:0x91fc = 0 then
    // destroys the window (seg7:0x659e).
    const int more = paint_rows(1, rec);
    if (const platform::WindowDc dc(icon_column().window); dc) present(dc.get());  // released before the window may go
    if (more == 0) icon_column_destroy();
}

void icon_column_rows_tick() {
    if (!icon_column().window) return;
    const int more = paint_rows(0, -1);
    if (const platform::WindowDc dc(icon_column().window); dc) present(dc.get());  // released before the window may go
    if (more == 0) icon_column_destroy();
}

void icon_column_destroy() {
    if (!icon_column().window) return;  // seg7:0x63fc
    HWND h = icon_column().window;
    icon_column().window = nullptr;  // seg7:0x640c
    DestroyWindow(h);
}

bool icon_column_exists() { return icon_column().window != nullptr; }

}  // namespace is::hud
#endif
