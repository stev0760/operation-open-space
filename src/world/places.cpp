// The special places (places.h; docs/re/hazards.md 3.9, 3.4, 3.5). Each routine follows its
// listing step by step, with the original's 16- and 32-bit widths and its rand() draws in their
// order (hazards.md 3.9 "The draws in order": H1, P1 ... P10, C1, C2, T1, T2). Portable.
#include "world/places.h"

#include <array>
#include <cstddef>

#include "base/arith16.h"
#include "world/flight.h"  // sin128, cos128, heading_dx, heading_dy
#include "world/hazard_blocks.h"  // HazardEntry: the side table's angle +0x2e and place +0x32
#include "world/line.h"    // the RTL long helpers seg5:0x110, seg5:0x314, seg5:0x346

namespace is::world {

namespace {

using std::int16_t;
using std::int32_t;

// ---- the words the routines read, by name
// The category counts World::categories (DGROUP:0x933a + 2c): c = 2 is the blocks' count
// DGROUP:0x933e, c = 4 the gun classes' DGROUP:0x9342 (world.md "Difficulty inputs").
constexpr std::size_t kBlocksCategory = 2;
constexpr std::size_t kGunsCategory = 4;

// The directory record's place table and counts (formats.md "Directory records").
constexpr std::size_t kDirBlocks = 0xa2;        // lo8(DGROUP:0x933e)
constexpr std::size_t kDirGuns = 0xa4;          // lo8(DGROUP:0x9342)
constexpr std::size_t kDirBlockCount = 0xa5;    // + k: lo8(DGROUP:0x4ee4 + 2k)
constexpr std::size_t kDirGunCount = 0xa7;      // + k: lo8(DGROUP:0x4ee0 + 2k)
constexpr std::size_t kDirPlaceFirst = 0x232;   // + p: lo8(entry +0x0)
constexpr std::size_t kDirPlaceEnd = 0x23c;     // + p: lo8(entry +0x2)
constexpr std::size_t kDirPlaceRadius = 0x246;  // + p: lo8(entry +0x4 / 80)
constexpr std::size_t kDirPlaceIcon = 0x250;    // + p: lo8(entry +0x6)
constexpr std::size_t kDirPlaceType = 0x25a;    // + p: lo8(entry +0x8)
constexpr std::size_t kDirPlaceCount = 0x264;   // lo8(DGROUP:0x9344)
constexpr std::size_t kDirPlaceRate = 0x265;    // + p: lo8(entry +0xe)
constexpr std::size_t kDirPlaceCentre = 0x26f;  // + 4p: entry +0xa, then +0xc at + 2
constexpr int16_t kRadiusUnit = 80;             // the saved radius' unit [BYTES seg9:0x5b1d seg9:0x4607]

// ---- the routine's constants
constexpr int kStackMembers = 40;        // the original's member arrays [BYTES seg9:0x4e83]
constexpr int kHeldMembers = 80;         // the port's: 5 places x 16 members [DESIGN ADR 0016 decision 2]
constexpr int kCentreTries = 10000;      // [DESIGN ADR 0016 decision 4]
constexpr int16_t kTurn = 2880;          // a full turn in 1/8 degree, 0xb40 [BYTES seg12:0x7087]
constexpr int32_t kVelocityScale = 82000;  // [BYTES seg12:0x71bb-0x71bd seg12:0x71e4-0x71e6]
constexpr int kIcons = 8;                // pool-0 records the fire permission tests [BYTES seg12:0x6f0c]
constexpr int kHeadings = 16;            // DGROUP:0x1050: 16 (dx, dy) pairs

// The world's size in units on each axis, DGROUP:0x5a0 << 3 and DGROUP:0x5a2 << 3 (16-bit).
constexpr int16_t world_units() { return shl16(kWorldCells, 3); }

// Which source fills a ring: [bp-0x168 + 2q] and [bp-0x172 + 2q] (s6-places.md "Locals").
enum RingSource : int16_t {
    kFromBlocks = 0,
    kFromGuns0 = 1,  // gun class DGROUP:0x4ed4, count DGROUP:0x4ee0
    kFromGuns1 = 2,  // gun class DGROUP:0x4ed6, count DGROUP:0x4ee2
    kFromNone = 10,  // [BYTES seg9:0x5067]
};

// The assignment's state word [bp-0x15e]: 2 after a first ring met its source's count with the
// place not yet advanced, so its second ring goes to the next source [BYTES seg9:0x509c
// seg9:0x5199].
constexpr int16_t kBetweenPlaces = 1;
constexpr int16_t kSecondRingPending = 2;

// One ring member as the routine keeps it on its stack: x [bp-0x110 + 4j], y [bp-0x10e + 4j]
// and the angle a % 360 in degrees [bp-0x5c + 2j].
struct RingMember {
    int16_t x = 0, y = 0, degrees = 0;
};

// One place q < 5 as the routine keeps it [BYTES seg9:0x4bfc-0x4c35 seg9:0x4c76 seg9:0x4cc0].
struct PlaceDraft {
    int16_t members = 0;           // m1[q] [bp-0x144 + 2q]: the first ring
    int16_t outer = 0;             // m2[q] [bp-0x14e + 2q]: the second ring, 0 when none
    int32_t spacing = 0;           // R*[q] [bp-0x132 + 4q]: the larger ring's radius
    int16_t cx = 0, cy = 0;        // the centre [bp-0x70 + 4q], [bp-0x6e + 4q]
    int16_t source = kFromNone;    // src1[q]
    int16_t outer_source = kFromNone;  // src2[q]
};

// The records the sources took [bp-0x154] and [bp-0x15a + 2k].
struct Taken {
    int16_t blocks = 0;
    std::array<int16_t, 2> guns{};
};

// The copy loop's record cursors: blocks [bp-0x156], class 0 [bp-0x176], class 1 [bp-0x174].
struct Cursors {
    int16_t blocks = 0, guns0 = 0, guns1 = 0;
};

// seg9:0x4896's frame.
struct PlacesWork {
    std::array<PlaceDraft, kMaxPlaces> place{};
    std::array<RingMember, kHeldMembers> member{};
    int16_t members_made = 0;  // j [bp-0x152]
    int16_t entry = 0;         // the entry index [bp-0x17e]
    int16_t remaining = 0;     // the budget left [bp-0x150]
    SpecialPlace scratch{};    // an entry index past the table [DESIGN ADR 0016 decision 2]
    PlacesViewCopy view;
};

// The log-once flags of this file's ADR 0016 sites.
bool g_once_members = false;
bool g_once_centre = false;
bool g_once_side_table = false;
bool g_once_record = false;
bool g_once_entry = false;
bool g_once_divisor = false;
bool g_once_trim = false;
bool g_once_heading = false;
bool g_once_icon = false;
bool g_once_fire_record = false;
bool g_once_mover_record = false;

// rand() % d for a divisor the original computes (`cwd; idiv`). d = 0 is the original's divide
// fault; the port takes 0 and logs once [DESIGN ADR 0016 decision 4]. The draw happens first.
int16_t rand_mod_word(shell::Rng& rng, int16_t d, const char* address) {
    const int16_t r = shell::rand_word(rng);
    if (d == 0) {
        guard_todo(g_once_divisor, "special places: rand() % 0 [DESIGN ADR 0016 decision 4]", address);
        return 0;
    }
    return imod16(r, d);
}

// Place entry p for a write: the table's entry, or the frame's scratch entry for an index past
// it [DESIGN ADR 0016 decision 2].
SpecialPlace& entry_for_write(World& w, PlacesWork& f, int16_t p, const char* address) {
    if (p < 0 || p >= kPlaceEntries) {
        guard_todo(g_once_entry, "special places: a place entry past the table of 10", address);
        f.scratch = SpecialPlace{};
        return f.scratch;
    }
    return w.places[static_cast<std::size_t>(p)];
}

PlaceDraft& draft(PlacesWork& f, int16_t q) {
    // q < DGROUP:0x9344 <= 5 at every call (the place loop stops at 5) [BYTES seg9:0x503b].
    return f.place[static_cast<std::size_t>(q)];
}

bool gun_class_stationary(const World& w, std::size_t k) {
    return hazard_class_row(w.classes, w.hazard_class[k]).stationary != 0;
}

// ---- the budget (seg9:0x48a6-0x4966)

// The members the places may hold: the blocks, gun class 0 when it is stationary or with chance
// 2/3 (draw H1), gun class 1 when it is stationary; scaled by min(L/2 + 5, 9)/9. Clears the
// entries' first and end words on the way [BYTES seg9:0x48a6-0x493a].
int16_t place_budget(World& w, shell::Rng& rng) {
    int16_t n = w.categories[kBlocksCategory];  // [BYTES seg9:0x48a6]
    if (w.w4ee0[0] != 0) {
        if (gun_class_stationary(w, 0)) {
            n = add16(n, w.w4ee0[0]);
        } else {
            const int h1 = shell::rand_mod(rng, 3);  // H1 [BYTES seg9:0x48c0]
            if (h1 < 2) n = add16(n, w.w4ee0[0]);
        }
    }
    // A moving class 1 never enters the budget, and never draws [BYTES seg9:0x48d7-0x48ed].
    if (w.w4ee0[1] != 0 && gun_class_stationary(w, 1)) n = add16(n, w.w4ee0[1]);
    for (SpecialPlace& p : w.places) {  // +0x4 ... +0xe are not cleared [BYTES seg9:0x48f1-0x4911]
        p.end = 0;
        p.first = 0;
    }
    // L/2 is `cwd; sub ax, dx; sar ax, 1` (toward zero); the product's high word is dropped by
    // the `cwd` before `idiv 9` [BYTES seg9:0x4917-0x4934].
    int16_t factor = add16(idiv16(w.score_level, 2), 5);
    if (factor > 9) factor = 9;
    return idiv16(mul16(factor, n), 9);
}

// ---- one place (seg9:0x496a-0x5047)

// The rings of one place before its centre: m, m2, the phases and the radii.
struct RingPlan {
    int16_t members = 0, outer = 0;
    int16_t phase = 0, outer_phase = 0;
    int32_t radius = 0;        // R1 [bp-0x136]: the first ring's members' radius
    int32_t outer_radius = 0;  // R2 [bp-0x13a], 0 without a second ring
};

// The second ring (seg9:0x4a22-0x4bf8): only for L > 2 (draw P6), P6 < 2, more than 2 of the
// budget left after the first ring, Detail >= 2, Complex > 1 and m in {3, 4, 5}. At Detail 1
// the bytes compare m with cx, which still holds P6's divisor 3, so Detail 1 never gets one
// [BYTES seg9:0x4a2e seg9:0x4a50-0x4a5b]. A second ring takes entry e + 1: the first ring's
// rate, negated on P10 = 1, and lo16(R2). Entry e's radius keeps the unshrunk R for m = 3 and
// 5 while the first ring's members use the shrunk R1 [BYTES seg9:0x4a00 seg9:0x4b06 seg9:0x4b86].
void plan_second_ring(World& w, shell::Rng& rng, PlacesWork& f, RingPlan& plan) {
    if (w.score_level <= 2) return;  // signed `jle` [BYTES seg9:0x4a22]
    constexpr int16_t kP6Divisor = 3;
    const int16_t p6 = static_cast<int16_t>(shell::rand_mod(rng, kP6Divisor));  // P6 [BYTES seg9:0x4a29]
    if (p6 >= 2) return;
    if (sub16(f.remaining, plan.members) <= 2) return;
    if (w.detail <= 0) return;
    if (w.detail < 2 && plan.members >= kP6Divisor) return;  // `cmp m, cx` [BYTES seg9:0x4a57]
    if (w.complex <= 1) return;
    if (plan.members == 4) {
        const int p7 = shell::rand_mod(rng, 3);  // P7 [BYTES seg9:0x4a6e]
        if (p7 < 2) {
            plan.outer = 4;
            const int p8 = shell::rand_mod(rng, 2);  // P8 [BYTES seg9:0x4a84]
            plan.outer_phase = add16(plan.phase, static_cast<int16_t>(p8 + p8));
            plan.outer_radius = div32_or_zero(mul32(plan.radius, 14), 10);
        } else {
            plan.outer = 8;
            plan.outer_radius = div32_or_zero(mul32(plan.radius, 185), 100);
            plan.outer_phase = add16(plan.phase, 1);
        }
    }
    if (plan.members == 3) {
        plan.radius = div32_or_zero(mul32(plan.radius, 3), 4);
        plan.outer = 3;
        const int p9 = rng.rand();  // P9, `test al, 1` on the raw value [BYTES seg9:0x4b11]
        plan.outer_phase = (p9 & 1) != 0 ? plan.phase : add16(plan.phase, 8);
        plan.outer_radius = add32(plan.radius, plan.radius);
    }
    if (plan.members == 5) {
        plan.outer = 5;
        plan.outer_phase = add16(plan.phase, 8);
        plan.radius = div32_or_zero(mul32(plan.radius, 3), 5);
        if (plan.radius < 1200) plan.radius = 1200;  // signed `cmp eax, 0x4b0` [BYTES seg9:0x4b79]
        plan.outer_radius = div32_or_zero(mul32(plan.radius, 223), 100);
    }
    if (plan.outer <= 0) return;  // [BYTES seg9:0x4ba3]
    const int p10 = shell::rand_mod(rng, 4);  // P10, `dec dx; jne` [BYTES seg9:0x4baa]
    const int16_t rate = entry_for_write(w, f, f.entry, "seg9:0x4bbf").rate;
    SpecialPlace& outer = entry_for_write(w, f, add16(f.entry, 1), "seg9:0x4bd2");
    outer.rate = p10 == 1 ? sub16(0, rate) : rate;  // +0xe: the rate [BYTES seg9:0x4bd2]
    outer.radius = lo16(plan.outer_radius);       // [BYTES seg9:0x4be1]
}

// The first ring's draws (seg9:0x496a-0x4a1e): m (P1, P2), the phase (P3), the radius (P4) into
// entry e +0x4 and the rate (P5) into entry e +0xe; then the second ring.
RingPlan plan_rings(World& w, shell::Rng& rng, PlacesWork& f) {
    RingPlan plan;
    plan.members = add16(static_cast<int16_t>(shell::rand_mod(rng, 6)), 3);  // P1 [BYTES seg9:0x496a]
    if (f.remaining > 15) {                                                  // signed [BYTES seg9:0x4982]
        const int p2 = shell::rand_mod(rng, 20);                             // P2 [BYTES seg9:0x4989]
        if (p2 == 0) plan.members = 16;
    }
    if (plan.members == 7) plan.members = 4;                           // before the radius [BYTES seg9:0x499e]
    plan.phase = static_cast<int16_t>(shell::rand_mod(rng, 16));       // P3 [BYTES seg9:0x49ab]
    const int16_t p4 = static_cast<int16_t>(shell::rand_mod(rng, 75)); // P4 [BYTES seg9:0x49ba]
    const int16_t radius = shl16(add16(add16(p4, mul16(plan.members, 18)), 120), 3);
    plan.radius = radius;  // `cwd` [BYTES seg9:0x49d4]
    SpecialPlace& first = entry_for_write(w, f, f.entry, "seg9:0x4a00");
    first.radius = radius;  // the unshrunk R [BYTES seg9:0x4a00]
    // `add cx, 7; add cx, cx`, then the remainder less L and 7 [BYTES seg9:0x4a06-0x4a1e].
    const int16_t span = add16(add16(w.score_level, 7), add16(w.score_level, 7));
    const int16_t p5 = rand_mod_word(rng, span, "seg9:0x4a15");  // P5 [BYTES seg9:0x4a06]
    entry_for_write(w, f, f.entry, "seg9:0x4a1e").rate = sub16(sub16(p5, w.score_level), 7);
    plan_second_ring(w, rng, f, plan);
    return plan;
}

// One try's distance tests [BYTES seg9:0x4cd3-0x4db0]: at least (R* sar 3) + 200 cells from
// every gate's odd pool-12 record 2i + 1 and ((R*_i + R*) sar 3) + 200 from every earlier place,
// signed 32-bit compares; both loops run to their end.
bool centre_clear(const World& w, const PlacesWork& f, int16_t q) {
    const PlaceDraft& d = f.place[static_cast<std::size_t>(q)];
    bool ok = true;
    int16_t dx = 0;
    int16_t dy = 0;
    const int32_t gate_limit = add32(sar32(d.spacing, 3), 200);
    for (int16_t i = 0; i < w.gates; i = add16(i, 1)) {
        const int rec = 2 * i + 1;  // es:[bx + 0xe0·i + 0x74] [BYTES seg9:0x4d0e-0x4d18]
        ObjectRecord gate{};
        if (rec < w.pools.records(kPoolGateCentres))
            gate = w.pools.rec(kPoolGateCentres, rec);
        else
            guard_todo(g_once_record, "special places: a gate centre past pool 12 reads 0 [DESIGN ADR 0016 decision 2]", "seg9:0x4d18");
        const int32_t dist = distance_cells(d.cx, d.cy, gate.x, gate.y, dx, dy);
        if (dist < gate_limit) ok = false;
    }
    for (int16_t i = 0; i < q; i = add16(i, 1)) {
        const PlaceDraft& other = f.place[static_cast<std::size_t>(i)];
        const int32_t limit = add32(sar32(add32(other.spacing, d.spacing), 3), 200);
        const int32_t dist = distance_cells(d.cx, d.cy, other.cx, other.cy, dx, dy);
        if (dist < limit) ok = false;
    }
    return ok;
}

// The centre (seg9:0x4c39-0x4db7): x = lo16(rand() % (8W - 2R*)) + lo16(R*) through the 32-bit
// remainder seg5:0x1aa (C1), then y with 8H (C2); each try also stores both, sign-extended,
// into the view origin's copies DGROUP:0x240c / 0x2410. The original retries without a bound;
// the port keeps the last try after 10 000 and logs once [DESIGN ADR 0016 decision 4].
void choose_centre(const World& w, shell::Rng& rng, PlacesWork& f, int16_t q) {
    PlaceDraft& d = draft(f, q);
    const int32_t span = sub32(world_units(), add32(d.spacing, d.spacing));  // R* <= 3936: span > 0
    bool ok = false;
    for (int tries = 0; !ok && tries < kCentreTries; ++tries) {
        const int c1 = rng.rand();  // C1 [BYTES seg9:0x4c65]
        d.cx = add16(lo16(span != 0 ? c1 % span : 0), lo16(d.spacing));
        f.view.x = d.cx;  // [BYTES seg9:0x4c80-0x4c85]
        const int c2 = rng.rand();  // C2 [BYTES seg9:0x4caf]
        d.cy = add16(lo16(span != 0 ? c2 % span : 0), lo16(d.spacing));
        f.view.y = d.cy;  // [BYTES seg9:0x4cca-0x4ccf]
        f.view.written = true;
        ok = centre_clear(w, f, q);
    }
    if (!ok) guard_todo(g_once_centre, "special places: no centre clear after 10000 tries", "seg9:0x4db7");
}

// Member i of a ring of mm (seg9:0x4dbb-0x4ed5, seg9:0x4f12-0x502c): a = lo16((360·i)/mm) +
// 22·phase degrees, the point lo16((cos128(a)·RR)/128) + cx, lo16((sin128(a)·RR)/128) + cy, the
// angle a % 360; y wrapped first, then x, by one step (8H and 8W themselves stay). The original
// keeps 40 members on its stack; from the 41st its stores land on the centres and then on the
// saved registers. The port keeps 80 in storage of its own and logs once [DESIGN ADR 0016
// decisions 2 and 4] [BYTES seg9:0x4e83 seg9:0x4eac seg9:0x4ec0 seg9:0x5bda].
void put_member(PlacesWork& f, int16_t i, int16_t mm, int16_t phase, int32_t rr, int16_t cx, int16_t cy) {
    const int16_t a = add16(lo16(div32_or_zero(mul32(360, i), mm)), mul16(phase, 22));
    const int32_t s = sin128(a);
    const int32_t c = cos128(a);
    int16_t y = add16(lo16(div32_or_zero(mul32(s, rr), 128)), cy);
    int16_t x = add16(lo16(div32_or_zero(mul32(c, rr), 128)), cx);
    const int16_t degrees = imod16(a, 360);
    if (y > world_units()) y = sub16(y, world_units());
    else if (y < 0) y = add16(y, world_units());
    if (x > world_units()) x = sub16(x, world_units());
    else if (x < 0) x = add16(x, world_units());
    if (f.members_made == kStackMembers)
        guard_todo(g_once_members, "special places: ring member 41 and on (the original's stack holds 40)", "seg9:0x4e83");
    if (f.members_made >= 0 && f.members_made < kHeldMembers)
        f.member[static_cast<std::size_t>(f.members_made)] = RingMember{x, y, degrees};
    f.members_made = add16(f.members_made, 1);
}

// The members and the centres of both entries (seg9:0x4dbb-0x502c).
void put_rings(World& w, PlacesWork& f, int16_t q, const RingPlan& plan) {
    const PlaceDraft& d = draft(f, q);
    for (int16_t i = 0; i < plan.members; i = add16(i, 1))
        put_member(f, i, plan.members, plan.phase, plan.radius, d.cx, d.cy);
    SpecialPlace& first = entry_for_write(w, f, f.entry, "seg9:0x4eec");
    first.x = d.cx;
    first.y = d.cy;
    f.entry = add16(f.entry, 1);
    if (plan.outer > 0) {
        SpecialPlace& outer = entry_for_write(w, f, f.entry, "seg9:0x4f06");
        outer.x = d.cx;
        outer.y = d.cy;
        f.entry = add16(f.entry, 1);
    }
    for (int16_t i = 0; i < plan.outer; i = add16(i, 1))
        put_member(f, i, plan.outer, plan.outer_phase, plan.outer_radius, d.cx, d.cy);
}

// The places (seg9:0x496a-0x5047): at least one, then more while fewer than 5 and more than 2
// of the budget remain.
void make_places(World& w, shell::Rng& rng, PlacesWork& f, int16_t budget) {
    f.remaining = budget;
    w.w9344 = 0;  // [BYTES seg9:0x4963]
    f.members_made = 0;
    do {
        const int16_t q = w.w9344;
        const RingPlan plan = plan_rings(w, rng, f);
        PlaceDraft& d = draft(f, q);
        d.members = plan.members;  // [BYTES seg9:0x4bfc-0x4c0e]
        d.outer = plan.outer;
        d.spacing = plan.outer_radius >= plan.radius ? plan.outer_radius : plan.radius;  // [BYTES seg9:0x4c12-0x4c35]
        choose_centre(w, rng, f, q);
        put_rings(w, f, q, plan);
        f.remaining = sub16(f.remaining, add16(plan.outer, plan.members));  // [BYTES seg9:0x502f]
        w.w9344 = add16(w.w9344, 1);
    } while (w.w9344 < kMaxPlaces && f.remaining > 2);  // [BYTES seg9:0x503b-0x5047]
}

// ---- members to records (seg9:0x504b-0x5866)

// Which source fills which ring (seg9:0x504b-0x5204): the blocks first, then gun class 0, then
// gun class 1, a whole ring at a time in place order; a source whose count a first ring met
// hands that place's second ring to the next source with a count. The stationary byte is not
// looked at: a moving class 1 still takes rings.
Taken assign_sources(World& w, PlacesWork& f) {
    Taken taken;
    int16_t state = kBetweenPlaces;
    int16_t c = 0;
    const int16_t blocks = w.categories[kBlocksCategory];
    if (blocks != 0) {  // [BYTES seg9:0x5083]
        do {
            PlaceDraft& d = draft(f, c);
            d.source = kFromBlocks;
            state = kSecondRingPending;
            taken.blocks = add16(taken.blocks, d.members);
            if (taken.blocks < blocks) {
                if (d.outer > 0) {
                    taken.blocks = add16(taken.blocks, d.outer);
                    d.outer_source = kFromBlocks;
                }
                c = add16(c, 1);
                state = kBetweenPlaces;
            }
        } while (taken.blocks < blocks && c < w.w9344);  // [BYTES seg9:0x50d6-0x50e6]
    }
    if (taken.blocks < blocks) taken.blocks = blocks;  // [BYTES seg9:0x50e8-0x50f5]
    for (std::size_t k = 0; k < 2; ++k) {
        const int16_t count = w.w4ee0[k];
        if (count == 0) continue;  // [BYTES seg9:0x518a]
        const auto source = static_cast<int16_t>(kFromGuns0 + static_cast<int16_t>(k));
        taken.guns[k] = 0;
        if (state == kSecondRingPending) {  // [BYTES seg9:0x5199-0x51c2]
            PlaceDraft& d = draft(f, c);
            if (d.outer > 0) {
                taken.guns[k] = d.outer;
                d.outer_source = source;
            }
            c = add16(c, 1);
            state = kBetweenPlaces;
        }
        while (taken.guns[k] < count && c < w.w9344) {  // [BYTES seg9:0x5101-0x515f]
            PlaceDraft& d = draft(f, c);
            state = kSecondRingPending;
            d.source = source;
            taken.guns[k] = add16(taken.guns[k], d.members);
            if (taken.guns[k] >= count) break;
            if (d.outer > 0) {
                taken.guns[k] = add16(taken.guns[k], d.outer);
                d.outer_source = source;
            }
            state = kBetweenPlaces;
            c = add16(c, 1);
        }
        if (taken.guns[k] < count) taken.guns[k] = count;  // [BYTES seg9:0x5161-0x5175]
    }
    return taken;  // seg9:0x51dd-0x5204 clamps again, to no effect
}

// The raises and the pool's growth (seg9:0x5206-0x52fc): a source that took more records than
// its count raises the count and the directory bytes (DGROUP:0x4ee4 stays, so the raised blocks
// take block class DGROUP:0x4eea in the placement); pool 8 grows to 2g plus every taken record,
// new records zero, old ones kept (GlobalReAlloc with GMEM_ZEROINIT).
void raise_counts(World& w, const Taken& taken) {
    DirRecord& dir = w.dir();
    const int16_t total = add16(add16(add16(add16(w.gates, w.gates), taken.guns[1]), taken.guns[0]), taken.blocks);
    if (taken.blocks > w.categories[kBlocksCategory]) {  // [BYTES seg9:0x521a-0x5248]
        dir.set_byte(kDirBlocks, taken.blocks);
        w.categories[kBlocksCategory] = taken.blocks;
        dir.set_byte(kDirBlockCount, taken.blocks);
    }
    for (std::size_t k = 0; k < 2; ++k) {  // [BYTES seg9:0x524d-0x52b7]
        if (taken.guns[k] <= w.w4ee0[k]) continue;
        w.w4ee0[k] = taken.guns[k];
        dir.set_byte(kDirGunCount + k, taken.guns[k]);
        const auto both = static_cast<std::uint8_t>(static_cast<std::uint8_t>(taken.guns[1]) +
                                                    static_cast<std::uint8_t>(taken.guns[0]));  // 8-bit add
        dir.set_byte(kDirGuns, both);
        w.categories[kGunsCategory] = dir.sbyte(kDirGuns);  // `cbw` [BYTES seg9:0x52aa]
    }
    if (total > w.pools.allocated(kPoolGatePosts)) {  // signed [BYTES seg9:0x52b9-0x52fc]
        w.pools.set_in_use(kPoolGatePosts, total);
        w.pools.resize(kPoolGatePosts, total);
    }
}

// A member's record k: x, y and the side table's angle. A record past pool 8's storage or past
// the 80-entry side table (the class table DGROUP:0x4d90 in the original) drops the store and
// logs once [DESIGN ADR 0016 decision 2] [BYTES seg9:0x535c seg9:0x540e seg9:0x54cc
// seg9:0x55ce seg9:0x56cf seg9:0x57e1].
void store_member(World& w, int16_t k, const RingMember& m) {
    if (k >= 0 && k < w.pools.records(kPoolGatePosts)) {
        ObjectRecord& r = w.pools.rec(kPoolGatePosts, k);
        r.x = m.x;
        r.y = m.y;
    } else {
        guard_todo(g_once_record, "special places: a ring member past pool 8", "seg9:0x533b");
    }
    if (k >= 0 && k < kPool8Max)
        HazardEntry(w.pool8[static_cast<std::size_t>(k)]).angle() = shl16(m.degrees, 3);
    else
        guard_todo(g_once_side_table, "special places: a member angle past side-table entry 79", "seg9:0x535c");
}

// The first record of a ring of `source` at the cursors' state: 2g + blocks, 2g + DGROUP:0x933e
// + class 0's, 2g + DGROUP:0x933e + DGROUP:0x4ee0 + class 1's (the raised counts).
int16_t ring_base(const World& w, int16_t source, const Cursors& cur) {
    const int16_t posts = add16(w.gates, w.gates);
    if (source == kFromBlocks) return add16(posts, cur.blocks);
    if (source == kFromGuns0) return add16(add16(posts, cur.guns0), w.categories[kBlocksCategory]);
    return add16(add16(add16(posts, cur.guns1), w.categories[kBlocksCategory]), w.w4ee0[0]);
}

// One ring's copy: entry e's first, the members in generation order, its end. Each member
// steps the blocks' cursor or class 0's; class 1's rings step class 0's cursor too and read
// their own, which stays 0, so a class-1 ring has first = end and all its members write one
// record, the last member winning (a fault kept: [BYTES seg9:0x565f seg9:0x56d7 seg9:0x5771
// seg9:0x57e9]). No class-0 ring follows a class-1 ring, so the stray steps change nothing.
SpecialPlace& copy_ring(World& w, PlacesWork& f, Cursors& cur, int16_t source, int16_t count) {
    SpecialPlace& e = entry_for_write(w, f, f.entry, "seg9:0x588e");
    e.first = ring_base(w, source, cur);
    for (int16_t i = 0; count > i; i = add16(i, 1)) {
        const int16_t j = f.members_made;
        const RingMember m = j >= 0 && j < kHeldMembers ? f.member[static_cast<std::size_t>(j)] : RingMember{};
        store_member(w, ring_base(w, source, cur), m);
        f.members_made = add16(f.members_made, 1);
        if (source == kFromBlocks)
            cur.blocks = add16(cur.blocks, 1);
        else
            cur.guns0 = add16(cur.guns0, 1);  // also for class 1 [BYTES seg9:0x56d7 seg9:0x57e9]
    }
    e.end = ring_base(w, source, cur);
    return e;
}

// A gun class's first ring: type 1 when its place has a second ring (L >= 3) and L < 7, else 2
// when L < 2, else 0 [BYTES seg9:0x5504-0x553d seg9:0x570b-0x5744].
int16_t gun_first_ring_type(const World& w, const PlaceDraft& d) {
    if (d.outer != 0 && w.score_level < 7) return kPlaceGuardQuiet;
    if (w.score_level < 2) return kPlaceFaceOut;
    return kPlaceGuard;
}

// A gun class's second ring: type 2 below level 8; from level 8 one rand() % L (T1 for class 0,
// T2 for class 1): below 4 gives 2, else 0 [BYTES seg9:0x5606-0x5632 seg9:0x581d-0x5849].
int16_t gun_second_ring_type(const World& w, shell::Rng& rng, const char* address) {
    if (w.score_level < 8) return kPlaceFaceOut;
    const int16_t t = rand_mod_word(rng, w.score_level, address);
    return t < 4 ? kPlaceFaceOut : kPlaceGuard;
}

// Entry e's type and place index, then the next entry.
void close_entry(PlacesWork& f, SpecialPlace& e, int16_t type, int16_t q) {
    e.type = type;  // +0x8 the type
    e.icon = q;     // +0x6 the place, the icon the fire permission tests [BYTES seg9:0x5396]
    f.entry = add16(f.entry, 1);
}

// The copy loop (seg9:0x5300-0x5866): for each place, the rings in the order blocks (first,
// second), class 0 (first, second), class 1 (first, second); blocks' rings get types 0 and 2.
void copy_members(World& w, shell::Rng& rng, PlacesWork& f) {
    Cursors cur;
    f.members_made = 0;  // [BYTES seg9:0x5300-0x5314]
    f.entry = 0;
    for (int16_t q = 0; q < w.w9344; q = add16(q, 1)) {
        const PlaceDraft& d = draft(f, q);
        if (d.source == kFromBlocks) {
            SpecialPlace& e = copy_ring(w, f, cur, kFromBlocks, d.members);
            close_entry(f, e, kPlaceGuard, q);
        }
        if (d.outer_source == kFromBlocks) {
            SpecialPlace& e = copy_ring(w, f, cur, kFromBlocks, d.outer);
            close_entry(f, e, kPlaceFaceOut, q);
        }
        for (int16_t source : {static_cast<int16_t>(kFromGuns0), static_cast<int16_t>(kFromGuns1)}) {
            if (d.source == source) {
                SpecialPlace& e = copy_ring(w, f, cur, source, d.members);
                close_entry(f, e, gun_first_ring_type(w, d), q);
            }
            if (d.outer_source == source) {
                SpecialPlace& e = copy_ring(w, f, cur, source, d.outer);
                const int16_t type = gun_second_ring_type(w, rng, source == kFromGuns0 ? "seg9:0x560d" : "seg9:0x5824");
                close_entry(f, e, type, q);
            }
        }
    }
}

// ---- the trim and the cap (seg9:0x589b-0x5ad5)

// A dropped ring's records come off the directory's counts only (bytes, wrapping).
void take_back(DirRecord& dir, int16_t source, int16_t count) {
    const auto n = static_cast<std::uint8_t>(count);
    const auto less = [&dir, n](std::size_t off) { dir.set_byte(off, static_cast<std::uint8_t>(dir.byte(off) - n)); };
    if (source == kFromBlocks) {
        less(kDirBlocks);
        less(kDirBlockCount);
    } else if (source == kFromGuns0 || source == kFromGuns1) {
        less(kDirGuns);
        less(source == kFromGuns0 ? kDirGunCount : kDirGunCount + 1);
    }
}

// While 2g plus every member of the counted places is above 40, the last place goes: one entry
// for its first ring and one more when it had a second ring, also when that ring had no source
// and so no entry (the previous place then loses its last entry from the count). Only the
// directory bytes and the counts of places and entries change: the records keep their ring
// positions and the placement treats them as free hazards [BYTES seg9:0x589b-0x5a2e].
void trim_places(World& w, PlacesWork& f) {
    DirRecord& dir = w.dir();
    for (;;) {
        int16_t total = add16(w.gates, w.gates);
        for (int16_t q = 0; q < w.w9344 && q < kMaxPlaces; q = add16(q, 1))
            total = add16(total, add16(draft(f, q).outer, draft(f, q).members));
        if (total <= kPool8Cap) return;
        if (w.w9344 <= 0 || w.w9344 > kMaxPlaces) {  // 2g <= 8 keeps the first place
            guard_todo(g_once_trim, "special places: trim with no place to drop [DESIGN ADR 0016 decision 4]", "seg9:0x58dc");
            return;
        }
        const PlaceDraft& last = draft(f, sub16(w.w9344, 1));
        f.entry = sub16(f.entry, 1);  // [BYTES seg9:0x58d4]
        take_back(dir, last.source, last.members);
        if (last.outer != 0) {
            f.entry = sub16(f.entry, 1);  // [BYTES seg9:0x5984]
            take_back(dir, last.outer_source, last.outer);
        }
        w.w9344 = sub16(w.w9344, 1);
    }
}

// The cap (seg9:0x5a32-0x5ad5): an allocated pool 8 above 40 loses the excess from the gun
// classes (class 1 when it holds more than the excess, else class 0, which can go negative) or
// else from the blocks (DGROUP:0x4ee4 and DGROUP:0x933e, which can go negative); then both pool-8
// counts are 40 and the block keeps its size.
void cap_pool8(World& w) {
    const int16_t allocated = w.pools.allocated(kPoolGatePosts);
    if (allocated <= kPool8Cap) return;
    DirRecord& dir = w.dir();
    const int16_t ex = sub16(allocated, kPool8Cap);
    int16_t& guns = w.categories[kGunsCategory];
    if (ex < guns) {
        guns = sub16(guns, ex);
        dir.set_byte(kDirGuns, guns);
        if (ex < w.w4ee0[1]) {
            w.w4ee0[1] = sub16(w.w4ee0[1], ex);
            dir.set_byte(kDirGunCount + 1, w.w4ee0[1]);
        } else {
            w.w4ee0[0] = sub16(w.w4ee0[0], ex);
            dir.set_byte(kDirGunCount, w.w4ee0[0]);
        }
    } else {
        w.w4ee4[0] = sub16(w.w4ee4[0], ex);
        dir.set_byte(kDirBlockCount, w.w4ee4[0]);
        int16_t& blocks = w.categories[kBlocksCategory];
        blocks = sub16(blocks, ex);
        dir.set_byte(kDirBlocks, blocks);
    }
    w.pools.set_in_use(kPoolGatePosts, kPool8Cap);
    w.pools.set_allocated(kPoolGatePosts, kPool8Cap);  // no GlobalReAlloc [BYTES seg9:0x5acf-0x5ad5]
}

// ---- the formation mover (seg12:0x7006)

// sin128 / cos128 of a8 in 1/8 degree, interpolated between whole degrees: v(d) + (f·(v(d + 1)
// - v(d)))/8 with d = a8 sar 3 and f = a8 % 8, 32-bit [BYTES seg12:0x70a0-0x716a].
int32_t interpolated(std::int16_t (*v)(std::int16_t), int16_t a8) {
    const int16_t d = sar16(a8, 3);
    const int32_t at = v(d);
    const int32_t next = v(add16(d, 1));
    const int32_t f = imod16(a8, 8);
    return add32(at, div32_or_zero(mul32(f, sub32(next, at)), 8));
}

// Member k of entry pl: the angle steps by the rate and wraps once each way (`jns`, then
// `cmp 0xb40; jle`), then x, y, vx and vy [BYTES seg12:0x7076-0x722f]. A record outside pool
// 8's storage or the 80-entry side table reads 0 and its stores are dropped [DESIGN ADR 0016
// decision 2].
void move_member(World& w, const SpecialPlace& pl, int16_t k) {
    const bool in_table = k >= 0 && k < kPool8Max;
    const bool in_pool = k >= 0 && k < w.pools.records(kPoolGatePosts);
    if (!in_table || !in_pool)
        guard_todo(g_once_mover_record, "formation mover: a member past pool 8 or its side table", "seg12:0x707d");
    int16_t a8 = add16(in_table ? HazardEntryView(w.pool8[static_cast<std::size_t>(k)]).angle() : int16_t{0}, pl.rate);
    if (a8 < 0) a8 = add16(a8, kTurn);
    if (a8 > kTurn) a8 = sub16(a8, kTurn);
    if (in_table) HazardEntry(w.pool8[static_cast<std::size_t>(k)]).angle() = a8;
    const int32_t s = interpolated(sin128, a8);
    const int32_t c = interpolated(cos128, a8);
    const int32_t radius = pl.radius;  // entry +0x4, the unshrunk R [BYTES seg12:0x713e seg12:0x719c]
    const int32_t rate = pl.rate;
    if (!in_pool) return;
    ObjectRecord& r = w.pools.rec(kPoolGatePosts, k);
    r.x = add16(lo16(div32_or_zero(mul32(c, radius), 128)), pl.x);
    r.y = add16(lo16(div32_or_zero(mul32(s, radius), 128)), pl.y);
    // vx = ((R·rate)·s) / -82000 with R·rate a 16 x 16 `imul`; vy = ((c·R)·rate) / 82000.
    r.vx = lo16(div32_or_zero(mul32(mul32(radius, rate), s), -kVelocityScale));
    r.vy = lo16(div32_or_zero(mul32(mul32(c, radius), rate), kVelocityScale));
    if (r.y > world_units()) r.y = sub16(r.y, world_units());  // y first [BYTES seg12:0x7218-0x722f]
    else if (r.y < 0) r.y = add16(r.y, world_units());
    if (r.x > world_units()) r.x = sub16(r.x, world_units());  // [BYTES seg12:0x7032-0x705d]
    else if (r.x < 0) r.x = add16(r.x, world_units());
}

// The pool-0 record `icon`'s state, for the fire permission's "alive" test.
int16_t icon_state(const World& w, int16_t icon) {
    if (icon < w.pools.records(kPoolIcons)) return w.pools.rec(kPoolIcons, icon).state;
    guard_todo(g_once_icon, "fire permission: an icon past pool 0", "seg12:0x6f18");
    return 0;  // a zeroed scratch record [DESIGN ADR 0016 decision 2]
}

}  // namespace

// ---- the entries

SpecialPlace place_at(const World& w, int p) {
    if (p >= 0 && p < kPlaceEntries) return w.places[static_cast<std::size_t>(p)];
    guard_todo(g_once_entry, "special places: a place entry past the table of 10", "seg9:0x4677");
    return SpecialPlace{};
}

std::int16_t place_of_record(const World& w, int k) {
    std::int16_t found = -1;
    for (std::int16_t p = 0; p < w.w9344; p = add16(p, 1)) {
        const SpecialPlace pl = place_at(w, p);
        if (pl.first <= k && k < pl.end) found = p;
    }
    return found;
}

PlacesViewCopy make_special_places(World& w, shell::Rng& rng) {
    PlacesWork f;
    const int16_t budget = place_budget(w, rng);
    f.entry = 0;  // [BYTES seg9:0x4913]
    if (budget != 0) {  // n = 0 goes straight to the trim [BYTES seg9:0x493a]
        make_places(w, rng, f, budget);
        const Taken taken = assign_sources(w, f);
        raise_counts(w, taken);
        copy_members(w, rng, f);
    }
    trim_places(w, f);
    cap_pool8(w);
    save_places(w, f.entry);
    return f.view;
}

void save_places(World& w, std::int16_t count) {
    DirRecord& dir = w.dir();
    for (std::size_t p = 0; p < static_cast<std::size_t>(kPlaceEntries); ++p) {
        const SpecialPlace& e = w.places[p];
        dir.set_byte(kDirPlaceFirst + p, e.first);
        dir.set_byte(kDirPlaceEnd + p, e.end);
        dir.set_byte(kDirPlaceRadius + p, idiv16(e.radius, kRadiusUnit));  // `cwd; idiv` [BYTES seg9:0x5b1d-0x5b27]
        dir.set_byte(kDirPlaceIcon + p, e.icon);
        dir.set_byte(kDirPlaceType + p, e.type);
        dir.set_word(kDirPlaceCentre + 4 * p, e.x);
        dir.set_word(kDirPlaceCentre + 4 * p + 2, e.y);
        dir.set_byte(kDirPlaceRate + p, e.rate);
    }
    dir.set_byte(kDirPlaceCount, count);  // [BYTES seg9:0x5bbb-0x5bd2]
    w.w9344 = count;
}

void restore_places(World& w) {
    DirRecord& dir = w.dir();
    const std::int16_t allocated = w.pools.allocated(kPoolGatePosts);  // the previous load's count
    for (std::size_t p = 0; p < static_cast<std::size_t>(kPlaceEntries); ++p) {
        // The stale-count guard: the zero-extended first byte against DGROUP:0x92fc, signed; the
        // end byte goes first, then the first byte takes it [BYTES seg9:0x45a3-0x45ce].
        if (dir.byte(kDirPlaceFirst + p) > allocated) {
            dir.set_byte(kDirPlaceEnd + p, 0);
            dir.set_byte(kDirPlaceFirst + p, dir.byte(kDirPlaceEnd + p));
        }
        SpecialPlace& e = w.places[p];
        e.first = dir.sbyte(kDirPlaceFirst + p);  // `cbw` [BYTES seg9:0x45d3-0x4654]
        e.end = dir.sbyte(kDirPlaceEnd + p);
        e.radius = mul16(dir.sbyte(kDirPlaceRadius + p), kRadiusUnit);  // `mov al, 0x50; imul byte`
        e.icon = dir.sbyte(kDirPlaceIcon + p);
        e.type = dir.sbyte(kDirPlaceType + p);
        e.x = dir.word(kDirPlaceCentre + 4 * p);
        e.y = dir.word(kDirPlaceCentre + 4 * p + 2);
        e.rate = dir.sbyte(kDirPlaceRate + p);
    }
    w.w9344 = dir.sbyte(kDirPlaceCount);  // [BYTES seg9:0x4671-0x4677]
}

void move_places(World& w) {
    for (std::int16_t p = 0; p < w.w9344; p = add16(p, 1)) {  // [BYTES seg12:0x7232-0x724a]
        const SpecialPlace pl = place_at(w, p);
        for (std::int16_t k = pl.first; pl.end > k; k = add16(k, 1)) move_member(w, pl, k);  // `jg`
    }
}

bool may_fire(World& w, int r, shell::Rng& rng, const ToScreen& to_screen) {
    // Entry and record r; past the table or the pool they read zero [DESIGN ADR 0016 decision 2].
    Pool8Entry entry{};
    ObjectRecord rec{};
    if (r >= 0 && r < kPool8Max && r < w.pools.records(kPoolGatePosts)) {
        entry = w.pool8[static_cast<std::size_t>(r)];
        rec = w.pools.rec(kPoolGatePosts, r);
    } else {
        guard_todo(g_once_fire_record, "fire permission: a record past pool 8", "seg12:0x6ee7");
    }
    const std::int16_t p = HazardEntryView(entry).place();
    if (p == -1) return true;  // outside a place [BYTES seg12:0x6eeb-0x6ef2]
    const SpecialPlace pl = place_at(w, p);
    const bool alive = pl.icon >= 0 && pl.icon < kIcons && icon_state(w, pl.icon) == 0;  // [BYTES seg12:0x6f01-0x6f24]
    const Point16 centre = to_screen ? to_screen(pl.x, pl.y) : Point16{};  // seg8:0x29ea [BYTES seg12:0x6f3f]
    const std::int16_t dx = sub16(centre.x, rec.scr_x);
    const std::int16_t dy = sub16(centre.y, rec.scr_y);
    if (pl.type == kPlaceGuard && !alive) {
        // This draw changes no result: both ways end in 1 below (a fault kept) [BYTES
        // seg12:0x6f77-0x6f95 seg12:0x6fef-0x6ff3].
        const std::int16_t draw = static_cast<std::int16_t>(shell::rand_mod(rng, 25));
        const std::int16_t gate = add16(add16(idiv16(w.score_level, 3), w.detail), 2);
        if (gate > draw) return true;
    }
    // The heading DGROUP:0x1050 + 4·frame; a frame outside 0 ... 15 reads 0 [DESIGN ADR 0016
    // decision 2]. The products keep their low words (`imul` then `add cx, ax`).
    std::int16_t hx = 0;
    std::int16_t hy = 0;
    if (rec.frame >= 0 && rec.frame < kHeadings) {
        hx = heading_dx(rec.frame);
        hy = heading_dy(rec.frame);
    } else {
        guard_todo(g_once_heading, "fire permission: a heading outside 0 ... 15", "seg12:0x6fab");
    }
    const std::int16_t dot = add16(mul16(hx, dx), mul16(hy, dy));
    if ((pl.type == kPlaceGuardQuiet || pl.type == kPlaceGuard) && dot < 0 && alive) return false;  // [BYTES seg12:0x6fc6-0x6fe0]
    if (pl.type != kPlaceFaceOut && !alive) return true;  // [BYTES seg12:0x6fe8-0x6ff3]
    return dot <= 0;  // [BYTES seg12:0x6ff5-0x6ffb]
}

}  // namespace is::world
