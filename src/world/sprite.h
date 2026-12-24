// The wave's sprite routine seg8:0xb76 (docs/re/world.md "Sprites") and the drawing interface the
// wave's portable code draws through (ADR 0013 decision 1: the surface is the window, the
// original's calls in the original's order).
//
// Blitter stands for the GDI calls the wave makes on the window DC DGROUP:0x13dc and on its
// memory DCs (the image slots DGROUP:0x39e8, the icon strip DGROUP:0x3a02, the radar bitmap
// DGROUP:0x93ce). DCs and brushes are 16-bit words as the original stores them (object +0x3c,
// the image-slot table, the brush table DGROUP:0x5004): the port keeps its own ids there and the
// Win32 Blitter (sprite_win32.cpp) maps them to HDCs and HBRUSHes [DESIGN ADR 0013]. A test
// drives the routines with RecordingBlitter and compares the call list.
//
// Portable, no Win32.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "world/records.h"
#include "world/world.h"  // Rect16, pt_in_rect

#ifdef _WIN32
#include <windows.h>

#include "platform/handles_win32.h"

namespace is::gfx {
class Gfx;
class Surface;
}  // namespace is::gfx
#endif

namespace is::world {

// A DC word: 0 is none. kDcWindow is the window DC DGROUP:0x13dc, which the port's surface
// stands for (ADR 0006 decision 2) [DESIGN ADR 0013].
using DcId = std::uint16_t;
constexpr DcId kDcNone = 0;
constexpr DcId kDcWindow = 1;
// The same window DC as the HUD's routines (the radar's blit to the strip) draw on it: the
// wave pass's clip (GdiBlitter::set_window_clip) does not apply [DESIGN ADR 0013] [OPEN Status
// display at wave start] (M3 s2 fixer).
constexpr DcId kDcHudWindow = 2;
// A brush word: 0 is none. Stock objects have fixed ids (GetStockObject(n) = kBrushStock + n).
using BrushId = std::uint16_t;
constexpr BrushId kBrushNone = 0;
constexpr BrushId kBrushStock = 0xff00;
constexpr BrushId kBrushWhite = kBrushStock + 0;  // GetStockObject(WHITE_BRUSH) [BYTES seg11:0x3866]
constexpr BrushId kBrushBlack = kBrushStock + 4;  // BLACK_BRUSH
// A pen word: 0 is none. Stock pens have fixed ids (GetStockObject(n) = kPenStock + n); pens the
// Blitter creates count up from 0x300 (M4 s7 TETHER) [DESIGN ADR 0013].
using PenId = std::uint16_t;
constexpr PenId kPenNone = 0;
constexpr PenId kPenStock = 0xfe00;
constexpr PenId kPenWhite = kPenStock + 6;  // GetStockObject(6) WHITE_PEN [BYTES seg8:0x25eb]
constexpr PenId kPenBlack = kPenStock + 7;  // GetStockObject(7) BLACK_PEN [BYTES seg11:0x9d07]
constexpr int kPsSolid = 0;                 // CreatePen style PS_SOLID [BYTES seg12:0x3289]

// The raster operations the wave passes [REF Win16 SDK, ternary raster operations].
constexpr std::uint32_t kSrcCopy = 0x00CC0020;    // SRCCOPY
constexpr std::uint32_t kMergeCopy = 0x00C000CA;  // MERGECOPY: source AND brush
constexpr std::uint32_t kSrcPaint = 0x00EE0086;   // SRCPAINT: source OR destination
constexpr std::uint32_t kBlackness = 0x00000042;  // BLACKNESS
constexpr std::uint32_t kWhiteness = 0x00FF0062;  // WHITENESS
constexpr std::uint32_t kPatCopy = 0x00F00021;    // PATCOPY
constexpr std::uint32_t kDpa = 0x00A000C9;        // DPa: destination AND brush (the player mask)
constexpr std::uint32_t kSrcAnd = 0x008800C6;     // SRCAND: source AND destination
constexpr std::uint32_t kDsna = 0x00220326;       // DSna: destination AND NOT source
constexpr int kColorOnColor = 3;                  // SetStretchBltMode COLORONCOLOR

// The GDI calls of the wave's drawing, with the original's arguments. Colours are COLORREFs as
// the original passes them (PALETTERGB 0x02xxxxxx included); the Win32 Blitter resolves them
// through Gfx::dc_colour (ADR 0007). The resource calls stand for the original's
// CreateCompatibleBitmap + CreateCompatibleDC pairs, LoadBitmap (seg10:0x6d38), the #4000
// loader (seg10:0x6c02) and CreateSolidBrush; each returns a new id, 0 when it fails.
class Blitter {
public:
    virtual ~Blitter() = default;
    virtual void bit_blt(DcId dst, int x, int y, int w, int h, DcId src, int sx, int sy,
                         std::uint32_t rop) = 0;
    virtual void pat_blt(DcId dst, int x, int y, int w, int h, std::uint32_t rop) = 0;
    virtual void stretch_blt(DcId dst, int x, int y, int w, int h, DcId src, int sx, int sy,
                             int sw, int sh, std::uint32_t rop) = 0;
    virtual void set_stretch_mode(DcId dc, int mode) = 0;
    // SelectObject(dc, brush): returns the brush that was selected.
    virtual BrushId select_brush(DcId dc, BrushId brush) = 0;
    virtual void set_pixel(DcId dc, int x, int y, std::uint32_t colorref) = 0;
    virtual void frame_rect(DcId dc, const Rect16& r, BrushId brush) = 0;

