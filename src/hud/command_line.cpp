// The draw of the command line (command_line.h).
#include "hud/command_line.h"

#include "base/guard.h"
#include "world/play_mode.h"
#include "world/world.h"

namespace is::hud {

void draw_command_line(world::World& w, Canvas& c, const shell::Box& line,
                       const std::function<std::string(int)>& lang) {
    if (w.play_mode != world::PlayMode::kCommand || w.command_line_changed == 0) return;  // [BYTES seg7:0x1f45-0x1f53]
    w.command_line_changed = 0;  // [BYTES seg7:0x1f5d]
    constexpr int kIndent = 10;
    c.pat_blt(Img::kScreen, line.x + kIndent, line.y, line.cx - kIndent, line.cy, kBlackness, Brush::none());
    std::string text = lang(kCommandLineLabel) + w.command_line;
    if (text.size() > kLabelledLineMax) {  // no bound in the original [DESIGN ADR 0016 decision 2]
        base::guard_todo_site("a command line past the 250 bytes of its buffer is cut", "DGROUP:0x8e68");
        text.resize(kLabelledLineMax);
    }
    ClippedText t;  // [BYTES seg7:0x1f57-0x1fbe seg7:0x200b-0x2032]
    t.font_h = 14;
    t.font_w = 9;
    t.colour = 0x02FFFF00;  // PALETTERGB(0, 255, 255)
    t.back = 0;
    t.x = line.x + kIndent;
    t.y = line.y;
    t.clip = {line.x, line.y, line.x + line.cx, line.y + line.cy};
    t.text = text;
    c.clipped_text(Img::kScreen, t);
}

}  // namespace is::hud
