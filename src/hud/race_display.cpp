#include "hud/race_display.h"

#include "base/arith16.h"
#include "world/race_time.h"
#include "world/record_checks.h"
#include "world/update.h"
#include "world/world.h"

namespace is::hud {

namespace {

constexpr int kLineX = 1;
constexpr int kPlaceY = 18, kBestLapY = 32, kRaceTimeY = 46, kLapY = 60;
constexpr int kPlaceW = 270, kPlaceH = 14;       // the box that clears the place line [BYTES seg11:0x436b-0x437b]
constexpr std::size_t kPlaceLineMost = 30;       // the byte that ends the line before it is kept [BYTES seg11:0x4357]
constexpr std::uint32_t kLastLapFrames = 140;    // how long a lap's time stands after the line [BYTES seg11:0x4467]
constexpr int kCountdownFont = 1;                // the bitmap font 12 x 18 [BYTES seg11:0x4757]
constexpr int kCountdownW = 50, kCountdownH = 30;  // the box that clears it [BYTES seg11:0x482e-0x4836]

const world::ShipRecord& player_ship(const world::World& w) { return w.ships[static_cast<std::size_t>(w.player)]; }

// The player's `race_status` is not kRacing: he has finished or was stopped.
bool stopped_or_finished(const world::World& w) {
    return world::rec_ok(w.pools, world::kPoolShips, w.player) &&
           w.pools.rec(world::kPoolShips, w.player).race_status != world::kRacing;
}

// The lap the player is in, from 1: laps + 1, or -laps while the finish line is ahead of him, which is the same lap
// [BYTES seg11:0x42ab-0x42cb seg11:0x4437-0x4457].
std::int16_t running_lap(const world::World& w) {
    const std::int16_t laps = player_ship(w).laps;
    return laps < 0 ? world::sub16(0, laps) : world::add16(laps, 1);
}

// The lap line: the last lap for a moment after the line and from the player's finish on, otherwise the running one
// [BYTES seg11:0x4422-0x4556].
std::string lap_text(const world::World& w, std::uint32_t frame, const briefing::LangLookup& lang) {
    const world::RaceState& r = w.race;
    const std::size_t p = static_cast<std::size_t>(w.player);
    const bool over = stopped_or_finished(w);
    std::int16_t lap = over ? r.laps : running_lap(w);
    std::uint32_t time = frame - r.crossing[p];
    if (over || (r.crossing[p] + kLastLapFrames > frame && r.best_lap[p] != 0)) {
        if (!over) lap = world::sub16(lap, 1);
        time = r.crossing[p] - r.crossing_before[p];
    }
    return lang(2199) + std::to_string(lap) + lang(2200) + world::race_clock(time);
}

// RACE TIME while the player races, FINAL TIME from his finish on. In a race that ended without him the word still holds
// the gun's frame, which stands there as a time, as in the original [BYTES seg11:0x455b-0x45f4] [ORACLE race-0002].
std::string race_time_text(const world::World& w, std::uint32_t frame, const briefing::LangLookup& lang) {
    const std::uint32_t start = w.race.start[static_cast<std::size_t>(w.player)];
    return stopped_or_finished(w) ? lang(2202) + world::race_clock(start) : lang(2201) + world::race_clock(frame - start);
}

// The directory itself, DGROUP:0x38c8, ends one character before its last '-' from the first repaint on: of
// "D:\\FAST - RACE\\" the next one shows "D:\\FAST", and so does the debriefing's page. A '-' in the first three
// characters does not count [BYTES seg11:0x4223-0x4249].
void cut_directory(std::string& directory) {
    const std::size_t at = directory.rfind('-');
    if (at != std::string::npos && at > 2) directory.resize(at - 1);
}

// The line as it is to stand, kept in RaceState::place_line. Returns whether it is another than before, when the original
// clears the line first [BYTES seg11:0x4344-0x437b].
bool take_place_line(world::RaceState& r, std::string text) {
    if (text == r.place_line) return false;
    if (text.size() > kPlaceLineMost) text.resize(kPlaceLineMost);
    r.place_line = std::move(text);
    return true;
}

// The display's lines on the panel, over what stands there or, in the repaint, on the black that it has laid.
void draw_line(Canvas& canvas, const RaceLine& line, bool full) {
    if (line.text.empty()) return;
    if (full)
        canvas.text_out(Img::kScreen, kLineX, line.y, kTaLeft, line.colour, line.text);
    else
        canvas.opaque_text_out(Img::kScreen, kLineX, line.y, line.colour, 0, line.text);
}

// The countdown on the wave's screen, beside the finish line [BYTES seg11:0x4736-0x475e seg11:0x4822-0x4836].
void draw_countdown(Canvas& canvas, const shell::Rect& play, const world::CountdownShown& step,
                    const briefing::LangLookup& lang) {
    canvas.set_view(play.left, play.top, play.right - play.left, play.bottom - play.top);
    const int x = step.x - play.left, y = step.y - play.top;
    const RaceLine line = countdown_line(step.what, lang);
    if (step.what == world::CountdownShown::What::kErase)
        canvas.pat_blt(Img::kScreen, x, y, kCountdownW, kCountdownH, kBlackness, Brush::none());
    else
        canvas.font_text(kCountdownFont, 0, line.colour, x, y, line.text);
    canvas.clear_view();
}

}  // namespace

std::string race_title(const world::World& w, const briefing::LangLookup& lang) {
    return std::to_string(w.race.laps) + lang(2194) + w.handover.directory;
}

std::string place_text(const world::World& w, const briefing::LangLookup& lang) {
    std::string text = briefing::ordinal(w.race.place, lang) + lang(2195);
    const std::int16_t lap = w.race.started == 0 ? std::int16_t{1} : running_lap(w);
    const std::int16_t left = world::add16(world::sub16(w.race.laps, lap), 1);
    if (left == 0 || stopped_or_finished(w)) return text;
    text += ' ';  // DGROUP:0xad8
    return text + (left == 1 ? lang(2196) : std::to_string(left) + lang(2197));
}

std::array<RaceLine, 3> race_lines(const world::World& w, std::uint32_t frame, const briefing::LangLookup& lang) {
    std::array<RaceLine, 3> lines{};
    if (w.race.started == 0) {
        lines[0] = {kRaceTimeY, kRaceGreen, lang(2203)};
        return lines;
    }
    const std::uint32_t best = w.race.best_lap[static_cast<std::size_t>(w.player)];
    if (best != 0) lines[0] = {kBestLapY, kRaceGreen, lang(2198) + world::race_clock(best)};
    lines[1] = {kLapY, kRaceGreen, lap_text(w, frame, lang)};
    lines[2] = {kRaceTimeY, kRaceGreen, race_time_text(w, frame, lang)};
    return lines;
}

RaceLine countdown_line(world::CountdownShown::What what, const briefing::LangLookup& lang) {
    using What = world::CountdownShown::What;
    switch (what) {
    case What::kThree: return {0, 0x000000FF, "3"};  // DGROUP:0xada
    case What::kTwo: return {0, 0x000000FF, "2"};    // DGROUP:0xadc
    case What::kOne: return {0, 0x000080FF, "1"};    // DGROUP:0xade
    case What::kGo: return {0, 0x0000FF80, lang(2204).substr(0, 4)};  // a buffer of 5 [BYTES seg11:0x47fe]
    case What::kNothing:
    case What::kErase: break;
    }
    return {};
}

void race_display(world::UpdateCtx& c, world::World& w, const RaceScreen& screen, bool full, bool show) {
    if (!world::ship_ok(w.player)) return;  // no ship of his own [DESIGN ADR 0016 decision 2]
    const auto lang = [&screen](int id) { return screen.lang ? screen.lang(id) : std::string(); };
    if (show) {
        const std::string title = full ? race_title(w, lang) : std::string();
        if (full) cut_directory(w.handover.directory);
        world::count_place(w);
        const bool other_place = take_place_line(w.race, place_text(w, lang));
        if (Canvas* const canvas = screen.canvas) {
            const shell::Box& b = screen.panel;
            if (!full) canvas->set_view(b.x, b.y, b.cx, b.cy);  // the 9th frame's GetDC of the panel
            draw_line(*canvas, {0, screen.monochrome ? 0x00FFFFFF : kRaceGreen, title}, full);
            if (other_place)
                canvas->pat_blt(Img::kScreen, kLineX, kPlaceY, kPlaceW, kPlaceH, kBlackness, Brush::none());
            draw_line(*canvas, {kPlaceY, kRaceYellow, w.race.place_line}, full);
            for (const RaceLine& line : race_lines(w, c.flight.g.game_frames, lang)) draw_line(*canvas, line, full);
            if (!full) canvas->clear_view();
        }
    }
    if (w.race.started != 0) return;
    const world::CountdownShown step = world::step_countdown(c, w);
    if (!screen.canvas || step.what == world::CountdownShown::What::kNothing) return;
    if (full) screen.canvas->clear_view();  // the text stands outside the panel
    draw_countdown(*screen.canvas, screen.play, step, lang);
    if (full) screen.canvas->set_view(screen.panel.x, screen.panel.y, screen.panel.cx, screen.panel.cy);
}

}  // namespace is::hud