    // A black memory image of w x h with its own DC (CreateCompatibleBitmap(DGROUP:0x13dc)).
    virtual DcId create_image(int w, int h) = 0;
    // seg10:0x6d38 (BITMAP name) and seg10:0x6c02 (#4000 id, mode, arg), each in its own DC.
    virtual DcId load_bitmap(const std::string& name) = 0;
    virtual DcId load_graphic(int id, int mode, int arg) = 0;
    virtual BrushId create_solid_brush(std::uint32_t colorref) = 0;
    // DeleteObject of a brush the Blitter made; the id is unusable afterwards. A brush still
    // selected in a DC stays there, usable, and goes when it is out (GdiBlitter). The default
    // forgets nothing.
    virtual void delete_brush(BrushId brush) { (void)brush; }
    // CreateBitmap(8, 8, 1, 1, rows) + CreatePatternBrush: an 8 x 8 monochrome pattern brush
    // from eight row bytes (shell.md "Pattern brushes"; the start-up's seg10:0xd8-0x10f). Not
    // pure, so the HUD's fakes need not know it; the default makes none.
    virtual BrushId create_pattern_brush(const std::uint8_t (&rows)[8]) {
        (void)rows;
        return kBrushNone;
    }
    // A memory image of w x h with its own DC holding the given top-down palette indices
    // (`index` is w * h bytes, row by row): the bitmap ISPACE.DLL ordinal 2 returns with the
    // ship sheet rendered in it, which seg10:0x6ee6 selects into a new CreateCompatibleDC
    // (src/world/player_sheet.h) [BYTES seg10:0x6f7f seg10:0x6f89 seg10:0x6f8e]. The default
    // makes a black image, for fakes that do not keep pixels (M5 s1 SPRITE).
    virtual DcId create_image_from(int w, int h, const std::vector<std::uint8_t>& index) {
        (void)index;
        return create_image(w, h);
    }
    // seg10:0x552(slot, 0) and seg12:0x26a4: SelectObject back, DeleteDC and DeleteObject of an
    // image the Blitter made; the id is unusable afterwards. The default forgets nothing.
    virtual void delete_image(DcId id) { (void)id; }
    // seg10:0x6ec6 (ISPACE.DLL ordinal 6) on the bitmap behind `src`, in a new DC: a monochrome
    // image of the same size, 1 where the source is black (gfx/gfx.h Gfx::mask). Its bits reach
    // an index image as index 255 (1) and 0 (0) through the DC colours of gfx/surface.cpp, so
    // SRCAND keeps where the source was black [BYTES seg13:0x4762 seg13:0x47cb seg13:0x469f]
    // (M4 s1 DEATH). The default makes none.
    virtual DcId create_mask(DcId src) {
        (void)src;
        return kDcNone;
    }

