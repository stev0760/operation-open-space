// State 3, the wave mission briefing (docs/re/shell.md "Screen states", State 3): the entry's
// text selection and drawing seg9:0x5cca / seg9:0x8934, the typewriter seg9:0x8d18, the
// 19-phase frame seg17:0x0 with the advance seg17:0x3b2, phase 1 seg17:0x600, the pages
// seg17:0x30b0 and the page typer seg17:0x2c5a. Portable: the drawing goes through Canvas, the
// clock, sounds, strings and resources through Host, and the phase (DGROUP:0x93aa), the Space
// flag (DGROUP:0x9462) and DGROUP:0x5ac live in shell::GameState.
//
// The globals keep the original's names in comments: L DGROUP:0x6084, T DGROUP:0x6086, R
// DGROUP:0x6088, the page bottom DGROUP:0x608a, the panel left DGROUP:0x607c and top
// DGROUP:0x607e.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "shell/frame_scheduler.h"
#include "shell/game_state.h"
#include "shell/shared_rules.h"
#include "world/hazard_classes.h"
#include "world/play_mode.h"

namespace is::world {
class World;
}

namespace is::briefing {

using shell::Tick;
using Colour = std::uint32_t;  // a COLORREF as the original passes it (0x02 = PALETTERGB)

// ---- seg9:0x8934's rectangles [BYTES seg9:0x8943-0x8a25 seg9:0x8b85-0x8be1]
struct Box {
    int L = 0, R = 0;      // DGROUP:0x6084 (= DGROUP:0x607c), DGROUP:0x6088 (= DGROUP:0x6080)
    int T = 0;             // DGROUP:0x6086, raised to 15 when H > 400
    int Y = 0;             // DGROUP:0x607e = T + bh - 180 with the unclamped T
    int bottom = 0;        // DGROUP:0x6082 = Y + 180
    int cL = 0, cR = 0;    // max(L, 0), min(R, W)
    // The page after the shrink: (L + 6, T + 11) to (R - 6, Y + 9), the clip region
    // DGROUP:0x93ae.
    int pl = 0, pt = 0, pr = 0, pb = 0;
};
// W = DGROUP:0x90ea, H = DGROUP:0x10.
Box box_for(int W, int H);

// The bevels seg11:0x1774(width, l, t, r, b) of the three bars [BYTES seg9:0x8a29-0x8a92].
struct Bevel {
    int width = 0, l = 0, t = 0, r = 0, b = 0;
};
std::vector<Bevel> box_bevels(const Box& b);

// A label of seg9:0x8bec [BYTES seg9:0x8a95-0x8b82].
struct Label {
    int x = 0, y = 0, height = 0, width = 0;
    unsigned align = 0;  // TA_LEFT 0, TA_RIGHT 2
    std::string text;
};

// The flags the entry and the phases test. They come from the wave set-up and the save
// loader (M3); a new game has them all 0.
struct WaveFlags {
    int demons_gate = 0;  // DGROUP:0x92e8: not 0 in a Demon's Gate wave; text #5000 102
    int race = 0;         // DGROUP:0x94e: the race code, 0 for no race; text 103, phases 2 and 5
    int duel = 0;         // DGROUP:0x950: the duel code, 0 for no duel; text 104
    // Allocated records of a pool (records.h kDgPoolAllocated).
    int rocks_allocated = 0;      // DGROUP:0x92f2, pool 3: phase 4
    int viruses_allocated = 0;    // DGROUP:0x92fe, pool 9: phase 6
    int defenders_allocated = 0;  // DGROUP:0x92f0, pool 2: phase 7
    // The counts of the wave's two gun classes (world.h World::gun_counts).
    int guns_1 = 0;  // DGROUP:0x4ee0: phase 8
    int guns_2 = 0;  // DGROUP:0x4ee2: phase 9
};

// seg9:0x5cca's text: the #5000 id (102, 103, 104 or 101), or 0 for the generated text
// seg9:0x91b0. `wave` is DGROUP:0x91f8 before the entry's increment [BYTES seg9:0x5ee7-0x5f46].
int text_resource(const WaveFlags& f, int wave);

// The inputs of seg9:0x91b0 (M3 globals, shell.md "Generated text").
struct GeneratedInputs {
    int kind = 0;          // DGROUP:0x9320
    int icon0_capturable = 0;  // byte `capturable` +0x53 of pool-0 record 0 (*DGROUP:0x1df8); 2 marks a virused icon
    int small_rocks = 0;   // DGROUP:0x933a
    int big_rocks = 0;     // DGROUP:0x933c
    int blocks = 0;        // DGROUP:0x933e, hazard blocks
    int viruses = 0;       // DGROUP:0x9340
    int guns_1 = 0, guns_2 = 0;      // DGROUP:0x4ee0, 0x4ee2: the two gun classes' counts
    int blocks_1 = 0, blocks_2 = 0;  // DGROUP:0x4ee4, 0x4ee6: the two block classes' counts
    int gates = 0;         // DGROUP:0x9318, gates in the wave
    int roster_count = 0;  // step 6's count of roster ships
};
// One %D argument (type, arg) with code 7.
struct Slot {
    int type = 0, arg = 0;
};
// seg9:0x91b0's plan: the string ids and slots in order (shell.md "Generated text" steps 1-6).
struct GeneratedPlan {
    int lead = 0;           // step 1's string id, 0 for none
    bool lead_space = false;
    int body = 0;           // 1189 or 3036
    std::vector<Slot> slots;  // for 3036, in the order 2, 1, 0
    int roster = 0;         // the 3037 count, 0 for none
};
GeneratedPlan generated_plan(const GeneratedInputs& in);
// seg9:0x91b0's inputs as the wave set-up left them in the World: DGROUP:0x9320, byte +0x53 of
// pool 0's record 0 (*DGROUP:0x1df8), the five category counts DGROUP:0x933a … 0x9342,
// DGROUP:0x4ee0 … 0x4ee6, DGROUP:0x9318 and step 6's count of ships k <= DGROUP:0x9316 with
// word +0x72 + 2·DGROUP:0x9646 != 0 and signed byte +0xee + DGROUP:0x9646 <= 5 (shell.md
// "Generated text") [BYTES seg9:0x91b0-0x94b8 seg9:0x9463-0x9491] (the
// doubled hint of a generated briefing).
GeneratedInputs generated_inputs(const world::World& w);

// Strings and resources for the texts.
class Strings {
public:
    virtual ~Strings() = default;
    virtual std::string lang(int id) = 0;  // ENG_LANG.DLL string, cp1252
};

// ---- the hazards the briefing names: phases 8 and 9 and %D type 8 (shell.md
// "Phases 8 and 9", hazards.md 3.3 and 3.12)

// The words of one entry of the pool-8 table DGROUP:0x3d50 + 0x34·k that the briefing reads,
// copied through world::HazardEntryView (hazard_blocks.h).
struct HazardEntryWords {
    int kind = 0;  // +0x1c DGROUP:0x3d6c: 1 a block, 2 a gun class, 3 a gate post
    int slot = 0;  // +0x1e DGROUP:0x3d6e: the image slot seg10:0x18b0 returned (gun records only)
    int cls = 0;   // +0x30 DGROUP:0x3d80: the class, a row of DGROUP:0x4d90
};
// A pool-8 record's cell side `size` +0x22 and gutter `gap` +0x24 (far DGROUP:0x1e18 + 0x70·k).
struct HazardCell {
    int cell = 0, gutter = 0;
};
// The entry table holds 80 entries, the pool-8 cap [BYTES seg9:0x2563].
constexpr int kHazardEntries = 80;
// The weapon table's 28 blocks DGROUP:0x2f54 + 0x50·w (world/records.h kWeaponTableBlocks).
constexpr int kWeaponNameWords = 28;
// What the hazard pages and %D type 8 read, as the placement seg9:0x6624 at the briefing entry
// left it; nothing changes it during the briefing (the phase inits' seg9:0x6624 calls return at
// once: pitfalls, "The briefing's phase inits do not rerun the placement").
struct HazardInputs {
    std::array<int, 2> classes{{-1, -1}};  // the gun classes DGROUP:0x4ed4, DGROUP:0x4ed6
    int in_use = 0;                         // the pool-8 in-use count DGROUP:0x9416
    std::array<HazardEntryWords, kHazardEntries> entries{};
    // The records of the pool-8 block, its allocated count DGROUP:0x92fc.
    std::vector<HazardCell> records;
    world::HazardClassTable table{};  // DGROUP:0x4d90, with the image builder's bytes +8 and +9
    // The name word W(w)+0x00 of each weapon, DGROUP:0x2f54 + 0x50·w.
    std::array<int, kWeaponNameWords> weapon_names{};
};
// The World's words for HazardInputs (hooks.cpp make_setup), read after the briefing entry's
// placement, as the routines read them in state 3.
HazardInputs hazard_inputs(const world::World& w);
// The entry search of the phase-8 and phase-9 inits seg17:0x4b9 / seg17:0x4fa: the first
// c < DGROUP:0x9416 (signed `jge` exit) whose class word +0x30 equals `cls`; with no match the
// loop's counter, which is DGROUP:0x9416 (0 for a negative count) [BYTES seg17:0x4d0-0x4f2
// seg17:0x510-0x52f].
int hazard_record(const HazardInputs& hz, int cls);
// seg17:0x7614's page for the class row `row`, `weapon_name` being the word W(w)+0x00 of the
// row's weapon w (0 for a w outside the table): string 3025 formatted by seg10:0xa332 with
// (10000 + name, stationary, 2073, 2072, w <= 0, w > 0, w == 1, weapon_name, 2077, 10000 + name,
// the difficulty 2079 / 2080 / 2081 by the mass) [BYTES seg17:0x7614-0x76e3].
std::string hazard_page_text(Strings& s, const world::HazardClass& row, int weapon_name);
// seg3:0x1542(1, 8, rec, buf, 7)'s pool-8 name, the %D type-8 text before the upper-casing:
// kind 2 the class plural (name +0x12 + 10000), kind 1 10363 "Hazard Blocks", kind 3 10362 (not
// in ENG_LANG.DLL: empty), any other kind nothing [BYTES seg3:0x1817-0x1899 seg3:0x155c].
std::string hazard_name(Strings& s, const HazardInputs& hz, int rec);

// ---- a race's course page, phase 2 (docs/re/races.md "The map and the course page")

constexpr int kCoursePageKind = 402;  // the phase + 400, seg17:0x30b0's first argument [BYTES seg17:0x144b-0x1453]
// The race that the page tells of.
struct CoursePage {
    int course = 0;  // DGROUP:0x9322: 0 Lazy Loop, 1 SDi Speedway, 2 Grand Prix
    int laps = 0;    // DGROUP:0x9ea0
    int guns = 0;    // DGROUP:0x9ebc + c, the guns of the course
};
// seg17:0x7a07-0x7b31, the page of course c: 1600 + 2c "This race course has ..." and 1601 + 2c "... for best results",
// and for the race's own course 2084 "This is a 5 lap race", what is said of that length, and, where the race has guns
// (`gun_counts`, DGROUP:0x4ee0 and DGROUP:0x4ee2), 3026 with their number and their classes' names. Each course but the
// race's has the first two sentences alone; only the help shows those [OPEN M8].
std::string course_page_text(Strings& s, const CoursePage& page, const HazardInputs& hz, std::array<int, 2> gun_counts);

// seg10:0xa332's %# (seg10:0xa558): n, a space, and string id for n = 1 or id + 10000
// otherwise [BYTES seg10:0xa558 seg10:0xa573 seg10:0xa5d5 seg10:0xa5e7].
std::string count_text(Strings& s, int n, int id);
// %D (seg10:0xa754) with code 7 for types 3 and 9 (10153 "Rocks", 10170 "Viruses") and 8 (the
// pool-8 record arg, hazard_name), upper-cased by seg3:0x1a1d. Without the pool-8 words (`hz`
// null) type 8 is empty and `todo` is set.
std::string d_text(Strings& s, const Slot& slot, bool* todo, const HazardInputs* hz = nullptr);
// The generated briefing text from the plan, NUL-free. The %< %> groups of 3036 are joined
// with ", " and string 797 " AND" before the last, as the Formatter joins consecutive enabled
// groups [OPEN: the join rule's exact spacing].
std::string generated_text(Strings& s, const GeneratedPlan& p, bool* todo, const HazardInputs* hz = nullptr);

// The four labels of seg9:0x8934 for the wave DGROUP:0x91f8 (after the increment), the
// directory DGROUP:0x38c8 and the count DGROUP:0x91fe.
std::vector<Label> box_labels(Strings& s, const Box& b, int wave, const std::string& directory,
                              int count);

// ---- drawing
struct Font {
    int height = 0, width = 0, weight = 0;
};
// TA_* values.
constexpr unsigned kTaLeft = 0, kTaRight = 2, kTaCenter = 6, kTaBaselineCenter = 6;

class Canvas {
public:
    virtual ~Canvas() = default;
    virtual void black(int x, int y, int w, int h) = 0;                // PatBlt BLACKNESS
    virtual void fill(int x, int y, int w, int h, Colour brush) = 0;  // solid brush PATCOPY
    // MoveTo(x0, y0), LineTo(x1, y1) with a 1-px solid pen (the stock BLACK_PEN and WHITE_PEN
    // are 0x000000 and 0xFFFFFF).
    virtual void line(Colour pen, int x0, int y0, int x1, int y1) = 0;
    // Rectangle with a 1-px pen and NULL_BRUSH, or LTGRAY_BRUSH when `ltgray`.
    virtual void rectangle(Colour pen, bool ltgray, int l, int t, int r, int b) = 0;
    virtual void set_pixel(int x, int y, Colour c) = 0;
    // CreateFont(h, w, 0, 0, weight, 0, 0, 0, 0, 0, 0, 2, 0x22, "Arial"), background 0,
    // TRANSPARENT, SetTextAlign(align), SetTextColor(c), TextOut.
    virtual void text(const Font& f, Colour c, unsigned align, int x, int y,
                      const std::string& cp1252) = 0;
    // GetTextExtent's width in that font.
    virtual int text_width(const Font& f, const std::string& cp1252) = 0;
    // SelectClipRgn(DGROUP:0x93ae) for the rest of the frame (on), or no clip (off).
    virtual void clip(bool on, int l, int t, int r, int b) = 0;
    // seg10:0x9962(0, dc, x, y, w, h, DGROUP:0x3a02, sx, sy, sw, sh, SRCCOPY): a stretched
    // copy from the icon cells.
    virtual void icon(int x, int y, int w, int h, int sx, int sy, int sw, int sh) = 0;
    // Whether the image slot DGROUP:0x39e8[slot] holds a picture the port can draw.
    virtual bool has_slot(int /*slot*/) { return false; }
    // Whether the program hands the ship sheets (slots 0x28 + i) to the canvas at all. Without
    // that link phase 11 draws the port's stand-in outline instead of skipping the ship as the
    // original does for an empty slot [DESIGN: a canvas with no slot source, as the unit tests'
    // canvases; the game's src/hud/wave_win32.cpp registers it].
    virtual bool ship_sheets_linked() { return false; }
    // SetStretchBltMode(3) and seg10:0x9962(0, dc, x, y, w, h, DGROUP:0x39e8[slot], sx, sy,
    // sw, sh, SRCCOPY).
    virtual void slot_blit(int /*slot*/, int /*x*/, int /*y*/, int /*w*/, int /*h*/, int /*sx*/,
                           int /*sy*/, int /*sw*/, int /*sh*/) {}
    // Phase 7's picture: SelectObject(dc, a solid brush of `brush`, the plain RGB
    // COLORREF of DGROUP:0x576c[n]), SetStretchBltMode(dc, mode), seg10:0x9962(0, dc, x, y, w, h,
    // DGROUP:0x39e8[slot], sx, sy, sw, sh, MERGECOPY) and the old brush back [BYTES
    // seg17:0x19c3-0x1a28 seg17:0x1a5b-0x1aca]. An empty slot draws nothing (a StretchBlt from
    // DC 0 fails).
    virtual void slot_merge(int /*slot*/, Colour /*brush*/, int /*mode*/, int /*x*/, int /*y*/, int /*w*/,
                            int /*h*/, int /*sx*/, int /*sy*/, int /*sw*/, int /*sh*/) {}
};

// The image slots the briefing draws from (DGROUP:0x39e8[n], shell.md "Image slots"): slot 5
// is the logo strip of seg10:0x39a8 (14 cells of 40 x 40 at x 6 + 46k), slot 7 the rocks and
// slot 0x16 the viruses' slot. A ship's sheet is slot 0x28 + ship word +0x50 (DGROUP:0x70e0 +
// 0x15a * ship), the ship's own index (seg14:0xd0a) [BYTES seg17:0x2109-0x211a seg14:0xd0a].
constexpr int kSlotStrip = 5, kSlotRocks = 7, kSlotViruses = 0x16, kSlotShipBase = 0x28;
// Slot 0, the defenders' sheet of seg10:0x464a (gfx/def_sheet.h), which phase 7 stretches from.
constexpr int kSlotDefenders = 0;
// The hazard slots of the image cache seg10:0x18b0 (hazards.md 3.10, "The cache"): a gun class's
// sheet in 0x17 ... 0x1b, or slot 1 when no slot was free; phases 8 and 9 stretch from the slot
// in the found record's entry word +0x1e [BYTES seg10:0x18bf-0x193a seg17:0x1bef seg17:0x1cc5].
constexpr int kSlotHazardFull = 1, kSlotHazardFirst = 0x17, kSlotHazardLast = 0x1b;

// The cell `size` +0x22 and gutter `gap` +0x24 of pool-2 record 0 (phase 7) and pool-9 record 0
// (phase 6, slide-in kind 9) as the object template seg10:0xb94 writes them at Size L (byte
// DGROUP:0x9156, signed `sar`): pool 2 (14 << L) >> 1 and (2 << L) >> 1 [BYTES seg10:0xd31-0xd4e],
// pool 9 (38 << L) >> 1 and (4 << L) >> 1 [BYTES seg10:0x11ec-0x121c]; at Size 1 14, 2, 38, 4. The
// pages read the records' words [BYTES seg17:0x19e4-0x19f4 seg17:0x1c1e-0x1c58]; the port takes
// them from the template's rule, which every load runs before the briefing [DESIGN].
int defender_cell(int size_level);
int defender_gutter(int size_level);
int virus_cell(int size_level);
int virus_gutter(int size_level);
// Phase 7's brush DGROUP:0x5780[n] = DGROUP:0x576c[10 + n], n = min(t, 49 - t) / 5 for the pulse
// t = DGROUP:0x18b4 [BYTES seg17:0x1a48-0x1a69]: the COLORREF seg10:0x4b2e gave it (world/effects.h
// kEffectBrushColours, the blues 10 ... 14). n outside 0 ... 4 gives 0 [DESIGN: t stays 0 ... 49].
Colour defenders_page_brush(int t);
// The colour of the placeholder outline the port draws where a slot's picture is not loaded
// yet [OPEN: the pools' images come with the wave set-up, M3].
constexpr Colour kPlaceholder = 0x02808080;

class Host : public Strings {
public:
    // seg10:0x744c (id) and seg10:0x754a (id, x, y, 4).
    virtual void sound(int id) = 0;
    // seg10:0x754a(id, x, y, mode); the default stands for hosts without positions.
    virtual void sound_at(int id, int x, int y, int mode) {
        (void)x, (void)y, (void)mode;
        sound(id);
    }
    // seg11:0xb09c(on, ship): the flame cells pasted into the ship's sheet (phase 11's calls,
    // [BYTES seg17:0x22fb seg17:0x25f2 seg17:0x2a32]). The default does nothing.
    virtual void flame(int on, int ship) { (void)on, (void)ship; }
    // DGROUP:0x9134, the World's play mode; a host without a World is in Action mode [DESIGN].
    virtual world::PlayMode play_mode() { return world::PlayMode::kAction; }
    // seg17:0x14fc: the picture of the race's course with its walls, a square of `side` at (x, y) (hud/course_picture.h
    // draw_course_page). A host without the picture draws nothing.
    virtual void course_picture(int x, int y, int side) { (void)x, (void)y, (void)side; }
    // An unimplemented path, once per address is the host's choice.
    virtual void todo(const std::string& what, const char* address) = 0;
    // ENG_LANG.DLL #5000 id; empty when absent.
    virtual std::vector<std::uint8_t> page(int id) = 0;
};

// seg11:0x1774(width, l, t, r, b) [BYTES seg11:0x1774-0x1a7b].
void draw_bevel(Canvas& c, int width, int l, int t, int r, int b);
// seg9:0x8bec(hdc, x, y, height, width, align, text) [BYTES seg9:0x8bec-0x8d17].
void draw_label(Canvas& c, const Label& l);

// The typewriter seg9:0x8d18 [BYTES seg9:0x8d26 seg9:0x8fc4 seg9:0x90e7].
class Typewriter {
public:
    Typewriter(Canvas& c, Host& h) : c_(c), h_(h) {}
    // The text (cp1252, cut at its NUL) and the panel: DGROUP:0x607c, DGROUP:0x607e,
    // DGROUP:0x6080, DGROUP:0x6082 and the wrap edge DGROUP:0x6088.
    void set_text(std::string text) { text_ = std::move(text); }
    void set_panel(int left, int top, int right, int bottom, int edge) {
        left_ = left, top_ = top, right_ = right, bottom_ = bottom, edge_ = edge;
    }
    // seg9:0x8d18(reset, instant): returns 'done' (DGROUP:0xa5a).
    int step(Tick now, int reset, int instant);
    bool done() const { return done_ != 0; }
    int index() const { return index_; }
    int x() const { return x_; }
    int y() const { return y_; }

