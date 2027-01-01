// The race display, seg11:0x41bc, which stands in the left display in place of the target (docs/re/races.md "The race
// display"): the place, the times and the laps, and the countdown beside the finish line. Portable, no Win32.
#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "briefing/lang_format.h"
#include "hud/canvas.h"
#include "shell/geometry.h"
#include "world/race.h"

namespace is::world {
class World;
struct UpdateCtx;
}  // namespace is::world

namespace is::hud {

// Where the display is drawn, and the strings it draws with.
struct RaceScreen {
    // The window's canvas; null in a run that has no screen, which plays the same race and draws nothing.
    Canvas* canvas = nullptr;
    // The left display on the screen, whose client area the lines stand in, and the play rectangle DGROUP:0x12, which
    // the countdown beside the finish line is cut at.
    shell::Box panel{};
    shell::Rect play{};
    bool monochrome = false;        // DGROUP:0x90ee = 1, a display of one bit
    briefing::LangLookup lang = {};  // LoadString(DGROUP:0x9212, id)
};

// seg11:0x41bc(hdc, full, show), cdecl. The ship mover calls it every 9th frame without `full`, the display's repaint
// with `full` and `show` [BYTES seg11:0x4108-0x418e seg11:0x2453-0x2475]; `show` says that the left display shows the
// target. What the game goes on by runs in every call, whatever is drawn and wherever: with `show` the player's place is
// counted (world/race.h count_place) [BYTES seg11:0x4274], and before the gun the countdown steps on (step_countdown)
// [BYTES seg11:0x45f6-0x487c]. In the repaint the canvas' view is the panel and is left so.
void race_display(world::UpdateCtx& c, world::World& w, const RaceScreen& screen, bool full, bool show);

// ---- the lines

// One line of the display, a TextOut at x = 1 of the panel. An empty text is a line that is not drawn.
struct RaceLine {
    int y = 0;
    Colour colour = 0;
    std::string text;
};
constexpr Colour kRaceGreen = 0x0000FF00, kRaceYellow = 0x0000FFFF;

// The title, L + 2194 " LAP RACE - " + the directory [BYTES seg11:0x41f1-0x421e].
std::string race_title(const world::World& w, const briefing::LangLookup& lang);
// The place line: the ordinal of RaceState::place + 2195 " PLACE", and for a player who has not finished the laps that
// are left, 2196 " LAST LAP" or 2197 " LAPS TO GO   " [BYTES seg11:0x4279-0x4341].
std::string place_text(const world::World& w, const briefing::LangLookup& lang);
// What stands below it at wave frame `frame`: before the gun 2203 "PREPARE TO RACE" alone; after it the best lap, the lap
// and the race's time, in the order of the original's calls [BYTES seg11:0x43a7-0x462b].
std::array<RaceLine, 3> race_lines(const world::World& w, std::uint32_t frame, const briefing::LangLookup& lang);

// The text of a step of the countdown and its colour; empty for a step that shows none or clears the place.
RaceLine countdown_line(world::CountdownShown::What what, const briefing::LangLookup& lang);

}  // namespace is::hud