    // The pen and line calls of the ropes and seg12:0x7256 (M4 s7 TETHER): CreatePen(style,
    // width, colorref), SelectObject(dc, pen) returning the pen that was selected,
    // DeleteObject(pen), MoveTo and LineTo (LineTo leaves out its last pixel [REF Win16 SDK
    // LineTo]). The colour goes through ADR 0007 as a brush's does. The defaults draw nothing,
    // so the fakes that never draw a line need not know them.
    virtual PenId create_pen(int style, int width, std::uint32_t colorref) {
        (void)style, (void)width, (void)colorref;
        return kPenNone;
    }
    virtual PenId select_pen(DcId dc, PenId pen) {
        (void)dc, (void)pen;
        return kPenNone;
    }
    virtual void delete_pen(PenId pen) { (void)pen; }
    virtual void move_to(DcId dc, int x, int y) { (void)dc, (void)x, (void)y; }
    virtual void line_to(DcId dc, int x, int y) { (void)dc, (void)x, (void)y; }

    // GetObject(hbm, 14, &bm)'s bmWidth and bmHeight of the bitmap behind `id`, as seg10:0x6308
    // measures the image it rescales [BYTES seg10:0x63c8] (s8-size-verify.md claim 31) (M4 s8
    // SIZE-CORE). False, with w and h untouched, for an id the Blitter does not hold (a GetObject
    // that fails); the default holds none.
    virtual bool image_size(DcId id, int& w, int& h) const {
        (void)id, (void)w, (void)h;
        return false;
    }
    // The pixels of the image behind `id` as 8-bit indices, top-down, w * h; a monochrome image's
    // bits read as 0 and 255, the indices GDI maps them to on an index image (gfx/surface.h's DC
    // colours). They let seg10:0x6308 make its copy from Wine's StretchBlt rule on every host
    // (world/rescale.h rescale_image) [DESIGN ADR 0017 decision 2] (M4 s8 fixer, review M1).
    // False when the Blitter holds no pixels for `id`; the default holds none, so the copy goes
    // through stretch_blt.
    virtual bool read_index(DcId id, std::vector<std::uint8_t>& px, int& w, int& h) const {
        (void)id, (void)px, (void)w, (void)h;
        return false;
    }
};

// The window's Blitter, the one the wave pass clips (GdiBlitter registers itself on
// construction and leaves on destruction): the wave's portable routines that draw beside
// seg8:0xb76 (the gate beam, the stars, update.h) reach it through UpdateHost::blitter()
// [DESIGN ADR 0013 decision 1] (M3 s4 DRAW). Null when there is none (host tests set their own).
Blitter* wave_blitter();
void set_wave_blitter(Blitter* b);

// One recorded call (RecordingBlitter). Unused fields stay 0.
struct BlitCall {
    enum Op {
        kBitBlt, kPatBlt, kStretchBlt, kStretchMode, kSelectBrush, kSetPixel, kFrameRect,
        // M4 s7 TETHER: kCreatePen (x = style, w = width, rop = colour, pen = the new id),
        // kSelectPen (dst, pen), kDeletePen (pen), kMoveTo and kLineTo (dst, x, y).
        kCreatePen, kSelectPen, kDeletePen, kMoveTo, kLineTo
    };
    Op op = kBitBlt;
    DcId dst = 0;
    int x = 0, y = 0, w = 0, h = 0;
    DcId src = 0;
    int sx = 0, sy = 0, sw = 0, sh = 0;
    std::uint32_t rop = 0;   // ROP; the mode for kStretchMode; the colour for kSetPixel
    BrushId brush = 0;       // kSelectBrush, kFrameRect
    PenId pen = 0;           // kCreatePen, kSelectPen, kDeletePen
    bool operator==(const BlitCall& o) const {
        return op == o.op && dst == o.dst && x == o.x && y == o.y && w == o.w && h == o.h &&
               src == o.src && sx == o.sx && sy == o.sy && sw == o.sw && sh == o.sh &&
               rop == o.rop && brush == o.brush && pen == o.pen;
    }
};
// Shorthands for expected calls.
inline BlitCall bit_blt_call(DcId dst, int x, int y, int w, int h, DcId src, int sx, int sy,
                             std::uint32_t rop) {
    BlitCall c;
    c.op = BlitCall::kBitBlt, c.dst = dst, c.x = x, c.y = y, c.w = w, c.h = h;
    c.src = src, c.sx = sx, c.sy = sy, c.rop = rop;
    return c;
}
inline BlitCall pat_blt_call(DcId dst, int x, int y, int w, int h, std::uint32_t rop) {
    BlitCall c;
    c.op = BlitCall::kPatBlt, c.dst = dst, c.x = x, c.y = y, c.w = w, c.h = h, c.rop = rop;
    return c;
}
// M4 s7 TETHER: the pen and line calls.
inline BlitCall create_pen_call(int style, int width, std::uint32_t colorref, PenId id) {
    BlitCall c;
    c.op = BlitCall::kCreatePen, c.x = style, c.w = width, c.rop = colorref, c.pen = id;
    return c;
}
inline BlitCall select_pen_call(DcId dc, PenId pen) {
    BlitCall c;
    c.op = BlitCall::kSelectPen, c.dst = dc, c.pen = pen;
    return c;
}
inline BlitCall delete_pen_call(PenId pen) {
    BlitCall c;
    c.op = BlitCall::kDeletePen, c.pen = pen;
    return c;
}
inline BlitCall move_to_call(DcId dc, int x, int y) {
    BlitCall c;
    c.op = BlitCall::kMoveTo, c.dst = dc, c.x = x, c.y = y;
    return c;
}
inline BlitCall line_to_call(DcId dc, int x, int y) {
    BlitCall c;
    c.op = BlitCall::kLineTo, c.dst = dc, c.x = x, c.y = y;
    return c;
}

// A Blitter that draws nothing and records every drawing call, for host tests. Resources get
// ids counting up from 0x100 (brushes from 0x200); select_brush tracks each DC's brush.
class RecordingBlitter : public Blitter {
public:
    std::vector<BlitCall> calls;

