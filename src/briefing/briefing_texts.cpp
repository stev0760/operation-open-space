// The briefing's texts: the choice of the #5000 text seg9:0x5ee7, the generated text seg9:0x91b0 with
// its %D names, and the load screen's greeting seg15:0x6640 (briefing.h). Portable.
#include "briefing/briefing.h"

#include "base/arith16.h"
#include "base/ascii.h"
#include "base/guard.h"
#include "briefing/lang_format.h"
#include "world/pilot.h"
#include "world/world.h"

#include <cstddef>
#include <string>
#include <vector>

namespace is::briefing {

namespace {

// seg3:0x1a1d with upper = 1: strips one trailing space and raises a-z [BYTES seg3:0x1a1d].
std::string upper_name(std::string s) {
    if (!s.empty() && s.back() == ' ') s.pop_back();
    for (char& c : s)
        c = ascii_upper(c);
    return s;
}

}  // namespace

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
    if (p.lead_space) t += ' ';  // DGROUP:0xa5f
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

namespace {

// The plural of a hazard class's name, string 10000 + its word +0x12 [BYTES seg17:0x7af8-0x7b04 seg17:0x7b0e-0x7b17].
std::int16_t class_plural(const HazardInputs& hz, int cls) {
    if (cls < 0 || cls >= world::kHazardClassRows) {
        base::guard_todo_site("the course page's hazard class outside the class table has no name", "seg17:0x7b0e");
        return 0;  // no string [DESIGN ADR 0016 decision 2]
    }
    return world::add16(hz.table[static_cast<std::size_t>(cls)].name_id, 10000);
}

// 3026 "there are 4 hazards on the course. Watch out for DOUGHNUT LAUNCHERS". The index of the first class is a local that
// no path writes; it reads 0, which names the first of the wave's two classes [DESIGN ADR 0016 decision 1] [BYTES
// seg17:0x7b09]. Without a gun of the second class its word becomes class 0, whose name the closed group leaves out
// [BYTES seg17:0x7aeb-0x7af2].
std::string course_guns_text(Strings& s, const CoursePage& page, const HazardInputs& hz, int guns_2) {
    const std::vector<FArg> args = {FArg(page.guns), FArg(2523), FArg(class_plural(hz, hz.classes[0])), FArg(guns_2),
                                    FArg(class_plural(hz, guns_2 == 0 ? 0 : hz.classes[1]))};
    return lang_format(s.lang(3026), args, [&s](int id) { return s.lang(id); });
}

// What the page says of a race of that many laps; of another number nothing but the full stop [BYTES
// seg17:0x7aad-0x7ad4].
std::string length_hint(Strings& s, int laps) {
    switch (laps) {
    case 1: return s.lang(2086);
    case 5: return s.lang(2087);
    case 10: return s.lang(2088);
    default: return {};
    }
}

}  // namespace

std::string course_page_text(Strings& s, const CoursePage& page, const HazardInputs& hz, std::array<int, 2> gun_counts) {
    const std::string stop = ". ";  // DGROUP:0x9ee
    std::string t = s.lang(1600 + 2 * page.course) + stop + s.lang(1601 + 2 * page.course) + stop;
    t += " \r\n \r\n";  // seg17:0x42ea(1) twice
    t += s.lang(2084) + std::to_string(page.laps) + s.lang(2085) + stop + length_hint(s, page.laps) + stop;
    if (gun_counts[0] != 0) t += course_guns_text(s, page, hz, gun_counts[1]);
    return t;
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

}  // namespace is::briefing