    static constexpr Font kFont{17, 11, 520};
    static constexpr Colour kColour = 0x0000FFFF;

private:
    char at(int i) const {
        return i >= 0 && i < static_cast<int>(text_.size()) ? text_[i] : '\0';
    }
    Canvas& c_;
    Host& h_;
    std::string text_;
    int left_ = 0, top_ = 0, right_ = 0, bottom_ = 0, edge_ = 0;
    int x_ = 0, y_ = 0;          // DGROUP:0x1830, DGROUP:0x1832
    int cx_ = 0, cy_ = 0;        // DGROUP:0x1834, DGROUP:0x1836
    int index_ = 0;              // DGROUP:0x1838
    Tick gate_ = 0;              // DGROUP:0x183c
    int done_ = 1;               // DGROUP:0xa5a starts at 1 [BYTES DGROUP:0xa5a]
    int blink_ = 0;              // DGROUP:0xa5c
};

// The page typer seg17:0x2c5a [BYTES seg17:0x2c5a-0x306d].
class PageTyper {
public:
    PageTyper(Canvas& c, Host& h) : c_(c), h_(h) {}
    // seg17:0x30b0's block DGROUP:0x6078 (2000 bytes, zero-filled), its word-wrap flag
    // DGROUP:0x9478 and hold DGROUP:0x6090.
    void set_page(std::string text, bool wrap, Tick hold) {
        text_ = std::move(text);
        wrap_ = wrap;
        hold_ = hold;
    }
    // The origin DGROUP:0x5000 / DGROUP:0x5002 and the wrap edge DGROUP:0x6088.
    void set_origin(int x, int y, int edge) { ox_ = x, oy_ = y, edge_ = edge; }
    // seg17:0x2c5a(reset, instant) in phase `phase` (DGROUP:0x93aa): 0 before the gate, 1
    // while typing or holding, 2 once the hold has passed.
    int step(Tick now, int reset, int instant, int phase);
    bool done() const { return done_ != 0; }

