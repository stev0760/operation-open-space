// The briefing's hazard-class pages, phases 8 and 9 (src/briefing/briefing.h; docs/re/shell.md
// "Phases 8 and 9", hazards.md 3.12): the entry search of the inits seg17:0x4b9 / seg17:0x4fa and
// its fall-back, the slide-in of kind 8 from the found record's slot, cell and gutter
// (seg17:0x1b3e), the page seg17:0x7614 through the formatter, %D type 8 of the generated text,
// and the pages and their timing against the oracle's briefings [ORACLE hazards-0002].
#include <array>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_store.h"
#include "briefing/briefing.h"
#include "doctest.h"
#include "shell/game_state.h"
#include "world/hazard_classes.h"

using namespace is::briefing;
using is::shell::GameState;
using is::shell::Tick;
namespace fs = std::filesystem;
namespace w = is::world;

namespace {

// The ENG_LANG.DLL strings the pages and the generated text read, as the module holds them
// [BYTES ENG_LANG.DLL STRING 190] id 3025 [BYTES ENG_LANG.DLL STRING 130] ids 2072-2079
// [BYTES ENG_LANG.DLL STRING 131] ids 2080-2081 [BYTES ENG_LANG.DLL STRING 12] ids 186-191
// [BYTES ENG_LANG.DLL STRING 13] ids 196-202 [BYTES ENG_LANG.DLL STRING 761] ids 12170-12175
// [BYTES ENG_LANG.DLL STRING 762] ids 12176-12181 [BYTES ENG_LANG.DLL STRING 648] id 10363
// (re/tests/test_re_facts_m5s6.py test_page_strings).
const std::map<int, std::string>& eng() {
    // clang-format off
    static const std::map<int, std::string> m = {
        {3025, "%S ARE %? HAZARDS IN THIS WAVE THAT %<POSE NO THREAT%>%<SHOOT %? AT NEARBY SHIPS%>. %S ARE %S TO DESTROY."},
        {2072, "STATIONARY"}, {2073, "MOVING"}, {2077, "THEIR GUNS"}, {2079, "VERY HARD"}, {2080, "HARD"},
        {2081, "NOT TOO HARD"}, {186, "NO WEAPON"}, {187, "RING OF DEATH"}, {190, "SNOWBALLS"},
        {191, "FIREBALLS"}, {196, "REAR-DEPLOYED MINES"}, {197, "DUMB MISSILES"}, {200, "BATTERIES"},
        {202, "DOUGHNUTS"}, {10363, "Hazard Blocks"}, {12170, "FIRE BLOCKS"}, {12171, "SNOW BLOCKS"},
        {12172, "SNOW BLOCKS"}, {12173, "WALLS"}, {12174, "GUN TURRETS"}, {12175, "MINE LAYERS"},
        {12176, "MISSILE LAUNCHERS"}, {12177, "FLAME THROWERS"}, {12178, "SNOW BLOWERS"}, {12179, "FANS"},
        {12180, "DOUGHNUT LAUNCHERS"}, {12181, "BATTERY LAUNCHERS"},
        {797, " AND"}, {1191, "A VOLATILE COMBINATION OF HAZARDS AWAITS YOU."},
        {1192, "HAZARD BLOCKS MAKE FLYING DANGEROUS!"}, {1193, "A VARIETY OF SPINNING HAZARDS AWAIT YOU."},
        {3036, "WATCH OUT FOR THE %<%D%<%D%<%D%> IN THIS WAVE."}, {10153, "Rocks"}, {10170, "Viruses"},
        {2537, "WAVE %d MISSION BRIEFING"}, {2268, "PRESS 'ESC' TO START"},
    };
    // clang-format on
    return m;
}

// The eight pages (classes 5 ... 12) of re/tests/test_re_facts_m5s6.py "PAGES"; the oracle's
// turret, missile launcher, flame thrower, snow blower and doughnut launcher pages read the same
// [ORACLE hazards-0001] [ORACLE hazards-0002].
const std::map<int, std::string>& pages() {
    static const std::map<int, std::string> m = {
        {5, "GUN TURRETS ARE STATIONARY HAZARDS IN THIS WAVE THAT SHOOT THEIR GUNS AT NEARBY SHIPS. GUN TURRETS ARE HARD TO DESTROY."},
        {6, "MINE LAYERS ARE MOVING HAZARDS IN THIS WAVE THAT SHOOT REAR-DEPLOYED MINES AT NEARBY SHIPS. MINE LAYERS ARE NOT TOO HARD TO DESTROY."},
        {7, "MISSILE LAUNCHERS ARE STATIONARY HAZARDS IN THIS WAVE THAT SHOOT DUMB MISSILES AT NEARBY SHIPS. MISSILE LAUNCHERS ARE HARD TO DESTROY."},
        {8, "FLAME THROWERS ARE MOVING HAZARDS IN THIS WAVE THAT SHOOT FIREBALLS AT NEARBY SHIPS. FLAME THROWERS ARE NOT TOO HARD TO DESTROY."},
        {9, "FANS ARE STATIONARY HAZARDS IN THIS WAVE THAT POSE NO THREAT. FANS ARE VERY HARD TO DESTROY."},
        {10, "SNOW BLOWERS ARE MOVING HAZARDS IN THIS WAVE THAT SHOOT SNOWBALLS AT NEARBY SHIPS. SNOW BLOWERS ARE NOT TOO HARD TO DESTROY."},
        {11, "DOUGHNUT LAUNCHERS ARE MOVING HAZARDS IN THIS WAVE THAT SHOOT DOUGHNUTS AT NEARBY SHIPS. DOUGHNUT LAUNCHERS ARE NOT TOO HARD TO DESTROY."},
        {12, "BATTERY LAUNCHERS ARE STATIONARY HAZARDS IN THIS WAVE THAT SHOOT BATTERIES AT NEARBY SHIPS. BATTERY LAUNCHERS ARE VERY HARD TO DESTROY."},
    };
    return m;
}

class MapStrings : public Strings {
public:
    std::string lang(int id) override {
        auto it = eng().find(id);
        return it == eng().end() ? std::string() : it->second;
    }
};

// A canvas that records each call with the rig's clock.
class TimedCanvas : public Canvas {
public:
    struct Op {
        Tick t = 0;
        std::string s;
    };
    std::vector<Op> ops;
    Tick now = 0;
    bool slots = true;
    bool linked = false;
    void put(const char* fmt, ...) {
        char buf[256] = {};
        va_list a{};
        va_start(a, fmt);
        std::vsnprintf(buf, sizeof buf, fmt, a);
        va_end(a);
        ops.push_back({now, buf});
    }
    std::vector<Op> with(const std::string& p) const {
        std::vector<Op> r;
        for (const auto& o : ops)
            if (o.s.compare(0, p.size(), p) == 0) r.push_back(o);
        return r;
    }
    void black(int x, int y, int ww, int h) override { put("black %d %d %d %d", x, y, ww, h); }
    void fill(int x, int y, int ww, int h, Colour c) override { put("fill %d %d %d %d %08x", x, y, ww, h, c); }
    void line(Colour, int, int, int, int) override {}
    void rectangle(Colour p, bool lt, int l, int t, int r, int b) override {
        put("rect %08x %d %d %d %d %d", p, lt ? 1 : 0, l, t, r, b);
    }
    void set_pixel(int, int, Colour) override {}
    void text(const Font& f, Colour c, unsigned align, int x, int y, const std::string& s) override {
        put("text %d/%d/%d %08x %u %d %d %s", f.height, f.width, f.weight, c, align, x, y, s.c_str());
    }
    int text_width(const Font&, const std::string& s) override { return 10 * static_cast<int>(s.size()); }
    void clip(bool, int, int, int, int) override {}
    void icon(int, int, int, int, int, int, int, int) override {}
    bool has_slot(int) override { return slots; }
    bool ship_sheets_linked() override { return linked; }
    void slot_blit(int slot, int x, int y, int ww, int h, int sx, int sy, int sw, int sh) override {
        put("slot %d %d %d %d %d %d %d %d %d", slot, x, y, ww, h, sx, sy, sw, sh);
    }
};

class PageHost : public Host {
public:
    MapStrings strings;
    std::vector<std::string> todos;
    std::vector<int> sounds;
    std::string lang(int id) override { return strings.lang(id); }
    void sound(int id) override { sounds.push_back(id); }
    void todo(const std::string& what, const char* a) override { todos.push_back(what + " " + a); }
    std::vector<std::uint8_t> page(int) override { return {}; }
};

// The class table as seg10:0x2ffa fills it, with the image builder's stored side and gap
// (hazards.md 3.10: 26/4 for the turret, 32/4 for the FAN, 34/4 for the other gun classes).
w::HazardClassTable class_table() {
    w::HazardClassTable t{};
    w::fill_hazard_classes(t);
    for (int c = w::kGunTurret; c <= w::kBatteryLauncher; ++c) {
        auto& r = t[static_cast<std::size_t>(c)];
        r.cell_side = static_cast<std::int8_t>(c == w::kGunTurret ? 26 : c == w::kFan ? 32
                                                                                      : 34);
        r.cell_gap = 4;
    }
    return t;
}

// The weapon table's name words W(w)+0x00 = 186 + w (structs.md "Weapon records").
std::array<int, kWeaponNameWords> weapon_names() {
    std::array<int, kWeaponNameWords> a{};
    for (int k = 0; k < kWeaponNameWords; ++k) a[static_cast<std::size_t>(k)] = 186 + k;
    return a;
}

// A wave's pool-8 words in the placement's order (hazards.md 3.2): 2g gate posts (kind 3, class
// -1), `blocks` blocks of class 1 (kind 1), then n0 records of class q0 and n1 of class q1 (kind
// 2). The first class built takes slot 0x1b, the next 0x1a (hazards.md 3.10 "The cache"); the
// records' size and gap are (side << S) >> 1 and (4 << S) >> 1 at Size S.
HazardInputs wave_words(int g, int blocks, int q0, int n0, int q1, int n1, int size_level = 1) {
    HazardInputs hz;
    hz.table = class_table();
    hz.weapon_names = weapon_names();
    hz.classes = {q0, q1};
    int k = 0;
    auto add = [&](int kind, int slot, int cls) {
        hz.entries[static_cast<std::size_t>(k)] = {kind, slot, cls};
        const int side = cls >= 0 && cls <= 12 ? hz.table[static_cast<std::size_t>(cls)].cell_side : 0;
        hz.records.push_back({(side << size_level) >> 1, (4 << size_level) >> 1});
        ++k;
    };
    for (int i = 0; i < 2 * g; ++i) add(3, 0, -1);
    for (int i = 0; i < blocks; ++i) add(1, 0, 1);
    for (int i = 0; i < n0; ++i) add(2, 0x1b, q0);
    for (int i = 0; i < n1; ++i) add(2, 0x1a, q1);
    hz.in_use = k;
    return hz;
}

struct Rig {
    GameState s;
    TimedCanvas c;
    PageHost h;
    Briefing b{c, h};
    Setup setup;
    Tick t = 1000;
    Tick dt = 14;  // the Rig's frame interval: 14 ms, the port's state-3 pace of 72 Hz
    Rig() {
        setup.W = 1024;
        setup.H = 768;
        setup.size_level = 1;
        setup.directory = "D:\\GAMES\\";
        b.set_wave(3);  // the oracle's restored game: DGROUP:0x91f8 = 3 at the briefing, no ambulance page
        auto& hk = s.hooks();
        hk.enter[is::shell::kBriefing] = [this](GameState& g) { b.enter_text(g, setup, "ENTER INNER SPACE"); };
        hk.frame[is::shell::kBriefing] = [this](GameState& g) { b.frame(g); };
        hk.repaint[is::shell::kBriefing] = [this](GameState& g) { b.repaint(g); };
    }
    void hazards(const HazardInputs& hz) {
        setup.hazards = hz;
        setup.flags.guns_1 = 0;
        setup.flags.guns_2 = 0;
        for (std::size_t k = 0; k < hz.entries.size() && static_cast<int>(k) < hz.in_use; ++k) {
            if (hz.entries[k].kind != 2) continue;
            if (hz.entries[k].cls == hz.classes[0]) ++setup.flags.guns_1;
            else if (hz.entries[k].cls == hz.classes[1]) ++setup.flags.guns_2;
        }
    }
    void start() {
        c.now = t;
        s.request(is::shell::kWave);
        s.change_step(t);
    }
    void tick() {
        t += dt;
        c.now = t;
        if (s.pass(t)) s.frame();
    }
    bool until_phase(int p, int max = 40000) {
        for (int i = 0; i < max; ++i) {
            if (s.state() == is::shell::kBriefing && s.briefing_phase() == p) return true;
            tick();
        }
        return false;
    }
};

// One hazard page as brief.py measures it in the oracle's videos: the picture counts from the
// first frame that draws it at least kVisible px wide to the last, the text is complete at the
// page typer's cursor erase that starts the hold (its 12 x 12 BLACKNESS) [ORACLE hazards-0002].
// kVisible stands for brief.py's 100 lit pixels in its crop: a 16 x 16 hazard cell holds about
// that many [DESIGN].
constexpr int kVisible = 16;
struct PageTimes {
    Tick start = 0, end = 0, typed = 0;
    std::string text;  // the page typer's characters in order
};
PageTimes page_times(const TimedCanvas& c, int slot, Tick from, Tick to) {
    PageTimes p;
    const std::string tag = "slot " + std::to_string(slot) + " ";
    bool seen = false;
    int line_y = 0;
    for (const auto& o : c.ops) {
        if (o.t < from || o.t >= to) continue;
        if (o.s.compare(0, tag.size(), tag) == 0) {
            int sl = 0, x = 0, y = 0, ww = 0;
            std::sscanf(o.s.c_str(), "slot %d %d %d %d", &sl, &x, &y, &ww);
            if (ww >= kVisible) {
                if (!seen) p.start = o.t;
                seen = true;
                p.end = o.t;
            }
        } else if (o.s.compare(0, 18, "text 13/6/0 00ffff") == 0) {
            // "text 13/6/0 00ffff00 0 x y c": a wrap at a space starts a line without drawing the
            // space, so a new line stands for it.
            int x = 0, y = 0;
            std::sscanf(o.s.c_str() + 23, "%d %d", &x, &y);
            if (!p.text.empty() && y != line_y && p.text.back() != ' ') p.text += ' ';
            line_y = y;
            p.text += o.s.substr(o.s.rfind(' ') + 1);
            if (o.s.back() == ' ') p.text += ' ';
        } else if (seen && p.typed == 0 && o.s.size() > 6 && o.s.compare(o.s.size() - 6, 6, " 12 12") == 0 &&
                   o.s.compare(0, 6, "black ") == 0) {
            p.typed = o.t;
        }
    }
    return p;
}

fs::path original_dir() {
    const char* v = std::getenv("IS_ORIGINAL_DIR");
    if (!v || !*v || !fs::is_directory(v)) return {};
    return v;
}

}  // namespace