    void bit_blt(DcId dst, int x, int y, int w, int h, DcId src, int sx, int sy,
                 std::uint32_t rop) override;
    void pat_blt(DcId dst, int x, int y, int w, int h, std::uint32_t rop) override;
    void stretch_blt(DcId dst, int x, int y, int w, int h, DcId src, int sx, int sy, int sw,
                     int sh, std::uint32_t rop) override;
    void set_stretch_mode(DcId dc, int mode) override;
    BrushId select_brush(DcId dc, BrushId brush) override;
    void set_pixel(DcId dc, int x, int y, std::uint32_t colorref) override;
    void frame_rect(DcId dc, const Rect16& r, BrushId brush) override;
    DcId create_image(int w, int h) override;
    DcId load_bitmap(const std::string& name) override;
    DcId load_graphic(int id, int mode, int arg) override;
    BrushId create_solid_brush(std::uint32_t colorref) override;
    void delete_brush(BrushId brush) override { deleted_brushes.push_back(brush); }
    BrushId create_pattern_brush(const std::uint8_t (&rows)[8]) override;
    DcId create_image_from(int w, int h, const std::vector<std::uint8_t>& index) override;
    void delete_image(DcId id) override;
    // Recorded as an image named "mask" whose `graphic` is the source id.
    DcId create_mask(DcId src) override;
    // M4 s8 SIZE-CORE: the size an image was made with (create_image, create_image_from) or given
    // by set_image_size (a loaded bitmap or graphic, recorded as 0 x 0); false for an id it never
    // handed out, one delete_image freed, or a 0 x 0 record.
    bool image_size(DcId id, int& w, int& h) const override;
    void set_image_size(DcId id, int w, int h);

