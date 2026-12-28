// The renderer on GDI (gfx_win32.h), and both builds' Gfx::blacken.
#include "gfx/gfx.h"

#ifdef _WIN32
#include "gfx/gfx_win32.h"

#include "gfx/font_win32.h"
#include "gfx/present_win32.h"
#include "platform/handles_win32.h"
#include "platform/text_win32.h"

namespace is::gfx {

void Gfx::blacken() {
    if (surface_.empty()) return;
    PatBlt(surface_dc(surface_), 0, 0, surface_.width(), surface_.height(), BLACKNESS);
}

// seg10:0x39a8 -> ordinal 2 with id -1000 and gap 6 -> ISPACE.DLL seg5:0x17c2 (ispace.md
// "Logo strip") [BYTES ISPACE.DLL seg5:0x17f5 seg5:0x1869 seg5:0x18bb seg5:0x18ea seg5:0x1946
// seg5:0x19dd seg5:0x1a3c seg5:0x1a9e seg5:0x1aff].
ImagePtr logo_strip(Gfx& g) {
    constexpr int gap = 6, c = 40;
    ImagePtr ring = g.load_graphic(220, 3, -1);
    ImagePtr cells = g.load_graphic(221, 3, -1);
    ImagePtr m = g.mask(*cells);
    ImagePtr strip = g.create_image(14 * c + 15 * gap, c + 2 * gap);
    HDC d = surface_dc(*strip);
    PatBlt(d, 0, 0, strip->width(), strip->height(), BLACKNESS);
    for (int i = 0; i < 14; ++i)
        BitBlt(d, (gap + c) * i + gap, gap, c, c, surface_dc(*ring), 0, 0, SRCCOPY);
    const auto put = [&](int x, int src_cell) {
        BitBlt(d, x, gap, c, c, surface_dc(*m), c * src_cell, 0, SRCAND);
        BitBlt(d, x, gap, c, c, surface_dc(*cells), c * src_cell, 0, SRCPAINT);
    };
    for (int k = 0; k < 4; ++k) {
        put((gap + c) * (k + 1) + gap, k);
        // turned 180 degrees: negative extents from (46(9 - k) + 45, 45)
        const int x = (gap + c) * (9 - k) + gap + c - 1;
        StretchBlt(d, x, gap + c - 1, -c, -c, surface_dc(*m), c * k, 0, c, c, SRCAND);
        StretchBlt(d, x, gap + c - 1, -c, -c, surface_dc(*cells), c * k, 0, c, c, SRCPAINT);
    }
    put(gap * 6 + 200, 4);
    for (int k = 0; k < 4; ++k) put((gap + c) * (k + 10) + gap, k + 5);
    return strip;
}

int text_extent(HDC dc, HFONT font, const std::string& cp1252) {
    if (!dc || cp1252.empty()) return 0;
    const platform::SelectGuard selected(dc, font);
    const std::wstring w = platform::widen(cp1252);
    SIZE sz{};
    GetTextExtentPoint32W(dc, w.c_str(), static_cast<int>(w.size()), &sz);
    return sz.cx;
}

void font_text(Gfx& g, int font, int align, std::uint32_t colour, int x, int y, const std::string& text) {
    FontCell cell;
    if (!font_cell_size(font, &cell) || !g.alphabet() || g.surface().empty()) return;
    draw_font_text(surface_dc(g), *g.alphabet(), cell.w, cell.h, align, dc_colour(g, colour), x, y, text);
}

void draw_frame(Gfx& g, int x, int y, int w, int h, int style) {
    if (!g.surface().empty()) draw_frame(surface_dc(g), x, y, w, h, style, resolve_dc_colour, &g);
}

void draw_bar(Gfx& g, int x, int y, int w, int h, int value) {
    if (!g.surface().empty()) draw_bar(surface_dc(g), x, y, w, h, value, resolve_dc_colour, &g);
}

bool present_dc(Gfx& g, HDC dc, int client_w, int client_h, bool force) {
    return g.presenter()->present(dc, client_w, client_h, g.factor(), g.surface(), g.palettes().device(),
                                  g.palettes().generation(), force);
}

bool present(Gfx& g, HWND hwnd, bool force) {
    if (!hwnd || g.surface().empty() || IsIconic(hwnd)) return false;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    // The child controls (the HUD scrollbar) are clipped out: they paint themselves over the
    // presented surface (ADR 0013 decision 5 and Consequences) [DESIGN].
    const platform::WindowDc dc(hwnd, GetDCEx(hwnd, nullptr, DCX_CACHE | DCX_CLIPCHILDREN));
    if (!dc) return false;
    return present_dc(g, dc.get(), rc.right, rc.bottom, force);
}

}  // namespace is::gfx

#else  // the host

#include <cstring>

namespace is::gfx {

void Gfx::blacken() {
    if (surface_.empty()) return;
    std::memset(surface_.pixels(), 0, static_cast<std::size_t>(surface_.stride()) * surface_.height());
}

}  // namespace is::gfx
#endif