TEST_CASE("hazard pages: seg17:0x7614's eight pages") {
    MapStrings s;
    const w::HazardClassTable t = class_table();
    const auto names = weapon_names();
    for (const auto& page : pages()) {
        const auto& want = page.second;
        const int q = page.first;
        CAPTURE(q);
        const w::HazardClass& row = t[static_cast<std::size_t>(q)];
        const int wpn = row.weapon;
        const int name = wpn >= 0 ? names[static_cast<std::size_t>(wpn)] : 0;  // the FAN's word reads 0
        CHECK(hazard_page_text(s, row, name) == want);
    }
    // The difficulty is the mass, signed `jle`: 1201 VERY HARD, 1200 and 701 HARD, 700 NOT TOO HARD
    // [BYTES seg17:0x763d seg17:0x7656].
    w::HazardClass r = t[w::kGunTurret];
    r.mass = 1201;
    CHECK(hazard_page_text(s, r, 187).find("ARE VERY HARD TO DESTROY.") != std::string::npos);
    r.mass = 1200;
    CHECK(hazard_page_text(s, r, 187).find("ARE HARD TO DESTROY.") != std::string::npos);
    r.mass = 701;
    CHECK(hazard_page_text(s, r, 187).find("ARE HARD TO DESTROY.") != std::string::npos);
    r.mass = 700;
    CHECK(hazard_page_text(s, r, 187).find("ARE NOT TOO HARD TO DESTROY.") != std::string::npos);
    r.mass = -5000;
    CHECK(hazard_page_text(s, r, 187).find("ARE NOT TOO HARD TO DESTROY.") != std::string::npos);
    // A weapon other than 1 names its word W(w)+0x00, whatever the word holds.
    r.weapon = 2;
    CHECK(hazard_page_text(s, r, 190).find("SHOOT SNOWBALLS AT NEARBY SHIPS.") != std::string::npos);
}