    static constexpr Font kFont{13, 6, 0};
    static constexpr Colour kColour = 0x00FFFF00;

private:
    char at(int i) const {
        return i >= 0 && i < static_cast<int>(text_.size()) ? text_[i] : '\0';
    }
    Canvas& c_;
    Host& h_;
    std::string text_;
    bool wrap_ = false;
    Tick hold_ = 0;
    int ox_ = 0, oy_ = 0, edge_ = 0;
    int x_ = 0, y_ = 0;    // DGROUP:0x190a, DGROUP:0x190c
    int cx_ = 0, cy_ = 0;  // DGROUP:0x190e
    int index_ = 0;        // DGROUP:0x1912
    Tick gate_ = 0;        // DGROUP:0x1916
    Tick until_ = 0;       // DGROUP:0x191a
    int done_ = 0;         // DGROUP:0xba2
};

// seg17:0x30b0's #5000 id for kind `kind` in phase `phase` (state 3), or 0 for the generated
// kinds 2, 8, 9, 11, 12, 16 and 406 [BYTES seg17:0x30b0-0x32dd]. `meal` is DGROUP:0x9214,
// `ship_page` DGROUP:0x9468.
int page_resource(int kind, int meal, int ship_page);
// DGROUP:0x9478 for phase p: 1 for phases 2, 3, 8-13 and 15-17 [BYTES seg17:0x30d7].
bool page_wraps(int phase);

// The phases' frame counts of the object slide-in seg17:0x1b3e for kinds 3, 7, 8 and 9
// [BYTES seg17:0x1b6d seg17:0x1bc2 seg17:0x1bf9 seg17:0x1bd8]. Other kinds: 0.
int slide_in_frames(int kind);
// seg17:0x1b3e's constants per kind [BYTES seg17:0x1b68-0x1c10]: the image slot, the frame
// count, the cells and the base size, plus the source cell and gutter of the pool record
// DGROUP:0x1df8[kind] + 0x70r (+0x22, +0x24), r = 0 but for kind 8 (DGROUP:0x946e) [BYTES
// seg17:0x1b4c seg17:0x1be9-0x1bec seg17:0x1c1e-0x1c58]. Kind 9's are pool-9 record 0's at Size 1
// (virus_cell, virus_gutter); slide_in takes them at the Setup's Size. Kind 8's slot, base, cell
// and gutter belong to the record DGROUP:0x946e (hazard_slide_kind); slide_kind(8) gives its
// frames and cells alone.
struct SlideKind {
    int slot = 0, frames = 0, cells = 0, base = 0;
    int cell = 0, gutter = 0;
    // Whether an empty slot draws the port's stand-in outline (kPlaceholder) for a picture the
    // port does not build yet [DESIGN]. Kind 8's slot is built by the cache, so an empty one is
    // the original's DC 0, which draws nothing [BYTES seg10:0x18d4-0x1908]; it takes the outline
    // only while the program links no slot source (Canvas::ship_sheets_linked).
    bool stand_in = true;
};
SlideKind slide_kind(int kind);
// Kind 8's constants for the record c = DGROUP:0x946e [BYTES seg17:0x1be9-0x1c10
// seg17:0x1c1e-0x1c58]: the slot entry word +0x1e, the base sext8(class byte +8) of the entry's
// class +0x30, and the cell and gutter, words +0x22 and +0x24 of pool-8 record c. An entry past
// the 80-entry table reads 0 and a record past the allocated block reads the zeroed scratch record
// (cell 0, gutter 0) [DESIGN ADR 0016 decision 2]; both log once.
SlideKind hazard_slide_kind(const HazardInputs& hz, int c);

// The CRT flash seg15:0x84b0(x, y) [BYTES seg15:0x84b0-0x8603]: sound 0x14 (state 3 is never
// state 0 step 7), a WHITE_PEN cross growing to half-length 19 and its erasure to black.
void crt_flash(Canvas& c, Host& h, int x, int y);

// ---- the load screen of seg10:0x0 (shell.md "Game-start dialogs" item 13, Greeting)

// seg10:0x9764(0), shared with the desk (shell/shared_rules.h).
using shell::day_part;
struct GreetingLine {
    int x = 0, y = 0;
    Colour colour = 0;
    std::string text;  // drawn in bitmap font 0, align 6
};
// seg15:0x6640's three lines for W = DGROUP:0x90ea, H = DGROUP:0x10, the local hour, the
// player DGROUP:0x380c and seg15:0x6558's drive text [BYTES seg15:0x6679-0x6810].
std::vector<GreetingLine> greeting_lines(Strings& s, int W, int H, int hour,
                                         const std::string& player, const std::string& drive);
// The sounds seg15:0x6640 plays: seg10:0x744c(0x6e) is 0x69 then 0x6e, then 0x6f [BYTES
// seg15:0x664e seg15:0x666f seg10:0x745f seg10:0x7465].
constexpr int kGreetingSounds[3] = {0x69, 0x6e, 0x6f};

// ---- the ship page (phase 11)

// The values of phase 11 for the player's ship (the ship records of the placement seg9:0x6624,
// src/world): seg17:0x33ee's 3035 page, seg17:0x4068's rank, seg17:0x3ba6's relation lines and
// the picture's measures. The defaults are start-0001's TRANSFORMER at wave 1.
struct ShipStats {
    long score = 0;      // dword DGROUP:0x1e58
    int captured = 0;    // word DGROUP:0x7162 + 0x15a * DGROUP:0x9646 (ship +0xd2)
    int destroyed = 0;   // word DGROUP:0x7160 + 0x15a * DGROUP:0x9646 (ship +0xd0)
    long credit = 150;   // dword DGROUP:0x716c + 0x15a * ship (+0xdc), in hundredths
    int resources = 0;   // word DGROUP:0x715e + 0x15a * ship (+0xce), in hundredths
    // The rating +0xd8 that seg13:0x33d6 gives with ship word +0x26 = 100 (seg17:0x4068)
    // [BYTES seg17:0x407b-0x4096]. The default is the shipped TRANSFORMER's (test_briefing_rating)
    // [DESIGN].
    int rating = 5900;
    int to_allies = 0;   // signed ship byte +0x5d (DGROUP:0x70ed)
    int to_enemies = 2;  // signed ship byte +0x5e (DGROUP:0x70ee)
    int sheet = 0;       // ship word +0x50: the picture is image slot 0x28 + sheet
    // The class size (roster byte +0x7a, or object +0x22 without a roster record) and the cell
    // side and gap (object +0x22, +0x24) [BYTES seg17:0x22b9-0x22e3 seg17:0x24ca-0x24e2].
    int size = 33, cell = 33, gap = 5;
    // The page of a ship other than the player's (seg17:0x33ee's other-ship branch,
    // seg17:0x4354 and seg17:0x3ba6(0); shell.md "The briefing's pages for the other ships").
    int index = 0;           // the ship index DGROUP:0x9464 of the page
    bool is_player = true;   // DGROUP:0x9464 = DGROUP:0x9646
    int team = 0;            // design word DGROUP:0x970a of the ship
    int player_team = 0;     // and of the player
    bool roster = false;     // word +0xd6 >= 0 (DGROUP:0x7166)
    int met = 0;             // the signed roster byte +0x77 (DGROUP:0x6e24 + 0x7c·(+0xd6))
    int team_view = 0;       // T(team, player team), the word DGROUP:0x3824 + 2·(8·team + player team)
    int view = 0;            // seg13:0x2688(DGROUP:0x9646, ship): the player's view of the ship
    // seg3:0x1542(0, 14, ship, buf, 3): the article 2740 + v + g ("THIS ") and the design name
    // +0x70 (DGROUP:0x9742 + 0xad·n), uncased; %D (14, ship, 3) of strings 921 and 3034 gives the
    // same text (code 3 is not one of %D's upper-case codes) [BYTES seg3:0x1582-0x15cb
    // seg3:0x196d-0x1add seg10:0xa754].
    std::string this_name;
};
// The ship pages' values for ship i from the ship records of the placement seg9:0x6624, as
// src/briefing/hooks.cpp player_stats gives the player's: the 3035 words, the rating of
// seg17:0x4068 (ship word +0x26 = 100 around seg13:0x33d6, restored), the relation bytes, the
// sheet and cell, and the other-ship words above. `design_flags44(n)` is the design byte +0x44 of
// the name's gender (body byte +9 bit 0x20 [BYTES seg14:0x1efd-0x1f09]; null: 0). `lang` loads
// the article. Returns false for a ship the World does not hold.
bool ship_page_stats(world::World& w, int i, ShipStats& st, const std::function<std::string(int)>& lang,
                     const std::function<int(int)>& design_flags44 = {});
// seg17:0x33ee's text for a ship other than the player's [BYTES seg17:0x349e-0x3745]: 921 "THIS
// IS YOUR FIRST ENCOUNTER WITH %D." for an Enforcer (team 7), a ship without a roster record or
// with roster byte +0x77 <= 1, else 3034 "YOU HAVE MET %D %<%?%>%<%d TIMES%>." with (%D, c < 4,
// c = 2, 922, 923, c >= 4, c - 1); then, on the same test, string 2046 and ". "; then 794 "HE %S
// YOUR TEAM %? HE %S YOU.%N%N" with the team word (793 for the same team, else 790 / 791 / 792 for
// T below -80, below 80, above), the "same" flag, 2048, 795 and the player's view's word (790 /
// 791 / 792), "same" being equal words or 792 with 793; then seg17:0x4068's sentence (the help
// window closed, as in the briefing).
std::string other_ship_text(Strings& s, const ShipStats& st, int rank);
// seg17:0x4354's two label lines for a ship other than the player's: 2521 "%S SHIP" with 581
// HOSTILE, 582 NEUTRAL or 583 FRIENDLY by seg13:0x2688(P, ship) below -80, below 80 or above, in
// 0x020080FF, 0x02D2D2D2 or 0x02FFAA00, and 2522 "(%<this is you%>%<from %? team%>)" with the
// first group off and 527 "another" / 528 "your" by the team (shell.md Phase 11, Labels).
struct LabelLines {
    std::string line1, line2;
    Colour colour = 0;
};
LabelLines other_ship_labels(Strings& s, const ShipStats& st);
// seg17:0x3ba6(0)'s first lower-left line for a ship other than the player's [BYTES
// seg17:0x3d99-0x3e3d]: DGROUP:0xbb1 "", then string 327 "THIS TEAMMATE" for a ship of the
// player's team or seg3:0x1542(0, 14, ship, buf, 3), then string 310 " IS ", at DGROUP:0x5002 + 0x90.
std::string other_ship_line(Strings& s, const ShipStats& st);
// seg6:0xf54 (dword) / seg6:0x1010 (word) with (v, 100, digits): "-" and the negation for a
// negative v, v / 100 in decimal, ".", then v % 100 in decimal without leading zeros, cut to
// `digits` characters: 150 -> "1.50", 0 -> "0.0", 105 -> "1.5" [BYTES seg6:0xf54-0x100f
// seg6:0x1010-0x10a9 seg6:0x10ce-0x11e9].
std::string hundredths_text(long v, int digits);
// seg17:0x4068's rank string for a rating +0xd8 (signed, strictly greater than): 709 above
// 32600, 710 above 25000, then 711 ... 721 above 100 x the words DGROUP:0x96a down to
// DGROUP:0x956 (143, 114, 97, 80, 70, 63, 55, 48, 40, 34, 28), else 722 [BYTES
// seg17:0x409a-0x41c6 DGROUP:0x956-0x96b].
int rank_string(int rating);
// seg17:0x4068's sentence 3023 "%<YOUR%>%<THIS%> SHIP IS %S." with (ship = player, ship !=
// player, rank) [BYTES seg17:0x41c6-0x41f8]. `rank` is the string id (rank_string).
std::string ship_sentence(Strings& s, bool player, int rank);
// seg17:0x3ba6(0)'s two relation lines for the player: 2528 "%S %? ALLIES AND" with (246 + byte
// +0x5d, byte +0x5d > 2, 541, 542) and 2524 "%S %? ENEMIES. " with (250 + byte +0x5e, byte +0x5e
// > 2, 541, 542) [BYTES seg17:0x3e52-0x4027]. %? takes its second id when the flag is set
// [ORACLE start-0001] [OPEN: seg10:0xa332's %? code is unread].
std::vector<std::string> relation_lines(Strings& s, int to_allies, int to_enemies);
// seg17:0x33ee's page for the player with the help window closed: string 3035 formatted as
// seg10:0xa332 does [BYTES seg17:0x341c-0x347c], two seg17:0x42ea(1) breaks " \r\n" [BYTES
// seg17:0x42ea DGROUP:0xbb5 DGROUP:0xbb7] and the sentence of seg17:0x4068 [BYTES
// seg17:0x3482-0x349a seg17:0x371d-0x3745]. %N is a CR LF [OPEN: the Formatter's %N bytes].
std::string ship_page_text(Strings& s, int wave, const std::string& directory,
                           const ShipStats& st, int rank);

// What the entry gets from the program.
struct Setup {
    int W = 0, H = 0;         // DGROUP:0x90ea, DGROUP:0x10
    int quick_intro = 0;      // DGROUP:0x8f70
    int command_line = 0;     // DGROUP:0x90f8 (DEMO or PLAY)
    int size_level = 1;       // DGROUP:0x9156
    std::string directory;    // DGROUP:0x38c8
    int icons = 0;            // DGROUP:0x91fe, the icon records
    std::vector<bool> gone;   // word +0x18 of each record != 0 (captured or destroyed)
    // The label of each record (the 35-byte record DGROUP:0x57b4 + 0x23k, seg17:0xc2e).
    std::vector<std::string> names;
    WaveFlags flags;
    // seg9:0x91b0's inputs for a wave without a #5000 text (generated_inputs).
    GeneratedInputs generated;
    // Phase 11's player ship, and whether the program gave it (else the ShipStats defaults).
    ShipStats player;
    bool ship_known = false;
    // The pages of every ship 0 ... DGROUP:0x9316 in index order, the player's among
    // them (seg17:0x20fa's next-ship step); empty: the player's page alone, as before.
    std::vector<ShipStats> ships;
    // The pool-8 words of phases 8 and 9 and of %D type 8 (hazard_inputs); the gates
    // are WaveFlags guns_1 and guns_2.
    HazardInputs hazards;
    CoursePage race;  // phase 2, in a race
};

// The briefing: entry drawing, frame and repaint.
class Briefing {
public:
    Briefing(Canvas& c, Host& h) : c_(c), h_(h), typer_(c, h), pages_(c, h) {}

