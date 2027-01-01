#include "world/invariants.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <tuple>
#include <utility>

#include "world/collide.h"
#include "world/defenders.h"
#include "world/missile.h"
#include "world/race_course.h"
#include "world/race_state.h"
#include "world/record_checks.h"
#include "world/view.h"
#include "world/world.h"

namespace is::world {

namespace {

// ---- where the original keeps the words, for the texts
constexpr int kDgLinkSlots = 0x65cc;  // + 0x20·k; end A, the held object, is its first word
constexpr int kLinkSlotSize = 0x20;
constexpr int kLinkEndB = 4;  // of a slot
constexpr int kDgPlayRect = 0x1d30;  // left, top, right, bottom
constexpr int kDgPlayMode = 0x9134;
constexpr int kDgIconsLeft = 0x91fc;
constexpr int kDgGates = 0x9318;
constexpr int kDgRosterLast = 0x931a;
constexpr int kDgPlayerRoster = 0x931c;
constexpr int kDgCourse = 0x9322;
constexpr int kDgDefenderUnits = 0x932e;
constexpr int kDgEffectCount = 0x9430;
constexpr int kDgLastEffect = 0x9434;
constexpr int kDgSmokeCount = 0x9456;
constexpr int kDgDirectory = 0x94a2;
constexpr int kDgServedShip = 0x952e;
constexpr int kDgAmbulanceState = 0x9e49;

// The words of a race (races.md "Notation", "The three state bytes"; race_state.h).
constexpr int kDgCountdown = 0x186a;
constexpr int kDgWallHitFlag = 0x1c08;  // + 2i
constexpr int kDgFinishLineDrawn = 0x1c2c;
constexpr int kDgPassages = 0x3d4c;
constexpr int kDgTankGoal = 0x8e34;  // + 2i
constexpr int kDgHandicap = 0x8e3c;  // + 2i
constexpr int kDgDifficulty = 0x94a8;
constexpr int kDgOpponent = 0x94aa;
constexpr int kDgCentresUnset = 0x9496;
constexpr int kDgPlace = 0x9684;
constexpr int kDgCrossing = 0x9e70;        // + 4i
constexpr int kDgCrossingBefore = 0x9e80;  // + 4i
constexpr int kDgLaps = 0x9ea0;
constexpr int kDgFlags = 0x9ea2;
constexpr int kDgWalls = 0x9ea4;
constexpr int kDgGuns = 0x9ea6;
constexpr int kDgStarted = 0x9eb4;
constexpr int kDgPhase = 0x9eb5;

// ---- the texts

std::string hex(int v) {
    std::array<char, 8> digits{};
    const std::to_chars_result end =
        std::to_chars(digits.data(), digits.data() + digits.size(), static_cast<unsigned>(v), 16);
    return "0x" + std::string(digits.data(), end.ptr);
}
std::string dgroup(int address) { return "DGROUP:" + hex(address); }
std::string object_word(std::size_t offset) { return "object word +" + hex(static_cast<int>(offset)); }
std::string ship_word(std::size_t offset) { return "ship word +" + hex(static_cast<int>(offset)); }
std::string pair_text(int pool, int rec) { return "(" + std::to_string(pool) + ", " + std::to_string(rec) + ")"; }

struct Range {
    int low = 0, high = 0;
    constexpr bool holds(int v) const { return v >= low && v <= high; }
};
std::string outside(const std::string& where, int value, Range r) {
    return where + " is " + std::to_string(value) + ", outside " + std::to_string(r.low) + " ... " + std::to_string(r.high);
}

Breach breach(std::string what) { return Breach{"", -1, -1, std::move(what)}; }
Breach breach_at(int pool, int rec, std::string what) { return Breach{"", pool, rec, std::move(what)}; }

// A single word of DGROUP against its range.
std::optional<Breach> word_outside(int address, int value, Range r) {
    if (r.holds(value)) return std::nullopt;
    return breach(outside(dgroup(address), value, r));
}

// ---- what the conditions run over

// The records a loop over the pool runs through, i < in use, as far as the storage goes.
int looped_records(const Pools& p, int pool) { return std::clamp<int>(p.in_use(pool), 0, p.records(pool)); }
// The ships of the wave, 0 ... DGROUP:0x9316, as far as the table goes.
int ships_of(const World& w) { return std::clamp(w.last_ship + 1, 0, kShipCount); }
// The pools whose records are drawn on the radar, hit and destroyed. The gate centres (12) have no
// routines, and pool 13 is empty.
constexpr std::array<int, 13> kPoolsWithRoutines = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, kPoolShips};

// ---- the conditions, in the order of the list below

// A pool's allocated count DGROUP:0x92ec + 2p lies within its block: each resize gives the block
// max(count, 1) records [BYTES seg9:0x2600-0x2619 seg14:0xa46-0xa61 seg7:0x52f5]. The cap of pool 8
// lowers the count and leaves the block [BYTES seg9:0x5acf-0x5ad5].
// Pool 2 is the exception: the briefing entry writes the count again behind the load that sized the
// block, and with one or two icons left it can come out higher (defenders.md 1.2). The launch refuses
// a record past the block (defenders.cpp). Both writers store 8 records for each unit of
// DGROUP:0x932e [BYTES seg9:0x24dc-0x24e3 seg9:0x5e64-0x5ee4], which is what is checked there.
std::optional<Breach> pool_storage(const World& w) {
    const Pools& p = w.pools;
    for (int pool = 0; pool < kStartupPools; ++pool) {
        const int allocated = p.allocated(pool);
        const int address = kDgPoolAllocated + 2 * pool;
        if (pool == kPoolDefenders) {
            const int wanted = shl16(w.pool2_units, 3);
            if (allocated == wanted) continue;
            return breach(dgroup(address) + " is " + std::to_string(allocated) + ", not 8 x " + dgroup(kDgDefenderUnits) +
                          " = " + std::to_string(wanted));
        }
        if (auto b = word_outside(address, allocated, {0, p.records(pool)})) return b;
    }
    return std::nullopt;
}

// A pool's in-use count DGROUP:0x9406 + 2p, the bound of every loop over the pool, lies within the
// allocated count and the block. Its writers set it with the allocated count, one past a record they
// have just made sure of, or by the recount seg7:0x2080, which walks down from the allocated count
// [BYTES seg9:0x24b5-0x257e seg11:0x7d41 seg13:0x1488 seg7:0x2cb6 seg7:0x20f6-0x211b]. The clamp of the
// 1500 ms tick, which would repair another value, is seg7:0x1090.
std::optional<Breach> pool_in_use(const World& w) {
    const Pools& p = w.pools;
    for (int pool = 0; pool < kStartupPools; ++pool) {
        const Range r{0, std::min<int>(p.allocated(pool), p.records(pool))};
        if (auto b = word_outside(kDgPoolInUse + 2 * pool, p.in_use(pool), r)) return b;
    }
    return std::nullopt;
}

// The wave has 1 to 8 ships, DGROUP:0x9316 is the last one's index, the ship pool holds as many
// records, and the player's is one of them. The ship set-up seg14:0x0 writes both pool counts beside
// the word [BYTES seg14:0xa23 seg14:0xa2f seg14:0xa33], and the recount passes over pool 14 [BYTES
// seg7:0x208d-0x20cd]. The player is ship 0 at the placement and then, after a perspective shift, one of
// 0 ... DGROUP:0x9316 [BYTES seg14:0x243 seg11:0xaf23-0xaf29 seg11:0xaff5].
std::optional<Breach> ship_count(const World& w) {
    if (auto b = word_outside(kDgLastShip, w.last_ship, {0, kShipCount - 1})) return b;
    const int in_use = w.pools.in_use(kPoolShips);
    if (in_use != w.last_ship + 1)
        return breach(dgroup(kDgPoolInUse + 2 * kPoolShips) + " is " + std::to_string(in_use) + ", not " + dgroup(kDgLastShip) +
                      " + 1 = " + std::to_string(w.last_ship + 1));
    return word_outside(kDgPlayer, w.player, {0, w.last_ship});
}

// The roles of the pools: ships 14, the radar's first pool 0, or 1 in Demon's Gate, the balls 5, the
// rocks 3 [BYTES seg9:0x22c2-0x22d6 seg9:0x2581-0x2588]. The Inner Demon game has roles of its own
// [BYTES seg18:0x973-0x985].
std::optional<Breach> pool_roles(const World& w) {
    if (w.inner_demon != 0) return std::nullopt;
    const PoolRoles& r = w.roles;
    if (auto b = word_outside(kDgShipPool, r.ships, {kPoolShips, kPoolShips})) return b;
    if (auto b = word_outside(kDgRadarFirstPool, r.radar_first, {0, 1})) return b;
    if (auto b = word_outside(kDgPool5Role, r.pool5, {kPool5, kPool5})) return b;
    return word_outside(kDgRockPool, r.rocks, {kPoolRocks, kPoolRocks});
}

// A ship whose words about a rope may differ from the link slots. A call-in that finds the wave full adds none: with
// seven ships for the player's own team, and with eight for any (roster_build.cpp add_other_teams leaves out the
// ninth, which the original writes past the ship table). It then builds the last ship anew, also one in play, and
// brings it in at a gate with -1 in its words +0x32 and +0x36 and no look at the slots, which is a fault of the
// original [BYTES seg14:0x6b4-0x6b8 seg14:0x797-0x79b seg14:0xb66-0xb73 seg13:0xb498 seg13:0xb4a7]. A rope that
// it held or hung on keeps its slot until it breaks or its other end lets go; meanwhile the ship may take another.
// No ship leaves the count before the next set-up, so it is ship 6 or 7.
bool may_have_come_again(int pool, int rec) { return pool == kPoolShips && rec >= kShipCount - 2; }

// A link slot is free at both ends or at none, and the holder of a taken one, end B, is a record that
// holds end A: its words +0x36/+0x38 are end A's pool and record, (10, k) while the hook of slot k
// flies [BYTES seg11:0x9a34-0x9a63 seg12:0x3703-0x3722]. The stores of -1 come in pairs, the slot's with
// the holder's: the release, the steal, the miss, the two breaks and the placement [BYTES
// seg11:0x9cc9-0x9cef seg12:0x363c-0x3644 seg12:0x3749-0x3751 seg12:0x387d-0x3885 seg8:0x2052-0x205a
// seg9:0x66dd-0x66e1 seg9:0x68e9]; a ship called in starts with -1 too [BYTES seg13:0xb4a7], which leaves a
// slot behind when it is the last ship over again (may_have_come_again). A user that holds something lets go in
// place of a second throw [BYTES seg11:0x9527], so no two slots have one other holder.
std::optional<Breach> link_slots(const World& w) {
    for (int k = 0; k < kLinkSlots; ++k) {
        const LinkSlot& l = w.links[ix(k)];
        if (l.pool_a == -1 && l.pool_b == -1) continue;
        const int address = kDgLinkSlots + kLinkSlotSize * k;
        if (l.pool_a == -1 || l.pool_b == -1)
            return breach_at(kPool10, k, dgroup(address) + " is " + std::to_string(l.pool_a) + " and " + dgroup(address + kLinkEndB) + " is " + std::to_string(l.pool_b) + ", one end free and one taken");
        if (l.pool_a == kPool10 && l.rec_a != k)
            return breach_at(kPool10, k, "the hook in flight of slot " + std::to_string(k) + " is record " + std::to_string(l.rec_a));
        if (!rec_ok(w.pools, l.pool_b, l.rec_b))
            return breach_at(kPool10, k, dgroup(address + kLinkEndB) + " names the holder " + pair_text(l.pool_b, l.rec_b) + ", which no pool has");
        const ObjectRecord& holder = w.pools.rec(l.pool_b, l.rec_b);
        if ((holder.held_pool != l.pool_a || holder.held_rec != l.rec_a) && !may_have_come_again(l.pool_b, l.rec_b))
            return breach_at(l.pool_b, l.rec_b,
                             "the holder of slot " + std::to_string(k) + " holds " + pair_text(holder.held_pool, holder.held_rec) + " in " + object_word(offsetof(ObjectRecord, held_pool)) + ", the slot " + pair_text(l.pool_a, l.rec_a));
    }
    return std::nullopt;
}

// The tether seen from the held object T: slot and object name each other. The attach stores the holder in
// T's words +0x32/+0x34 and the slot in its byte +0x30, and the hook of slot k is record k of pool 10, with
// the holder in the same words [BYTES seg12:0x36c7-0x36ec seg11:0x9a16-0x9a24 seg11:0x9a34-0x9a3d]. The
// release, the steal, the break and the end of a dead tether store -1 in T's word +0x32 with the slot's [BYTES
// seg11:0x9cb7 seg12:0x3615 seg8:0x202b seg12:0x3860], and a new record starts with it [BYTES seg9:0x68df
// seg7:0x2936 seg7:0x53cf seg7:0x584a seg13:0x145b seg13:0xb498]. A hook that misses is out of play. An object
// in play whose word is not -1 is towed by the integrator, which takes the slot of its byte +0x30 [BYTES
// seg8:0x1ba0-0x1baf seg8:0x1e60]: without a slot it would be towed by a rope that nobody holds.
std::optional<Breach> held_ends(const World& w) {
    for (int k = 0; k < kLinkSlots; ++k) {
        const LinkSlot& l = w.links[ix(k)];
        if (l.pool_a == -1) continue;
        if (!rec_ok(w.pools, l.pool_a, l.rec_a))
            return breach_at(kPool10, k, dgroup(kDgLinkSlots + kLinkSlotSize * k) + " names the held object " + pair_text(l.pool_a, l.rec_a) + ", which no pool has");
        const ObjectRecord& held = w.pools.rec(l.pool_a, l.rec_a);
        if ((held.owner_pool != l.pool_b || held.owner_rec != l.rec_b) && !may_have_come_again(l.pool_a, l.rec_a))
            return breach_at(l.pool_a, l.rec_a,
                             "the object that slot " + std::to_string(k) + " holds has the holder " + pair_text(held.owner_pool, held.owner_rec) + " in " + object_word(offsetof(ObjectRecord, owner_pool)) + ", the slot " + pair_text(l.pool_b, l.rec_b));
    }
    for (int pool = 0; pool < kStartupPools; ++pool) {
        const int n = looped_records(w.pools, pool);
        for (int i = 0; i < n; ++i) {
            const ObjectRecord& o = w.pools.rec(pool, i);
            if (o.state != 0 || o.owner_pool == -1) continue;
            const int k = pool == kPool10 ? i : o.held_slot;
            const bool holds = k >= 0 && k < kLinkSlots && w.links[ix(k)].pool_a == pool && w.links[ix(k)].rec_a == i;
            if (!holds)
                return breach_at(pool, i, "held by " + pair_text(o.owner_pool, o.owner_rec) + " in slot " + std::to_string(k) + ", which does not hold it");
        }
    }
    return std::nullopt;
}

// Whether id is a routine that a record can have in the slot; every routine is a constant of
// world.h, the ships' two of collide.h [DESIGN ADR 0013].
bool is_damage_routine(std::uint32_t id) {
    switch (id) {
    case kDamageIcon:
    case kDamageGeneric:
    case kDamageRock:
    case kDamagePool2:
    case kDamagePool4:
    case kDamagePool5:
    case kDamagePool7:
    case kDamageShip: return true;
    default: return false;
    }
}
bool is_radar_routine(std::uint32_t id) {
    return id == kRadarDot || id == kRadarSmall || id == kRadarBig || id == kRadarShip;
}
// None for the icons, the defenders, the rocks, the balls and the gate posts.
bool is_destroy_routine(std::uint32_t id) {
    return id == 0 || id == kDestroyGeneric || id == kDestroyPickup || id == kDestroyPool11 || id == kDestroyShip;
}

std::string routine_text(std::size_t offset, std::uint32_t id) {
    return "object word +" + hex(static_cast<int>(offset)) + " is seg" + std::to_string(id >> 16) + ":" +
           hex(static_cast<int>(id & 0xffffu)) + ", no routine of that slot";
}

// A record in play has its routines: the wave set-up's templates give them to every allocated record,
// and what grows a pool gives them to the new one (structs.md "Radar callbacks", "Callbacks of the ship
// pool", world.md "Record templates") [BYTES seg10:0xb94 seg9:0x10d4 seg14:0x212a-0x2158]. Without its
// damage routine an object would take no harm, and nothing would say so.
std::optional<Breach> callbacks(const World& w) {
    const Pools& p = w.pools;
    for (const int pool : kPoolsWithRoutines) {
        const int n = looped_records(p, pool);
        for (int i = 0; i < n; ++i) {
            const ObjectRecord& o = p.rec(pool, i);
            if (o.state != 0) continue;
            const std::uint32_t damage = o.on_damage.get(), radar = o.radar_draw.get(), destroy = o.on_destroy.get();
            if (!is_damage_routine(damage)) return breach_at(pool, i, routine_text(offsetof(ObjectRecord, on_damage), damage));
            if (!is_radar_routine(radar)) return breach_at(pool, i, routine_text(offsetof(ObjectRecord, radar_draw), radar));
            if (!is_destroy_routine(destroy)) return breach_at(pool, i, routine_text(offsetof(ObjectRecord, on_destroy), destroy));
        }
    }
    return std::nullopt;
}

// The health of a ship's four systems, 0 ... 101: a hit lowers it and stops at 0 [BYTES seg8:0x4aeb-0x4b1c]
// (core.md "Damage to a ship" step 10); the ship set-up reads the roster's byte or writes 100 [BYTES
// seg14:0x1775-0x179b seg14:0x1ae4]; auto-repair stops above 81 [BYTES seg11:0x1db0-0x1e41]; the
// ambulance adds 2 below 100, so an odd value ends at 101 [BYTES seg16:0x14f0-0x1543 seg16:0x1630-0x1672].
std::optional<Breach> ship_systems(const World& w) {
    constexpr Range kHealth{0, 101};
    for (int i = 0; i < ships_of(w); ++i) {
        const ShipRecord& s = w.ships[ix(i)];
        const std::array<int, 4> healths = {s.engine_health, s.gun_health, s.thruster_health, s.special_health};
        for (std::size_t k = 0; k < healths.size(); ++k)
            if (!kHealth.holds(healths[k]))
                return breach_at(kPoolShips, i, outside(ship_word(offsetof(ShipRecord, engine_health) + 2 * k), healths[k], kHealth));
    }
    return std::nullopt;
}

// The heading of a ship in play, the index of the 16-entry vector table DGROUP:0x1050 (world.md
// "Flight model"): each step of a turn wraps it [BYTES seg13:0x1051-0x105e seg4:0x0 seg11:0x592a], and an
// aim outside the table keeps the old one [BYTES seg13:0xf87-0xf93].
std::optional<Breach> ship_heading(const World& w) {
    constexpr Range kHeadings{0, 15};
    for (int i = 0; i < std::min(ships_of(w), w.pools.records(kPoolShips)); ++i) {
        const ObjectRecord& o = w.pools.rec(kPoolShips, i);
        if (o.state == 0 && !kHeadings.holds(o.frame))
            return breach_at(kPoolShips, i, outside(object_word(offsetof(ObjectRecord, frame)), o.frame, kHeadings));
    }
    return std::nullopt;
}

// A ship in play has a mass: the set-up gives it the design's strength, and the tick of every second that and a
// twentieth of the fuel [BYTES seg14:0x1e68 seg11:0x1cfe-0x1d26]. Thrust, brake, drag and the pull of a tether
// divide by it [BYTES seg11:0x6613 seg11:0x6894 seg8:0x22fb].
std::optional<Breach> ship_mass(const World& w) {
    for (int i = 0; i < std::min(ships_of(w), w.pools.records(kPoolShips)); ++i) {
        const ObjectRecord& o = w.pools.rec(kPoolShips, i);
        if (o.state == 0 && o.mass <= 0)
            return breach_at(kPoolShips, i, object_word(offsetof(ObjectRecord, mass)) + " is " + std::to_string(o.mass) + ", no mass of a ship");
    }
    return std::nullopt;
}

// A ship's word +0x4e names one of the eight design records, and its word +0xd6 a record of the roster,
// or none (-1) for an Enforcer [BYTES seg14:0xa90-0xb5e seg14:0x118d-0x1195 seg14:0x7d2-0x8b5]. The player's
// roster index DGROUP:0x931c is the word of the ship he flies: the placement, a perspective shift and
// the wave's end store them together [BYTES seg14:0x42c-0x450 seg11:0xb038-0xb042 seg9:0x2e8c].
std::optional<Breach> ship_indices(const World& w) {
    const Range designs{0, kShipCount - 1};
    const Range roster{-1, static_cast<int>(w.roster.size()) - 1};
    for (int i = 0; i < ships_of(w); ++i) {
        const ShipRecord& s = w.ships[ix(i)];
        if (!designs.holds(s.design_index))
            return breach_at(kPoolShips, i, outside(ship_word(offsetof(ShipRecord, design_index)), s.design_index, designs));
        if (!roster.holds(s.roster_index))
            return breach_at(kPoolShips, i, outside(ship_word(offsetof(ShipRecord, roster_index)), s.roster_index, roster));
    }
    if (!ship_ok(w.player)) return std::nullopt;  // ship_count has it
    const int of_ship = w.ships[ix(w.player)].roster_index;
    if (w.player_roster == of_ship) return std::nullopt;
    return breach_at(kPoolShips, w.player, dgroup(kDgPlayerRoster) + " is " + std::to_string(w.player_roster) + ", the player's " + ship_word(offsetof(ShipRecord, roster_index)) + " " + std::to_string(of_ship));
}

// The roster grows by a ship only while its highest index DGROUP:0x931a is at most 38 [BYTES seg14:0xdf0].
std::optional<Breach> roster_size(const World& w) {
    return word_outside(kDgRosterLast, static_cast<int>(w.roster.size()) - 1, {-1, kRosterMaxIndex});
}

// `PlayMode` is one of the five modes: no store of the original's writes another (pilots.md "PlayMode:
// every writer and the readers"). A value outside them in the INI is kept, as in the original.
std::optional<Breach> play_mode_word(const World& w) {
    return word_outside(kDgPlayMode, play_mode_int(w.play_mode), {play_mode_int(PlayMode::kAction), play_mode_int(PlayMode::kVirusedDemo)});
}

// The play rectangle DGROUP:0x1d30, which the drawing of the objects is cut to, lies in the view of the
// wave's Size (view.h view_span): whatever changes the client or the Size makes the rectangle again before
// the next frame [BYTES seg2:0xca4-0xd55] [DESIGN ADR 0006 decision 6].
std::optional<Breach> play_rectangle(const World& w) {
    const int left = view_margin(w.W, w.shift), top = view_margin(w.H, w.shift);
    const Range across{left, left + view_span(w.W, w.shift)}, down{top, top + view_span(w.H, w.shift)};
    const Rect16& r = w.play_rect;
    for (const auto& [offset, value, range] : {std::tuple{0, r.l, across}, {2, r.t, down}, {4, r.r, across}, {6, r.b, down}})
        if (std::optional<Breach> b = word_outside(kDgPlayRect + offset, value, range)) return b;
    return std::nullopt;
}

// The player's ship in play is on the screen: the view stands round it, and every frame looks what lies in the view's
// boxes, after the ship has come in and before anything moves [BYTES seg8:0x14-0x62 seg8:0x4e5d-0x4ebe seg7:0xb87-0xba2].
// A box that the view's arithmetic has thrown elsewhere holds nothing, and everything stands still on the screen. Not while
// the view flies from one ship to another or the ambulance has the ship, whose picture is its own then [BYTES
// seg8:0x4f4e-0x4f5a], and not before the wave's first frame.
std::optional<Breach> player_on_screen(const World& w) {
    if (w.frames == 0 || w.autopilot != 0 || w.served_ship == w.player || w.player < 0 || w.player >= ships_of(w) || !rec_ok(w.pools, kPoolShips, w.player)) return std::nullopt;
    const ObjectRecord& o = w.pools.rec(kPoolShips, w.player);
    if (o.state != 0 || o.mass == 0 || o.on_screen == 1) return std::nullopt;
    return breach_at(kPoolShips, w.player, object_word(offsetof(ObjectRecord, on_screen)) + " is " + std::to_string(o.on_screen) + " for the player's ship at " + pair_text(o.x, o.y));
}

// How far outside 0 ... 25600 a rock or a virus may stand between two frames. The integrator wraps it at
// every step, but the response to a collision puts it back to the point of contact on the screen by
// seg8:0x2bbe, which wraps the upper edge alone [BYTES seg8:0x2c3c-0x2c5d], and it stays there until its
// own mover's next turn. The step back is at most 2.9 times the sum of the two half extents, 344 for two
// big rocks [BYTES ISPACE.DLL seg2:0x389-0x514], and the pieces of a big rock start up to 120 units from
// it, without a wrap [BYTES seg7:0x5616-0x5632].
// Below 0 the point of contact can lie far off the screen: an object that has come into view stands at
// the parked point (-1000, -1000) until its own mover draws it, and after a jump of the view, as at the
// end of the ambulance's visit, one that has just left the screen can meet it there (world.md
// "Visibility pass") [BYTES seg8:0x4ed4-0x4f0a]. At Size 1 the point is (1000 + 44) x 8 units before the
// view's origin and at Size 2 about half of that: with the step back and the pieces below 9500. Above 25600
// the wrap leaves the step back and the pieces.
// At Size 0 the parked point is (1000 + 22) x 16 units before the view's origin, and 16 more for each pixel at
// which the view begins inside the play area (view.h view_margin). A hit there can pass the margin where the
// origin is small: the one breach that is no fault. The margin is not widened for it, because an object that a
// wrong conversion throws by the world's width comes to stand between it and -25600.
// The view is never wider or higher than the world [DESIGN ADR 0006 decision 6], so that the conversion to the
// screen puts every object into it and none a world's width beside it [BYTES seg8:0x2a2f-0x2a8f].
// A record that no longer wraps goes on by up to 40 units a frame and passes either margin.
constexpr int kMarginBelow = 10240;
constexpr int kMarginAbove = 2048;

// The rocks and the viruses stay in the world [BYTES seg8:0x1c09-0x1ca1]. Not in the Inner Demon game, which does
// not wrap [BYTES seg8:0x1c23].
std::optional<Breach> positions(const World& w) {
    if (w.inner_demon != 0) return std::nullopt;
    constexpr Range kWorld{-kMarginBelow, kWorldUnits + kMarginAbove};
    for (const int pool : {static_cast<int>(kPoolRocks), static_cast<int>(kPool9)}) {
        const int n = looped_records(w.pools, pool);
        for (int i = 0; i < n; ++i) {
            const ObjectRecord& o = w.pools.rec(pool, i);
            if (o.state != 0) continue;
            if (!kWorld.holds(o.x)) return breach_at(pool, i, outside(object_word(offsetof(ObjectRecord, x)), o.x, kWorld));
            if (!kWorld.holds(o.y)) return breach_at(pool, i, outside(object_word(offsetof(ObjectRecord, y)), o.y, kWorld));
        }
    }
    return std::nullopt;
}

// The ambulance's state is 0 ... 10 and the ship it serves one of the eight, or none (globals.md
// DGROUP:0x9e49, DGROUP:0x952e) [BYTES seg16:0xbf8-0xbfb seg16:0x8c1-0x8c7 seg9:0x5d4c-0x5d52].
std::optional<Breach> ambulance_words(const World& w) {
    if (auto b = word_outside(kDgAmbulanceState, w.amb_state, {0, 10})) return b;
    return word_outside(kDgServedShip, w.served_ship, {-1, kShipCount - 1});
}

// The counts whose tables have a fixed length: the icons left, recounted over the 8 records of pool 0
// [BYTES seg7:0x5a46-0x5a5f]; the highest effect entry the frame visits, of 45 [BYTES seg8:0x453b-0x4560
// seg12:0x28e9]; the gates, at most 4 [BYTES seg9:0x4496-0x44f8]; the gate posts and hazards, at most 80
// [BYTES seg9:0x2563]; the missiles, at most 10 [BYTES seg11:0x7c2b].
std::optional<Breach> counts(const World& w) {
    if (auto b = word_outside(kDgIconsLeft, w.icons_b, {0, kIconRecords})) return b;
    if (auto b = word_outside(kDgLastEffect, w.last_effect, {0, kEffectCount - 1})) return b;
    if (auto b = word_outside(kDgGates, w.gates, {0, kMaxGates})) return b;
    if (auto b = word_outside(kDgPoolInUse + 2 * kPoolGatePosts, w.pools.in_use(kPoolGatePosts), {0, kPool8Max})) return b;
    return word_outside(kDgPoolInUse + 2 * kPoolMissiles, w.pools.in_use(kPoolMissiles), {0, kMissileSlots});
}

// The count of the live effect entries is not below their number, or the last of them would never end:
// the frame runs the effects only while the count is above 0 [BYTES seg7:0x977]. Every creator adds 1 for
// each entry it makes, an entry's end subtracts 1, and the placement clears both (globals.md
// DGROUP:0x9430). It can stand above the number, and above 45: with no free entry to move it to, a
// break-up, a spark and a defender's burst overwrite an entry in use and add their 1 all the same
// [BYTES seg7:0x2eca-0x2f6f seg8:0x9453 seg8:0x93d0].
std::optional<Breach> effect_count(const World& w) {
    const auto live = std::count_if(w.effects.begin(), w.effects.end(), [](const EffectEntry& e) { return e.frame != kEffectFree; });
    if (w.effect_count >= live) return std::nullopt;
    return breach(dgroup(kDgEffectCount) + " is " + std::to_string(w.effect_count) + ", below the " + std::to_string(live) +
                  " live entries of " + dgroup(kDgEffectTable));
}

// The count of the live smoke records is their number: the two makers of a puff add 1 for the record
// they take, its end subtracts 1, and the placement clears both (globals.md DGROUP:0x9456) [BYTES
// seg7:0x5c76 seg7:0x5df9 seg7:0x608b seg9:0x670a seg9:0x6747-0x675d].
std::optional<Breach> smoke_count(const World& w) {
    const auto live = std::count_if(w.smoke.begin(), w.smoke.end(), [](const SmokeRecord& s) { return s.counter != -1; });
    if (w.smoke_count == live) return std::nullopt;
    return breach(dgroup(kDgSmokeCount) + " is " + std::to_string(w.smoke_count) + ", not the " + std::to_string(live) +
                  " live records of " + dgroup(kDgSmokeTable));
}

// A ship's order is one that a routine gives (structs.md "The pilot's order words"): -1 to plan again,
// 0 none, the commands and the waits up to 0x0e, the Enforcers' 0x14 ... 0x17, and 0x3e to fight back.
bool is_order(int order) { return Range{-1, 0x0e}.holds(order) || Range{0x14, 0x17}.holds(order) || order == 0x3e; }

std::optional<Breach> order_word(const World& w) {
    for (int i = 0; i < ships_of(w); ++i) {
        const int order = w.ships[ix(i)].order;
        if (!is_order(order))
            return breach_at(kPoolShips, i, ship_word(offsetof(ShipRecord, order)) + " is " + std::to_string(order) + ", no order");
    }
    return std::nullopt;
}

// The wave's directory has its record: Enter finds or adds it, and the wave writes into it to its end
// (nav.md; formats.md "Directory records") [BYTES seg6:0x36f3 seg6:0x3791 seg9:0x4663].
std::optional<Breach> directory_record(const World& w) {
    return word_outside(kDgDirectory, w.record, {0, static_cast<int>(w.records.size()) - 1});
}

// ---- a race (races.md)

// A value of the word that is none of those that the original's writers store.
std::optional<Breach> none_of(int address, int value, std::initializer_list<int> values) {
    if (std::find(values.begin(), values.end(), value) != values.end()) return std::nullopt;
    std::string text = dgroup(address) + " is " + std::to_string(value) + ", none of";
    for (const int v : values) text += " " + std::to_string(v);
    return breach(std::move(text));
}

// The options of a race and the counts of its course. 1, 5 or 10 laps, or 0 when the INI's `RaceLaps` names no row of
// the box before the first race [BYTES seg6:0x3434-0x3444]; the two lists without a row in use give -1 [BYTES
// seg6:0x3392 seg6:0x33dc]. The counts are the course's, the guns' 0 where the course has none switched on [BYTES
// seg9:0x40fc-0x412c].
std::optional<Breach> race_course_words(const World& w) {
    if (w.kind != kRaceWave) return std::nullopt;
    const RaceState& r = w.race;
    if (auto b = word_outside(kDgCourse, r.course, {0, kCourses - 1})) return b;
    if (auto b = none_of(kDgLaps, r.laps, {0, 1, 5, 10})) return b;
    if (w.player_game != 0) {  // the demo takes `DDiff` from the INI as it stands [BYTES seg6:0x3267]
        if (auto b = word_outside(kDgDifficulty, r.difficulty, {-1, 2})) return b;
        if (auto b = word_outside(kDgOpponent, r.opponent, {-1, 5})) return b;
    }
    const RaceCourse& course = race_course(r.course);
    if (auto b = word_outside(kDgFlags, r.flags, {course.flags, course.flags})) return b;
    if (auto b = word_outside(kDgWalls, r.walls, {course.posts - course.flags, course.posts - course.flags})) return b;
    return none_of(kDgGuns, r.guns, {0, course.guns});
}

// The words of the race as a whole. The countdown stands at 17 from the gun on, and with a race that is set up it counts
// from 0: above 17 before the gun it would never start [BYTES seg11:0x4639-0x487c]. The place is counted from 1, by the
// race display alone, so that it may be an older race's, or 0 before the first [BYTES seg4:0x8b99-0x8c50]. The table of
// the passages has the entries of every lap, flag and ship, and entry 0 that nothing uses [BYTES seg9:0x4174-0x41aa].
std::optional<Breach> race_words(const World& w) {
    if (w.kind != kRaceWave) return std::nullopt;
    const RaceState& r = w.race;
    constexpr int kAtTheGun = 17;
    if (auto b = none_of(kDgPhase, r.phase, {kRaceRuns, kRaceOver, kRaceNotShown})) return b;
    if (auto b = none_of(kDgStarted, r.started, {0, 1})) return b;
    if (auto b = word_outside(kDgCountdown, r.countdown, {r.started != 0 ? kAtTheGun : 0, kAtTheGun})) return b;
    if (r.started != 0 && r.phase == kRaceNotShown) return breach(dgroup(kDgPhase) + " is 255 behind the gun");
    if (auto b = word_outside(kDgPlace, r.place, {0, kShipCount})) return b;
    if (auto b = none_of(kDgFinishLineDrawn, r.finish_line.drawn, {0, 1})) return b;
    if (auto b = none_of(kDgCentresUnset, r.centres_unset, {0, 1})) return b;
    const int entries = static_cast<int>(r.passages.size()), all = r.laps * r.flags * kShipCount + 1;
    if (entries == all) return std::nullopt;
    return breach(dgroup(kDgPassages) + " has " + std::to_string(entries) + " entries, not " + std::to_string(all));
}

// What the race keeps of each ship, once its first flag routine has run (races.md "Flags and laps"). Its next flag is
// one of the course, or 0xfe behind the race's end. The laps of a ship that races are l or -1 - l, and at its finish
// those of the race; a player who has finished comes to L + 1. Behind a computer ship's finish or the race's end the
// word is the thrust routine's speed limit as well, which has no bound of a race's [BYTES seg11:0x5c81-0x5d1b].
std::optional<Breach> race_ship_words(const World& w, int i) {
    const ShipRecord& s = w.ships[ix(i)];
    const RaceState& r = w.race;
    const auto of_ship = [i](std::optional<Breach> b) {
        if (b) b->pool = kPoolShips, b->rec = i;
        return b;
    };
    const Range flags{0, std::max(r.flags - 1, 0)}, laps{-1 - r.laps, r.laps + 1};
    if (!flags.holds(s.checkpoint) && s.checkpoint != kCheckpointOffCourse)
        return breach_at(kPoolShips, i, outside("ship byte +0x148", s.checkpoint, flags));
    if (w.pools.rec(kPoolShips, i).race_status == kRacing && r.phase == kRaceRuns && !laps.holds(s.laps))
        return breach_at(kPoolShips, i, outside(ship_word(offsetof(ShipRecord, laps)), s.laps, laps));
    // The tank of the course that a computer ship heads for [BYTES seg4:0x23ab-0x244c], and its handicap, one below the
    // race's base to three above it [BYTES seg4:0x20c8-0x2153 seg9:0x2599-0x25e3].
    if (auto b = of_ship(word_outside(kDgTankGoal + 2 * i, r.tank[ix(i)], {-1, race_course(r.course).tanks - 1}))) return b;
    if (auto b = of_ship(word_outside(kDgHandicap + 2 * i, r.handicap[ix(i)], {0, 6}))) return b;
    // The flag of its last hit on a wall, as a signed byte, of this race or of an older one on another course [BYTES
    // seg12:0x452e-0x458c]. The count beside it, DGROUP:0x1c10 + 2i, has no bound: nothing clears it at a wave's start,
    // so each race that a ship of this number loses by it takes it one up.
    if (auto b = of_ship(word_outside(kDgWallHitFlag + 2 * i, r.hit_flag[ix(i)], {-2, kMostFlags - 1}))) return b;
    // Its crossings of the line, the gun before the first, in their order. The gun writes them for the ships that stand in
    // line; the Interceptor of crime 8 comes later, and its words are an older race's [BYTES seg11:0x4842-0x487a].
    if (r.started == 0 || i > (w.handover.race - 1) % 4) return std::nullopt;
    if (r.crossing[ix(i)] > w.frames)
        return breach_at(kPoolShips, i, dgroup(kDgCrossing + 4 * i) + " is " + std::to_string(r.crossing[ix(i)]) + ", past the frame " + std::to_string(w.frames));
    if (r.crossing_before[ix(i)] > r.crossing[ix(i)])
        return breach_at(kPoolShips, i, dgroup(kDgCrossingBefore + 4 * i) + " is " + std::to_string(r.crossing_before[ix(i)]) + ", past " + dgroup(kDgCrossing + 4 * i) + " = " + std::to_string(r.crossing[ix(i)]));
    return std::nullopt;
}

std::optional<Breach> race_ships(const World& w) {
    if (w.kind != kRaceWave) return std::nullopt;
    for (int i = 0; i < std::min(ships_of(w), w.pools.records(kPoolShips)); ++i) {
        const ObjectRecord& o = w.pools.rec(kPoolShips, i);
        constexpr Range kStatus{kRacing, kFinished};
        if (!kStatus.holds(o.race_status))
            return breach_at(kPoolShips, i, outside(object_word(offsetof(ObjectRecord, race_status)), o.race_status, kStatus));
        if (w.ships[ix(i)].checkpoint == kCheckpointUnset) continue;  // as the set-up leaves it [BYTES seg14:0x15d8]
        if (std::optional<Breach> b = race_ship_words(w, i)) return b;
    }
    return std::nullopt;
}

// Nothing of a race's course moves: its flags and posts stand at the places of the table, behind the gate's posts
// [BYTES seg9:0x2268-0x22a9]. A destroyed one keeps its place, by which the walls stand [BYTES seg12:0x406b-0x40bb].
std::optional<Breach> race_posts(const World& w) {
    if (w.kind != kRaceWave) return std::nullopt;
    const RaceCourse& course = race_course(w.race.course);
    for (int k = 0; k < course.posts; ++k) {
        const int rec = 2 * w.gates + k;
        if (!rec_ok(w.pools, kPoolGatePosts, rec)) return breach("the course's post " + std::to_string(k) + " has no record");
        const ObjectRecord& o = w.pools.rec(kPoolGatePosts, rec);
        const CourseEntry& at = course.entry(k);
        if (o.x != at.x || o.y != at.y)
            return breach_at(kPoolGatePosts, rec, "the post stands at " + pair_text(o.x, o.y) + ", not at " + pair_text(at.x, at.y));
    }
    return std::nullopt;
}

// ---- a duel

// The gap between the posts of a duel's gate: it stands open at 1200, closes until it is below 80, which is 72, and opens
// until it is above 1200, each post by 8 units at a time [BYTES seg9:0x6501-0x6508 seg12:0x1776-0x1852] [ORACLE
// hazards-0003]. The open gate has no widest place: each further ship that goes through it or dies with no opponent left,
// the player's too, and each press of the cheat key '2' opens it by another step [BYTES seg12:0x24ea-0x2546
// seg16:0xa42-0xa9b seg11:0x73d0-0x73d7]. Gate 0 alone: the others of a directory that is a duel have the speeds of any
// wave.
std::optional<Breach> duel_gate(const World& w) {
    constexpr int kShutGap = 72;
    if (w.kind != kDuelWave || !rec_ok(w.pools, kPoolGatePosts, 1)) return std::nullopt;
    const ObjectRecord &left = w.pools.rec(kPoolGatePosts, 0), &right = w.pools.rec(kPoolGatePosts, 1);
    const int gap = right.x - right.extent - left.x;
    if (gap >= kShutGap) return std::nullopt;
    return breach_at(kPoolGatePosts, 1, "the gap of gate 0 is " + std::to_string(gap) + ", below " + std::to_string(kShutGap));
}

// The conditions, those first on which the later ones stand: the pools and their counts, the ships,
// the records, the single words.
struct Condition {
    const char* name = "";
    std::optional<Breach> (*check)(const World&) = nullptr;
    bool in_wave_only = false;
};
constexpr bool kAlways = false, kInWave = true;
constexpr std::array<Condition, 27> kConditions = {{
    {"pool-storage", pool_storage, kAlways},
    {"pool-in-use", pool_in_use, kAlways},
    {"ship-count", ship_count, kInWave},
    {"pool-roles", pool_roles, kAlways},
    {"link-slots", link_slots, kInWave},
    {"held-ends", held_ends, kInWave},
    {"callbacks", callbacks, kInWave},
    {"ship-systems", ship_systems, kInWave},
    {"ship-heading", ship_heading, kInWave},
    {"ship-mass", ship_mass, kInWave},
    {"ship-indices", ship_indices, kInWave},
    {"roster-size", roster_size, kAlways},
    {"play-mode", play_mode_word, kAlways},
    {"play-rectangle", play_rectangle, kInWave},
    {"player-on-screen", player_on_screen, kInWave},
    {"positions", positions, kInWave},
    {"ambulance", ambulance_words, kAlways},
    {"counts", counts, kAlways},
    {"effect-count", effect_count, kInWave},
    {"smoke-count", smoke_count, kInWave},
    {"order-word", order_word, kInWave},
    {"directory", directory_record, kInWave},
    {"race-course", race_course_words, kInWave},
    {"race", race_words, kInWave},
    {"race-ships", race_ships, kInWave},
    {"race-posts", race_posts, kInWave},
    {"duel-gate", duel_gate, kInWave},
}};

}  // namespace

std::optional<Breach> first_breach(const World& w, bool in_wave) {
    for (const Condition& c : kConditions) {
        if (c.in_wave_only && !in_wave) continue;
        std::optional<Breach> b = c.check(w);
        if (!b) continue;
        b->name = c.name;
        return b;
    }
    return std::nullopt;
}

std::string breach_text(const Breach& b) {
    std::string text = std::string(b.name) + ": ";
    if (b.pool != -1) text += "pool " + std::to_string(b.pool) + " record " + std::to_string(b.rec) + ": ";
    return text + b.what;
}

}  // namespace is::world
