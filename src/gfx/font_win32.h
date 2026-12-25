// The drawing of the bitmap font (ordinal 33), the frame (ordinal 34) and the bar (ordinal 35);
// font.h has the character map and the layout. Win32 only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include <string>

#include "gfx/font.h"

namespace is::gfx {

class Surface;

// Ordinal 33 on `hdc` with the font bitmap `alphabet` (a monochrome Surface; nothing is drawn
// when it is empty, where the original reads a zero handle): per cell a StretchBlt of glyph
// (18 * cell, 0, 18, 20) to (cx, y, cell_w, cell_h) with MERGECOPY and a solid brush of `brush`
// (a COLORREF the DC resolves; pass it through gfx::dc_colour), PatBlt BLACKNESS for blanks,
// SetStretchBltMode(hdc, COLORONCOLOR) left set [BYTES ISPACE.DLL seg8:0x3b1-0x59d].
void draw_font_text(HDC hdc, const Surface& alphabet, int cell_w, int cell_h, int align,
                    COLORREF brush, int x, int y, const std::string& text);
// Ordinal 34: the bevelled frame of style 0-3 [BYTES ISPACE.DLL seg8:0x5ac-0x71a]. `rgb`
// resolves a plain RGB COLORREF for the DC (gfx::dc_colour).
using ColourFn = COLORREF (*)(COLORREF, const void* ctx);
void draw_frame(HDC hdc, int x, int y, int w, int h, int style, ColourFn rgb, const void* ctx);
// Ordinal 35: the bevelled bar filled to value percent [BYTES ISPACE.DLL seg8:0x768-0xa26].
void draw_bar(HDC hdc, int x, int y, int w, int h, int value, ColourFn rgb, const void* ctx);

}  // namespace is::gfx
#endif
