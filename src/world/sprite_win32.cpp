// GdiBlitter: the wave's Blitter on the renderer's surface and images (ADR 0013 decision 1,
// ADR 0006 decision 2, ADR 0007). Win32 only.
#ifdef _WIN32
#include <windows.h>

#include <exception>
#include <utility>

#include "gfx/gfx_win32.h"
#include "world/rock_images.h"
#include "world/sprite_win32.h"
#include "world/tether.h"

namespace is::world {

GdiBlitter::GdiBlitter(World& w, gfx::Gfx& gfx) : w_(w), gfx_(gfx) { set_wave_blitter(w_, this); }

GdiBlitter::~GdiBlitter() {
    if (wave_blitter(w_) == this) {
        set_wave_blitter(w_, nullptr);
        // The brush and image ids of the World's wave_graphics are this Blitter's: none outlives it
        // (M3 s4 fixer, review L4).
        wave_graphics(w_) = WaveGraphics{};
        tether_state(w_).pens = {};  // the rope pens' ids too (M4 s7 TETHER)
    }
    // An owned brush may still be selected into the surface DC (the radar callbacks leave theirs
    // selected, as the original does): a stock brush goes back first (M3 s2 fixer, review L2).
    // These selections span calls, so no guard holds them; they are undone here, before the
    // pools let go of their owned objects.
    if (HDC d = gfx::surface_dc(gfx_)) SelectObject(d, GetStockObject(WHITE_BRUSH));
    for (auto& [id, img] : images_)
        if (img && gfx::surface_dc(*img)) SelectObject(gfx::surface_dc(*img), GetStockObject(WHITE_BRUSH));
    retired_brushes_.clear();
    brushes_.clear();  // deletes the owned brushes; the borrowed ones stay their owners'
    // A created pen may still be selected: the stock black pen goes back first (M4 s7 TETHER).
    if (HDC d = gfx::surface_dc(gfx_)) SelectObject(d, GetStockObject(BLACK_PEN));
    for (auto& [id, img] : images_)
        if (img && gfx::surface_dc(*img)) SelectObject(gfx::surface_dc(*img), GetStockObject(BLACK_PEN));
    pens_.clear();  // deletes the owned pens
}

HDC GdiBlitter::clip(DcId id, HDC d) const {
    if (d && id == kDcWindow && clipped_) {
        SaveDC(d);
        IntersectClipRect(d, clip_.l, clip_.t, clip_.r, clip_.b);
    }
    return d;
}

void GdiBlitter::unclip(DcId id, HDC d) const {
    if (d && id == kDcWindow && clipped_) RestoreDC(d, -1);
}

DcId GdiBlitter::bind(std::shared_ptr<gfx::Surface> image) {
    if (!image || image->empty()) return kDcNone;
    const DcId id = next_free_id(next_dc_, kDcFirst, kDcLast, [this](DcId d) { return images_.count(d) != 0; });
    if (id == kDcNone) return kDcNone;  // every id holds a live image
    images_[id] = std::move(image);
    return id;
}

BrushId GdiBlitter::next_brush_id() {
    return next_free_id(next_brush_, kBrushFirst, kBrushLast, [this](BrushId b) { return brushes_.count(b) != 0; });
}

PenId GdiBlitter::next_pen_id() {
    return next_free_id(next_pen_, kPenFirst, kPenLast, [this](PenId p) { return pens_.count(p) != 0; });
}

BrushId GdiBlitter::bind_brush(HBRUSH brush) {
    if (!brush) return kBrushNone;
    const BrushId id = next_brush_id();
    if (id == kBrushNone) return kBrushNone;
    brushes_[id] = platform::MaybeOwnedBrush::borrowed(brush);  // the caller's: never deleted here
    return id;
}

HDC GdiBlitter::hdc(DcId id) const {
    if (id == kDcWindow || id == kDcHudWindow) return gfx::surface_dc(gfx_);
    const auto it = images_.find(id);
    return it == images_.end() ? nullptr : gfx::surface_dc(*it->second);
}

std::shared_ptr<gfx::Surface> GdiBlitter::image(DcId id) const {
    const auto it = images_.find(id);
    return it == images_.end() ? nullptr : it->second;
}

HBRUSH GdiBlitter::hbrush(BrushId id) const {
    if (id >= kBrushStock && id <= kBrushStock + BLACK_BRUSH)
        return static_cast<HBRUSH>(GetStockObject(id - kBrushStock));
    const auto it = brushes_.find(id);
    return it == brushes_.end() ? nullptr : it->second.get();
}

BrushId GdiBlitter::brush_id(HBRUSH h) {
    if (!h) return kBrushNone;
    for (int s = WHITE_BRUSH; s <= BLACK_BRUSH; ++s)
        if (GetStockObject(s) == h) return static_cast<BrushId>(kBrushStock + s);
    for (const auto& [id, b] : brushes_)
        if (b.get() == h) return id;
    return bind_brush(h);  // a brush the DC held before: known from now on, not owned
}

void GdiBlitter::bit_blt(DcId dst, int x, int y, int w, int h, DcId src, int sx, int sy,
                         std::uint32_t rop) {
    HDC d = hdc(dst), s = hdc(src);
    if (!d || !s) return;
    clip(dst, d);
    BitBlt(d, x, y, w, h, s, sx, sy, rop);
    unclip(dst, d);
}

void GdiBlitter::pat_blt(DcId dst, int x, int y, int w, int h, std::uint32_t rop) {
    HDC d = hdc(dst);
    if (!d) return;
    clip(dst, d);
    PatBlt(d, x, y, w, h, rop);
    unclip(dst, d);
}

void GdiBlitter::stretch_blt(DcId dst, int x, int y, int w, int h, DcId src, int sx, int sy,
                             int sw, int sh, std::uint32_t rop) {
    HDC d = hdc(dst), s = hdc(src);
    if (!d || !s) return;
    clip(dst, d);
    StretchBlt(d, x, y, w, h, s, sx, sy, sw, sh, rop);
    unclip(dst, d);
}

void GdiBlitter::set_stretch_mode(DcId dc, int mode) {
    if (HDC d = hdc(dc)) SetStretchBltMode(d, mode);
}

BrushId GdiBlitter::select_brush(DcId dc, BrushId brush) {
    HDC d = hdc(dc);
    HBRUSH b = hbrush(brush);
    if (!d || !b) return kBrushNone;
    return brush_id(static_cast<HBRUSH>(SelectObject(d, b)));
}

void GdiBlitter::set_pixel(DcId dc, int x, int y, std::uint32_t colorref) {
    HDC d = hdc(dc);
    if (!d) return;
    clip(dc, d);
    SetPixel(d, x, y, gfx::dc_colour(gfx_, colorref));
    unclip(dc, d);
}

void GdiBlitter::frame_rect(DcId dc, const Rect16& r, BrushId brush) {
    HDC d = hdc(dc);
    HBRUSH b = hbrush(brush);
    if (!d || !b) return;
    const RECT rc{r.l, r.t, r.r, r.b};
    FrameRect(d, &rc, b);
}

// CreateCompatibleBitmap gives a 1 x 1 bitmap for a width or height of 0, and where it fails (a
// negative one) the memory DC keeps the 1 x 1 bitmap it was made with: either way the original's
// draws land on one pixel and the wave goes on [REF Win32 SDK CreateCompatibleBitmap,
// CreateCompatibleDC]. The image is one pixel here too. The entry effect asks for such an image
// for a ship of size 0 (seg12:0x2593: a ship whose sheet was kept and whose roster record holds
// no size, met in a game restored after Exit in the same run of the program).
DcId GdiBlitter::create_image(int w, int h) {
    if (w <= 0 || h <= 0) {
        static LogOnce once;
        guard_todo(once, "an image of no size: one pixel, as CreateCompatibleBitmap gives", "seg12:0x2593");
        w = 1;
        h = 1;
    }
    return bind(gfx_.create_image(w, h));
}

// Surface::index8 and the indices row by row into its DIB section (stride (w + 3) & ~3); the
// DIB section is the bitmap, so GDI sees the pixels at once [DESIGN ADR 0013] (M5 s1 SPRITE).
DcId GdiBlitter::create_image_from(int w, int h, const std::vector<std::uint8_t>& index) {
    if (w <= 0 || h <= 0) return kDcNone;
    auto s = std::make_shared<gfx::Surface>(gfx::Surface::index8(w, h));
    if (s->empty() || !s->pixels()) return kDcNone;
    GdiFlush();
    const std::size_t need = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    for (int y = 0; y < h; ++y) {
        std::uint8_t* row = s->pixels() + static_cast<std::size_t>(y) * s->stride();
        for (int x = 0; x < w; ++x) {
            const std::size_t k = static_cast<std::size_t>(y) * w + x;
            row[x] = k < need && k < index.size() ? index[k] : 0;
        }
    }
    return bind(std::move(s));
}

void GdiBlitter::delete_image(DcId id) { images_.erase(id); }

// GetObject's bmWidth / bmHeight: the bound Surface's (M4 s8 SIZE-CORE) [BYTES seg10:0x63c8].
bool GdiBlitter::image_size(DcId id, int& w, int& h) const {
    const std::shared_ptr<gfx::Surface> img = image(id);
    if (!img || img->empty()) return false;
    w = img->width();
    h = img->height();
    return true;
}

// The bound Surface's pixels: an index bitmap's bits after GdiFlush, a monochrome bitmap's bits
// as 0 (text colour DIBINDEX(0)) and 255 (background DIBINDEX(255)) (M4 s8 fixer, review M1).
bool GdiBlitter::read_index(DcId id, std::vector<std::uint8_t>& px, int& w, int& h) const {
    const std::shared_ptr<gfx::Surface> img = image(id);
    if (!img || img->empty()) return false;
    img->flush();
    w = img->width();
    h = img->height();
    const bool mono = img->format() == gfx::Surface::Format::kMono1;
    px.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const std::uint8_t v = img->at(x, y);
            px[static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)] =
                mono ? static_cast<std::uint8_t>(v != 0 ? 255 : 0) : v;
        }
    return true;
}

