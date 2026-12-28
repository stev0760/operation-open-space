// The font, frame and bar on GDI (font_win32.h). Win32 only: the host build compiles this file
// empty.
#ifdef _WIN32
#include "gfx/font_win32.h"

#include "gfx/surface_win32.h"
#include "platform/handles_win32.h"

namespace is::gfx {

void draw_font_text(HDC hdc, const Surface& alphabet, int cell_w, int cell_h, int align,
                    COLORREF brush, int x, int y, const std::string& text) {
    if (alphabet.empty()) return;
    const platform::UniqueBrush b(CreateSolidBrush(brush));
    const platform::SelectGuard selected(hdc, b.get());  // out of hdc before b is deleted
    // The original selects ALPHABET into its own memory DC; the port's bitmap stays in its DC.
    HDC mdc = surface_dc(alphabet);
    SetStretchBltMode(hdc, COLORONCOLOR);  // never restored [BYTES ISPACE.DLL seg8:0x3f2]
    for (const GlyphPlace& g : font_layout(text, align, x, cell_w)) {
        if (g.cell == kCellBlank)
            PatBlt(hdc, g.x, y, cell_w, cell_h, BLACKNESS);
        else
            StretchBlt(hdc, g.x, y, cell_w, cell_h, mdc, kGlyphWidth * g.cell, 0, kGlyphWidth,
                       kGlyphHeight, MERGECOPY);
    }
}

namespace {
void line(HDC hdc, COLORREF c, const POINT* pts, int n) {
    const platform::UniquePen pen(CreatePen(PS_SOLID, 1, c));
    const platform::SelectGuard selected(hdc, pen.get());
    MoveToEx(hdc, pts[0].x, pts[0].y, nullptr);
    for (int i = 1; i < n; ++i) LineTo(hdc, pts[i].x, pts[i].y);
}
void fill(HDC hdc, HBRUSH br, int x, int y, int w, int h) {  // `br` is the caller's
    const platform::SelectGuard selected(hdc, br);
    PatBlt(hdc, x, y, w, h, PATCOPY);
}
}  // namespace

void draw_frame(HDC hdc, int x, int y, int w, int h, int style, ColourFn rgb, const void* ctx) {
    // style: brush, pen 1 grey (right and bottom), pen 2 grey (top and left, -1 none)
    int fill_stock = 0, g1 = 0, g2 = 0;
    switch (style) {
    case 0:
        fill_stock = BLACK_BRUSH;
        g1 = 0xc0;
        g2 = -1;
        break;
    case 1:
        // clang-format off
    case 2: fill_stock = LTGRAY_BRUSH; g1 = 0x00; g2 = 0xff; break;
    case 3: fill_stock = LTGRAY_BRUSH; g1 = 0xff; g2 = 0x80; break;
    // clang-format on
    default: return;  // the original uses uninitialised objects above 3 [DESIGN]
    }
    // The stock brushes are plain RGB colours: black, and RGB(192, 192, 192).
    const COLORREF fc = fill_stock == BLACK_BRUSH ? RGB(0, 0, 0) : RGB(0xc0, 0xc0, 0xc0);
    {
        const platform::UniqueBrush br(CreateSolidBrush(rgb(fc, ctx)));
        fill(hdc, br.get(), x, y, w, h);
    }
    const POINT p1[3] = {{x + w, y}, {x + w, y + h}, {x, y + h}};
    line(hdc, rgb(RGB(g1, g1, g1), ctx), p1, 3);
    if (g2 >= 0) {
        const POINT p2[3] = {{x + w, y}, {x, y}, {x, y + h}};
        line(hdc, rgb(RGB(g2, g2, g2), ctx), p2, 3);
    }
    if (style == 2) {
        const POINT p3[2] = {{x, y + h}, {x + w, y + h}};
        line(hdc, rgb(0x808080, ctx), p3, 2);
    }
}

void draw_bar(HDC hdc, int x, int y, int w, int h, int value, ColourFn rgb, const void* ctx) {
    const int fw = bar_fill_width(w, value);
    PatBlt(hdc, x - 2, y + h + 1, w + 4, 1, WHITENESS);
    PatBlt(hdc, x + w + 1, y - 2, 1, h + 3, WHITENESS);
    {
        const platform::UniqueBrush dark(CreateSolidBrush(rgb(RGB(0x40, 0x40, 0x40), ctx)));  // DKGRAY_BRUSH
        fill(hdc, dark.get(), x - 2, y - 2, 1, h + 3);
        fill(hdc, dark.get(), x - 1, y - 2, w + 2, 1);
    }
    PatBlt(hdc, x + fw, y, w - fw, h, BLACKNESS);
    if (fw == 0) return;
    const COLORREF green = rgb(0x0000FF00, ctx), yellow = rgb(0x0000FFFF, ctx),
                   dkgreen = rgb(0x00008000, ctx);
    {
        const platform::UniqueBrush b(CreateSolidBrush(green));
        fill(hdc, b.get(), x + 3, y + 3, fw - 6, h - 6);
    }
    {
        const platform::UniqueBrush b(CreateSolidBrush(yellow));
        fill(hdc, b.get(), x, y, fw, 3);
        fill(hdc, b.get(), x, y, 3, h);
    }
    {
        const platform::UniqueBrush b(CreateSolidBrush(dkgreen));
        fill(hdc, b.get(), x, y + h - 3, fw, 3);
        fill(hdc, b.get(), x + fw - 3, y, 3, h);
    }
    SetPixel(hdc, x, y + h - 3, yellow);
    SetPixel(hdc, x, y + h - 2, yellow);
    SetPixel(hdc, x + 1, y + h - 3, yellow);
    SetPixel(hdc, x + fw - 3, y, yellow);
    SetPixel(hdc, x + fw - 2, y, yellow);
    SetPixel(hdc, x + fw - 3, y + 1, yellow);
}

}  // namespace is::gfx
#endif
