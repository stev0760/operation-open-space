// The briefing's defenders page (phase 7, seg17:0x193c) and viruses page (phase 6, the slide-in
// seg17:0x1b3e with kind 9) (src/briefing/briefing.h), on a fake clock with a recording canvas:
// the label, the picture of each page from its image slot with the pool record's cell and
// gutter, phase 7's brush pulse DGROUP:0x5780[n], and the pages' texts against the oracle's
// briefings [ORACLE hazards-0001] [ORACLE ships-0005]. M5 stage 5, track PICTURES.
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "assets/asset_store.h"
#include "briefing/briefing.h"
#include "doctest.h"
#include "shell/game_state.h"
#include "world/effects.h"

using namespace is::briefing;
using is::shell::GameState;
using is::shell::Tick;
namespace fs = std::filesystem;

namespace {

class PageCanvas : public Canvas {
public:
    std::vector<std::string> ops;
    void put(const char* fmt, ...) {
        char buf[256];
        va_list a;
        va_start(a, fmt);
        std::vsnprintf(buf, sizeof buf, fmt, a);
        va_end(a);
        ops.emplace_back(buf);
    }
    std::vector<std::string> with(const std::string& p) const {
        std::vector<std::string> r;
        for (const auto& s : ops)
            if (s.compare(0, p.size(), p) == 0) r.push_back(s);
        return r;
    }
    void black(int x, int y, int w, int h) override { put("black %d %d %d %d", x, y, w, h); }
    void fill(int x, int y, int w, int h, Colour c) override { put("fill %d %d %d %d %08x", x, y, w, h, c); }
    void line(Colour p, int x0, int y0, int x1, int y1) override { put("line %08x %d %d %d %d", p, x0, y0, x1, y1); }
    void rectangle(Colour p, bool lt, int l, int t, int r, int b) override {
        put("rect %08x %d %d %d %d %d", p, lt ? 1 : 0, l, t, r, b);
    }
    void set_pixel(int x, int y, Colour c) override { put("pixel %d %d %08x", x, y, c); }
    void text(const Font& f, Colour c, unsigned align, int x, int y, const std::string& s) override {
        put("text %d/%d/%d %08x %u %d %d %s", f.height, f.width, f.weight, c, align, x, y, s.c_str());
    }
    int text_width(const Font&, const std::string& s) override { return 10 * static_cast<int>(s.size()); }
    void clip(bool, int, int, int, int) override {}
    void icon(int, int, int, int, int, int, int, int) override {}
    bool has_slot(int) override { return true; }
    void slot_blit(int slot, int x, int y, int w, int h, int sx, int sy, int sw, int sh) override {
        put("slot %d %d %d %d %d %d %d %d %d", slot, x, y, w, h, sx, sy, sw, sh);
    }
    void slot_merge(int slot, Colour brush, int mode, int x, int y, int w, int h, int sx, int sy, int sw,
                    int sh) override {
        put("merge %d %06x %d %d %d %d %d %d %d %d %d", slot, brush, mode, x, y, w, h, sx, sy, sw, sh);
    }
};

class PageHost : public Host {
public:
    std::map<int, std::string> strings = {{2537, "WAVE %d MISSION BRIEFING"}, {2268, "PRESS 'ESC' TO START"},
                                          {12530, "Defenders"}, {10170, "Viruses"}};
    std::map<int, std::string> pages = {{304, "COMPUTER VIRUSES"}, {305, "DEFENDERS ARE"}};
    std::vector<std::string> todos;
    std::string lang(int id) override {
        auto it = strings.find(id);
        return it == strings.end() ? std::string() : it->second;
    }
    void sound(int) override {}
    void todo(const std::string& w, const char* a) override { todos.push_back(w + " " + a); }
    std::vector<std::uint8_t> page(int id) override {
        auto it = pages.find(id);
        if (it == pages.end()) return {};
        std::vector<std::uint8_t> v(it->second.begin(), it->second.end());
        v.push_back(0);
        return v;
    }
};

struct Rig {
    GameState s;
    PageCanvas c;
    PageHost h;
    Briefing b{c, h};
    Setup setup;
    Tick t = 1000;
    explicit Rig(int size_level = 1) {
        setup.W = 1024;
        setup.H = 768;
        setup.size_level = size_level;
        setup.directory = "D:\\GAMES\\";
        auto& hk = s.hooks();
        hk.enter[is::shell::kBriefing] = [this](GameState& g) { b.enter_text(g, setup, "ENTER INNER SPACE"); };
        hk.frame[is::shell::kBriefing] = [this](GameState& g) { b.frame(g); };
        hk.repaint[is::shell::kBriefing] = [this](GameState& g) { b.repaint(g); };
    }
    void start() {
        s.request(is::shell::kWave);
        s.change_step(t);
    }
    void tick(Tick dt = 14) {
        t += dt;
        if (s.pass(t)) s.frame();
    }
    bool until_phase(int p, int max = 20000) {
        for (int i = 0; i < max; ++i) {
            if (s.state() == is::shell::kBriefing && s.briefing_phase() == p) return true;
            tick();
        }
        return false;
    }
};

std::string merge_op(std::uint32_t brush, int sx, int sw) {
    // 1024 x 768: the page's right edge DGROUP:0x6088 = 816 and top DGROUP:0x6086 = 165 (shell.md
    // "Box"), so x = 816 / 2 - 200 = 208 and y = 165 + 30 + 50 = 245.
    char buf[96];
    std::snprintf(buf, sizeof buf, "merge 0 %06x 2 208 245 13 13 %d %d %d %d", brush, sx, sx, sw, sw);
    return buf;
}

fs::path original_dir() {
    const char* v = std::getenv("IS_ORIGINAL_DIR");
    if (!v || !*v || !fs::is_directory(v)) return {};
    return v;
}

// The page as a run of words: the #5000 text's CR LF and double spaces collapse.
std::string words(const std::string& s) {
    std::string out;
    bool space = false;
    for (char ch : s) {
        if (ch == '\0') break;
        if (std::isspace(static_cast<unsigned char>(ch))) {
            space = !out.empty();
            continue;
        }
        if (space) out += ' ';
        space = false;
        out += ch;
    }
    return out;
}

}  // namespace

