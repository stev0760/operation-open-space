#include "briefing/gdi_canvas.h"

#include "world/world.h"

#ifdef _WIN32
#include <exception>
#include <string>
#include <utility>
#include <vector>

namespace is::briefing {

namespace {
std::wstring widen1252(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(1252, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(1252, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}
}  // namespace

GdiCanvas::~GdiCanvas() = default;

HFONT GdiCanvas::font(const Font& f) {
    const auto key = std::make_tuple(f.height, f.width, f.weight);
    auto it = fonts_.find(key);
    if (it != fonts_.end()) return it->second.get();
    // CreateFont(h, w, 0, 0, weight, 0, 0, 0, 0, 0, 0, 2, 0x22, "Arial").
    platform::UniqueFont h(CreateFontW(f.height, f.width, 0, 0, f.weight, 0, 0, 0, 0, 0, 0, 2, 0x22, L"Arial"));
    const HFONT lent = h.get();
    fonts_.emplace(key, std::move(h));
    return lent;
}

void GdiCanvas::black(int x, int y, int w, int h) { PatBlt(dc(), x, y, w, h, BLACKNESS); }

void GdiCanvas::fill(int x, int y, int w, int h, Colour brush) {
    const platform::UniqueBrush b(CreateSolidBrush(gfx_.dc_colour(brush)));
    const platform::SelectGuard selected(dc(), b.get());
    PatBlt(dc(), x, y, w, h, PATCOPY);
}

void GdiCanvas::line(Colour pen, int x0, int y0, int x1, int y1) {
    const platform::UniquePen p(CreatePen(PS_SOLID, 1, gfx_.dc_colour(pen)));
    const platform::SelectGuard selected(dc(), p.get());
    MoveToEx(dc(), x0, y0, nullptr);
    LineTo(dc(), x1, y1);
}

void GdiCanvas::rectangle(Colour pen, bool ltgray, int l, int t, int r, int b) {
    const platform::UniquePen p(CreatePen(PS_SOLID, 1, gfx_.dc_colour(pen)));
    const platform::SelectGuard pen_selected(dc(), p.get());
    // LTGRAY_BRUSH is a static colour (0xC0C0C0); the surface takes it through dc_colour like
    // the other colours [DESIGN]. The stock NULL_BRUSH is borrowed.
    const platform::MaybeOwnedBrush br =
        ltgray ? platform::MaybeOwnedBrush(platform::UniqueBrush(CreateSolidBrush(gfx_.dc_colour(0x00C0C0C0))))
               : platform::MaybeOwnedBrush::borrowed(static_cast<HBRUSH>(GetStockObject(NULL_BRUSH)));
    const platform::SelectGuard brush_selected(dc(), br.get());
    Rectangle(dc(), l, t, r, b);
    // The old brush goes back, then the old pen; each object is deleted once it is out.
}

void GdiCanvas::set_pixel(int x, int y, Colour c) { SetPixel(dc(), x, y, gfx_.dc_colour(c)); }

void GdiCanvas::text(const Font& f, Colour c, unsigned align, int x, int y,
                     const std::string& cp1252) {
    const platform::SelectGuard selected(dc(), font(f));  // the cache's font, out again at the end
    const COLORREF bk = SetBkColor(dc(), gfx_.dc_colour(0));
    const int mode = SetBkMode(dc(), TRANSPARENT);
    const UINT al = SetTextAlign(dc(), align);
    const COLORREF tc = SetTextColor(dc(), gfx_.dc_colour(c));
    const std::wstring w = widen1252(cp1252);
    // seg9:0x8bec's TextOut (GDI.33) [BYTES seg9:0x8cab seg9:0x8cdb], with the glyphs placed at the
    // advances of the text extent. On the port's 8-bit DIB section (ADR 0007 decision 2) Wine draws
    // monochrome glyphs and steps by their hinted cells, which fall short of the extent TA_RIGHT and
    // TA_CENTER place the string by; on the original's true-colour window DC it steps by the
    // extent. CreateFont gets the original's arguments (seg9:0x8c19-0x8c3d: h, w, 0, 0, 600, ...,
    // 2, 0x22, "Arial"), and the font is not the difference: "PRESS 'ESC' TO CONTINUE" at (14, 0)
    // is 160 px of extent at both depths, its ink spans 158 px on a 32-bit DIB as in the oracle's
    // debriefing (642 ... 799), 150 px on an 8-bit DIB, and 158 px on the 8-bit DIB with the
    // extent's advances (a Win32 GDI probe under the oracle's Wine 11.0). Where the two agree, as
    // GDI on Windows keeps them, the advances change nothing [DESIGN ADR 0007] [ORACLE core-0001]
    // (M4 s5, triage S1-7).
    const int n = static_cast<int>(w.size());
    std::vector<INT> part(static_cast<std::size_t>(n)), dx(static_cast<std::size_t>(n));
    SIZE ext{};
    if (n > 1 && GetTextExtentExPointW(dc(), w.c_str(), n, 0, nullptr, part.data(), &ext)) {
        for (int i = 0; i < n; ++i)
            dx[static_cast<std::size_t>(i)] = part[static_cast<std::size_t>(i)] - (i > 0 ? part[static_cast<std::size_t>(i - 1)] : 0);
        ExtTextOutW(dc(), x, y, 0, nullptr, w.c_str(), static_cast<UINT>(n), dx.data());
    } else {
        TextOutW(dc(), x, y, w.c_str(), n);
    }
    SetTextColor(dc(), tc);
    SetTextAlign(dc(), al);
    SetBkMode(dc(), mode);
    SetBkColor(dc(), bk);
}

int GdiCanvas::text_width(const Font& f, const std::string& cp1252) {
    const platform::SelectGuard selected(dc(), font(f));
    const std::wstring w = widen1252(cp1252);
    SIZE sz{};
    GetTextExtentPoint32W(dc(), w.c_str(), static_cast<int>(w.size()), &sz);
    return sz.cx;
}

void GdiCanvas::clip(bool on, int l, int t, int r, int b) {
    if (!on) {
        SelectClipRgn(dc(), nullptr);
        return;
    }
    const platform::UniqueRegion rgn(CreateRectRgn(l, t, r, b));
    SelectClipRgn(dc(), rgn.get());  // the DC keeps a copy
}

void GdiCanvas::icon(int x, int y, int w, int h, int sx, int sy, int sw, int sh) {
    if (!cells_) return;
    // SetStretchBltMode(3) in seg17:0x600; seg10:0x9962's stretch with SRCCOPY.
    const int old = SetStretchBltMode(dc(), COLORONCOLOR);
    StretchBlt(dc(), x, y, w, h, cells_->hdc(), sx, sy, sw, sh, SRCCOPY);
    SetStretchBltMode(dc(), old);
}

gfx::ImagePtr GdiCanvas::slot_image(int slot) {
    // A ship's sheet, slot 0x28 + i of DGROUP:0x39e8, comes from the wave's image table
    // (src/world/world.h slot_image) [BYTES seg17:0x2109-0x211a seg17:0x255e-0x2563].
    if (slot >= kSlotShipBase) return world::slot_image(slot);
    // Slots 0 and 0x16, the DEF sheet and the virus cells the load built (M5 s5).
    if (slot == kSlotDefenders || slot == kSlotViruses) return world::slot_image(slot);
    // The hazard slots of seg10:0x18b0's cache, 0x17 ... 0x1b, and slot 1 for a full cache: the
    // pictures of phases 8 and 9 [BYTES seg17:0x1bef seg17:0x1cc5-0x1cca] (M5 s6).
    if (slot == kSlotHazardFull || (slot >= kSlotHazardFirst && slot <= kSlotHazardLast))
        return world::slot_image(slot);
    if (slot != kSlotStrip) return {};
    if (!strip_tried_) {
        strip_tried_ = true;
        try {
            strip_ = gfx_.logo_strip();
        } catch (const std::exception&) {
            strip_.reset();
        }
    }
    return strip_;
}

bool GdiCanvas::has_slot(int slot) { return slot_image(slot) != nullptr; }

bool GdiCanvas::ship_sheets_linked() { return world::slot_images_linked(); }

// Phase 7's picture: the brush, the stretch mode and seg10:0x9962's MERGECOPY StretchBlt [BYTES
// seg17:0x19c3-0x1a28] (M5 s5).
void GdiCanvas::slot_merge(int slot, Colour brush, int mode, int x, int y, int w, int h, int sx, int sy, int sw,
                           int sh) {
    const gfx::ImagePtr img = slot_image(slot);
    if (!img) return;
    const platform::UniqueBrush b(CreateSolidBrush(gfx_.dc_colour(brush)));
    const platform::SelectGuard selected(dc(), b.get());
    const int om = SetStretchBltMode(dc(), mode);
    StretchBlt(dc(), x, y, w, h, img->hdc(), sx, sy, sw, sh, 0x00C000CA);  // MERGECOPY
    // The original leaves mode 2 set on DGROUP:0x13dc after the stretch [BYTES seg17:0x19d3-0x19d9
    // seg17:0x1a21-0x1a28]; the port restores the mode, because its surface DC is shared with
    // drawing whose original sets its own mode (seg17:0x600, seg17:0x1c9e: mode 3) and with the
    // port's own GDI calls, so no pixel of the original depends on the mode left [DESIGN] (M5 s5
    // fixer, review L6).
    SetStretchBltMode(dc(), om);
}

void GdiCanvas::slot_blit(int slot, int x, int y, int w, int h, int sx, int sy, int sw, int sh) {
    const gfx::ImagePtr img = slot_image(slot);
    if (!img) return;
    // SetStretchBltMode(3) and seg10:0x9962's stretch with SRCCOPY [BYTES seg17:0x1c9e
    // seg17:0x1cde seg17:0x253a-0x2581].
    const int old = SetStretchBltMode(dc(), COLORONCOLOR);
    StretchBlt(dc(), x, y, w, h, img->hdc(), sx, sy, sw, sh, SRCCOPY);
    SetStretchBltMode(dc(), old);
}

}  // namespace is::briefing
#endif
