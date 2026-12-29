// The draw of the command line seg7:0x1f38 (src/hud/command_line.h), recorded.
#include <string>

#include "doctest.h"
#include "hud/command_line.h"
#include "hud_fakes.h"
#include "shell/geometry.h"
#include "world/world.h"

using namespace is::hud;
using is::world::PlayMode;
using is::world::World;

namespace {

class TextCanvas final : public hudtest::RecordingCanvas {
public:
    std::vector<ClippedText> texts;
    std::size_t calls_before_text = 0;  // the calls recorded when the last text came
    void clipped_text(Img dst, const ClippedText& t) override {
        CHECK(dst == Img::kScreen);
        texts.push_back(t);
        calls_before_text = calls.size();
    }
};

std::string label(int id) { return id == 2345 ? "Cmd Mode: " : ""; }  // [BYTES ENG_LANG.DLL STRING 147]

}  // namespace

TEST_CASE("seg7:0x1f38: the command line over the foot of the play area [BYTES seg7:0x1f45-0x2032]") {
    // 1024 x 768 with the Border inset, in Command mode [BYTES seg2:0xca4-0xcf4].
    const is::shell::PlayArea area = is::shell::play_area_from_size(1024, 768, 1024, 768);
    const is::shell::Box line = is::shell::clip_rect(area, true, true).text_line;
    CHECK(line == is::shell::Box{68, 643, 888, 20});
    World w;
    TextCanvas c;
    w.play_mode = PlayMode::kCommand;
    w.command_line = "You Are Drifting Aimlessly.";
    w.command_line_changed = 1;
    draw_command_line(w, c, line, label);
    REQUIRE(c.calls.size() == 1);
    const hudtest::Call& black = c.calls[0];
    CHECK(black.op == hudtest::Call::kPat);
    CHECK(black.rop == kBlackness);
    CHECK(black.x == 78);
    CHECK(black.y == 643);
    CHECK(black.w == 878);
    CHECK(black.h == 20);
    REQUIRE(c.texts.size() == 1);
    CHECK(c.calls_before_text == 1);
    const ClippedText& t = c.texts[0];
    CHECK(t.text == "Cmd Mode: You Are Drifting Aimlessly.");
    CHECK(t.x == 78);
    CHECK(t.y == 643);
    CHECK(t.font_h == 14);
    CHECK(t.font_w == 9);
    CHECK(t.colour == 0x02FFFF00);
    CHECK(t.back == 0);
    CHECK(t.clip == is::shell::Rect{68, 643, 956, 663});
    // Drawn once: the draw clears DGROUP:0x58c.
    CHECK(w.command_line_changed == 0);
    draw_command_line(w, c, line, label);
    CHECK(c.texts.size() == 1);
}

TEST_CASE("seg7:0x1f38: only Command mode draws, and only there does the word go [BYTES seg7:0x1f45-0x1f5d]") {
    for (const PlayMode m : {PlayMode::kAction, PlayMode::kVirusedAction, PlayMode::kVirusedCommand, PlayMode::kVirusedDemo}) {
        World w;
        TextCanvas c;
        w.play_mode = m;
        w.command_line = "You Are Attacking ROCK.";
        w.command_line_changed = 1;
        draw_command_line(w, c, {0, 663, 1024, 20}, label);
        CHECK(c.calls.empty());
        CHECK(c.texts.empty());
        CHECK(w.command_line_changed == 1);
    }
}

TEST_CASE("seg7:0x1f38: the label and the text hold 249 characters together [DESIGN ADR 0016 decision 2]") {
    World w;
    TextCanvas c;
    w.play_mode = PlayMode::kCommand;
    w.command_line = std::string(300, 'x');
    w.command_line_changed = 1;
    draw_command_line(w, c, {0, 663, 1024, 20}, label);
    REQUIRE(c.texts.size() == 1);
    CHECK(c.texts[0].text == "Cmd Mode: " + std::string(239, 'x'));
}