TEST_CASE("hazard pages golden: the eight pages from ENG_LANG.DLL") {
    const fs::path dir = original_dir();
    if (dir.empty()) {
        MESSAGE("skipped: IS_ORIGINAL_DIR not available");
        return;
    }
    is::assets::AssetStore store(dir);
    struct DllStrings : Strings {
        is::assets::AssetStore& st;
        explicit DllStrings(is::assets::AssetStore& a) : st(a) {}
        std::string lang(int id) override {
            const std::optional<std::string> v = st.find_string(static_cast<std::uint16_t>(id));
            return v ? *v : std::string();
        }
    } s(store);
    const w::HazardClassTable t = class_table();
    for (const auto& page : pages()) {
        const auto& want = page.second;
        const int q = page.first;
        CAPTURE(q);
        const w::HazardClass& row = t[static_cast<std::size_t>(q)];
        const int wpn = row.weapon;
        CHECK(hazard_page_text(s, row, wpn >= 0 ? 186 + wpn : 0) == want);
    }
    // %D type 8's names: the plurals, 10363 "Hazard Blocks" and the absent 10362.
    const HazardInputs hz = wave_words(1, 2, w::kGunTurret, 3, w::kFan, 1);
    CHECK(hazard_name(s, hz, 0).empty());                 // a gate post: 10362 is not in the module
    CHECK(hazard_name(s, hz, 2) == "Hazard Blocks");      // 10363
    CHECK(hazard_name(s, hz, 4) == "GUN TURRETS");        // 12174
    CHECK(hazard_name(s, hz, 7) == "FANS");               // 12179
}