// seg10:0x6ec6 -> ordinal 6 on the image behind `src` (Gfx::mask): a monochrome Surface in its
// own DC (M4 s1 DEATH).
DcId GdiBlitter::create_mask(DcId src) {
    const std::shared_ptr<gfx::Surface> img = image(src);
    if (!img || img->empty()) return kDcNone;
    return bind(gfx_.mask(*img));
}

DcId GdiBlitter::load_bitmap(const std::string& name) {
    try {
        return bind(gfx_.load_bitmap(name));
    } catch (const std::exception&) {
        return kDcNone;  // the resource is missing: nothing to draw from [DESIGN]
    }
}

DcId GdiBlitter::load_graphic(int id, int mode, int arg) {
    try {
        return bind(gfx_.load_graphic(id, mode, arg));
    } catch (const std::exception&) {
        return kDcNone;
    }
}

BrushId GdiBlitter::create_solid_brush(std::uint32_t colorref) {
    platform::UniqueBrush h(CreateSolidBrush(gfx::dc_colour(gfx_, colorref)));
    if (!h) return kBrushNone;
    const BrushId id = next_brush_id();
    if (id == kBrushNone) return kBrushNone;  // h deletes the brush
    brushes_[id] = std::move(h);  // owned: deleted with the blitter
    return id;
}

