// hud::Canvas on the ADR 0006 surface and the HUD's index bitmaps (ADR 0007), with the GDI
// calls the original makes. Every colour goes through gfx::dc_colour. Win32 only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include <array>
#include <functional>
#include <string>

#include "gfx/gfx.h"
#include "hud/canvas.h"
#include "platform/handles_win32.h"

namespace is::hud {

class GdiCanvas final : public Canvas {
public:
    // `font` gives DGROUP:0x90fe, the HFONT of the IS_INFO texts.
    GdiCanvas(gfx::Gfx& gfx, std::function<HFONT()> font);
    ~GdiCanvas() override;
    GdiCanvas(const GdiCanvas&) = delete;
    GdiCanvas& operator=(const GdiCanvas&) = delete;

    // seg11:0x0's HUD loads [BYTES seg11:0x4b-0xdd]: BITMAP METAL, graphics 250 and 240
    // (seg10:0x6c02(id, 0, -1)), graphic 45, graphic 260 (mode 0 at 8 bits per pixel), BITMAP
    // DIGITAL and BITMAP SYSTEMS, and the METAL pattern brush DGROUP:0x500a. RADSHIP, the radar
    // bitmap and the radar brushes are the radar's. Returns false, with `why`,
    // when one is missing.
    bool load(std::string* why);
    // An image in a slot (tests, and the weapon picture DGROUP:0x5040 [OPEN: its loader]).
    void set_image(Img img, gfx::ImagePtr image);
    gfx::ImagePtr image(Img img) const { return images_[static_cast<std::size_t>(img)]; }
    // DGROUP:0x500a, the METAL pattern brush (null before load()) (the radar's
    // brush 3), lent: the canvas owns it. The radar binds it into the wave's blitter for the
    // program's life (ship_sheets_win32.cpp), so load() makes it once (hooks.cpp ensure_loaded).
    HBRUSH metal_brush() const { return metal_.get(); }

    bool has(Img img) const override;
    int width(Img img) const override;
    int height(Img img) const override;
    void create(Img img, int w, int h) override;
    void pat_blt(Img dst, int x, int y, int w, int h, std::uint32_t rop,
                 const Brush& brush) override;
    void bit_blt(Img dst, int x, int y, int w, int h, Img src, int sx, int sy, std::uint32_t rop,
                 const Brush& brush) override;
    void lines(Img dst, const Pen& pen, const Point* p, int n) override;
    void rectangle(Img dst, const Pen& pen, const Brush& brush, int l, int t, int r,
                   int b) override;
    void set_pixel(Img dst, int x, int y, Colour c) override;
    bool is_black(Img dst, int x, int y) const override;
    void stretch_blt(Img dst, int x, int y, int w, int h, Img src, int sx, int sy, int sw, int sh,
                     std::uint32_t rop, const Brush& brush = Brush::none()) override;
    void frame(Img dst, int x, int y, int w, int h, int style) override;
    void font_text(int font, int align, Colour c, int x, int y, const std::string& text) override;
    void text_out(Img dst, int x, int y, unsigned align, Colour c,
                  const std::string& text) override;
    void opaque_text_out(Img dst, int x, int y, Colour c, Colour back, const std::string& text) override;
    void clipped_text(Img dst, const ClippedText& t) override;
    void set_view(int x, int y, int w, int h) override;
    void clear_view() override;

private:
    HDC dc(Img img) const;
    // TextOut in the program's font on `dst`, its background transparent without `back`.
    void text_in_font(Img dst, int x, int y, unsigned align, Colour c, const Colour* back, const std::string& text);
    // The brush of a call: created for it (owned, deleted after the call) or borrowed (a stock
    // object, metal_); empty for Brush::none().
    platform::MaybeOwnedBrush make_brush(const Brush& b) const;
    // The pen of a call, always created for it.
    platform::UniquePen make_pen(const Pen& p) const;

    gfx::Gfx& gfx_;
    std::function<HFONT()> font_;
    std::array<gfx::ImagePtr, static_cast<std::size_t>(Img::kCount)> images_{};
    platform::UniqueBrush metal_;  // DGROUP:0x500a
    int view_saved_ = 0;
};

// The weapon sheet seg10:0x533a renders for weapon w into a slot 0x30 ... 0x38: seg10:0x6ee6(k,
// W(w)-2 = graphic, "", 2, 0x63, W+0x1a, W+0x1c, 1, 0, 0xc, 0xc, 0, sel 0), the ship renderer
// (gfx/ship_sheet.h) with gap 99, four headings filled to 16 by quarter turns, schemes 12 / 12,
// mode 0 and the scale flag `scale` (Size >= 2) (s2-display-verify.md claims 14-16) [BYTES
// seg10:0x53e3-0x5409 seg10:0x5426-0x5461]. The hPal indices become the image's index pixels
// (ADR 0007 decision 2), the BLACKNESS-only pixels index 0. Null when the graphic is not a 4-bpp
// sprite. [DESIGN: the HUD's copy of seg10:0x533a, for the weapon picture while
// Links::weapon_sheet_slot (src/hud/program.h) is unset or gives -1.]
gfx::ImagePtr render_weapon_sheet(gfx::Gfx& gfx, const fmt::Dib& sprite, int graphic, int scale);

}  // namespace is::hud
#endif