TEST_CASE("hazard pages: the inits' entry search and its fall-back to DGROUP:0x9416") {
    // Two gun posts (one gate), two blocks, three turrets (records 4-6), two flame throwers (7-8).
    HazardInputs hz = wave_words(1, 2, w::kGunTurret, 3, w::kFlameThrower, 2);
    CHECK(hazard_record(hz, w::kGunTurret) == 4);
    CHECK(hazard_record(hz, w::kFlameThrower) == 7);
    // No record of the class (the 40-record cap took them): c = DGROUP:0x9416 [BYTES seg17:0x4f2].
    CHECK(hazard_record(hz, w::kFan) == hz.in_use);
    CHECK(hazard_record(hz, -1) == 0);  // the gate posts carry class -1: the first one matches
    // The search stops at DGROUP:0x9416: an entry past it does not count.
    hz.entries[20] = {2, 0x1b, w::kFan};
    CHECK(hazard_record(hz, w::kFan) == hz.in_use);
    // A negative in-use count leaves the counter at 0 [BYTES seg17:0x4d0-0x4e0].
    HazardInputs none;
    none.in_use = -3;
    CHECK(hazard_record(none, w::kGunTurret) == 0);

    // Kind 8's constants for the found record: its slot, the stored side of its class as the
    // base, its cell and gutter [BYTES seg17:0x1be9-0x1c58].
    SlideKind k = hazard_slide_kind(hz, 4);
    CHECK(k.slot == 0x1b);
    CHECK(k.base == 26);
    CHECK(k.cell == 26);
    CHECK(k.gutter == 4);
    CHECK(k.frames == 0x70);
    CHECK(k.cells == 0x10);
    CHECK_FALSE(k.stand_in);
    k = hazard_slide_kind(hz, 7);
    CHECK(k.slot == 0x1a);
    CHECK(k.base == 34);
    CHECK(k.cell == 34);
    // The fall-back: entry DGROUP:0x9416 is read as held (an earlier wave's words), the record
    // past the allocated block is the zeroed scratch record [DESIGN ADR 0016 decision 2].
    hz.entries[static_cast<std::size_t>(hz.in_use)] = {2, 0x1a, w::kMissileLauncher};
    k = hazard_slide_kind(hz, hz.in_use);
    CHECK(k.slot == 0x1a);
    CHECK(k.base == 34);
    CHECK(k.cell == 0);
    CHECK(k.gutter == 0);
    // At c = 80 the entry reads 0 too; a class outside the table's rows gives base 0.
    k = hazard_slide_kind(hz, kHazardEntries);
    CHECK(k.slot == 0);
    CHECK(k.base == 0);
    hz.entries[9] = {2, 0x1b, 40};
    CHECK(hazard_slide_kind(hz, 9).base == 0);
    // At Size 2 the record's words are doubled while the base stays the Size-1 side, so the page's
    // picture is 52 px from a 52-px cell: 1:1 (shell.md "The slide-in, kind 8").
    const HazardInputs big = wave_words(0, 0, w::kGunTurret, 1, -1, 0, 2);
    k = hazard_slide_kind(big, 0);
    CHECK(k.base == 26);
    CHECK(k.cell == 52);
    CHECK(k.gutter == 8);
}