    // DGROUP:0x91f8, the wave: the entry increments it (seg9:0x5fbf).
    int wave() const { return wave_; }
    void set_wave(int w) { wave_ = w; }

    // seg9:0x5cca after its window work: picks the text (with the wave before the
    // increment), increments the wave and runs seg9:0x8934(1). Returns the #5000 id used, or
    // 0 for the generated text.
    int enter(shell::GameState& s, const Setup& setup);
    // The entry with a text in hand (tests, and the generated text).
    void enter_text(shell::GameState& s, const Setup& setup, std::string text);
    // seg9:0x8934(arg): the box, bevels, labels and clip, phase 0 and seg17:0x0(arg == 0, 1).
    void draw_box(shell::GameState& s, int arg);
    // seg11:0xafe case 3: seg9:0x8934(0) unless the phase is 18 [BYTES seg11:0x169f].
    void repaint(shell::GameState& s);
    // The tick's frame: seg17:0x0(0, 0).
    void frame(shell::GameState& s) { run(s, 0, 0); }

    const Box& box() const { return box_; }
    const Typewriter& typewriter() const { return typer_; }
    const PageTyper& page_typer() const { return pages_; }
    // Phase 1's state, for tests: DGROUP:0x1880, DGROUP:0x1882, DGROUP:0x187a.
    int icon_index() const { return icon_index_; }
    int icon_size() const { return icon_size_; }
    Tick phase1_end() const { return phase1_end_; }
    Tick next_advance() const { return next_advance_; }
    // The pool-8 record of the hazard page, DGROUP:0x946e (phases 8 and 9), for tests.
    int hazard_record_index() const { return hazard_rec_; }

private:
    // seg17:0x0(a, b).
    void run(shell::GameState& s, int a, int b);
    // seg17:0x3b2: the advance's work after the increment.
    void advance(shell::GameState& s);
    // One phase routine of the table at seg17:0x355 (init 0) or seg17:0x5d1 (init 1); returns
    // non-zero to advance.
    int routine(shell::GameState& s, int phase, int init);
    int phase1(shell::GameState& s, int init);  // seg17:0x600
    int hazards(int i, int init);               // phases 8 and 9: seg17:0x279/0x280, seg17:0x4b9/0x4fa
    std::string hazard_page(int i) const;       // seg17:0x7614(i)
    std::string generated_page(int kind) const;  // the pages seg17:0x30b0 writes itself
    int slide_in(int init, int kind);           // seg17:0x1b3e
    int race(int init);                         // seg17:0x13ca
    int defenders(int init);                    // seg17:0x193c
    int ship(int init, int next = 0);           // seg17:0x20fa(init, next, 0)
    int ship_slot() const;                      // 0x28 + ship word +0x50
    const ShipStats& page_ship() const;         // the ShipStats of DGROUP:0x9464
    int last_ship() const;                      // DGROUP:0x9316
    void ship_setup();                          // seg17:0x22b0-0x23ee
    void ship_labels();                         // seg17:0x4354 and seg17:0x3ba6(0)
    void icon_label(int k, int x, int y);       // seg17:0xc2e
    void slide_draw(const SlideKind& k, int x, int y, int s, int sx, int sy, int sw);
    int held(int init, const char* what, const char* address);
    // seg17:0x30b0(kind, hold).
    void load_page(int phase, int kind, Tick hold);
    void black_page();
    int slot() const { return icons_left_ < 7 ? 80 : 70; }

