// Win32 only: the host build compiles this file empty.
#ifdef _WIN32
#include "hud/gdi_canvas.h"

#include <exception>

#include "formats/bytes.h"
#include "gfx/font_win32.h"
#include "gfx/gfx_win32.h"
#include "gfx/launch_ship_win32.h"
#include "gfx/ship_sheet.h"

namespace is::hud {

GdiCanvas::GdiCanvas(gfx::Gfx& gfx, std::function<HFONT()> font)
    : gfx_(gfx), font_(std::move(font)) {}

GdiCanvas::~GdiCanvas() = default;  // metal_ deleted, then the images freed

bool GdiCanvas::load(std::string* why) {
    try {
        set_image(Img::kMetal, gfx_.load_bitmap("METAL"));      // seg11:0x4f: DGROUP:0x5032
        set_image(Img::kLamps, gfx_.load_graphic(0xfa, 0, -1));  // seg11:0x61: DGROUP:0x5034
        set_image(Img::kButton, gfx_.load_graphic(0xf0, 0, -1)); // seg11:0x73: DGROUP:0x5036
        set_image(Img::kTiles, gfx_.load_graphic(0x2d, 0, -1));  // seg11:0x89: DGROUP:0x5044
        // seg11:0x94-0xa8: graphic 260 in mode 0 at 8 bits per pixel (DGROUP:0x90f0 != 0).
        set_image(Img::kFuelBar, gfx_.load_graphic(0x104, 0, -1));
        set_image(Img::kDigital, gfx_.load_bitmap("DIGITAL"));  // seg11:0xb7: DGROUP:0x5038
        set_image(Img::kSystems, gfx_.load_bitmap("SYSTEMS"));  // seg11:0xd5: DGROUP:0x5030
    } catch (const std::exception& x) {
        if (why) *why = x.what();
        return false;
    }
    metal_.reset();  // a brush of an earlier load goes first
    metal_ = platform::UniqueBrush(
        CreatePatternBrush(gfx::surface_bitmap(*images_[static_cast<std::size_t>(Img::kMetal)])));  // seg11:0xe9
    if (!metal_) {
        if (why) *why = "CreatePatternBrush(METAL) failed";
        return false;
    }
    return true;
}

void GdiCanvas::set_image(Img img, gfx::ImagePtr image) {
    images_[static_cast<std::size_t>(img)] = std::move(image);
}

HDC GdiCanvas::dc(Img img) const {
    if (img == Img::kScreen) return gfx_.surface().empty() ? nullptr : gfx::surface_dc(gfx_);
    const auto& p = images_[static_cast<std::size_t>(img)];
    return p ? gfx::surface_dc(*p) : nullptr;
}

bool GdiCanvas::has(Img img) const {
    if (img == Img::kScreen) return !gfx_.surface().empty();
    return images_[static_cast<std::size_t>(img)] != nullptr;
}

int GdiCanvas::width(Img img) const {
    if (img == Img::kScreen) return gfx_.logical_width();
    const auto& p = images_[static_cast<std::size_t>(img)];
    return p ? p->width() : 0;
}

int GdiCanvas::height(Img img) const {
    if (img == Img::kScreen) return gfx_.logical_height();
    const auto& p = images_[static_cast<std::size_t>(img)];
    return p ? p->height() : 0;
}

void GdiCanvas::create(Img img, int w, int h) {
    if (img == Img::kScreen) return;
    set_image(img, gfx_.create_image(w, h));  // CreateCompatibleBitmap: black
}

platform::MaybeOwnedBrush GdiCanvas::make_brush(const Brush& b) const {
    switch (b.kind) {
    case Brush::Kind::kSolid: return platform::UniqueBrush(CreateSolidBrush(gfx::dc_colour(gfx_, b.colour)));
    case Brush::Kind::kStock:
        if (b.stock == kNullBrush)
            return platform::MaybeOwnedBrush::borrowed(static_cast<HBRUSH>(GetStockObject(NULL_BRUSH)));
        // The stock brushes are plain RGB colours; the LTGRAY one is RGB(192, 192, 192), a
        // static colour (font_win32.cpp draw_frame does the same) [DESIGN ADR 0007].
        if (b.stock == kLtGrayBrush)
            return platform::UniqueBrush(CreateSolidBrush(gfx::dc_colour(gfx_, RGB(0xc0, 0xc0, 0xc0))));
        return platform::UniqueBrush(CreateSolidBrush(gfx::dc_colour(gfx_, RGB(0, 0, 0))));
    case Brush::Kind::kMetal: return platform::MaybeOwnedBrush::borrowed(metal_.get());  // the canvas's
    case Brush::Kind::kChecker:  // DGROUP:0x5eaa, made at each use as gfx/launch_ship_win32.h does [DESIGN]
        return gfx::make_checker_brush();
    case Brush::Kind::kNone: break;
    }
    return {};
}

platform::UniquePen GdiCanvas::make_pen(const Pen& p) const {
    if (p.is_stock)  // WHITE_PEN and BLACK_PEN are the static white and black [DESIGN ADR 0007]
        return platform::UniquePen(CreatePen(
            PS_SOLID, 1, gfx::dc_colour(gfx_, p.stock == kWhitePen ? RGB(255, 255, 255) : RGB(0, 0, 0))));
    return platform::UniquePen(CreatePen(PS_SOLID, 1, gfx::dc_colour(gfx_, p.colour)));
}

void GdiCanvas::pat_blt(Img dst, int x, int y, int w, int h, std::uint32_t rop,
                        const Brush& brush) {
    HDC d = dc(dst);
    if (!d) return;
    const platform::MaybeOwnedBrush b = make_brush(brush);
    const platform::SelectGuard selected(d, b.get());
    PatBlt(d, x, y, w, h, rop);
}

void GdiCanvas::bit_blt(Img dst, int x, int y, int w, int h, Img src, int sx, int sy,
                        std::uint32_t rop, const Brush& brush) {
    HDC d = dc(dst), s = dc(src);
    if (!d || !s) return;
    const platform::MaybeOwnedBrush b = make_brush(brush);
    const platform::SelectGuard selected(d, b.get());
    // A monochrome source maps through the destination's text (0) and background (1) colours;
    // the original's DCs had black and white [REF Win16 SDK BitBlt] [DESIGN ADR 0007].
    const COLORREF tc = SetTextColor(d, 0x10FF0000u | 0u);
    const COLORREF bc = SetBkColor(d, 0x10FF0000u | 255u);
    BitBlt(d, x, y, w, h, s, sx, sy, rop);
    SetTextColor(d, tc);
    SetBkColor(d, bc);
}

void GdiCanvas::lines(Img dst, const Pen& pen, const Point* p, int n) {
    HDC d = dc(dst);
    if (!d || n < 1) return;
    const platform::UniquePen hp = make_pen(pen);
    const platform::SelectGuard selected(d, hp.get());
    MoveToEx(d, p[0].x, p[0].y, nullptr);
    for (int i = 1; i < n; ++i) LineTo(d, p[i].x, p[i].y);
}

void GdiCanvas::rectangle(Img dst, const Pen& pen, const Brush& brush, int l, int t, int r,
                          int b) {
    HDC d = dc(dst);
    if (!d) return;
    const platform::UniquePen hp = make_pen(pen);  // the pen made first, then the brush
    const platform::MaybeOwnedBrush hb = make_brush(brush);
    // The pen selected first, then the brush; they come out in the reverse order (each puts back
    // a different kind of object, so no pixel depends on it), then the brush and the pen go.
    const platform::SelectGuard pen_selected(d, hp.get());
    const platform::SelectGuard brush_selected(d, hb.get());
    Rectangle(d, l, t, r, b);
}

void GdiCanvas::set_pixel(Img dst, int x, int y, Colour c) {
    if (HDC d = dc(dst)) SetPixel(d, x, y, gfx::dc_colour(gfx_, c));
}

// The fixed colour table of the index bitmaps has one black, index 0 (gfx/surface.h) [DESIGN ADR 0007].
bool GdiCanvas::is_black(Img dst, int x, int y) const {
    HDC d = dc(dst);
    return d && GetPixel(d, x, y) == RGB(0, 0, 0);
}

void GdiCanvas::stretch_blt(Img dst, int x, int y, int w, int h, Img src, int sx, int sy, int sw,
                            int sh, std::uint32_t rop, const Brush& brush) {
    HDC d = dc(dst), s = dc(src);
    if (!d || !s) return;
    const platform::MaybeOwnedBrush b = make_brush(brush);
    // seg13:0x5cc6's SelectObject (pool 2); put back at the end, seg13:0x60e6-0x60f2.
    const platform::SelectGuard selected(d, b.get());
    const int mode = SetStretchBltMode(d, COLORONCOLOR);  // seg13:0x5c98: mode 3
    StretchBlt(d, x, y, w, h, s, sx, sy, sw, sh, rop);
    SetStretchBltMode(d, mode);
}

void GdiCanvas::frame(Img dst, int x, int y, int w, int h, int style) {
    if (HDC d = dc(dst)) gfx::draw_frame(d, x, y, w, h, style, gfx::resolve_dc_colour, &gfx_);
}

void GdiCanvas::font_text(int font, int align, Colour c, int x, int y, const std::string& text) {
    if (text.empty()) return;
    gfx::font_text(gfx_, font, align, c, x, y, text);
}

void GdiCanvas::text_out(Img dst, int x, int y, unsigned align, Colour c,
                         const std::string& text) {
    text_in_font(dst, x, y, align, c, nullptr, text);
}

void GdiCanvas::opaque_text_out(Img dst, int x, int y, Colour c, Colour back, const std::string& text) {
    text_in_font(dst, x, y, kTaLeft, c, &back, text);
}

void GdiCanvas::text_in_font(Img dst, int x, int y, unsigned align, Colour c, const Colour* back,
                             const std::string& text) {
    HDC d = dc(dst);
    if (!d || text.empty()) return;
    // The DC's state comes back at the end, the borrowed font with it.
    const platform::SaveDcGuard saved(d);
    if (font_) {
        if (HFONT f = font_()) SelectObject(d, f);  // the program's font, borrowed
    }
    SetBkMode(d, back ? OPAQUE : TRANSPARENT);
    if (back) SetBkColor(d, gfx::dc_colour(gfx_, *back));
    SetTextAlign(d, align);
    SetTextColor(d, gfx::dc_colour(gfx_, c));
    const std::u16string w = fmt::cp1252_to_utf16(text);
    TextOutW(d, x, y, reinterpret_cast<const wchar_t*>(w.c_str()), static_cast<int>(w.size()));
}

void GdiCanvas::clipped_text(Img dst, const ClippedText& t) {
    HDC d = dc(dst);
    if (!d || t.text.empty()) return;
    const platform::UniqueFont font(CreateFontW(t.font_h, t.font_w, 0, 0, 0, 0, 0, 0, 0, 0, 0, PROOF_QUALITY,
                                                VARIABLE_PITCH | FF_SWISS, L"Arial"));
    // The DC's state comes back before the font goes. The original puts back the font and the two
    // colours and leaves the background mode and the alignment; every text of the port sets its own
    // [DESIGN].
    const platform::SaveDcGuard saved(d);
    if (font) SelectObject(d, font.get());
    SetBkColor(d, gfx::dc_colour(gfx_, t.back));
    SetBkMode(d, OPAQUE);
    SetTextAlign(d, TA_LEFT);
    SetTextColor(d, gfx::dc_colour(gfx_, t.colour));
    const RECT clip{t.clip.left, t.clip.top, t.clip.right, t.clip.bottom};
    const std::u16string w = fmt::cp1252_to_utf16(t.text);
    ExtTextOutW(d, t.x, t.y, ETO_CLIPPED, &clip, reinterpret_cast<const wchar_t*>(w.c_str()),
                static_cast<UINT>(w.size()), nullptr);
}

void GdiCanvas::set_view(int x, int y, int w, int h) {
    HDC d = dc(Img::kScreen);
    if (!d) return;
    view_saved_ = SaveDC(d);
    SetViewportOrgEx(d, x, y, nullptr);
    IntersectClipRect(d, 0, 0, w, h);
}

void GdiCanvas::clear_view() {
    HDC d = dc(Img::kScreen);
    if (!d || view_saved_ == 0) return;
    RestoreDC(d, view_saved_);
    view_saved_ = 0;
}

gfx::ImagePtr render_weapon_sheet(gfx::Gfx& gfx, const fmt::Dib& sprite, int graphic, int scale) {
    gfx::SheetArgs a;
    a.gap = 0x63;      // [BYTES seg10:0x53ee]
    a.four = 1;
    a.scale = scale;
    a.scheme_a = 0xc;  // [BYTES seg10:0x53f9 seg10:0x53fe]
    a.scheme_b = 0xc;
    a.mode = 0;
    const gfx::ShipSheet sh = gfx::ship_sheet_for(sprite, graphic, gfx.palettes(), gfx.palette(), a);
    if (!sh.ok()) return nullptr;
    gfx::ImagePtr im = gfx.create_image(sh.width, sh.height);
    if (!im) return nullptr;
    for (int y = 0; y < sh.height; ++y)
        for (int x = 0; x < sh.width; ++x) {
            const std::int16_t v = sh.at(x, y);
            im->pixels()[static_cast<std::size_t>(y) * im->stride() + x] =
                v < 0 ? std::uint8_t{0} : static_cast<std::uint8_t>(v & 0xff);
        }
    return im;
}

}  // namespace is::hud
#endif