TEST_CASE("hazard pages: %D type 8 in the generated text (categories 2, 4 and 5)") {
    MapStrings s;
    // One gate (records 0, 1), six blocks (2-7), four turrets (8-11), two flame throwers (12-13).
    const HazardInputs hz = wave_words(1, 6, w::kGunTurret, 4, w::kFlameThrower, 2);
    GeneratedInputs in;
    in.kind = 4;  // 1191
    in.blocks = 6;
    in.guns_1 = 4;
    in.guns_2 = 2;
    in.blocks_1 = 6;
    in.gates = 1;
    const GeneratedPlan p = generated_plan(in);
    REQUIRE(p.slots.size() == 3);
    CHECK(p.slots[0].arg == 2 + 6 + 0 + 4);  // category 5: 2g + DGROUP:0x4ee6 + 0x4ee4 + 0x4ee0
    CHECK(p.slots[1].arg == 2 + 6);          // category 4: 2g + DGROUP:0x933e
    CHECK(p.slots[2].arg == 2);              // category 2: 2g
    bool todo = false;
    CHECK(generated_text(s, p, &todo, &hz) ==
          "A VOLATILE COMBINATION OF HAZARDS AWAITS YOU. WATCH OUT FOR THE FLAME THROWERS, GUN TURRETS AND "
          "HAZARD BLOCKS IN THIS WAVE.");
    CHECK_FALSE(todo);
    // Without the pool-8 words the name is empty and flagged, as before.
    (void)generated_text(s, p, &todo);
    CHECK(todo);
    // Category 5 when seg9:0x4896 raised DGROUP:0x933e without DGROUP:0x4ee4: the index lands
    // early, on a turret (hazards.md 3.9 "Note", shell.md "Phases 8 and 9").
    CHECK(d_text(s, Slot{8, 2 + 3 + 0 + 4}, nullptr, &hz) == "GUN TURRETS");
    // A gate post's 10362 is absent: an empty name; a kind of 0 names nothing; an index past the
    // 80 entries reads 0 [DESIGN ADR 0016 decision 2].
    CHECK(d_text(s, Slot{8, 0}, nullptr, &hz).empty());
    CHECK(d_text(s, Slot{8, 40}, nullptr, &hz).empty());
    CHECK(d_text(s, Slot{8, 200}, nullptr, &hz).empty());
}

