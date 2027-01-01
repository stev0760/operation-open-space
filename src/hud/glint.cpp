#include "hud/glint.h"

#include "base/arith16.h"

namespace is::hud {

namespace {

constexpr std::int16_t kCellLast = 0x2b;       // the last place in the cell [BYTES seg13:0x5579 seg13:0x55b7]
constexpr int kCellPlaces = 0x2b;              // rand() % 43 [BYTES seg13:0x558d seg13:0x55cb]
constexpr Colour kGlintColour = 0x00FFFF00;    // [BYTES seg13:0x5597 seg13:0x55d5]

int on_screen(std::int16_t place, int origin, int scale) {
    return sar16(add16(place, static_cast<std::int16_t>(origin)), shift_count(scale));  // `sar ax, cl`
}

// A glint past one side of the cell enters at the other, at a drawn place along it.
void wrap(std::int16_t& along, std::int16_t& across, Colour& colour, const std::function<int()>& rand) {
    if (along >= 0 && along <= kCellLast) return;
    along = along < 0 ? kCellLast : std::int16_t{0};
    across = static_cast<std::int16_t>(rand() % kCellPlaces);
    colour = kGlintColour;
}

}  // namespace

void erase_glint(Glint& g, const CellMotion& m, const GlintPlace& at, CellPixels& px) {
    if (m.still() || !g.lit) return;  // [BYTES seg13:0x5474-0x54a2]
    px.set(on_screen(g.x, at.ox, at.scale), on_screen(g.y, at.oy, at.scale), 0);
    g.lit = false;  // [BYTES seg13:0x54cb]
}

void move_glint(Glint& g, const CellMotion& m, const GlintPlace& at, CellPixels& px, const std::function<int()>& rand) {
    if (m.still()) return;  // [BYTES seg13:0x54ee-0x5511]
    g.x = sub16(g.x, sar16(m.vx, 2));  // [BYTES seg13:0x552d-0x5543]
    g.y = sub16(g.y, sar16(m.vy, 2));
    if (m.shake != 0) {  // [BYTES seg13:0x5547-0x555e]
        g.x = add16(g.x, sar16(m.shake_x, 2));
        g.y = add16(g.y, sar16(m.shake_y, 2));
    }
    wrap(g.x, g.y, g.colour, rand);  // [BYTES seg13:0x5562-0x5597]
    wrap(g.y, g.x, g.colour, rand);  // [BYTES seg13:0x55a0-0x55d5]
    const int x = on_screen(g.x, at.ox, at.scale), y = on_screen(g.y, at.oy, at.scale);
    g.lit = px.black(x, y);  // [BYTES seg13:0x5606-0x560d seg13:0x5622 seg13:0x562e]
    if (g.lit) px.set(x, y, g.colour);
}

}  // namespace is::hud
