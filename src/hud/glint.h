// The glint of an object's cell (docs/re/world.md "Object pictures", 3): one pixel that drifts over
// the 43-pixel cell of the target display, the icon column and the ships' windows against the
// object's motion, as if the object flew past a star. It shows only where the cell is black, and
// each time it leaves the cell it enters at the other side, at a place that rand() draws. Portable.
#pragma once

#include <cstdint>
#include <functional>

#include "hud/canvas.h"

namespace is::hud {

// The glint's words of a mark entry DGROUP:0x6e38 + 0x1e·d. They are 0 when the program starts and
// nothing resets the place, the colour or the lit flag [BYTES seg13:0x5460-0x563b].
struct Glint {
    int count = 0;           // +0x14: 0, 1, 2, 0, ...; the glint moves at 0 (target.h plan_cell)
    bool lit = false;        // +0x06: the pixel is on the screen
    Colour colour = 0;       // +0x08: black until the glint first leaves the cell, then cyan
    std::int16_t x = 0, y = 0;  // +0x10, +0x12: the place in the cell, 0 ... 43
};

// What moves the glint of an object.
struct CellMotion {
    std::int16_t vx = 0, vy = 0;            // the object's words +0x0c, +0x0e
    std::int16_t shake = 0;                 // DGROUP:0x238c: the view shakes while not 0
    std::int16_t shake_x = 0, shake_y = 0;  // DGROUP:0x2390, 0x2392
    bool still() const { return shake == 0 && vx == 0 && vy == 0; }
};

// The pixels of the window a cell is drawn in.
class CellPixels {
public:
    virtual ~CellPixels() = default;
    virtual bool black(int x, int y) const = 0;  // GetPixel(hdc, x, y) = 0
    virtual void set(int x, int y, Colour c) = 0;  // SetPixel
};
class CanvasPixels final : public CellPixels {
public:
    explicit CanvasPixels(Canvas& c) : c_(c) {}
    bool black(int x, int y) const override { return c_.is_black(Img::kScreen, x, y); }
    void set(int x, int y, Colour c) override { c_.set_pixel(Img::kScreen, x, y, c); }

private:
    Canvas& c_;
};

// Where a cell's glint is drawn: the mark's origin +0x16 / +0x18 and the scale shift of the call, any word:
// a shift takes its low five bits [BYTES seg13:0x54ac-0x54b9 seg13:0x55de-0x55fe].
struct GlintPlace {
    int ox = 0, oy = 0;
    int scale = 0;
};

// seg13:0x5460(hdc, 0, d, pool, rec, scale), before the picture: the glint's pixel black again. An
// object that stands still, with a view that does not shake, keeps its glint.
void erase_glint(Glint& g, const CellMotion& m, const GlintPlace& at, CellPixels& px);
// seg13:0x54da(hdc, 0, d, pool, rec, scale), after the picture: the glint a quarter of the object's
// velocity back (and of the shake's on), `rand` drawn once for each side of the cell it leaves, and
// its pixel where the cell is black.
void move_glint(Glint& g, const CellMotion& m, const GlintPlace& at, CellPixels& px, const std::function<int()>& rand);

}  // namespace is::hud