TEST_CASE("hazard pages: phase 8 draws the record's cells from its slot and types the page") {
    Rig r;
    r.hazards(wave_words(1, 2, w::kGunTurret, 3, -1, 0));
    r.start();
    REQUIRE(r.until_phase(8));
    CHECK(r.b.hazard_record_index() == 4);
    while (r.s.briefing_skip() == 0) r.tick();
    const auto blits = r.c.with("slot 27 ");
    REQUIRE(blits.size() == 112);
    // The growth: s = min(52, lo16(26·n)/55), x = 512 - s/2 - n' - 30 with n' the last n below
    // full size, y = page middle - s/2; the cell a/2 for a = 1, 2, ... wrapping at 32, source
    // (4 + 30·(a/2), 4, 26, 26) [BYTES seg17:0x1c3f-0x1d15].
    for (int n = 1; n <= 112; ++n) {
        CAPTURE(n);
        const int s = std::min(52, (26 * n) / 55);
        const int slide_shift = s < 52 ? n : 109;
        const int a = n % 32;
        char want[96] = {};
        std::snprintf(want, sizeof want, "slot 27 %d %d %d %d %d 4 26 26", 512 - s / 2 - slide_shift - 30,
                      (165 - 443) / 2 - s / 2 + 443, s, s, 4 + 30 * (a / 2));
        CHECK(blits[static_cast<std::size_t>(n - 1)].s == want);
    }
    // The page: seg17:0x7614(0) typed at (x + s + 0x5a, y - 10).
    while (r.s.briefing_skip() == 1) r.tick();
    const PageTimes p = page_times(r.c, 27, 0, r.t);
    CHECK(p.text == pages().at(w::kGunTurret));
    // The picture keeps turning under the page, then shrinks for 51 frames from gutter - 2 with
    // cell + 4 (2 + 30·(a/2), 2, 30, 30).
    REQUIRE(r.until_phase(9));
    const auto all = r.c.with("slot 27 ");
    CHECK(all.back().s.find(" 2 30 30") != std::string::npos);
    // No todo of the old stub, no stand-in outline.
    for (const auto& s : r.h.todos) CHECK(s.find("seg17:0x7614") == std::string::npos);
    CHECK(r.c.with("rect 02808080").empty());
}

TEST_CASE("hazard pages: one record with the zeroed table and no cells still runs 112 growth frames") {
    // The set-up of test_briefing.cpp's frame-count case for kind 8 (the report's binding request):
    // one class-5 entry in slot 0x1b, no allocated record (the scratch record's cell 0) and a
    // zeroed class table (base 0) [DESIGN ADR 0016 decision 2].
    Rig r;
    r.setup.flags.guns_1 = 1;
    r.setup.hazards.classes = {5, -1};
    r.setup.hazards.in_use = 1;
    r.setup.hazards.entries[0] = {2, kSlotHazardLast, 5};
    r.start();
    REQUIRE(r.until_phase(8));
    while (r.s.briefing_skip() == 0) r.tick();
    const auto blits = r.c.with("slot 27 ");
    CHECK(blits.size() == 112);
    CHECK(blits.front().s == "slot 27 482 304 0 0 0 0 0 0");
}