TEST_CASE("briefing pages: the cells of pools 2 and 9 as the template writes them") {
    CHECK(defender_cell(1) == 14);
    CHECK(defender_gutter(1) == 2);
    CHECK(defender_cell(0) == 7);
    CHECK(defender_gutter(0) == 1);
    CHECK(defender_cell(2) == 28);
    CHECK(defender_gutter(2) == 4);
    CHECK(virus_cell(1) == 38);
    CHECK(virus_gutter(1) == 4);
    CHECK(virus_cell(0) == 19);
    CHECK(virus_gutter(0) == 2);
    CHECK(virus_cell(2) == 76);
    CHECK(virus_gutter(2) == 8);
}

TEST_CASE("briefing pages: phase 7's brush DGROUP:0x5780[min(t, 49 - t) / 5], the blues") {
    // DGROUP:0x576c[10 ... 14]: 0x800000, 0x8a2800, 0xa05000, 0xc4a000, 0xffc400 (COLORREFs,
    // blue in the high byte) [BYTES seg10:0x4c0b-0x4d16].
    CHECK(defenders_page_brush(0) == 0x800000u);
    CHECK(defenders_page_brush(4) == 0x800000u);
    CHECK(defenders_page_brush(5) == 0x8a2800u);
    CHECK(defenders_page_brush(19) == 0xc4a000u);
    CHECK(defenders_page_brush(20) == 0xffc400u);
    CHECK(defenders_page_brush(24) == 0xffc400u);
    CHECK(defenders_page_brush(25) == 0xffc400u);  // 49 - 25 = 24
    CHECK(defenders_page_brush(29) == 0xffc400u);
    CHECK(defenders_page_brush(30) == 0xc4a000u);
    CHECK(defenders_page_brush(49) == 0x800000u);
    for (int t = 0; t < 50; ++t) {
        const int n = (t < 25 ? t : 49 - t) / 5;
        CHECK(defenders_page_brush(t) == is::world::kEffectBrushColours[static_cast<std::size_t>(10 + n)]);
    }
}

// The label goes through seg11:0x3fd4(buf, 1), which raises a ... z but skips the character
// after a '(' [BYTES seg17:0x5661-0x5668 seg11:0x40d4-0x40da].
TEST_CASE("briefing pages: the defenders label keeps the case of the character after a '('") {
    Rig r;
    r.h.strings[12530] = "De(fe)nders";
    r.setup.flags.defenders_allocated = 8;
    r.start();
    REQUIRE(r.until_phase(7));
    while (r.s.briefing_skip() == 0) r.tick();
    CHECK(r.c.with("text 15/10/0 020080ff 0 248 185 DE(fE)NDERS").size() == 1);
}

