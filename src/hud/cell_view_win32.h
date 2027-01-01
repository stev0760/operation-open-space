// The words beside the World that the program's cells read (hud/target.h CellView). Win32 only.
#pragma once

#ifdef _WIN32
#include "gfx/gfx.h"
#include "hud/canvas.h"
#include "hud/target.h"

namespace is::hud {

// The view's shake and INI ShipAnim, 1 without the key [BYTES seg6:0xd0a].
CellView program_cell_view();
// What a canvas takes for `source` (target.h lend_cell_images): the slot's `image`, and for the logo strip
// without one the renderer's seg10:0x39a8 strip (650 x 52, 14 logo cells), as the briefing's canvas does
// [DESIGN].
gfx::ImagePtr lent_image(Img source, const gfx::ImagePtr& image);

}  // namespace is::hud
#endif