TEST_CASE("hazard pages: no page for the fire block and the snow block") {
    // A wave with blocks and no gun class (hazards-0002 b01, b05, rv2): DGROUP:0x4ee0 = 0x4ee2 = 0,
    // so phases 8 and 9 pass in a frame each and draw nothing [ORACLE hazards-0002].
    Rig r;
    HazardInputs hz = wave_words(1, 8, -1, 0, -1, 0);
    r.hazards(hz);
    REQUIRE(r.setup.flags.guns_1 == 0);
    r.start();
    REQUIRE(r.until_phase(8));
    const Tick t8 = r.t;
    REQUIRE(r.until_phase(10));
    CHECK(r.t - t8 == 2 * r.dt);  // one frame each
    for (const auto& o : r.c.ops) {
        if (o.t < t8) continue;
        CHECK(o.s.compare(0, 5, "slot ") != 0);
        CHECK(o.s.compare(0, 18, "text 13/6/0 00ffff") != 0);
    }
}

TEST_CASE("hazard pages: a page with no record of its class draws only the slide-in's black") {
    // DGROUP:0x4ee0 non-zero after the cap with no record of class DGROUP:0x4ed4 left: c =
    // DGROUP:0x9416, entry c read as held, the scratch record's 0 x 0 cells [DESIGN ADR 0016
    // decision 2]; the page text reads only DGROUP:0x4ed4 and is whole.
    Rig r;
    r.c.slots = false;
    r.c.linked = true;  // the program's image table: an empty slot draws nothing
    HazardInputs hz = wave_words(1, 2, w::kMissileLauncher, 0, -1, 0);
    hz.entries[static_cast<std::size_t>(hz.in_use)] = {2, 0x1b, w::kGunTurret};  // an earlier wave's words
    r.hazards(hz);
    r.setup.flags.guns_1 = -2;  // the cap's negative count still passes the gate
    r.start();
    REQUIRE(r.until_phase(8));
    CHECK(r.b.hazard_record_index() == hz.in_use);
    REQUIRE(r.until_phase(9));
    CHECK(r.c.with("slot ").empty());
    CHECK(r.c.with("rect 02808080").empty());
    const PageTimes p = page_times(r.c, 27, 0, r.t);
    CHECK(p.text == pages().at(w::kMissileLauncher));
}

TEST_CASE("hazard pages: a class of -1 gives an empty page [DESIGN ADR 0016 decision 2]") {
    Rig r;
    HazardInputs hz = wave_words(1, 0, w::kGunTurret, 2, -1, 0);
    hz.classes = {-1, -1};
    r.hazards(hz);
    r.setup.flags.guns_1 = 2;
    r.start();
    REQUIRE(r.until_phase(9));
    const PageTimes p = page_times(r.c, 0, 0, r.t);
    CHECK(p.text.find_first_not_of(' ') == std::string::npos);  // the typer's one NUL cell, no letter
}

namespace {

// Two hazard pages of one briefing (classes q0 then q1, built in slots 0x1b and 0x1a) on a
// clock whose frames come `dt` ms apart, measured as page_times does.
struct TwoPages {
    PageTimes p0, p1;
    Tick t8 = 0, t9 = 0, t10 = 0;
    Tick load = 0;  // the frame that draws n = 112 and starts the page (seg17:0x30b0)
    int shrink = 0;  // slot 0x1b's frames with the shrink's source side cell + 4
    Tick shrink_first = 0, shrink_last = 0;
    Tick next = 0;  // phase 9's first frame
};
TwoPages two_pages(int q0, int q1, Tick dt) {
    Rig r;
    r.dt = dt;
    const HazardInputs hz = wave_words(1, 2, q0, 3, q1, q1 < 0 ? 0 : 3);
    r.hazards(hz);
    r.start();
    TwoPages tp;
    if (!r.until_phase(8)) return tp;
    tp.t8 = r.t;
    if (!r.until_phase(9)) return tp;
    tp.t9 = r.t;
    if (!r.until_phase(10)) return tp;
    tp.t10 = r.t;
    tp.p0 = page_times(r.c, 0x1b, tp.t8, tp.t9);
    tp.p1 = page_times(r.c, 0x1a, tp.t9, tp.t10);
    const int cell = hz.records[4].cell;
    int frames = 0;
    for (const auto& o : r.c.with("slot 27 ")) {
        int v[9] = {};
        std::sscanf(o.s.c_str(), "slot %d %d %d %d %d %d %d %d %d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6],
                    &v[7], &v[8]);
        if (++frames == 112) tp.load = o.t;
        if (v[7] == cell + 4) {
            if (tp.shrink++ == 0) tp.shrink_first = o.t;
            tp.shrink_last = o.t;
        }
    }
    const auto next = r.c.with("slot 26 ");
    if (!next.empty()) tp.next = next.front().t;
    return tp;
}

// The page typer types ten characters a step [BYTES seg17:0x2c5a-0x306d] (briefing_typers.cpp PageTyper).
int typer_steps(const std::string& text) { return (static_cast<int>(text.size()) + 9) / 10; }

}  // namespace

