#ifdef _WIN32
#include "hud/cell_view_win32.h"

#include "app/app.h"
#include "gfx/gfx_win32.h"
#include "settings/settings.h"
#include "world/flight.h"
#include "world/flight_hooks.h"
#include "world/view.h"

namespace is::hud {

CellView program_cell_view() {
    const world::ViewState& view = world::flight_view();
    CellView v;
    v.shake = world::flight_globals().shake_vx;
    v.shake_x = view.shake_x;
    v.shake_y = view.shake_y;
    v.ship_anim = app::g.ini ? app::g.ini->get_int(settings::kGameSection, "ShipAnim", 1) : 1;
    return v;
}

gfx::ImagePtr lent_image(Img source, const gfx::ImagePtr& image) {
    if (image || source != Img::kLogoStrip || !app::g.gfx) return image;
    return gfx::logo_strip(*app::g.gfx);
}

}  // namespace is::hud
#endif