bool GdiBlitter::brush_selected(HBRUSH brush) const {
    if (HDC d = gfx::surface_dc(gfx_); d && GetCurrentObject(d, OBJ_BRUSH) == brush) return true;
    for (const auto& [id, img] : images_)
        if (img && gfx::surface_dc(*img) && GetCurrentObject(gfx::surface_dc(*img), OBJ_BRUSH) == brush) return true;
    return false;
}

void GdiBlitter::delete_brush(BrushId brush) {
    const auto made = brushes_.find(brush);
    if (made == brushes_.end() || !made->second.owned()) return;
    retired_brushes_.insert(brush);
    for (auto id = retired_brushes_.begin(); id != retired_brushes_.end();) {
        const auto it = brushes_.find(*id);
        if (it != brushes_.end() && brush_selected(it->second.get())) {
            ++id;
            continue;
        }
        if (it != brushes_.end()) brushes_.erase(it);  // the owner deletes the brush
        id = retired_brushes_.erase(id);
    }
}

// CreateBitmap(8, 8, 1, 1, rows) and CreatePatternBrush, as seg10:0xd8-0x10f makes
// DGROUP:0x3820 and DGROUP:0x5ea8: word-aligned rows, the byte then 0x00 (shell.md "Pattern
// brushes") [BYTES seg10:0xe4 seg10:0x10a]. The bitmap is deleted at once: the brush keeps its
// own copy of the pattern [REF Win32 SDK CreatePatternBrush].
BrushId GdiBlitter::create_pattern_brush(const std::uint8_t (&rows)[8]) {
    std::uint8_t bits[16] = {};
    for (int i = 0; i < 8; ++i) bits[2 * i] = rows[i];
    platform::UniqueBrush h;
    {
        const platform::UniqueBitmap bm(CreateBitmap(8, 8, 1, 1, bits));
        if (!bm) return kBrushNone;
        h = platform::UniqueBrush(CreatePatternBrush(bm.get()));
    }  // the bitmap is deleted here, at once
    if (!h) return kBrushNone;
    const BrushId id = next_brush_id();
    if (id == kBrushNone) return kBrushNone;  // h deletes the brush
    brushes_[id] = std::move(h);  // owned: deleted with the blitter
    return id;
}

