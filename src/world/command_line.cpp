// The command line's text and notices (command_line.h).
#include "world/command_line.h"

#include <utility>

#include "world/world.h"

namespace is::world {

std::string held_command_line(std::string text) {
    if (text.size() > kCommandLineMax) {
        base::guard_todo_site("a command line past the 80 bytes of its buffer is cut", "DGROUP:0x8630");
        text.resize(kCommandLineMax);
    }
    return text;
}

std::string loaded_40(std::string text) {
    if (text.size() > 39) text.resize(39);
    return text;
}

void command_line_notice(World& w, std::string text) {
    w.command_line = held_command_line(std::move(text));
    w.command_line_changed = 1;
}

}  // namespace is::world
