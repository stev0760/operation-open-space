// The briefing's hazard pages, phases 8 and 9: the pool-8 words they read, the page text
// seg17:0x7614 and the %D type 8 name (briefing.h). Portable.
#include "briefing/briefing.h"

#include "base/arith16.h"
#include "briefing/lang_format.h"
#include "world/collide.h"
#include "world/hazard_blocks.h"
#include "world/world.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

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

// The ADR 0016 guards' log-once flags (world::guard_todo), one per site.
base::LogOnce g_once_entry_search;  // seg17:0x4e9 / 0x529: an entry outside the 80-entry table
base::LogOnce g_once_entry_slide;   // seg17:0x1bef: the same for the slide-in's record
base::LogOnce g_once_entry_name;    // seg3:0x1817: the same for %D type 8's record
base::LogOnce g_once_record;        // seg17:0x1c2e: a pool-8 record past the allocated block
base::LogOnce g_once_no_record;     // seg17:0x4f2: phase 8 or 9 with no record of its class
base::LogOnce g_once_page_class;    // seg17:0x7614: a class outside the table's rows
base::LogOnce g_once_weapon;        // seg17:0x768e: the weapon word outside the weapon table

// Entry k of the pool-8 table, or a zeroed entry outside the 80 entries, logged once at the
// reading site `address` [DESIGN ADR 0016 decision 2] (the original reads the bytes past
// DGROUP:0x3d50 + 0x34·80, the class table).
HazardEntryWords entry_at(const HazardInputs& hz, int k, base::LogOnce& once, const char* address) {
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

}  // namespace

// ---- the hazards the briefing names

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
        hz.weapon_names[static_cast<std::size_t>(k)] = world::weapon_word(w, k, world::ww::kName);  // W(k)+0x00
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
    const int difficulty = mass > kVeryHardMass ? kVeryHard : mass > kHardMass ? kHard
                                                                               : kNotTooHard;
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

}  // namespace is::briefing