TEST_CASE("briefing pages: the defenders page draws its label and the pulsing pool-2 cell") {
    Rig r;
    r.setup.flags.defenders_allocated = 8;  // one unit of pool-2 records; the entry makes the wave 1
    r.start();
    REQUIRE(r.until_phase(7));
    const std::size_t before = r.c.with("merge ").size();
    const std::size_t labels = r.c.with("text 15/10/0 020080ff 0 248 185 DEFENDERS").size();
    while (r.s.briefing_skip() == 0) r.tick();
    // Sub-step 0: the label at (DGROUP:0x6084 + 40, DGROUP:0x6086 + 20) and the first picture with
    // brush DGROUP:0x5780 (blue 0x800000) from (2, 2, 14, 14) of slot 0 [BYTES seg17:0x19c3-0x1a28].
    const auto m = r.c.with("merge ");
    REQUIRE(m.size() == before + 1);
    CHECK(m.back() == merge_op(0x800000u, 2, 14));
    CHECK(r.c.with("text 15/10/0 020080ff 0 248 185 DEFENDERS").size() == labels + 1);
    // Sub-step 1: one picture per frame with the pulse t = 1, 2, ... 49, 0, 1 ...
    for (int f = 1; f <= 60 && r.s.briefing_skip() == 1; ++f) {
        r.tick();
        const auto all = r.c.with("merge ");
        const int t = f % 50;
        INFO("frame ", f);
        CHECK(all.back() == merge_op(defenders_page_brush(t), 2, 14));
    }
    // The page #5000 305 types at (DGROUP:0x6088 - 0x140, DGROUP:0x6086 + 0x1e).
    CHECK_FALSE(r.c.with("text 13/6/0 00ffff00 0 496 195 D").empty());
    // No placeholder fill and no todo for the page.
    CHECK(r.c.with("fill 208 245 13 13").empty());
    for (const auto& s : r.h.todos) CHECK(s.find("seg17:0x193c") == std::string::npos);
}

TEST_CASE("briefing pages: the defenders page at Size 2 takes the doubled cell") {
    Rig r(2);
    r.setup.flags.defenders_allocated = 8;
    r.start();
    REQUIRE(r.until_phase(7));
    while (r.s.briefing_skip() == 0) r.tick();
    CHECK(r.c.with("merge ").back() == merge_op(0x800000u, 4, 28));
}

TEST_CASE("briefing pages: the viruses page stretches slot 0x16 from 4 + 42 per cell") {
    Rig r;
    r.setup.flags.viruses_allocated = 9;
    r.start();
    REQUIRE(r.until_phase(6));
    while (r.s.briefing_skip() == 0) r.tick();
    const auto blits = r.c.with("slot 22 ");
    REQUIRE(blits.size() >= 18);
    // The growth's cells: a = 1, 2, ... (wrapping at 2·9), source x = 4 + 42·(a/2), y 4, 38 x 38
    // [BYTES seg17:0x1ca3-0x1cde].
    for (std::size_t i = 0; i < 18; ++i) {
        const int a = static_cast<int>(i + 1) % 18;
        char want[48];
        std::snprintf(want, sizeof want, " %d 4 38 38", 4 + 42 * (a / 2));
        INFO("frame ", i);
        const std::string& b = blits[i];
        CHECK(b.compare(b.size() - std::strlen(want), std::string::npos, want) == 0);
    }
    // The shrink takes gutter - 2 and cell + 4: (2 + 42·(a/2), 2, 42, 42) [BYTES seg17:0x1f77-0x2040].
    while (r.s.briefing_skip() == 1) r.tick();
    r.tick();
    const auto all = r.c.with("slot 22 ");
    const std::string& last = all.back();
    CHECK(last.find(" 2 42 42") != std::string::npos);
}

TEST_CASE("briefing pages: the viruses page at Size 2") {
    Rig r(2);
    r.setup.flags.viruses_allocated = 9;
    r.start();
    REQUIRE(r.until_phase(6));
    r.tick();
    const auto blits = r.c.with("slot 22 ");
    REQUIRE_FALSE(blits.empty());
    CHECK(blits.front().find(" 8 8 76 76") != std::string::npos);  // a = 1: 8 + 84·0
}

TEST_CASE("briefing pages golden: the texts #5000 304 and 305 against the oracle's briefings") {
    const fs::path dir = original_dir();
    if (dir.empty()) {
        MESSAGE("skipped: IS_ORIGINAL_DIR not available");
        return;
    }
    is::assets::AssetStore store(dir);
    const is::fmt::NeModule& lang = store.language_dll();
    auto page = [&lang](int id) {
        const is::fmt::NeResource* r = lang.find(5000, static_cast<std::uint16_t>(id));
        REQUIRE(r != nullptr);
        return std::string(reinterpret_cast<const char*>(lang.data(*r)), lang.size(*r));
    };
    CHECK(page_resource(6, 0, 0) == 304);
    CHECK(page_resource(7, 0, 0) == 305);
    // The viruses page as hazards-0001 (`t1`, `y6`) and ships-0005 (`tools`) read it.
    CHECK(words(page(304)) ==
          "COMPUTER VIRUSES ARE A HAZARD OF INNER SPACE THAT INFECT ICONS AND STRIKE ANY PASSING OBJECT. "
          "INFECTED ICONS SHOULD BE DESTROYED. VIRUSES LOSE ENERGY WHEN THEY STRIKE AND REQUIRE TIME TO "
          "RECHARGE.");
    // The defenders page: no oracle run shows it (ships-0006: phase 7 needs wave 1 with pool-2
    // records); its head as the resource holds it.
    CHECK(words(page(305)).rfind("DEFENDERS ARE CREATED BY ICONS AS A DEFENSE AGAINST ATTACKS.", 0) == 0);
}
