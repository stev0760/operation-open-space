// GdiBlitter, the wave's Blitter (sprite.h) on GDI, in sprite_win32.cpp. Win32 only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "platform/handles_win32.h"
#include "world/sprite.h"

namespace is::gfx {
class Gfx;
class Surface;
}  // namespace is::gfx

namespace is::world {

class World;

// The Blitter on GDI (sprite_win32.cpp): kDcWindow is the renderer's surface DC (surface_dc,
// looked up on every call because a resize makes a new surface); every other DC is an index
// image of the renderer (Gfx::create_image, load_bitmap, load_graphic) or one the caller binds.
// Colours go through gfx::dc_colour (ADR 0007). Brushes it creates are deleted with it; stock
// brushes are GetStockObject(id - kBrushStock).
class GdiBlitter : public Blitter {
public:
    // The World whose brush tables (rock_images.h wave_graphics) and rope pens (tether.h
    // TetherState::pens) hold this Blitter's ids; its end empties them, so the World must outlive it.
    GdiBlitter(World& w, gfx::Gfx& gfx);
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
    PenId next_pen_ = kPenFirst;  // M4 s7 TETHER
    // M4 s7 TETHER: the pens it created (owned, deleted with it or by delete_pen) and the ones a
    // DC held before (known, borrowed, never deleted here).
    std::map<PenId, platform::MaybeOwnedPen> pens_;
    // The window DC with the pass's clip applied (SaveDC + IntersectClipRect), undone by
    // unclip() (RestoreDC) [DESIGN ADR 0013].
    HDC clip(DcId id, HDC d) const;
    void unclip(DcId id, HDC d) const;
    Rect16 clip_{};
    bool clipped_ = false;
    World& w_;
    gfx::Gfx& gfx_;
    // The ids are given from their ranges in turn and again once free (sprite.h next_free_id).
    DcId next_dc_ = kDcFirst;
    BrushId next_brush_ = kBrushFirst;
    BrushId next_brush_id();
    PenId next_pen_id();
    std::map<DcId, std::shared_ptr<gfx::Surface>> images_;
    // The brushes it created (owned, deleted with it) and the ones it knows without owning
    // (bind_brush: the HUD's METAL brush; brush_id: a brush a DC held before), borrowed.
    std::map<BrushId, platform::MaybeOwnedBrush> brushes_;
    // Whether the window DC or an image's DC has the brush selected.
    bool brush_selected(HBRUSH brush) const;
    // Ids given to delete_brush whose brush was still selected; their owners stay in brushes_.
    std::set<BrushId> retired_brushes_;
};

}  // namespace is::world
#endif
