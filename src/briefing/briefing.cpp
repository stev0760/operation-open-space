#include "briefing/briefing.h"

#include "base/arith16.h"
#include "base/ascii.h"
#include "base/text.h"
#include "briefing/lang_format.h"
#include "intro/texts.h"
#include "world/collide.h"
#include "world/effects.h"
#include "world/hazard_blocks.h"
#include "world/pilot.h"
#include "world/relations.h"
#include "world/world.h"

#include <algorithm>
#include <cstdio>

namespace is::briefing {

static_assert(kHazardEntries == world::kPool8Max, "the pool-8 entry table holds 80 entries");
static_assert(kWeaponNameWords == world::kWeaponTableBlocks, "the weapon table's 28 blocks");

namespace {

// %D's code 7 adds 10000 to a name's string id: the plural [BYTES seg3:0x155c-0x156c].
constexpr std::int16_t kPluralOffset = 10000;
// seg17:0x7614's strings: the format 3025, MOVING 2073 / STATIONARY 2072, THEIR GUNS 2077 and the
// difficulties VERY HARD 2079, HARD 2080, NOT TOO HARD 2081 [BYTES seg17:0x7645-0x7665
// seg17:0x767f seg17:0x76bd seg17:0x76cc].
constexpr int kHazardPageFormat = 3025;
constexpr int kMoving = 2073, kStationary = 2072, kTheirGuns = 2077;
constexpr int kVeryHard = 2079, kHard = 2080, kNotTooHard = 2081;
// The mass thresholds of the difficulty, signed `jle` [BYTES seg17:0x763d seg17:0x7656].
constexpr int kVeryHardMass = 1200, kHardMass = 700;
// The weapon byte 1 (RING OF DEATH, the turret's): its page says THEIR GUNS (`dec dl`) [BYTES
// seg17:0x7695-0x7697].
constexpr int kTurretWeapon = 1;
// The two hazard phases, DGROUP:0x93aa = 8 (the class DGROUP:0x4ed4) and 9 (DGROUP:0x4ed6).
constexpr int kFirstHazardPhase = 8;

// The ADR 0016 guards' log-once flags (world::guard_todo), one per site.
bool g_once_entry_search = false;  // seg17:0x4e9 / 0x529: an entry outside the 80-entry table
bool g_once_entry_slide = false;   // seg17:0x1bef: the same for the slide-in's record
bool g_once_entry_name = false;    // seg3:0x1817: the same for %D type 8's record
bool g_once_record = false;        // seg17:0x1c2e: a pool-8 record past the allocated block
bool g_once_no_record = false;     // seg17:0x4f2: phase 8 or 9 with no record of its class
bool g_once_page_class = false;    // seg17:0x7614: a class outside the table's rows
bool g_once_weapon = false;        // seg17:0x768e: the weapon word outside the weapon table

// Entry k of the pool-8 table, or a zeroed entry outside the 80 entries, logged once at the
// reading site `address` [DESIGN ADR 0016 decision 2] (the original reads the bytes past
// DGROUP:0x3d50 + 0x34·80, the class table).
HazardEntryWords entry_at(const HazardInputs& hz, int k, bool& once, const char* address) {
    if (k < 0 || k >= kHazardEntries) {
        world::guard_todo(once, "a pool-8 entry outside the 80-entry table DGROUP:0x3d50 reads 0", address);
        return {};
    }
    return hz.entries[static_cast<std::size_t>(k)];
}

// Record k's cell and gutter, or the zeroed scratch record past the allocated block [DESIGN
// ADR 0016 decision 2].
HazardCell record_at(const HazardInputs& hz, int k) {
    if (k < 0 || k >= static_cast<int>(hz.records.size())) {
        world::guard_todo(g_once_record, "a pool-8 record past the allocated block reads the scratch record",
                          "seg17:0x1c2e");
        return {};
    }
    return hz.records[static_cast<std::size_t>(k)];
}

// The byte before the measured word in the two typers' word measure is a never-written stack
// byte (bp - 0x44) [BYTES seg9:0x909b seg17:0x2c5a]. The port measures a space there [OPEN:
// shell.md "Open questions", the stack byte's value].
constexpr char kUnknownByte = ' ';

std::string cut_at_nul(const std::vector<std::uint8_t>& bytes, std::size_t max) {
    std::string s;
    for (std::size_t i = 0; i < bytes.size() && i < max; ++i) {
        if (bytes[i] == 0) break;
        s.push_back(static_cast<char>(bytes[i]));
    }
    return s;
}

// seg3:0x1a1d with upper = 1: strips one trailing space and raises a-z [BYTES seg3:0x1a1d].
std::string upper_name(std::string s) {
    if (!s.empty() && s.back() == ' ') s.pop_back();
    for (char& c : s)
        c = ascii_upper(c);
    return s;
}

}  // namespace

// ---- geometry

Box box_for(int W, int H) {
    // seg9:0x8943-0x8a25: bw and bh, then the corners with truncating halvings.
    const int bw = W < 640 ? W + 20 : std::min(W - 20, 620);
    const int bh = H < 440 ? H + 20 : std::min(H - 20, 460);
    Box b;
    b.L = W / 2 - bw / 2;
    b.R = b.L + bw;
    b.T = H / 2 - bh / 2;
    b.bottom = b.T + bh;
    b.Y = b.bottom - 180;  // with the unclamped T
    if (H > 400 && b.T < 15) b.T = 15;
    b.cL = b.L < 0 ? 0 : b.L;
    b.cR = W < b.R ? W : b.R;
    // seg9:0x8b85-0x8bb0: the page and the clip region.
    b.pl = b.L + 6;
    b.pr = b.R - 6;
    b.pt = b.T + 11;
    b.pb = b.Y + 9;
    return b;
}

std::vector<Bevel> box_bevels(const Box& b) {
    return {
        {2, b.L, b.T - 15, b.R, b.Y + 180},    // the frame
        {-1, b.cL, b.T - 15, b.cR, b.T + 10},  // the title bar
        {-1, b.cL, b.Y + 20, b.cR, b.Y + 40},  // the status bar
    };
}

int text_resource(const WaveFlags& f, int wave) {
    // seg9:0x5ee7-0x5f46: 102, 103, 104 by flag, 101 for the first wave, else generated.
    if (f.demons_gate) return 102;
    if (f.race) return 103;
    if (f.duel) return 104;
    if (wave == 0) return 101;
    return 0;
}

GeneratedPlan generated_plan(const GeneratedInputs& in) {
    GeneratedPlan p;
    // Step 1 [BYTES seg9:0x91b0].
    switch (in.kind) {
    case 0: p.lead = 1189; break;
    case 2: p.lead = in.icon0_capturable == 2 ? 1998 : 1190; break;
    case 3: p.lead = 1192; break;
    case 4: p.lead = 1191; break;
    case 5: p.lead = 1193; break;
    default: break;
    }
    p.lead_space = in.kind != -1;
    // Step 2: DGROUP:0x933c += DGROUP:0x933a, DGROUP:0x933a = 0, and the ranking.
    const int rocks = in.big_rocks + in.small_rocks;
    const int v[6] = {0, 0, in.blocks, in.viruses, in.guns_1, in.guns_2};
    int count = 0, slot[3] = {-1, -1, -1}, max[3] = {0, 0, 0};
    for (int j = 0; j < 3; ++j) {
        for (int c = 0; c < 6; ++c) {
            bool ok = true;
            if (j > 0) ok = c != slot[0];
            if (j > 1 && c == slot[1]) ok = false;
            if (ok && max[j] < v[c]) {
                count = j + 1;
                slot[j] = c;
                max[j] = v[c];
            }
        }
    }
    // Step 3: rocks.
    if (count < 3) {
        if (!(rocks < 16 && (count != 0 || rocks < 1))) slot[count++] = 1;
    } else if (!(slot[2] == 3 || rocks <= max[2] || rocks < 16)) {
        slot[2] = 1;
    }
    // Step 4: the %D arguments.
    Slot args[3] = {{0, 0}, {0, 0}, {0, 0}};
    for (int j = 0; j < count; ++j) {
        switch (slot[j]) {
        case 1: args[j] = {3, 0}; break;
        case 2: args[j] = {8, 2 * in.gates}; break;
        case 3: args[j] = {9, 0}; break;
        case 4: args[j] = {8, 2 * in.gates + in.blocks}; break;
        case 5: args[j] = {8, 2 * in.gates + in.blocks_2 + in.blocks_1 + in.guns_1}; break;
        default: break;
        }
    }
    if (args[0].type == 0 && args[1].type == 0 && args[2].type == 0) {
        p.body = 1189;
    } else {
        p.body = 3036;
        for (int j = 2; j >= 0; --j)
            if (args[j].type != 0) p.slots.push_back(args[j]);
    }
    // Step 6.
    p.roster = in.roster_count;
    return p;
}

GeneratedInputs generated_inputs(const world::World& w) {
    GeneratedInputs in;
    in.kind = w.kind;  // DGROUP:0x9320
    if (w.pools.records(world::kPoolIcons) > 0) in.icon0_capturable = w.pools.rec(world::kPoolIcons, 0).capturable;
    in.small_rocks = w.categories[0];
    in.big_rocks = w.categories[1];
    in.blocks = w.categories[2];
    in.viruses = w.categories[3];
    in.guns_1 = w.gun_counts[0];  // DGROUP:0x4ee0
    in.guns_2 = w.gun_counts[1];  // DGROUP:0x4ee2
    in.blocks_1 = w.block_counts[0];  // DGROUP:0x4ee4
    in.blocks_2 = w.block_counts[1];  // DGROUP:0x4ee6
    in.gates = w.gates;
    // Step 6 [BYTES seg9:0x9463-0x9491]: `jle` on DGROUP:0x9316, `jg` on the signed byte.
    const int p = w.player;
    for (int k = 0; k <= w.last_ship && k < world::kShipCount; ++k) {
        const world::ShipRecord& s = w.ships[static_cast<std::size_t>(k)];
        if (p < 0 || p > 7) break;
        if (world::ship_w(s, world::pw::kRevenge0 + 2 * p) != 0 && world::ship_sb(s, world::pw::kMemoryKind0 + p) <= 5) ++in.roster_count;
    }
    return in;
}

std::string count_text(Strings& s, int n, int id) {
    return std::to_string(n) + " " + s.lang(n == 1 ? id : id + 10000);
}

// ---- the hazards the briefing names (M5 stage 6, track BRIEFING)

HazardInputs hazard_inputs(const world::World& w) {
    HazardInputs hz;
    hz.classes = {w.hazard_class[0], w.hazard_class[1]};  // DGROUP:0x4ed4, DGROUP:0x4ed6
    hz.in_use = w.pools.in_use(world::kPoolGatePosts);    // DGROUP:0x9416
    for (int k = 0; k < kHazardEntries; ++k) {
        const world::HazardEntryView e = world::hazard_entry(w, k);
        hz.entries[static_cast<std::size_t>(k)] = {e.kind(), e.image_slot(), e.class_id()};
    }
    // The block holds DGROUP:0x92fc records; the port's storage may hold more (the start-up's ten).
    const int n = std::min<int>(w.pools.allocated(world::kPoolGatePosts), w.pools.records(world::kPoolGatePosts));
    for (int k = 0; k < n; ++k) {
        const world::ObjectRecord& o = w.pools.rec(world::kPoolGatePosts, k);
        hz.records.push_back({o.size, o.gap});
    }
    hz.table = w.classes;
    for (int k = 0; k < kWeaponNameWords; ++k)
        hz.weapon_names[static_cast<std::size_t>(k)] = world::weapon_word(k, world::ww::kName);  // W(k)+0x00
    return hz;
}

int hazard_record(const HazardInputs& hz, int cls) {
    // [BYTES seg17:0x4d0-0x4f2 seg17:0x510-0x52f]: `cmp [bx + 0x3d80], ax` against DGROUP:0x4ed4
    // (phase 9: DGROUP:0x4ed6), the loop's exit `jge` on DGROUP:0x9416; the counter [bp - 4] goes
    // to DGROUP:0x946e.
    int c = 0;
    for (; c < hz.in_use; ++c)
        if (entry_at(hz, c, g_once_entry_search, "seg17:0x4e9").cls == cls) break;
    if (c >= hz.in_use)  // seg17:0x4e0 / seg17:0x520: no record of the class [DESIGN ADR 0016 decision 2]
        world::guard_todo(g_once_no_record,
                          "briefing phase 8/9 with no record of its class reads entry and record DGROUP:0x9416",
                          "seg17:0x4f2");
    return c;
}

SlideKind hazard_slide_kind(const HazardInputs& hz, int c) {
    SlideKind k = slide_kind(8);
    const HazardEntryWords e = entry_at(hz, c, g_once_entry_slide, "seg17:0x1bef");
    k.slot = e.slot;  // word DGROUP:0x3d6e + 0x34c [BYTES seg17:0x1bef-0x1bf6]
    // sext8(byte DGROUP:0x4d98 + 0x14·class): the stored side at Size 1 (`cbw`) [BYTES
    // seg17:0x1c03-0x1c10]
    k.base = world::hazard_class_row(hz.table, e.cls).cell_side;
    const HazardCell r = record_at(hz, c);  // far DGROUP:0x1e18 + 0x70c [BYTES seg17:0x1c1e-0x1c58]
    k.cell = r.cell;
    k.gutter = r.gutter;
    return k;
}

std::string hazard_page_text(Strings& s, const world::HazardClass& row, int weapon_name) {
    // [BYTES seg17:0x7614-0x76e3]. A store of 2089 for class 11 at seg17:0x762e is overwritten on
    // every path below it [BYTES seg17:0x7627-0x766a].
    const int mass = row.mass;  // word +0x0a, signed
    const int difficulty = mass > kVeryHardMass ? kVeryHard : mass > kHardMass ? kHard : kNotTooHard;
    const std::int16_t name = world::add16(row.name_id, kPluralOffset);  // word +0x12 + 10000, a 16-bit add
    const int stationary = static_cast<std::int8_t>(row.stationary);    // sext8(byte +2)
    const int w = row.weapon;                                            // sext8(byte +3)
    // seg10:0xa332(far DGROUP:0x6078, 3025, 1, ...), cdecl, writing from position 0 [BYTES
    // seg17:0x7684-0x76d9]. The formatter's %? reads its three words whatever the output flag, so
    // the list stays aligned when the SHOOT group is off [BYTES seg10:0xa713-0xa751].
    const std::vector<FArg> args = {
        FArg(name),         // %S: the plural
        FArg(stationary),   // %?: STATIONARY for 1, MOVING for 0
        FArg(kMoving),
        FArg(kStationary),
        FArg(w <= 0 ? 1 : 0),  // %<: POSE NO THREAT
        FArg(w > 0 ? 1 : 0),   // %<: SHOOT ... AT NEARBY SHIPS
        FArg(w == kTurretWeapon ? 1 : 0),  // %?: THEIR GUNS for the turret, else the weapon's name
        FArg(weapon_name),
        FArg(kTheirGuns),
        FArg(name),         // %S
        FArg(difficulty),   // %S
    };
    return lang_format(s.lang(kHazardPageFormat), args, [&s](int id) { return s.lang(id); });
}

std::string hazard_name(Strings& s, const HazardInputs& hz, int rec) {
    const HazardEntryWords e = entry_at(hz, rec, g_once_entry_name, "seg3:0x1817");
    // The kind's name (world/hazard_blocks.h hazard_name_id), + 10000 for the plural.
    const std::int16_t id =
        world::hazard_name_id(static_cast<std::int16_t>(e.kind), static_cast<std::int16_t>(e.cls), hz.table);
    return id < 0 ? std::string{} : s.lang(world::add16(id, kPluralOffset));
}

std::string d_text(Strings& s, const Slot& slot, bool* todo, const HazardInputs* hz) {
    // Code 7 adds 10000 to the string id [BYTES seg10:0xa787 seg3:0x155c].
    switch (slot.type) {
    case 3: return upper_name(s.lang(10153));
    case 9: return upper_name(s.lang(10170));
    case 8:
        if (hz) return upper_name(hazard_name(s, *hz, slot.arg));
        if (todo) *todo = true;  // no pool-8 words were handed in
        return {};
    default:
        if (todo) *todo = true;
        return {};
    }
}

std::string generated_text(Strings& s, const GeneratedPlan& p, bool* todo, const HazardInputs* hz) {
    std::string t;
    if (p.lead) t += s.lang(p.lead);
    if (p.lead_space) t += " ";  // DGROUP:0xa5f
    if (p.body == 3036) {
        std::vector<std::string> names;
        for (const Slot& sl : p.slots) names.push_back(d_text(s, sl, todo, hz));
        std::string list;
        for (std::size_t i = 0; i < names.size(); ++i) {
            if (i > 0) list += i + 1 == names.size() ? s.lang(797) + " " : std::string(", ");
            list += names[i];
        }
        std::string f = s.lang(3036);
        const auto a = f.find("%<");
        const auto b = f.find("%>");
        if (a != std::string::npos && b != std::string::npos && b > a)
            f = f.substr(0, a) + list + f.substr(b + 2);
        t += f;
    } else if (p.body) {
        t += s.lang(p.body);
    }
    if (p.roster) {
        std::string f = s.lang(3037);
        const auto a = f.find("%#");
        if (a != std::string::npos) f = f.substr(0, a) + count_text(s, p.roster, 2538) + f.substr(a + 2);
        t += f;
    }
    return t;
}

std::vector<Label> box_labels(Strings& s, const Box& b, int wave, const std::string& directory,
                              int count) {
    // seg9:0x8a95-0x8b82; the formatter writes into a 120-byte buffer (bp - 0x7c).
    std::vector<Label> v;
    v.push_back({b.cL + 5, b.T - 13, 22, 10, kTaLeft, intro::replace_first_d(s.lang(2537), wave)});
    v.push_back({b.cR - 7, b.T - 6, 14, 0, kTaRight, s.lang(2268)});
    v.push_back({b.cL + 5, b.Y + 22, 15, 8, kTaLeft, directory.substr(0, 119)});
    if (count != 0) {
        std::string f = s.lang(2316);  // "%#"
        const auto a = f.find("%#");
        if (a != std::string::npos) f = f.substr(0, a) + count_text(s, count, 2515) + f.substr(a + 2);
        v.push_back({b.cR - 5, b.Y + 22, 15, 8, kTaRight, f});
    }
    return v;
}

// ---- drawing helpers

void draw_bevel(Canvas& c, int p, int l, int t, int r, int b) {
    const bool filled = p == -1;
    if (filled) p = 2;
    constexpr Colour kShade = 0x02808080, kLight = 0x02C0C0C0;
    constexpr Colour kBlackPen = 0x00000000, kWhitePen = 0x00FFFFFF;
    c.line(kShade, l, b, r, b);
    c.line(kShade, l + 1, b - 1, r - 1, b - 1);
    c.line(kShade, r - 1, b - 1, r - 1, t);
    c.line(kShade, l + p + 2, b - p - 3, l + p + 2, t + p + 2);
    c.line(kShade, l + p + 2, t + p + 2, r - p - 2, t + p + 2);
    if (p == 4) c.line(kShade, r, b, r, t);
    if (p != 4) c.line(kBlackPen, r, b, r, t);  // GetStockObject(BLACK_PEN)
    // GetStockObject(WHITE_PEN)
    c.line(kWhitePen, l + p + 2, b - p - 2, r - p - 2, b - p - 2);
    c.line(kWhitePen, r - p - 2, b - p - 2, r - p - 2, t + p + 1);
    c.line(kWhitePen, l, b, l, t);
    c.line(kWhitePen, l, t, r, t);
    c.line(kWhitePen, l + 1, b - 1, l + 1, t + 1);
    c.line(kWhitePen, l + 1, t + 1, r - 1, t + 1);
    // `p` nested Rectangles, NULL_BRUSH or LTGRAY_BRUSH for width -1.
    for (int i = 0; i < p; ++i) c.rectangle(kLight, filled, l + i + 2, t + i + 2, r - i - 1, b - i - 1);
    c.set_pixel(r, t, kShade);
    c.set_pixel(r - 1, t + 1, kLight);
    c.set_pixel(l, b, kLight);
    c.set_pixel(l + 1, b - 1, kLight);
}

void draw_label(Canvas& c, const Label& l) {
    const bool thirteen = l.height == 13;
    const Font f{thirteen ? 14 : l.height, l.width, 600};
    if (f.height > 13 && !thirteen) c.text(f, 0x02FFFFFF, l.align, l.x + 2, l.y + 2, l.text);
    c.text(f, 0x025A5A5A, l.align, l.x, l.y, l.text);
}

// ---- the typewriter seg9:0x8d18
//
// Rate [DESIGN]: both typers run one step on the first frame at or after their gate and re-arm
// it to now + 50 ms (docs/re/shell.md "Screen states", State 3, Page typer, **Rate**). The port
// keeps that gate as the only pace, so a step takes max(50 ms, one frame) on every machine: at
// the port's state-3 cadence of 72 Hz (frame_scheduler.h) a step is the fourth frame after the
// last, 55.6 ms, against the 64 ms of the Wine oracle's 16-ms frames (newgame-0002).

int Typewriter::step(Tick now, int reset, int instant) {
    // DGROUP:0x9460 (the help window) is 0 in state 3: the briefing frame does not run while it
    // is open.
    if (reset) {  // seg9:0x8d26
        x_ = left_ + 25;
        y_ = top_ + 55;
        if (!instant) crt_flash(c_, h_, x_ + 10, y_ + 10);  // [BYTES seg9:0x8d60]
        gate_ = now + 500;
        done_ = 0;
        index_ = 0;
        return 0;
    }
    int count = 2;
    if (!instant) {
        if (now < gate_) return done_;
        gate_ = now + 50;
    } else {
        count = 2000;
        c_.black(left_ + 6, top_ + 55, right_ - left_ - 12, bottom_ - top_ - 61);
    }
    if (done_ != 0) {
        // The blink [BYTES seg9:0x90e7].
        gate_ = now + 400;
        if (blink_ == 0)
            c_.black(x_ + 4, y_ + 2, 12, 15);
        else
            c_.fill(x_ + 4, y_ + 2, 12, 15, kColour);
        blink_ = blink_ == 0;
        return done_;
    }
    for (int n = 0; n < count; ++n) {
        bool wrap = false;
        if (at(index_) == ' ') {
            // seg9:0x8fc4: the next word with its delimiter.
            std::string word;
            int j = index_;
            char ch;
            do {
                ++j;
                ch = at(j);
                word.push_back(ch);
                if (ch == '\0' || ch == ' ') break;
            } while (ch != '\r');
            const int p3 = static_cast<int>(word.size());
            const std::string measured = kUnknownByte + word.substr(0, word.size() - 1);
            const int w = c_.text_width(kFont, measured);
            const int m = p3 < 6 ? 22 : 9;
            if (edge_ - m < w + x_) wrap = true;
        }
        if (at(index_) == '\r' || wrap) {
            x_ = left_ + 25;
            y_ += 25;
            if (at(index_) == '\r') ++index_;
        } else {
            if (index_ != 0) c_.black(cx_ + 4, cy_ + 2, 12, 15);
            const std::string ch(1, at(index_));
            c_.text(kFont, kColour, kTaLeft, x_, y_, ch);
            x_ += c_.text_width(kFont, ch);
            if (!instant) c_.fill(x_ + 4, y_ + 2, 12, 15, kColour);
            cx_ = x_;
            cy_ = y_;
        }
        ++index_;
        if (!instant) h_.sound_at(0x2b, cx_, cy_, 4);  // seg10:0x754a(0x2b, DGROUP:0x1834, DGROUP:0x1836, 4) (M7)
        if (at(index_) == '\r' && at(index_ - 1) == '\n') {
            gate_ = now + 2000;
            break;
        }
        if (at(index_) == '\0') {
            done_ = 1;
            break;
        }
    }
    return done_;
}

// ---- the page typer seg17:0x2c5a

int PageTyper::step(Tick now, int reset, int instant, int phase) {
    int count = 10;
    if (!reset) {
        if (now < gate_) return 0;  // seg17:0x2ced
        gate_ = now + 50;
    } else {
        if (!instant) crt_flash(c_, h_, ox_ + 15, oy_ + 10);  // [BYTES seg17:0x2c87]
        done_ = 0;
        index_ = 0;
        x_ = ox_;
        y_ = oy_;
        gate_ = now + 500;
        until_ = 0;
        if (!instant) return 0;
        count = 1000;
    }
    if (done_ == 0) {
        for (int n = 0; n < count; ++n) {
            bool wrap = false;
            if (wrap_ && at(index_) == ' ') {
                std::string word;
                bool tab_or_cr = false;
                int j = index_;
                char ch;
                do {
                    ++j;
                    ch = at(j);
                    word.push_back(ch);
                    if (ch == '\t' || ch == '\r') tab_or_cr = true;
                } while (ch != '\0' && ch != ' ' && ch != '\r');
                if (!tab_or_cr) {
                    const int p3 = static_cast<int>(word.size());
                    const std::string measured = kUnknownByte + word.substr(0, word.size() - 1);
                    const int w = c_.text_width(kFont, measured);
                    const int m = p3 < 6 ? 22 : 9;
                    if (edge_ - m < w + x_) wrap = true;
                }
            }
            if (at(index_) == '\r' || wrap) {
                x_ = ox_;
                y_ += 18;
                if (at(index_) == '\r') ++index_;
            } else if (at(index_) == '\t') {
                // TAB and three digits: x = DGROUP:0x5000 + the number.
                x_ = ((at(index_ + 1) * 10 + at(index_ + 2)) * 10 + at(index_ + 3)) + ox_ - 0x14d0;
                index_ += 3;
            } else {
                if (index_ != 0 && !instant) c_.black(cx_ + 4, cy_ + 2, 12, 18);
                const std::string ch(1, at(index_));
                c_.text(kFont, kColour, kTaLeft, x_, y_, ch);
                x_ += c_.text_width(kFont, ch);
                if (!instant) {
                    c_.fill(x_ + 4, y_ + 2, 12, 12, kColour);
                    cx_ = x_;
                    cy_ = y_;
                }
            }
            ++index_;
            if (!instant) {
                h_.sound(0x2b);  // seg10:0x744c(0x2b)
                if (at(index_) == '\r' && at(index_ - 1) == '\n' && phase != 15 && phase != 17) {
                    gate_ = now + 900;
                    break;
                }
            }
            if (at(index_) == '\0') {
                done_ = 1;
                break;
            }
        }
        if (done_ == 0) return 0;
    } else {
        gate_ = now + 400;
        if (until_ == 0) {
            until_ = hold_ + now;
            if (!instant) c_.black(x_ + 4, y_ + 2, 12, 12);
        }
    }
    return (until_ == 0 || now <= until_) ? 1 : 2;
}

int page_resource(int kind, int meal, int ship_page) {
    switch (kind) {
    case 2: case 8: case 9: case 11: case 12: case 16: case 402: return 0;  // [BYTES seg17:0x313a]
    default: break;
    }
    if (kind == 3) {
        switch (meal) {
        case 0: return 301;
        case 1: return 181;
        case 2: return 182;
        case 3: return 180;
        case 4: return 183;
        default: return 3;  // the id stays the kind
        }
    }
    if (kind < 110) {
        switch (kind) {
        case 15: return 320 + ship_page;
        case 17: return 137;
        case 4: return 302;
        case 5: return 303;
        case 7: return 305;
        case 6: return 304;
        default: return kind + 299;
        }
    }
    return kind;
}

bool page_wraps(int p) {
    return p == 2 || p == 3 || (p >= 8 && p <= 13) || (p >= 15 && p <= 17);
}

int slide_in_frames(int kind) {
    switch (kind) {
    case 3: return 0x96;
    case 7: return 0xbe;
    case 8: return 0x70;
    case 9: return 0x66;
    default: return 0;
    }
}

SlideKind slide_kind(int kind) {
    // The cells and gutters are the pool records' words +0x22 and +0x24, which the wave set-up
    // fills (M3). Kind 7's 40 and 6 are the logo strip's (start-0001); the others are the
    // port's stand-ins for the placeholder [OPEN: seg17:0x1c2e seg17:0x1c54].
    switch (kind) {
    case 3: return {kSlotRocks, 0x96, 0x12, 0x2c, 40, 6};
    case 7: return {kSlotStrip, 0xbe, 0x0a, 0x28, 40, 6};
    // Kind 8: 0x70 frames and 0x10 cells (a/2 runs through the 16 headings); the slot, the base
    // and the cell and gutter are the record DGROUP:0x946e's (hazard_slide_kind) [BYTES
    // seg17:0x1be9-0x1c10]. An empty slot is the cache's DC 0, which draws nothing.
    case 8: {
        SlideKind k{-1, 0x70, 0x10, 0, 0, 0};
        k.stand_in = false;
        return k;
    }
    // Kind 9, the viruses' page: slot 0x16 (DGROUP:0x3a14, IGRAPHIC #340's nine cells at 5 + 42k,
    // seg10:0x58ce) and pool-9 record 0's cell 38 and gutter 4 at Size 1 (virus_cell,
    // virus_gutter), so each frame stretches a 38 x 38 window at 4 + 42·(a/2) with the cell's black
    // column and row at its top-left [BYTES seg17:0x1bd3-0x1be7 seg17:0x1c1e-0x1c58
    // seg17:0x1ca3-0x1cde] (M5 stage 5, track PICTURES).
    case 9: return {kSlotViruses, 0x66, 0x09, 0x26, 38, 4};
    default: return {};
    }
}

int defender_cell(int size_level) { return (14 << size_level) >> 1; }   // [BYTES seg10:0xd31-0xd3e]
int defender_gutter(int size_level) { return (2 << size_level) >> 1; }  // [BYTES seg10:0xd41-0xd4e]
int virus_cell(int size_level) { return (38 << size_level) >> 1; }      // [BYTES seg10:0x11ec-0x11ff]
int virus_gutter(int size_level) { return (4 << size_level) >> 1; }     // [BYTES seg10:0x1211-0x121c]

Colour defenders_page_brush(int t) {
    // t < 25 ? t : 49 - t, `cdq; idiv 5`, the word DGROUP:0x5780 + 2n [BYTES seg17:0x1a48-0x1a69]
    const int m = t < 0x19 ? t : 0x31 - t;
    const int n = m / 5;
    if (n < 0 || n > 4) return world::kEffectBrushColours[10];
    return world::kEffectBrushColours[static_cast<std::size_t>(10 + n)];
}

void crt_flash(Canvas& c, Host& h, int x, int y) {
    h.sound_at(0x14, x, y, 4);  // seg10:0x754a(0x14, x, y, 4) [BYTES seg15:0x84d5] (M7)
    constexpr Colour kWhitePen = 0x00FFFFFF;
    // MoveTo/LineTo with the stock WHITE_PEN; LineTo stops before the end point.
    for (int i = 2; i < 200; ++i) {
        const int r = i / 10;
        c.line(kWhitePen, x, y - r, x, y + r);
        c.line(kWhitePen, x - r, y, x + r, y);
    }
    for (int i = 200; i > 0; --i) {
        const int r = i / 10;
        c.set_pixel(x, y - r, 0);
        c.set_pixel(x, y + r, 0);
        c.set_pixel(x - r, y, 0);
        c.set_pixel(x + r, y, 0);
        c.black(x - 1, y - 1, 2, 2);
    }
}

std::vector<GreetingLine> greeting_lines(Strings& s, int W, int H, int hour,
                                         const std::string& player, const std::string& drive) {
    const int part = day_part(hour);
    std::string first = part == 3 ? s.lang(590) : s.lang(311) + " ";
    first += s.lang(639 + part) + ", " + player + "!";
    return {
        {W / 2, H / 2 - 90, 0x0000FF80, first},
        {W / 2, H / 2 - 55, 0x0000FF80, s.lang(645)},
        {W / 2, H / 2, 0x0000FF00, s.lang(936) + drive},
    };
}

std::string hundredths_text(long v, int digits) {
    // [BYTES seg6:0xf54-0x100f seg6:0x1010-0x10a9]: the sign, seg6:0x10ce(v / 100) with its exact
    // digit count, ".", and seg6:0x10ce(v % 100) without padding, cut to `digits` characters.
    std::string t;
    if (v < 0) {
        t = "-";
        v = -v;
    }
    t += std::to_string(v / 100) + ".";
    std::string frac = std::to_string(v % 100);
    if (digits >= 0 && static_cast<int>(frac.size()) > digits) frac.resize(static_cast<std::size_t>(digits));
    return t + frac;
}

namespace {
// seg10:0xa332 over word arguments: the %< groups with their ", " and " AND" joins, %> , %S with
// its caret cut, %? and %N, as shell.md Formatter and Other directives give them (C073-C076)
// (M4 s4 fixer: the port's one formatter, lang_format.h).
std::string format_ids(Strings& s, const std::string& f, const std::vector<int>& args) {
    const std::vector<FArg> a(args.begin(), args.end());
    return lang_format(f, a, [&s](int id) { return s.lang(id); });
}
}  // namespace

int rank_string(int rating) {
    const auto r = static_cast<std::int16_t>(rating);
    if (r > 32600) return 709;
    if (r > 25000) return 710;
    // The words DGROUP:0x96a, 0x968, ... 0x956, each x 100 in a 16-bit imul [BYTES
    // seg17:0x40bf-0x41c1 DGROUP:0x956-0x96b].
    static constexpr int kBands[11] = {143, 114, 97, 80, 70, 63, 55, 48, 40, 34, 28};
    for (int k = 0; k < 11; ++k)
        if (r > kBands[k] * 100) return 711 + k;
    return 722;
}

std::string ship_sentence(Strings& s, bool player, int rank) {
    return format_ids(s, s.lang(3023), {player ? 1 : 0, player ? 0 : 1, rank});
}

std::vector<std::string> relation_lines(Strings& s, int to_allies, int to_enemies) {
    return {format_ids(s, s.lang(2528), {246 + to_allies, to_allies > 2 ? 1 : 0, 541, 542}),
            format_ids(s, s.lang(2524), {250 + to_enemies, to_enemies > 2 ? 1 : 0, 541, 542})};
}

std::string ship_page_text(Strings& s, int wave, const std::string& directory,
                           const ShipStats& st, int rank) {
    // 3035 through seg10:0xa332 with, in order [BYTES seg17:0x341c-0x347c]: max(wave, 1), the
    // directory, the score dword, the two counts with 2515, and seg6:0xf54(credit, 100, 2) and
    // seg6:0x1010(resources, 100, 2) as strings (shell.md Phase 11, Text) (M4 s4 fixer).
    std::string out = lang_format(s.lang(3035),
                                  {FArg(std::max(wave, 1)), FArg(directory), FArg(st.score),
                                   FArg(st.captured), FArg(2515), FArg(st.destroyed), FArg(2515),
                                   FArg(hundredths_text(st.credit, 2)),
                                   FArg(hundredths_text(st.resources, 2))},
                                  [&s](int id) { return s.lang(id); });
    // seg17:0x42ea(1) twice: " " and "  " appended, the last two bytes overwritten by CR LF
    // [BYTES seg17:0x42ea DGROUP:0xbb5 DGROUP:0xbb7], then seg17:0x4068's sentence (lstrcat).
    out += " \r\n \r\n";
    out += ship_sentence(s, true, rank);
    return out;
}

bool ship_page_stats(world::World& w, int i, ShipStats& st, const std::function<std::string(int)>& lang,
                     const std::function<int(int)>& design_flags44) {
    if (i < 0 || i >= world::kShipCount || w.pools.records(w.roles.ships) <= i) return false;
    world::ShipRecord& s = w.ship(i);
    const world::ObjectRecord& o = w.ship_object(i);
    st.index = i;
    st.is_player = i == w.player;
    st.score = static_cast<long>(w.score);       // dword DGROUP:0x1e58
    st.captured = s.captured;                    // +0xd2
    st.destroyed = s.destroyed;                  // +0xd0
    st.credit = s.credit.get_signed();  // +0xdc
    st.resources = s.resources;                  // +0xce
    // seg17:0x4068: ship word +0x26 = 100 around seg13:0x33d6(ship) and restored [BYTES
    // seg17:0x407b-0x4096]; the records do not change during the briefing, so the port rates the
    // ship here [DESIGN, as player_stats].
    const std::int16_t saved = s.engine_health;
    s.engine_health = 100;
    st.rating = world::rate_ship(w, i);
    s.engine_health = saved;
    st.to_allies = s.allies;                   // DGROUP:0x70ed
    st.to_enemies = s.enemies;  // DGROUP:0x70ee
    st.sheet = s.sprite_slot;                  // ship word +0x50
    // size: roster byte +0x7a, or object +0x22 for +0xd6 = -1; cell and gap: object +0x22 / +0x24
    // [BYTES seg17:0x22b9-0x22e3 seg17:0x24ca-0x24e2].
    const world::RosterRecord* r = world::roster_of(w, i);
    st.size = r != nullptr ? static_cast<std::int8_t>(r->size) : o.size;
    st.cell = o.size;
    st.gap = o.gap;
    st.team = world::ship_team(w, i);
    st.player_team = world::ship_team(w, w.player);
    st.roster = s.roster_index >= 0;
    // The met byte is read only for +0xd6 >= 0 (below); a roster record the port lacks reads 0
    // [DESIGN ADR 0016 decision 2].
    st.met = r != nullptr ? static_cast<std::int8_t>(r->met) : 0;
    if (r == nullptr && st.roster) {
        static bool once = false;
        world::guard_todo(once, "the briefing's roster record +0xd6 outside the roster: met reads 0", "seg17:0x349e");
    }
    st.team_view = world::team_word(st.team, st.player_team);
    st.view = world::relation(w, w.player, i);
    // seg3:0x1542(0, 14, i, buf, 3): v = a vowel first, g = 0 when design +0x44 has bit 0x20,
    // else 2; the article 2740 + v + g (2740 ... 2743 are all "THIS ") [BYTES seg3:0x15b7-0x15c6
    // seg3:0x1970-0x199f seg3:0x1a04-0x1a17]. The same rule as src/hud/activity.cpp object_name,
    // which the briefing cannot call (isbriefing does not link ishud) [DESIGN].
    const int n = s.design_index;
    const std::string name = n >= 0 && n < world::kShipCount ? w.design_names[static_cast<std::size_t>(n)] : std::string();
    const char c0 = name.empty() ? '\0' : name[0];
    const int v = (c0 == 'A' || c0 == 'E' || c0 == 'I' || c0 == 'O' || c0 == 'U' || c0 == 'a' || c0 == 'e' || c0 == 'i' ||
                   c0 == 'o' || c0 == 'u')
                      ? 1
                      : 0;
    const int g = ((design_flags44 ? design_flags44(n) : 0) & 0x20) != 0 ? 0 : 2;
    std::string article = lang ? lang(0xab4 + v + g) : std::string();
    if (article.size() > 0x27) article.resize(0x27);  // LoadString into the 40-byte [bp-0x34]
    st.this_name = article + name;
    return true;
}

namespace {
// The relation word of seg17:0x3560-0x3655: < -80 790 "DOESN'T LIKE", < 80 791 "IS NEUTRAL TO",
// else 792 "LIKES" (signed `jge`).
int relation_word(int v) {
    const auto x = static_cast<std::int16_t>(v);
    return x < -80 ? 0x316 : x < 80 ? 0x317 : 0x318;
}
}  // namespace

std::string other_ship_text(Strings& s, const ShipStats& st, int rank) {
    const auto lang = [&s](int id) { return s.lang(id); };
    std::string out;
    const bool known = st.team != 7 && st.roster && static_cast<std::int8_t>(st.met) > 1;  // [BYTES seg17:0x349e-0x34c6]
    const FArg d = FArg(st.this_name);
    if (!known) {
        out = lang_format(s.lang(0x399), {d, FArg(0), FArg(0)}, lang);  // 921 with (14, s, 3) [BYTES seg17:0x3522-0x3534]
    } else {
        const int c = static_cast<std::int8_t>(st.met);  // [BYTES seg17:0x34c8-0x3518]
        out = lang_format(s.lang(0xbda),
                          {d, FArg(0), FArg(0), FArg(c < 4 ? 1 : 0), FArg(c == 2 ? 1 : 0), FArg(0x39a), FArg(0x39b),
                           FArg(c >= 4 ? 1 : 0), FArg(static_cast<std::int16_t>(c - 1))},
                          lang);
        // seg9:0x95ba(2046): LoadString into a 199-byte buffer, appended; then ". " [BYTES
        // seg17:0x353c-0x3578 seg9:0x95c8-0x95e8 DGROUP:0x9ee].
        out += s.lang(0x7fe) + ". ";
    }
    // [BYTES seg17:0x357d-0x3655]
    const int tf = st.team == st.player_team ? 0x319 : relation_word(st.team_view);
    const int yf = relation_word(st.view);
    const int same = yf == tf || (yf == 0x318 && tf == 0x319) ? 1 : 0;
    out += lang_format(s.lang(0x31a), {FArg(tf), FArg(same), FArg(0x800), FArg(0x31b), FArg(yf)}, lang);
    // seg17:0x4068(ship, buf), appended (the help window closed) [BYTES seg17:0x371d-0x3739].
    out += ship_sentence(s, false, rank);
    return out;
}

LabelLines other_ship_labels(Strings& s, const ShipStats& st) {
    const auto lang = [&s](int id) { return s.lang(id); };
    LabelLines l;
    const auto v = static_cast<std::int16_t>(st.view);
    const int id = v < -80 ? 0x245 : v < 80 ? 0x246 : 0x247;  // 581 / 582 / 583
    l.colour = v < -80 ? 0x020080FF : v < 80 ? 0x02D2D2D2 : 0x02FFAA00;
    l.line1 = lang_format(s.lang(0x9d9), {FArg(id)}, lang);  // 2521 "%S SHIP"
    l.line2 = lang_format(s.lang(0x9da), {FArg(0), FArg(1), FArg(st.team == st.player_team ? 1 : 0), FArg(0x20f), FArg(0x210)},
                          lang);  // 2522 with 527 "another" / 528 "your"
    return l;
}

std::string other_ship_line(Strings& s, const ShipStats& st) {
    std::string out;  // DGROUP:0xbb1 ""
    out += st.team == st.player_team ? s.lang(0x147) : st.this_name;  // seg9:0x9580(327) / seg3:0x1542(0, 14, s, buf, 3)
    out += s.lang(0x136);                                              // seg9:0x9580(310) " IS "
    return out;
}

// ---- the briefing

int Briefing::enter(shell::GameState& s, const Setup& setup) {
    const int id = text_resource(setup.flags, wave_);
    std::string text;
    if (id != 0) {
        text = cut_at_nul(h_.page(id), 0xffff);
    } else {
        // seg9:0x91b0 reads the wave set-up's counts (Setup::generated, from the World) (M4 s4
        // fixer B) and names a hazard slot's pool-8 record through %D type 8 (Setup::hazards).
        text = generated_text(h_, generated_plan(setup.generated), nullptr, &setup.hazards);
        if (text.size() > 1999) text.resize(1999);  // the 2000-byte block DGROUP:0x93a8
    }
    enter_text(s, setup, std::move(text));
    return id;
}

void Briefing::enter_text(shell::GameState& s, const Setup& setup, std::string text) {
    setup_ = setup;
    text_ = std::move(text);
    icons_left_ = 0;
    for (int k = 0; k < setup_.icons; ++k)
        if (k >= static_cast<int>(setup_.gone.size()) || !setup_.gone[k]) ++icons_left_;
    ++wave_;  // seg9:0x5fbf
    draw_box(s, 1);
}

void Briefing::draw_box(shell::GameState& s, int arg) {
    box_ = box_for(setup_.W, setup_.H);
    if (setup_.quick_intro == 0 && setup_.command_line == 0) {  // seg9:0x8a29 seg9:0x8a32
        for (const Bevel& b : box_bevels(box_)) draw_bevel(c_, b.width, b.l, b.t, b.r, b.b);
        for (const Label& l : box_labels(h_, box_, wave_, setup_.directory, setup_.icons))
            draw_label(c_, l);
    }
    typer_.set_text(text_);
    typer_.set_panel(box_.L, box_.Y, box_.R, box_.bottom, box_.pr);
    s.set_briefing_phase(0);  // seg9:0x8bcb
    run(s, arg == 0, 1);      // seg9:0x8bdc
}

void Briefing::repaint(shell::GameState& s) {
    if (s.briefing_phase() != shell::kBriefingLastPhase) draw_box(s, 0);
}

void Briefing::black_page() { c_.black(box_.pl, box_.pt, box_.pr - box_.pl, box_.pb - box_.pt); }

void Briefing::run(shell::GameState& s, int a, int b) {
    now_ = s.now();
    // Step 1 [BYTES seg17:0x14 seg17:0x1b seg17:0x29].
    if ((setup_.quick_intro != 0 || setup_.command_line != 0) &&
        s.briefing_phase() != shell::kBriefingLastPhase) {
        s.set_briefing_phase(shell::kBriefingLastPhase);
        return;
    }
    // Step 2 (DGROUP:0x946c, the ship index of phase 11, is not kept).
    bool space = false;
    if (s.briefing_skip() == -3) {  // only the help window sets -3 and -2
        black_page();
        h_.sound(0x6e);
        h_.todo("briefing ship page redraw seg17:0x20fa(1, 0, 1)", "seg17:0x20fa");
    }
    if (s.briefing_skip() == -2) advance(s);
    if (s.briefing_skip() == -1) {
        if (s.briefing_phase() == 11) {  // seg17:0x93-0x10b
            black_page();
            h_.sound(0x6e);
            // seg17:0x20fa(1, 1, 0): the next ship; past the last ship DGROUP:0x9316 it arms
            // DGROUP:0x18c2 = now + 100 and returns 1 [BYTES seg17:0x2283-0x22a4].
            const int r = ship(1, 1);
            if (s.briefing_skip() == -1) s.set_briefing_skip(0);
            if (r != 0) {
                s.set_briefing_phase(shell::kBriefingLastPhase);
                advance(s);
            }
        } else {
            space = true;
            b = 1;
            next_advance_ = now_ - 10;
        }
    }
    // Step 3.
    if (b != 0) {
        int r;
        if (space) {
            r = typer_.step(now_, 0, 0);
        } else {
            typer_.step(now_, 1, a);
            r = a;
            if (s.briefing_phase() != 0) next_advance_ = now_ - 10;
        }
        if (r == 0) {
            if (a != 0 || space) {
                typer_.step(now_, 1, 1);
                typer_.step(now_, 0, 1);
                next_advance_ = now_ - 10;
            } else {
                s.set_briefing_phase(0);
            }
        }
    }
    // Step 4.
    const int done = typer_.step(now_, 0, 0);
    // Step 5.
    const int phase = s.briefing_phase();
    if (phase != 0) c_.clip(true, box_.pl, box_.pt, box_.pr, box_.pb);
    // Step 6.
    int adv = 0;
    if (phase == 0) {
        if (done != 0 && next_advance_ == 0) next_advance_ = now_ + 500;
    } else if (phase == shell::kBriefingLastPhase) {
        // seg17:0x332-0x343: DGROUP:0x5ac = now once, and seg17:0x6036.
        if (s.deadlines().briefing_end == 0) {
            s.deadlines().briefing_end = now_;
            // seg17:0x6036 only deletes the briefing's GDI objects and windows and sets
            // DGROUP:0x946c = -1 (shell.md "Clean-up"); the port's clip region and fonts are
            // released with the frame and the canvas, so nothing is left to do [BYTES
            // seg17:0x6036].
        }
        c_.clip(false, 0, 0, 0, 0);
        return;
    } else if (phase < shell::kBriefingLastPhase) {
        adv = routine(s, phase, 0);
    }
    // Step 7.
    if (next_advance_ != 0 && next_advance_ < now_) {
        next_advance_ = 0;
        adv = 1;
    }
    if (adv != 0) {
        s.set_briefing_phase(s.briefing_phase() + 1);
        advance(s);
    }
    // The original's frame DC is released after each pass; the port's surface DC lives on, so
    // the clip region goes with the frame [DESIGN].
    c_.clip(false, 0, 0, 0, 0);
}

void Briefing::advance(shell::GameState& s) {
    // seg17:0x3b2 [BYTES seg17:0x3bf seg17:0x3c7 seg17:0x3cd seg17:0x3d4 seg17:0x3db].
    h_.sound(0x6e);
    s.set_briefing_skip(0);
    if (s.briefing_phase() > 17 && setup_.play_mode == 0) s.set_briefing_phase(1);
    black_page();
    const int p = s.briefing_phase();
    if (p >= 1 && p <= 17) routine(s, p, 1);
}

int Briefing::held(int init, const char* what, const char* address) {
    // A phase whose drawing is open: the port logs it at its init and advances at the next
    // frame [DESIGN].
    if (init) {
        h_.todo(what, address);
        return 0;
    }
    return 1;
}

void Briefing::slide_draw(const SlideKind& k, int x, int y, int sz, int sx, int sy, int sw) {
    if (c_.has_slot(k.slot)) {
        c_.slot_blit(k.slot, x, y, sz, sz, sx, sy, sw, sw);
    } else if (!k.stand_in && c_.ship_sheets_linked()) {
        // An empty slot of the program's image table: the StretchBlt from DC 0 draws nothing
        // [BYTES seg17:0x1cc5-0x1cde seg10:0x18d4-0x1908].
    } else {
        // The slot's picture comes with the wave set-up (M3): the destination's outline
        // [OPEN: seg17:0x1cde].
        c_.black(x, y, sz, sz);
        if (sz > 1) c_.rectangle(kPlaceholder, false, x, y, x + sz, y + sz);
    }
}

int Briefing::slide_in(int init, int kind) {
    // seg17:0x1b3e(init, kind) [BYTES seg17:0x1b3e-0x20f8]. x uses W = DGROUP:0x608c (the
    // play-area width), y the page DGROUP:0x6086 / DGROUP:0x608a.
    SlideKind k = slide_kind(kind);
    if (kind == 9) {  // pool-9 record 0's words at the wave's Size [BYTES seg17:0x1c2e seg17:0x1c54]
        k.cell = virus_cell(setup_.size_level);
        k.gutter = virus_gutter(setup_.size_level);
    }
    // Kind 8 reads the record DGROUP:0x946e's words on every call [BYTES seg17:0x1be9-0x1c58].
    if (kind == 8) k = hazard_slide_kind(setup_.hazards, hazard_rec_);
    const int W = setup_.W;
    const int T = box_.pt, Yb = box_.pb;
    if (init) {
        h_.sound(0x6e);  // seg10:0x744c(0x6e), (0x13) [BYTES seg17:0x1b84 seg17:0x1b8c]
        h_.sound(0x13);
        slide_end_ = 0;
        slide_step_ = 1;
        slide_cell_ = 1;
        slide_shift_ = 0;
    }
    if (slide_end_ != 0) return slide_end_ < now_ ? 1 : 0;  // [BYTES seg17:0x1ba4-0x1bb5]
    const int two = 2 * k.base;
    auto size_of = [&](int n) { return std::min(two, static_cast<int>(static_cast<std::int16_t>(k.base * n)) / 55); };
    if (sub() == 0) {
        // Growth [BYTES seg17:0x1c1e-0x1d4e].
        const int sz = size_of(slide_step_);
        if (sz < two) slide_shift_ = slide_step_;
        const int x = W / 2 - sz / 2 - slide_shift_ - 30;
        const int y = (T - Yb) / 2 - sz / 2 + Yb;
        slide_draw(k, x, y, sz, k.gutter + (k.gutter + k.cell) * (slide_cell_ / 2), k.gutter, k.cell);
        c_.black(x + sz, y, 2, sz);
        ++slide_step_;
        if (2 * k.cells <= ++slide_cell_) slide_cell_ = 0;
        if (k.frames < slide_step_) {
            set_sub(1);
            pages_ox_ = sz + x + 0x5a;
            pages_oy_ = y - 10;
            load_page(cur_phase_, cur_phase_, 5000);
        }
    } else if (sub() == 1) {
        // Page [BYTES seg17:0x1e2c-0x1f74]: kinds 8 and 9 keep turning.
        if (kind != 3 && kind != 7) {
            const int sz = size_of(slide_step_);
            if (sz < two) slide_shift_ = slide_step_;
            const int x = W / 2 - sz / 2 - slide_shift_ - 30;
            const int y = (T - Yb) / 2 - sz / 2 + Yb;
            slide_draw(k, x, y, sz, k.gutter + (k.gutter + k.cell) * (slide_cell_ / 2), k.gutter,
                       k.cell);
            c_.black(x + sz, y, 2, sz);
            if (2 * k.cells <= ++slide_cell_) slide_cell_ = 0;
        }
        const int r = pages_.step(now_, 0, 0, cur_phase_);
        if (r == 2) {
            h_.sound(0x15);  // seg10:0x744c(0x15)
            slide_step_ = prev_slide_step_ = 110;
            set_sub(2);
        }
        // r == 1 calls seg10:0x565a, the meal slot, which draws nothing [BYTES seg17:0x1f46].
    } else if (sub() == 2) {
        // Shrink [BYTES seg17:0x1f77-0x20da].
        const int sz = std::min(two, static_cast<int>(static_cast<std::int16_t>(k.base * prev_slide_step_)) / 55);
        if (sz < two) slide_shift_ = slide_step_;
        const int x = W / 2 - sz / 2 - slide_shift_ - 30;
        const int y = (T - Yb) / 2 - sz / 2 + Yb;
        slide_draw(k, x, y, sz, k.gutter - 2 + (k.gutter + k.cell) * (slide_cell_ / 2), k.gutter - 2,
                   k.cell + 4);
        c_.black(x - 4, y, 4, sz);
        c_.black(x - 10, y - 10, sz + 10, 10);
        prev_slide_step_ = slide_step_;
        slide_step_ -= 2;
        if (--slide_cell_ < 0) slide_cell_ = 2 * k.cells - 1;
        if (slide_step_ <= 8) {
            c_.black(x - 4, y - 4, sz + 8, sz + 8);
            slide_end_ = now_ + 1000;
        }
    }
    return 0;
}

int Briefing::race(int init) {
    // seg17:0x13ca, phase 2 [BYTES seg17:0x13ca seg17:0x144b seg17:0x5008 seg17:0x14fc
    // seg17:0x14d2].
    if (init) {
        race_end_ = 0;
        return 0;
    }
    if (sub() == 0) {
        set_sub(sub() + 1);
        // seg17:0x5008: string 0x2e4 + DGROUP:0x9322 (the race, M3: 0) [OPEN].
        h_.todo("briefing race: DGROUP:0x9322 and the race picture seg10:0x8b1c", "seg17:0x13ca");
        c_.text(Font{15, 10, 0}, 0x02FFD600, kTaLeft, box_.pr - 0x118, box_.pt + 20,
                h_.lang(0x2e4));
        const int side = box_.pb - box_.pt;
        c_.rectangle(kPlaceholder, false, box_.pl, box_.pt, box_.pl + side, box_.pt + side);
        pages_ox_ = box_.pr - 0x118;
        pages_oy_ = box_.pt + 0x36;
        load_page(cur_phase_, 402, 3000);
    } else if (sub() == 1) {
        if (pages_.step(now_, 0, 0, cur_phase_) == 2) set_sub(sub() + 1);
    } else {
        if (race_end_ == 0) race_end_ = now_ + 1000;
        else if (race_end_ < now_) return 1;
    }
    return 0;
}

int Briefing::defenders(int init) {
    // seg17:0x193c, phase 7 (M5 stage 5, track PICTURES: read whole from the listing)
    // [BYTES seg17:0x193c-0x1b3c]. Every return 0 also clears DGROUP:0x9474, the help window's
    // instant-page flag [BYTES seg17:0x1958-0x195a], which the port's state 3 does not keep
    // (DGROUP:0x9460 = 0, the help window closed).
    if (init) {
        defenders_end_ = 0;  // [BYTES seg17:0x194f]
        return 0;
    }
    // seg17:0x55e2(-1): 12530 "Defenders" through seg11:0x3fd4(buf, 1), Arial 15 x 10 weight 0,
    // 0x020080FF, background 0, TRANSPARENT, TA_LEFT at (DGROUP:0x6084 + 40, DGROUP:0x6086 + 20)
    // [BYTES seg17:0x55ef-0x56ab] [BYTES ENG_LANG.DLL STRING 784] id 12530.
    auto label = [&] {
        c_.text(Font{15, 10, 0}, 0x020080FF, kTaLeft, box_.pl + 40, box_.pt + 20,
                case_rule(h_.lang(12530), 1));
    };
    // The pool-2 cell (pool-2 record 0's gutter and cell: heading 0, row 0, with the black column
    // and row of its border) stretched to 13 x 13 at (DGROUP:0x6088 / 2 - 200, DGROUP:0x5002 + 50)
    // with stretch mode 2, MERGECOPY and brush DGROUP:0x5780[n] [BYTES seg17:0x19c3-0x1a28
    // seg17:0x1a5b-0x1aca].
    auto picture = [&](int t) {
        const int g = defender_gutter(setup_.size_level), s = defender_cell(setup_.size_level);
        c_.slot_merge(kSlotDefenders, defenders_page_brush(t), 2, box_.pr / 2 - 200, pages_oy_ + 50, 13, 13, g, g,
                      s, s);
    };
    if (sub() == 0) {
        set_sub(1);                    // [BYTES seg17:0x1991]
        pages_ox_ = box_.pr - 0x140;   // DGROUP:0x5000 [BYTES seg17:0x1995-0x199b]
        pages_oy_ = box_.pt + 0x1e;    // DGROUP:0x5002 [BYTES seg17:0x199e-0x19a4]
        load_page(cur_phase_, cur_phase_, 4500);  // seg17:0x30b0(phase, 4500) [BYTES seg17:0x19a7-0x19b1]
        label();                       // [BYTES seg17:0x19b7-0x19ba]
        pulse_ = 0;                    // [BYTES seg17:0x19be-0x19c0]
        picture(0);                    // brush DGROUP:0x5780, n = 0 [BYTES seg17:0x19c7]
    } else if (sub() == 1) {
        label();                                  // [BYTES seg17:0x1a30-0x1a33]
        pulse_ = pulse_ + 1 > 49 ? 0 : pulse_ + 1;  // [BYTES seg17:0x1a37-0x1a42]
        picture(pulse_);                          // [BYTES seg17:0x1a48-0x1aca]
        if (pages_.step(now_, 0, 0, cur_phase_) == 2) set_sub(2);  // [BYTES seg17:0x1b03-0x1b1e]
    } else {
        // DGROUP:0x18b0 = now + 1000, then 1 once it is below now [BYTES seg17:0x1960-0x1976
        // seg17:0x1b25-0x1b2f].
        if (defenders_end_ == 0) defenders_end_ = now_ + 1000;
        else if (defenders_end_ < now_) return 1;
    }
    return 0;
}

// ---- phase 11, seg17:0x20fa

namespace {
// m = 2 when DGROUP:0x90ee < 8, else 3 [BYTES seg17:0x211d-0x212b]: 3, since the port behaves
// as a 256-colour display [DESIGN ADR 0007 decision 1].
constexpr int kShipM = 3;
}  // namespace

// DGROUP:0x9316: the last ship of the placement; without the ships' pages the player's alone.
int Briefing::last_ship() const {
    return setup_.ships.empty() ? 0 : static_cast<int>(setup_.ships.size()) - 1;
}

// The ShipStats of DGROUP:0x9464; the player's when the program gave no ships' pages.
const ShipStats& Briefing::page_ship() const {
    if (setup_.ships.empty()) return setup_.player;
    const int k = ship_ < 0 ? 0 : ship_ > last_ship() ? last_ship() : ship_;
    return setup_.ships[static_cast<std::size_t>(k)];
}

// The slot 0x28 + ship word +0x50, read at each call's entry: the Space call raises the ship
// index after that read, so the next ship's first growth frame stretches the previous ship's
// slot with the new ship's cell and gutter (shell.md Phase 11, Slot; C061) [BYTES seg17:0x2109
// seg17:0x211a seg17:0x228c]: Briefing::ship latches it in slot_latch_ before the Space step
// raises DGROUP:0x9464 (M5 stage 4).
int Briefing::ship_slot() const { return kSlotShipBase + page_ship().sheet; }

void Briefing::ship_setup() {
    // [BYTES seg17:0x22b9-0x23ee]
    auto& f = fl_;
    f = Flight{};
    f.motion = 1;
    f.width0 = 20;
    f.width_d = 80;
    f.scale0 = 25;
    f.scale_d = 100 * kShipM - 25;
    f.mid = (box_.pt - box_.pb) / 2 + box_.pb;
    f.cell0 = 400;
    f.px10 = (box_.pl + 40) * 10;
    f.end = (box_.pr - box_.pl) * 11 / 3 + f.px10;
    f.cx = static_cast<int>(f.px10 / 10);
    f.cy = static_cast<int>(f.mid);
    h_.sound(0x13);  // seg10:0x754a(0x13, 100, DGROUP:0x90ec/2, 4): played as seg10:0x744c until the briefing has DGROUP:0x90ec [OPEN] (M7)
    // seg11:0xb09c(1, ship) inside object +0x1a = 1 ... 0, which seg11:0xb09c never reads
    // [BYTES seg17:0x22ef-0x230c seg11:0xb09c-0xb305].
    h_.flame(1, ship_);
    if (!setup_.ship_known) h_.todo("ship page: the ship records of the placement (src/world)", "seg9:0x6624");
}

int Briefing::ship(int init, int next) {
    auto& f = fl_;
    slot_latch_ = ship_slot();  // read at the entry [BYTES seg17:0x2109-0x211a]
    if (init) {
        // seg17:0x2260-0x22b9: DGROUP:0x91f8 + 1 around seg9:0x6624 (the placement, a no-op after
        // the entry's), then ship 0 at the phase start or, for Space (next != 0), the next ship
        // with DGROUP:0x9462 = 0; past DGROUP:0x9316 DGROUP:0x18c2 = now + 100 and the phase ends
        // [BYTES seg17:0x2260-0x22a4].
        if (next != 0) {
            ++ship_;
            if (ship_ > last_ship()) {
                f.end_at = now_ + 100;
                return 1;
            }
            set_sub(0);
        } else {
            ship_ = 0;
        }
        ship_setup();
    }
    // No sheet in the slot: the phase returns 1 before anything is drawn [BYTES
    // seg17:0x23f7-0x2401 seg17:0x22a4]. Without the program's sheet link the port draws its
    // stand-in outline instead (Canvas::ship_sheets_linked) [DESIGN].
    const bool sheet = c_.has_slot(slot_latch_);
    if (!sheet && c_.ship_sheets_linked()) return 1;
    if (f.end_at != 0) return f.end_at < now_ ? 1 : 0;  // [BYTES seg17:0x2405-0x241a]
    const ShipStats& ps = page_ship();
    // One flight frame at `pos` (px10 for the fly-in, DGROUP:0x18fe for the fly-out).
    auto fly = [&](long pos, bool out) {
        const long scale = f.scale0 + (f.end ? f.scale_d * pos / f.end : 0);
        const long step = (scale / 2) * f.motion;
        const long width = f.width0 + (f.end ? pos * f.width_d / f.end : 0);
        const long k = f.frames == 0 ? f.cell0 / 100
                                     : (f.cell0 + f.cell_d * f.frame / f.frames) / 100;
        f.cy = static_cast<int>(f.mid + (f.end ? f.dy * pos / f.end : 0));
        // h = lo16(size·scale%) / 100 and w = lo16(h·width%) / 100, 16-bit `imul` and `idiv`, so
        // a size above 109 wraps at m = 3 (shell.md Phase 11, Fly-in; C064) (M4 s4 fixer); the
        // source cell (gap + (gap + cell) k, gap, cell, cell), row 0 [BYTES seg17:0x24ca-0x24e2
        // seg17:0x2503-0x2511 seg17:0x2521-0x252c seg17:0x2545-0x255d].
        const int h = lo16(lo16(ps.size) * lo16(static_cast<std::int32_t>(scale))) / 100;
        f.y = f.cy - h / 2;
        const int w = lo16(h * lo16(static_cast<std::int32_t>(width))) / 100;
        f.x = f.cx - w / 2;
        f.h = h;
        const int sx = ps.gap + (ps.gap + ps.cell) * static_cast<int>(k);
        if (sheet) {
            c_.slot_blit(slot_latch_, f.x, f.y, w, h, sx, ps.gap, ps.cell, ps.cell);
        } else if (w > 0 && h > 0) {
            c_.black(f.x, f.y, w, h);
            c_.rectangle(kPlaceholder, false, f.x, f.y, f.x + w, f.y + h);
        }
        if (!out) {
            c_.black(f.x - 20, f.y - 20, 20, h + 20);  // [BYTES seg17:0x25a0]
        } else {
            c_.black(f.x - 20, f.y - 20, w + 20, 20);
            c_.black(f.x - 20, f.y + h, w + 20, 20);
            c_.black(f.x - 20, f.y - 20, 20, h + 20);
        }
        f.px10 += step;
        f.cx = static_cast<int>(f.px10 / 10);
        ++f.frame;
        return step;
    };
    if (sub() == 0) {
        // Fly-in and the 10-frame spin [BYTES seg17:0x2450-0x26b8].
        fly(f.px10, false);
        if (f.px10 >= f.end && f.frame >= f.frames) {
            // The arrival block, at the arrival and at the end of the hold: seg11:0xb09c(0, ship)
            // [BYTES seg17:0x25e7-0x25fb].
            h_.flame(0, ship_);
            ++f.pass;
            f.width0 = 100, f.width_d = 0;
            f.scale0 = 100 * kShipM, f.scale_d = 0;
            f.mid = f.cy, f.dy = 0;
            f.cell0 = 400, f.cell_d = -400;
            f.frame = 0, f.frames = 10;
            f.motion = 0;
            if (f.pass > 1) {
                // The page: the invisible spin's set-up, then seg17:0x30b0(11, hold).
                f.out = f.end;
                f.pass = 0;
                f.scale0 = 0;
                f.cell0 = 0, f.cell_d = 400;
                set_sub(1);
                pages_ox_ = f.h + f.x + 0x27;
                pages_oy_ = (box_.pt - box_.pb) / 2 + box_.pb - 0x56;
                // The hold: 3500 ms for the player's page after wave 0, else 5000 [BYTES
                // seg17:0x26b8-0x270b]; seg17:0x33ee's text for the player or another ship.
                const bool player = ps.is_player;
                const Tick hold = (wave_ != 0 && player) ? 3500 : 5000;
                std::string text = player ? ship_page_text(h_, wave_, setup_.directory, ps, rank_string(ps.rating))
                                          : other_ship_text(h_, ps, rank_string(ps.rating));
                pages_.set_page(std::move(text), page_wraps(cur_phase_), hold);
                pages_.set_origin(pages_ox_, pages_oy_, box_.pr);
                pages_.step(now_, 1, 0, cur_phase_);
                ship_labels();
            }
        }
    } else if (sub() == 1) {
        // The page [BYTES seg17:0x27c5-0x2836].
        const int r = pages_.step(now_, 0, 0, cur_phase_);
        if (r == 2) {
            set_sub(sub() + 1);
            c_.black(pages_ox_, pages_oy_, box_.pr - pages_ox_, box_.pb - pages_oy_);
            c_.black(box_.pl, pages_oy_, pages_ox_ - 100, box_.pb - pages_oy_);
        }
    } else if (sub() == 2) {
        // The invisible spin and the fly-out [BYTES seg17:0x283e-0x2c38].
        const long step = fly(f.out, true);
        f.out += step;
        if (f.out >= f.end && f.frame >= f.frames) {
            // seg11:0xb09c(1, ship) before the fly-out's set-up [BYTES seg17:0x2a1f-0x2a3b].
            h_.flame(1, ship_);
            f.motion = 1;
            f.width0 = 100, f.width_d = -80;
            f.scale0 = 100 * kShipM, f.scale_d = 50 - 100 * kShipM;
            f.mid = f.cy, f.dy = 0;
            f.cell0 = 400, f.cell_d = 0;
            f.out = 0;
            f.end = box_.pr * 10L - f.px10 - 200;
            f.frames = f.frame = 0;
            ++f.pass;
            if (f.pass == 1) {
                h_.sound(0x15);  // seg10:0x754a(0x15, DGROUP:0x6088/2 + 250, ...): played as seg10:0x744c, the y is unread [OPEN] (M7)
            } else {
                black_page();
                if (++ship_ > last_ship()) {
                    f.end_at = now_ + 1000;
                } else {
                    // seg11:0xb09c(1, next ship) before the next ship's set-up, wrapped in
                    // object +0x1a = 1 ... 0, which it never reads [BYTES seg17:0x2b1e-0x2b4c].
                    h_.flame(1, ship_);
                    set_sub(0);
                    ship_setup();
                }
            }
        }
    }
    return 0;
}

void Briefing::ship_labels() {
    // seg17:0x4354 [BYTES seg17:0x4354]: Arial 15 x 10 weight 0.
    const int x = pages_ox_ - 0x14a;
    const Font f{15, 10, 0};
    const ShipStats& ps = page_ship();
    if (!ps.is_player) {
        const LabelLines l = other_ship_labels(h_, ps);
        c_.text(f, l.colour, kTaLeft, x, pages_oy_, l.line1);
        c_.text(f, l.colour, kTaLeft, x, pages_oy_ + 20, l.line2);  // [OPEN: line 2's colour is line 1's]
        // seg17:0x3ba6(0) for another ship: from DGROUP:0x5002 + 0x90, 18 px apart [BYTES
        // seg17:0x3d99-0x3e51].
        const Font lf{13, 6, 0};
        const int y0 = pages_oy_ + 0x90;
        c_.text(lf, 0x00FFFF00, kTaLeft, x, y0, other_ship_line(h_, ps));
        const std::vector<std::string> rel = relation_lines(h_, ps.to_allies, ps.to_enemies);
        c_.text(lf, 0x00FFFF00, kTaLeft, x, y0 + 18, rel[0]);
        c_.text(lf, 0x00FFFF00, kTaLeft, x, y0 + 36, rel[1]);
        return;
    }
    c_.text(f, 0x02FFD600, kTaLeft, x, pages_oy_, h_.lang(523));
    // 2522 "(%<this is you%>%<from %? team%>)" with the first group on [OPEN: the line's
    // colour is the first line's].
    std::string t = h_.lang(2522);
    const auto a = t.find("%<"), b = t.find("%>");
    if (a != std::string::npos && b != std::string::npos && b > a) {
        const std::string first = t.substr(a + 2, b - a - 2);
        const auto c = t.find("%<", b), d = t.find("%>", b + 2);
        std::string rest = c != std::string::npos && d != std::string::npos ? t.substr(d + 2) : t.substr(b + 2);
        t = t.substr(0, a) + first + rest;
    }
    c_.text(f, 0x02FFD600, kTaLeft, x, pages_oy_ + 20, t);
    // seg17:0x3ba6(0): Arial 13 x 6 in 0x00FFFF00, TA_LEFT, transparent, from DGROUP:0x5002 +
    // 0xa2, 18 px apart: 2053 "YOU HAVE BEEN" and the two relation lines. The 2051/2052 variant
    // needs wave 0 (or wave < 2 with the help window open), which state 3 never has [BYTES
    // seg17:0x3ba6-0x3c10 seg17:0x3d8b-0x3e4c seg17:0x3e52-0x4027].
    const Font lf{13, 6, 0};
    const int y0 = pages_oy_ + 0xa2;
    c_.text(lf, 0x00FFFF00, kTaLeft, x, y0, h_.lang(2053));
    const std::vector<std::string> rel =
        relation_lines(h_, ps.to_allies, ps.to_enemies);
    c_.text(lf, 0x00FFFF00, kTaLeft, x, y0 + 18, rel[0]);
    c_.text(lf, 0x00FFFF00, kTaLeft, x, y0 + 36, rel[1]);
}

void Briefing::icon_label(int k, int x, int y) {
    // seg17:0xc2e(k, x, y): one line, CreateFont(12, 0, ...) "Arial" in 0x0200FF80,
    // TA_CENTER, at (x + 32, y + 68) [BYTES seg17:0xc3b-0xccc].
    if (k < 0 || k >= static_cast<int>(setup_.names.size())) return;
    std::string name = setup_.names[k];
    if (name.size() > 35) name.resize(35);  // the 35-byte record
    c_.text(Font{12, 0, 0}, 0x0200FF80, kTaCenter, x + 32, y + 68, name);
}

int Briefing::routine(shell::GameState& s, int p, int init) {
    // The 19-entry table seg17:0x355 (init 0) and the 17-entry table seg17:0x5d1 (init 1)
    // with DGROUP:0x9460 = 0. A failed condition returns 1 from the frame table (the phase
    // passes in the same frame) and nothing from the init table [BYTES seg17:0x1d5-0x379
    // seg17:0x3b2 seg17:0x5d1]. In state 3 the wave is at least 1, so phases 3 and 4 always
    // skip [BYTES seg9:0x5fbf].
    const WaveFlags& f = setup_.flags;
    const int skip = init ? 0 : 1;
    cur_phase_ = p;
    gs_ = &s;
    switch (p) {
    case 1: return phase1(s, init);
    case 2:
        if (f.race == 0) return skip;
        return race(init);
    case 3:
        if (wave_ != 0) return skip;
        return held(init, "briefing phase 3", "seg17:0xd22");
    case 4:
        if (wave_ != 0 || f.rocks_allocated == 0) return skip;
        return slide_in(init, 3);
    case 5:
        if (!(f.race == 0 && wave_ == 1)) return skip;
        return slide_in(init, 7);
    case 6:
        if (f.viruses_allocated == 0) return skip;
        return slide_in(init, 9);
    case 7:
        if (wave_ != 1 || f.defenders_allocated == 0) return skip;
        return defenders(init);
    case 8:  // the gun class DGROUP:0x4ed4 [BYTES seg17:0x279 seg17:0x4b9]
        if (f.guns_1 == 0) return skip;
        return hazards(0, init);
    case 9:  // the gun class DGROUP:0x4ed6 [BYTES seg17:0x280 seg17:0x4fa]
        if (f.guns_2 == 0) return skip;
        return hazards(1, init);
    case 11: return ship(init);
    default:  // 10 and 12-17: the help window's pages only
        return skip;
    }
}

int Briefing::hazards(int i, int init) {
    // The gate words DGROUP:0x4ee0 / 0x4ee2 are tested by the caller (`cmp word, 0`: a negative
    // count after the 40-record cap passes) [BYTES seg17:0x279-0x289 seg17:0x4b9-0x4be
    // seg17:0x4fa-0x4ff].
    if (init) {
        // seg17:0x4b9 / seg17:0x4fa raise DGROUP:0x91f8 around seg9:0x6624, which returns at once
        // in state 3 (its latch DGROUP:0x93b0, set by the briefing entry's own call), so the init's
        // only effects are DGROUP:0x946e and the slide-in's init [BYTES seg17:0x4c3-0x4cc
        // seg9:0x6633-0x663c seg9:0x5e5d].
        hazard_rec_ = hazard_record(setup_.hazards, setup_.hazards.classes[static_cast<std::size_t>(i)]);
    }
    return slide_in(init, 8);  // seg17:0x1b3e(init, 8) [BYTES seg17:0x236-0x23f seg17:0x447-0x44d]
}

std::string Briefing::hazard_page(int i) const {
    // seg17:0x7614(i): q = word DGROUP:0x4ed4 + 2i [BYTES seg17:0x7622].
    const int q = setup_.hazards.classes[static_cast<std::size_t>(i)];
    if (q < 0 || q >= world::kHazardClassRows) {
        // A class of -1 reads row -1 of DGROUP:0x4d90 in the original: an empty page [DESIGN ADR
        // 0016 decision 2].
        world::guard_todo(g_once_page_class, "seg17:0x7614 for a class outside DGROUP:0x4d90: an empty page",
                          "seg17:0x7614");
        return {};
    }
    const world::HazardClass& row = setup_.hazards.table[static_cast<std::size_t>(q)];
    // word DGROUP:0x2f54 + 0x50·w: the FAN's w = -1 reads DGROUP:0x2f04, outside the weapon table,
    // which reads 0 (its %? group is off, so nothing shows) [DESIGN ADR 0016 decision 2] [BYTES
    // seg17:0x7684-0x768e].
    const int w = row.weapon;
    int weapon_name = 0;
    if (w >= 0 && w < kWeaponNameWords)
        weapon_name = setup_.hazards.weapon_names[static_cast<std::size_t>(w)];
    else
        world::guard_todo(g_once_weapon, "seg17:0x7614's weapon word outside the weapon table reads 0",
                          "seg17:0x768e");
    return hazard_page_text(h_, row, weapon_name);
}

void Briefing::load_page(int phase, int kind, Tick hold) {
    // seg17:0x30b0(kind, hold): DGROUP:0x9214 (the meal) and DGROUP:0x9468 are not kept by
    // the port yet: 0.
    const int id = page_resource(kind, 0, 0);
    std::string text;
    if (kind == kFirstHazardPhase || kind == kFirstHazardPhase + 1) {
        text = hazard_page(kind - kFirstHazardPhase);  // seg17:0x7614(0) / (1) [BYTES seg17:0x3122-0x3169]
    } else if (id == 0) {
        h_.todo("generated briefing page kind " + std::to_string(kind), "seg17:0x30b0");
    } else {
        text = cut_at_nul(h_.page(id), 2000);  // the zero-filled 2000-byte block DGROUP:0x6078
    }
    pages_.set_page(std::move(text), page_wraps(phase), hold);
    pages_.set_origin(pages_ox_, pages_oy_, box_.pr);
    pages_.step(now_, 1, 0, phase);
}

int Briefing::phase1(shell::GameState& s, int init) {
    // seg17:0x600 [BYTES seg17:0x600-0xb71].
    const int b = setup_.size_level;
    const int o = (6 << b) >> 1;
    const int sz = (32 << b) >> 1;
    const int slot = this->slot();
    const int total = setup_.icons;  // DGROUP:0x91fe
    auto gone = [&](int k) {
        return k >= 0 && k < static_cast<int>(setup_.gone.size()) && setup_.gone[k];
    };
    const int L = box_.pl, R = box_.pr, T = box_.pt, Yb = box_.pb;
    if (init) {
        if (icons_left_ == 0) {
            phase1_end_ = now_ - 1;  // seg17:0x63f: the next frame ends the phase
            return 1;
        }
        phase1_end_ = 0;
        icon_size_ = 0;
        icon_index_ = 0;
        icon_place_ = 0;
        if (gone(0)) {
            do {
                ++icon_index_;
                if (!gone(icon_index_)) break;
            } while (icon_index_ < total);
        }
    }
    if (phase1_end_ != 0) return phase1_end_ < now_ ? 1 : 0;
    const int sub = s.briefing_skip();  // DGROUP:0x9462 is phase 1's sub-step
    if (sub == 0) {
        // Grow: one icon at a time, 4 to 64 px, centred at the page middle + 52.
        // (The "NO ICONS LEFT" branch for DGROUP:0x91fc = 0 runs only with the help window.)
        const int size = icon_size_ + 4;
        const int x = ((-L - (slot * icons_left_ - R)) / 2 - size / 2) + icon_place_ * slot + L + 32;
        const int y = ((T - Yb) / 2 - size / 2) + Yb + 52;
        c_.icon(x, y, size, size, (sz + o) * icon_index_ + o, o, sz, sz);
        icon_size_ += 3;
        if (icon_size_ == 12) h_.sound_at(0x13, x, y, 4);  // seg10:0x754a(0x13, x, y, 4) (M7)
        if (icon_size_ > 60) {
            icon_label(icon_index_, x, y);  // on the frame that draws size 64 [BYTES seg17:0x880]
            do {
                ++icon_index_;
                if (total <= icon_index_) break;
            } while (gone(icon_index_));
            ++icon_place_;
            icon_size_ = 0;
        }
        if (total <= icon_index_) {
            icon_size_ = 0;
            s.set_briefing_skip(sub + 1);
            pages_ox_ = (R - L) / 2 + L - 265;
            pages_oy_ = y - 106;
            load_page(s.briefing_phase(), s.briefing_phase(), wave_ == 0 ? 5000 : 3000);
        }
    } else if (sub == 1) {
        const int r = pages_.step(now_, 0, 0, s.briefing_phase());
        if (r == 1) {
            // seg9:0x6624 with the wave incremented (M3).
        } else if (r == 2) {
            icon_index_ = 0;
            s.set_briefing_skip(sub + 1);
            prev_icon_size_ = 60;
            icon_size_ = 60;
            h_.sound(0x13);  // seg10:0x754a [OPEN: its arguments]; played as seg10:0x744c (M7)
        }
    } else if (sub == 2) {
        // Shrink: by 4 px per frame, x from the previous size, y from the current one.
        const int base = (-L - (slot * total - R)) / 2;
        c_.icon((base - (prev_icon_size_ + 4) / 2) + icon_index_ * slot + L + 32,
                ((T - Yb) / 2 - (icon_size_ + 4) / 2) + Yb + 52, prev_icon_size_ + 4, prev_icon_size_ + 4,
                (sz + o) * icon_index_ + o - 2, o - 2, sz + 4, sz + 4);
        const int next = icon_size_ - 4;
        prev_icon_size_ = icon_size_;
        icon_size_ = next;
        if (next == 48) {
            h_.sound(0x6e);
            h_.sound(icon_index_ == 0 ? 0x15 : 0x13);
        }
        if (icon_size_ < 1) {
            c_.black(icon_index_ * slot + base + L - 6, (T - Yb) / 2 + Yb + 20, 76, slot);
            icon_size_ = 60;
            prev_icon_size_ = 60;
            ++icon_index_;
            if (total <= icon_index_) phase1_end_ = now_ + 1000;
        }
    }
    return 0;
}

}  // namespace is::briefing
