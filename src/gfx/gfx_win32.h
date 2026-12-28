// The renderer's GDI side: the surface's DC, the colours GDI gets, the logo strip, the font, frame
// and bar on the surface, and the presents. Free functions over the portable Gfx (gfx.h). Win32
// only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include <cstdint>
#include <string>

#include "gfx/gfx.h"
#include "gfx/surface_win32.h"

namespace is::gfx {

// DGROUP:0x13dc: the renderer's surface. Looked up at every use: a resize makes a new surface.
inline HDC surface_dc(const Gfx& g) { return surface_dc(g.surface()); }
// The same for a caller that may run before the renderer: null without one or while its surface is
// empty.
inline HDC surface_dc_or_null(const Gfx* g) { return g && !g->surface().empty() ? surface_dc(*g) : nullptr; }
// DIBINDEX(n), n the index the colour takes on the 8-bit display (gfx.h COLOURS).
inline COLORREF dc_colour(const Gfx& g, COLORREF c) {
    return 0x10FF0000u | static_cast<COLORREF>(g.colour_index(c));
}
// dc_colour as the resolver of font_win32.h draw_frame and draw_bar; gfx is the Gfx.
inline COLORREF resolve_dc_colour(COLORREF c, const void* gfx) {
    return dc_colour(*static_cast<const Gfx*>(gfx), c);
}
ImagePtr logo_strip(Gfx& g);  // seg10:0x39a8
// PatBlt(BLACKNESS) of a rectangle; nothing without a DC.
inline void black_rect(HDC dc, int x, int y, int w, int h) {
    if (dc) PatBlt(dc, x, y, w, h, BLACKNESS);
}
// The width of a cp1252 text in `font`, which is in the DC for the call only; 0 without a DC or a
// text.
int text_extent(HDC dc, HFONT font, const std::string& cp1252);
// Onto the surface, seg10:0x94c4, seg10:0x949c and seg10:0x6d52; nothing while it is empty.
void font_text(Gfx& g, int font, int align, std::uint32_t colour, int x, int y, const std::string& text);
void draw_frame(Gfx& g, int x, int y, int w, int h, int style);
void draw_bar(Gfx& g, int x, int y, int w, int h, int value);
// The surface to the window's client area, or to a DC of it: true when it drew (present_win32.h).
bool present(Gfx& g, HWND hwnd, bool force);
bool present_dc(Gfx& g, HDC dc, int client_w, int client_h, bool force);

}  // namespace is::gfx
#endif