TEST_CASE("hazard pages: the oracle's five pages word for word, in the order of the picks") {
    // hazards-0002: t5 (snow blower, then gun turret), m1 (gun turret, then doughnut launcher),
    // z2 (doughnut launcher, then flame thrower), t7 (missile launcher) [ORACLE hazards-0002].
    struct Wave {
        int q0 = 0, q1 = 0;
    };
    for (const Wave wv : {Wave{w::kSnowBlower, w::kGunTurret}, Wave{w::kGunTurret, w::kDoughnutLauncher},
                          Wave{w::kDoughnutLauncher, w::kFlameThrower}, Wave{w::kMissileLauncher, -1}}) {
        CAPTURE(wv.q0);
        const TwoPages tp = two_pages(wv.q0, wv.q1, 14);
        CHECK(tp.p0.text == pages().at(wv.q0));
        if (wv.q1 >= 0) {
            CHECK(tp.p1.text == pages().at(wv.q1));
            CHECK(tp.p1.start > tp.p0.end);
        } else {
            CHECK(tp.t10 - tp.t9 == 14);  // phase 9 passes in one frame
        }
    }
}

TEST_CASE("hazard pages: the timing at the port's pace of 72 Hz") {
    // The pace-free parts of seg17:0x1b3e and the page typer at the port's state-3 pace (frames
    // 14 ms apart, frame_scheduler.h kScreenRate): the page starts with the frame that draws n =
    // 112; the text is complete 500 ms + 50 ms per ten characters after it; the hold is 5000 ms
    // behind the 400-ms gate; the shrink is 51 frames; the next page starts 1000 ms after the
    // shrink [BYTES seg17:0x1d1b-0x1d48 seg17:0x1f35-0x1f56 seg17:0x2099-0x20cc seg17:0x1ba4-0x1bb5].
    constexpr Tick dt = 14;
    for (const int q : {w::kGunTurret, w::kMissileLauncher, w::kFlameThrower, w::kSnowBlower,
                        w::kDoughnutLauncher}) {
        CAPTURE(q);
        const TwoPages tp = two_pages(q, q == w::kGunTurret ? w::kSnowBlower : w::kGunTurret, dt);
        REQUIRE(tp.t10 != 0);
        CHECK(tp.load - tp.t8 == 111 * dt);
        const int n = typer_steps(pages().at(q));
        CHECK(tp.p0.typed - tp.load >= 500 + 50 * n);
        CHECK(tp.p0.typed - tp.load <= 500 + 50 * n + (n + 1) * dt);
        CHECK(tp.shrink == 51);
        CHECK(tp.shrink_first - tp.p0.typed >= 5000);
        CHECK(tp.shrink_first - tp.p0.typed <= 5400 + 2 * dt);
        CHECK(tp.shrink_last - tp.shrink_first == 50 * dt);
        CHECK(tp.next - tp.shrink_last > 1000);
        CHECK(tp.next - tp.shrink_last <= 1000 + dt);
        CHECK(tp.next == tp.t9);
    }
}

TEST_CASE("hazard pages: the timing at the oracle's pace") {
    // The oracle's state-3 frames come in bursts a few ms apart (shell.md "Cadence": 5.2 ... 5.6 ms in
    // start-0001's later cycles; the cycles of hazards-0002 imply 3.4 ... 9.8 ms for the 163
    // slide-in frames of a page). At 6 ms the port's pages, measured as brief.py measures the
    // oracle's videos, fall in hazards-0002's ranges: typing 1.2 ... 2.4 s, the picture 5.3 ... 8.2
    // s, the next page's picture 8.2 ... 8.7 s after this one's [ORACLE hazards-0002]. At the port's
    // own 72 Hz the 163 frames take 2.3 s against about 1 s, so a page cycles in 9.6 ... 10.0 s
    // [DESIGN ADR 0001 decision 8].
    constexpr Tick dt = 6;
    for (const int q : {w::kGunTurret, w::kMissileLauncher, w::kFlameThrower, w::kSnowBlower,
                        w::kDoughnutLauncher}) {
        CAPTURE(q);
        const TwoPages tp = two_pages(q, q == w::kGunTurret ? w::kSnowBlower : w::kGunTurret, dt);
        REQUIRE(tp.t10 != 0);
        const Tick typing = tp.p0.typed - tp.p0.start;
        const Tick picture = tp.p0.end - tp.p0.start;
        const Tick cycle = tp.p1.start - tp.p0.start;
        CHECK(typing >= 1200);
        CHECK(typing <= 2400);
        CHECK(picture >= 5300);
        CHECK(picture <= 8200);
        CHECK(cycle >= 8200);
        CHECK(cycle <= 8700);
    }
}