    // M4 s7 TETHER: pens get ids counting up from 0x300; select_pen tracks each DC's pen and
    // returns the previous one (kPenNone at first).
    PenId create_pen(int style, int width, std::uint32_t colorref) override {
        const PenId id = next_pen_++;
        calls.push_back(create_pen_call(style, width, colorref, id));
        pens.push_back(Pen{id, colorref});
        return id;
    }
    PenId select_pen(DcId dc, PenId pen) override {
        calls.push_back(select_pen_call(dc, pen));
        for (auto& [d, p] : selected_pen_)
            if (d == dc) {
                const PenId old = p;
                p = pen;
                return old;
            }
        selected_pen_.emplace_back(dc, pen);
        return kPenNone;
    }
    void delete_pen(PenId pen) override { calls.push_back(delete_pen_call(pen)); }
    void move_to(DcId dc, int x, int y) override { calls.push_back(move_to_call(dc, x, y)); }
    void line_to(DcId dc, int x, int y) override { calls.push_back(line_to_call(dc, x, y)); }
    struct Pen { PenId id; std::uint32_t colorref; };
    std::vector<Pen> pens;

    // What the resource calls were given, by id. `pixels` holds create_image_from's indices.
    struct Image { DcId id; int w, h; std::string name; int graphic; std::vector<std::uint8_t> pixels{}; };
    std::vector<Image> images;
    std::vector<DcId> deleted;  // delete_image's ids in call order
    // A solid brush's COLORREF; a pattern brush has colorref 0 and its eight rows.
    struct Brush { BrushId id; std::uint32_t colorref; std::array<std::uint8_t, 8> rows{}; };
    std::vector<Brush> brushes;
    std::vector<BrushId> deleted_brushes;  // delete_brush's ids in call order

private:
    DcId next_dc_ = 0x100;
    BrushId next_brush_ = 0x200;
    std::vector<std::pair<DcId, BrushId>> selected_;
    PenId next_pen_ = 0x300;                            // M4 s7 TETHER
    std::vector<std::pair<DcId, PenId>> selected_pen_;  // M4 s7 TETHER
};

// A point in screen pixels.
struct Point16 {
    std::int16_t x = 0, y = 0;
};
// seg8:0x29ea: a world point (dword +0x04: x, y) to the screen ([View](world.md#view)); the
// view owner provides it.
using ToScreen = std::function<Point16(std::int16_t x, std::int16_t y)>;
// The screen point of (x, y), or (0, 0) without a mapping [DESIGN].
inline Point16 screen_or_origin(const ToScreen& to_screen, std::int16_t x, std::int16_t y) {
    return to_screen ? to_screen(x, y) : Point16{};
}

// The DGROUP words seg8:0xb76 reads and writes. Names follow world.md where it gives one; the
// others are named by address.
struct SpriteGlobals {
    DcId window_dc = kDcWindow;          // DGROUP:0x13dc
    std::int16_t ship_pool = kPoolShips; // DGROUP:0x9324
    std::int16_t player = 0;             // DGROUP:0x9646
    std::int16_t play_w = 0;             // W, DGROUP:0x90ea
    std::int16_t play_h = 0;             // H, DGROUP:0x90ec
    std::int16_t autopilot = 0;          // DGROUP:0x951a: not 0 while the view pans or the computer flies
                                         // the player's ship; the player then moves on screen
    std::int16_t shake_vx = 0;           // DGROUP:0x238c, the shake's x velocity: the view shakes while not 0 [BYTES seg8:0x0]
    std::int16_t shake_vy = 0;           // DGROUP:0x238e, its y velocity; the sprite routine also reads it as
                                         // "re-pin the player once" and clears it [BYTES seg8:0xc75]
    std::int16_t served_ship = 0;        // DGROUP:0x952e, the ship the ambulance is serving, -1 when idle
    std::int16_t lift = 0;               // DGROUP:0x9e47, the ambulance's lift, 0 ... 15
    std::int16_t amb_state = 0;          // DGROUP:0x9e49, the ambulance's state 0 ... 10
    std::int16_t dg_913a = 0;            // DGROUP:0x913a [OPEN]
    std::int16_t dg_913c = 0;            // DGROUP:0x913c [OPEN]
    BrushId player_mask_brush = 0;       // DGROUP:0x5ea8, the 0x00A000C9 PatBlt's brush (WaveGraphics::mask)
};

// seg8:0xb76(pool*256 + rec, kind, srcDC, masked) [BYTES seg8:0xb76]: draws one object's cell on
// the window DC, erasing what its last cell uncovered. Returns the routine's result (0 for the
// first early exit, 1 otherwise). Kinds: 4 and 5 move the screen position without drawing
// (5 only off screen), 6 blits SRCPAINT without an erase, 7 draws a 3 x 3 WHITENESS dot; every
// other kind (the callers pass 1) erases and blits. `masked` picks MERGECOPY over SRCCOPY:
// MERGECOPY uses whatever brush the caller selected into the window DC.
int draw_sprite(Pools& pools, std::int16_t pool_rec, std::int16_t kind, DcId src_dc,
                std::int16_t masked, SpriteGlobals& g, const ToScreen& to_screen, Blitter& out);

// The erase that seg8:0xb76 makes before the blit (seg8:0xdfd-0x1015), separated so the
// geometry is testable on its own: dx, dy are the move (+0x00 - +0x08, +0x02 - +0x0a), the
// cell is at (x, y) now and was at (old_x, old_y); size and gap are +0x22 and +0x24.
// Returns true when the gap case replaces the erase and the blit by one larger blit (made
// here); false when the caller still blits the cell (after the strips or the old cell were
// blacked here).
bool erase_and_merge(Blitter& out, DcId dst, DcId src, std::int16_t x, std::int16_t y,
                     std::int16_t old_x, std::int16_t old_y, std::int16_t size,
                     std::int16_t gap, std::int16_t src_x, std::int16_t src_y,
                     std::uint32_t rop);

#ifdef _WIN32
// The Blitter on GDI (sprite_win32.cpp): kDcWindow is the renderer's surface DC (Gfx::dc(),
// looked up on every call because a resize makes a new surface); every other DC is an index
// image of the renderer (Gfx::create_image, load_bitmap, load_graphic) or one the caller binds.
// Colours go through Gfx::dc_colour (ADR 0007). Brushes it creates are deleted with it; stock
// brushes are GetStockObject(id - kBrushStock).
class GdiBlitter : public Blitter {
public:
    explicit GdiBlitter(gfx::Gfx& gfx);
    ~GdiBlitter() override;
    GdiBlitter(const GdiBlitter&) = delete;
    GdiBlitter& operator=(const GdiBlitter&) = delete;