// --- Pens and lines (M4 s7 TETHER) -------------------------------------------------------------
// CreatePen(style, width, c) with c through gfx::dc_colour, as create_solid_brush does (ADR
// 0007): the ropes' RGB COLORREFs reach the 8-bit surface by its colour rule [BYTES
// seg12:0x3289 seg10:0x4db2-0x4df3].
PenId GdiBlitter::create_pen(int style, int width, std::uint32_t colorref) {
    platform::UniquePen h(CreatePen(style, width, gfx::dc_colour(gfx_, colorref)));
    if (!h) return kPenNone;
    const PenId id = next_pen_id();
    if (id == kPenNone) return kPenNone;  // h deletes the pen
    pens_[id] = std::move(h);  // owned: deleted by delete_pen or with the blitter
    return id;
}

HPEN GdiBlitter::hpen(PenId id) const {
    if (id >= kPenStock + WHITE_PEN && id <= kPenStock + NULL_PEN)
        return static_cast<HPEN>(GetStockObject(id - kPenStock));
    const auto it = pens_.find(id);
    return it == pens_.end() ? nullptr : it->second.get();
}

PenId GdiBlitter::pen_id(HPEN h) {
    if (!h) return kPenNone;
    for (int s = WHITE_PEN; s <= NULL_PEN; ++s)
        if (GetStockObject(s) == h) return static_cast<PenId>(kPenStock + s);
    for (const auto& [id, p] : pens_)
        if (p.get() == h) return id;
    const PenId id = next_pen_id();  // a pen the DC held before: known from now on, not owned
    if (id == kPenNone) return kPenNone;
    pens_[id] = platform::MaybeOwnedPen::borrowed(h);
    return id;
}

PenId GdiBlitter::select_pen(DcId dc, PenId pen) {
    HDC d = hdc(dc);
    HPEN p = hpen(pen);
    if (!d || !p) return kPenNone;
    return pen_id(static_cast<HPEN>(SelectObject(d, p)));
}

// DeleteObject(pen): the original deletes a pen after it selected the old one back
// [BYTES seg12:0x32c8]; a stock pen is never deleted, nor a pen the blitter only knows.
void GdiBlitter::delete_pen(PenId pen) {
    const auto it = pens_.find(pen);
    if (it == pens_.end() || !it->second.owned()) return;
    pens_.erase(it);  // the owner deletes the pen
}

void GdiBlitter::move_to(DcId dc, int x, int y) {
    if (HDC d = hdc(dc)) MoveToEx(d, x, y, nullptr);  // GDI.20 MoveTo
}

void GdiBlitter::line_to(DcId dc, int x, int y) {
    HDC d = hdc(dc);
    if (!d) return;
    clip(dc, d);
    LineTo(d, x, y);  // GDI.19 LineTo
    unclip(dc, d);
}

}  // namespace is::world
#endif
