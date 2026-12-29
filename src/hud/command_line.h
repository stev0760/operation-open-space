// The draw of the command line seg7:0x1f38 (docs/re/pilots.md "The command line"): what the player's
// ship is doing under the computer pilot, in cyan over the foot of the play area, while the play mode
// is Command. The text and the word that says it changed are the World's (world/command_line.h).
// Portable.
#pragma once

#include <cstddef>
#include <functional>
#include <string>

#include "hud/canvas.h"
#include "shell/geometry.h"

namespace is::world {
class World;
}

namespace is::hud {

constexpr int kCommandLineLabel = 2345;  // "Cmd Mode: "
// DGROUP:0x8e68, where the label and the text meet, has 250 bytes.
constexpr std::size_t kLabelledLineMax = 249;

// seg7:0x1f38() [BYTES seg7:0x1f38-0x207f]: nothing unless DGROUP:0x9134 = 1 and DGROUP:0x58c != 0,
// which it clears. Then the line's rectangle DGROUP:0x1d28 (`line`, seg2:0xca4: shell::clip_rect) is
// blacked but for its first ten columns, and the label and the text stand at its left edge + 10 in
// Arial 14 x 9, clipped to the rectangle. `lang` is LoadString.
void draw_command_line(world::World& w, Canvas& c, const shell::Box& line,
                       const std::function<std::string(int)>& lang);

}  // namespace is::hud