    // An image the caller made gets a DC id; the blitter keeps it alive.
    DcId bind(std::shared_ptr<gfx::Surface> image);
    // A brush the caller made (the HUD's METAL pattern brush): an id, not deleted here.
    BrushId bind_brush(HBRUSH brush);
    HDC hdc(DcId id) const;
    HBRUSH hbrush(BrushId id) const;
    // The image behind a DC id, null for the window and unknown ids.
    std::shared_ptr<gfx::Surface> image(DcId id) const;
    // SelectClipRgn(DGROUP:0x13dc, DGROUP:0x12) of the wave pass (seg7:0x84a): the wave's draws
    // on the window DC are clipped to the play rectangle from now on. The port clips the wave's
    // own blits only, not the HUD canvas that shares the surface [DESIGN ADR 0013] [OPEN Status
    // display at wave start] (M3 s2 fixer).
    void set_window_clip(const Rect16& r) {
        clip_ = r;
        clipped_ = true;
    }

    void bit_blt(DcId dst, int x, int y, int w, int h, DcId src, int sx, int sy,
                 std::uint32_t rop) override;
    void pat_blt(DcId dst, int x, int y, int w, int h, std::uint32_t rop) override;
    void stretch_blt(DcId dst, int x, int y, int w, int h, DcId src, int sx, int sy, int sw,
                     int sh, std::uint32_t rop) override;
    void set_stretch_mode(DcId dc, int mode) override;
    BrushId select_brush(DcId dc, BrushId brush) override;
    void set_pixel(DcId dc, int x, int y, std::uint32_t colorref) override;
    void frame_rect(DcId dc, const Rect16& r, BrushId brush) override;
    DcId create_image(int w, int h) override;
    DcId load_bitmap(const std::string& name) override;
    DcId load_graphic(int id, int mode, int arg) override;
    BrushId create_solid_brush(std::uint32_t colorref) override;
    // A borrowed or unknown id does nothing. A brush still selected in the window DC or an
    // image's DC waits in retired_brushes_ until a later call finds it out of every DC: GDI does
    // not delete a selected object [REF Win32 SDK DeleteObject], and the wave leaves shot
    // brushes selected on purpose (world/update.cpp).
    void delete_brush(BrushId brush) override;
    BrushId create_pattern_brush(const std::uint8_t (&rows)[8]) override;
    DcId create_image_from(int w, int h, const std::vector<std::uint8_t>& index) override;
    void delete_image(DcId id) override;
    DcId create_mask(DcId src) override;
    // The bound Surface's width and height (M4 s8 SIZE-CORE).
    bool image_size(DcId id, int& w, int& h) const override;
    // The bound Surface's pixels after GdiFlush (M4 s8 fixer).
    bool read_index(DcId id, std::vector<std::uint8_t>& px, int& w, int& h) const override;
    // M4 s7 TETHER: the pens (stock pens are GetStockObject(id - kPenStock)); the line calls on
    // the window DC take the pass's clip as the blits do.
    PenId create_pen(int style, int width, std::uint32_t colorref) override;
    PenId select_pen(DcId dc, PenId pen) override;
    void delete_pen(PenId pen) override;
    void move_to(DcId dc, int x, int y) override;
    void line_to(DcId dc, int x, int y) override;

private:
    BrushId brush_id(HBRUSH h);
    PenId pen_id(HPEN h);         // M4 s7 TETHER
    HPEN hpen(PenId id) const;    // M4 s7 TETHER
    PenId next_pen_ = 0x300;      // M4 s7 TETHER
    // M4 s7 TETHER: the pens it created (owned, deleted with it or by delete_pen) and the ones a
    // DC held before (known, borrowed, never deleted here).
    std::map<PenId, platform::MaybeOwnedPen> pens_;
    // The window DC with the pass's clip applied (SaveDC + IntersectClipRect), undone by
    // unclip() (RestoreDC) [DESIGN ADR 0013].
    HDC clip(DcId id, HDC d) const;
    void unclip(DcId id, HDC d) const;
    Rect16 clip_{};
    bool clipped_ = false;
    gfx::Gfx& gfx_;
    DcId next_dc_ = 0x100;
    BrushId next_brush_ = 0x200;
    std::map<DcId, std::shared_ptr<gfx::Surface>> images_;
    // The brushes it created (owned, deleted with it) and the ones it knows without owning
    // (bind_brush: the HUD's METAL brush; brush_id: a brush a DC held before), borrowed.
    std::map<BrushId, platform::MaybeOwnedBrush> brushes_;
    // Whether the window DC or an image's DC has the brush selected.
    bool brush_selected(HBRUSH brush) const;
    // Ids given to delete_brush whose brush was still selected; their owners stay in brushes_.
    std::set<BrushId> retired_brushes_;
};
#endif

}  // namespace is::world