    Canvas& c_;
    Host& h_;
    Typewriter typer_;
    PageTyper pages_;
    Setup setup_;
    Box box_;
    std::string text_;
    int wave_ = 0;
    int icons_left_ = 0;  // DGROUP:0x91fc
    Tick now_ = 0;
    Tick next_advance_ = 0;  // DGROUP:0x1876, when the next phase starts, 0 for not yet
    // Phase 1 (shell.md): DGROUP:0x187a, its end; 0x187e, the drawn icon's place in the row, which counts
    // only the icons left; 0x1880, its icon record; 0x1882, its size less 4, and 0x1884, that of the
    // frame before, while the icon shrinks; DGROUP:0x9462 is its sub-step.
    Tick phase1_end_ = 0;
    int icon_place_ = 0, icon_index_ = 0, icon_size_ = 0, prev_icon_size_ = 0;
    int pages_ox_ = 0, pages_oy_ = 0;  // DGROUP:0x5000, DGROUP:0x5002
    // seg17:0x1b3e, the slide-in (shell.md): DGROUP:0x18b6, its end, 0 while it runs; 0x18ba, its step n, up
    // while it grows and down while it shrinks; 0x18bc, the step of the frame before; 0x18be, how far left
    // of the middle the picture stands, the last step below full size; 0x18c0, the turning picture's cell.
    Tick slide_end_ = 0;
    int slide_step_ = 0, prev_slide_step_ = 0, slide_shift_ = 0, slide_cell_ = 0;
    // DGROUP:0x946e: the pool-8 record whose picture phases 8 and 9 show (hazard_record).
    int hazard_rec_ = 0;
    // seg17:0x13ca and seg17:0x193c: DGROUP:0x18a0, when the race phase ends, DGROUP:0x18b0, when the
    // defenders' phase ends, and the defender picture's colour pulse DGROUP:0x18b4, 0 ... 49.
    Tick race_end_ = 0, defenders_end_ = 0;
    int pulse_ = 0;
    // seg17:0x20fa: DGROUP:0x18c2 and the flight words DGROUP:0x18c6-0x1908.
    struct Flight {
        Tick end_at = 0;            // DGROUP:0x18c2
        long pass = 0;              // DGROUP:0x18c6
        long width0 = 0, width_d = 0;   // DGROUP:0x18ca, DGROUP:0x18ce (%)
        long px10 = 0, end = 0;     // DGROUP:0x18d2, DGROUP:0x18d6
        long frame = 0, frames = 0; // DGROUP:0x18da, DGROUP:0x18de
        long scale0 = 0, scale_d = 0;   // DGROUP:0x18e2, DGROUP:0x18e6 (%)
        long mid = 0, dy = 0;       // DGROUP:0x18ea, DGROUP:0x18ee
        long cell0 = 0, cell_d = 0; // DGROUP:0x18f2, DGROUP:0x18f6 (hundredths)
        long motion = 0;            // DGROUP:0x18fa
        long out = 0;               // DGROUP:0x18fe
        int cx = 0, cy = 0;         // DGROUP:0x1902, DGROUP:0x1904
        int x = 0, y = 0;           // DGROUP:0x1906, DGROUP:0x1908
        int h = 0;                  // the last drawn height
    } fl_;
    int ship_ = 0;  // DGROUP:0x9464
    int slot_latch_ = kSlotShipBase;  // the slot seg17:0x20fa reads at its entry [BYTES seg17:0x2109-0x211a]
    // The phase routine's context: the phase DGROUP:0x93aa and its sub-step DGROUP:0x9462.
    int cur_phase_ = 0;
    shell::GameState* gs_ = nullptr;
    int sub() const { return gs_ ? gs_->briefing_skip() : 0; }
    void set_sub(int v) {
        if (gs_) gs_->set_briefing_skip(v);
    }
};

}  // namespace is::briefing
