// The wave's state: the part of the original's DGROUP that the wave set-up writes and the other
// wave routines read (docs/re/world.md "Wave set-up", docs/re/structs.md). One World lives for
// the whole game, as DGROUP does: pools keep their records across waves (GlobalReAlloc keeps the
// leading records), and the directory records keep what a revisit reads. Portable.
//
// Owners: the set-up (src/world/setup*) writes it; flight (B), drawing (C) and the movers (D)
// read and write the pools, the ship records and the counters through this header. Each field
// names its DGROUP address. Fields that no stage-2 routine reads beyond the set-up are kept
// where the set-up writes them, so that a later port has the original's values.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "base/guard.h"
#include "formats/icon_source.h"
#include "nav/dir_offsets.h"
#include "world/hazard_classes.h"
#include "world/hazard_guns.h"
#include "world/hazard_images.h"
#include "world/pilot.h"
#include "world/play_mode.h"
#include "world/rating.h"
#include "world/records.h"

namespace is::gfx {
class Surface;
}  // namespace is::gfx
namespace is::shell {
class Rng;  // shell/rng.h
}  // namespace is::shell

namespace is::world {

// ---- handler ids of the far-pointer slots (object +0x5e, +0x62, +0x66)
// A FarPtr slot holds handler(seg, off), the original routine's segment number and offset, so
// the dispatchers (B, C, D) switch on the routine the original would call [DESIGN ADR 0013].
constexpr std::uint32_t handler(int seg, std::uint16_t off) {
    return (static_cast<std::uint32_t>(seg) << 16) | off;
}
constexpr std::uint32_t kRadarDot = handler(11, 0x39d8);      // radar_draw seg11:0x39d8
constexpr std::uint32_t kRadarSmall = handler(11, 0x3914);    // radar_draw seg11:0x3914
constexpr std::uint32_t kRadarBig = handler(11, 0x3bae);      // radar_draw seg11:0x3bae
constexpr std::uint32_t kRadarShip = handler(11, 0x37a0);     // radar_draw seg11:0x37a0
constexpr std::uint32_t kDamageIcon = handler(7, 0x233c);     // on_damage seg7:0x233c
constexpr std::uint32_t kDamageGeneric = handler(7, 0x2652);  // on_damage seg7:0x2652
constexpr std::uint32_t kDamageRock = handler(7, 0x5090);     // on_damage seg7:0x5090
constexpr std::uint32_t kDamagePool2 = handler(8, 0x95f2);    // on_damage seg8:0x95f2
constexpr std::uint32_t kDamagePool4 = handler(12, 0xdc4);    // on_damage seg12:0xdc4
constexpr std::uint32_t kDamagePool5 = handler(7, 0x570a);    // on_damage seg7:0x570a, pool 5 [BYTES seg10:0x105a]
constexpr std::uint32_t kDamagePool7 = handler(16, 0x85e);    // on_damage seg16:0x85e
constexpr std::uint32_t kDestroyGeneric = handler(12, 0x274a);  // on_destroy seg12:0x274a
constexpr std::uint32_t kDestroyPickup = handler(7, 0x2e02);    // on_destroy seg7:0x2e02
constexpr std::uint32_t kDestroyPool11 = handler(12, 0x6a60);   // on_destroy seg12:0x6a60

// ---- the 0x297-byte directory record (formats.md "Directory records")
// The bytes of the current record DGROUP:0x69f4 + 0x297·DGROUP:0x94a2, as the set-up reads and
// writes them. The port keeps them in memory beside nav::Records, indexed by the same record
// number [DESIGN] (nav.md: the records are not saved yet).
constexpr std::size_t kDirRecordSize = 0x297;
struct DirRecord {
    std::array<std::uint8_t, kDirRecordSize> b{};
    // A new record: +0x1c0..+0x1c7 = 0xff [BYTES seg6:0x3788 seg6:0x3791].
    DirRecord() {
        for (int i = 0; i < 8; ++i) b[nav::kDirResidents + static_cast<std::size_t>(i)] = 0xff;
    }
    std::int8_t sbyte(std::size_t off) const { return static_cast<std::int8_t>(b[off]); }
    std::uint8_t byte(std::size_t off) const { return b[off]; }
    void set_byte(std::size_t off, int v) { b[off] = static_cast<std::uint8_t>(v); }
    std::int16_t word(std::size_t off) const {
        return to_i16(static_cast<std::uint32_t>(b[off] | (b[off + 1] << 8)));
    }
    void set_word(std::size_t off, int v) {
        b[off] = static_cast<std::uint8_t>(v);
        b[off + 1] = static_cast<std::uint8_t>(static_cast<unsigned>(v) >> 8);
    }
    std::uint32_t dword(std::size_t off) const {
        return static_cast<std::uint16_t>(word(off)) |
               (static_cast<std::uint32_t>(static_cast<std::uint16_t>(word(off + 2))) << 16);
    }
    void set_dword(std::size_t off, std::uint32_t v) {
        set_word(off, static_cast<int>(v & 0xffff));
        set_word(off + 2, static_cast<int>(v >> 16));
    }
    // +0x1e2 + n/8, bit n % 8: icon number n already taken [BYTES seg9:0xac4].
    bool icon_taken(int n) const {
        const int byte_ix = idiv16(static_cast<std::int16_t>(n), 8);  // (n + (n>>15 & 7)) >> 3
        const int bit = imod16(static_cast<std::int16_t>(n), 8);
        return (b[nav::kDirIconsTaken + static_cast<std::size_t>(byte_ix)] & (1u << (bit & 0x1f))) != 0;
    }
};

// seg8:0x285a (the DGROUP:0x9130 = 0 path): the distance from (x1, y1) to (x2, y2) in 1/8-unit
// cells across the world's wrap: dx = (x1 >> 3) - (x2 >> 3), moved by the world size when |dx|
// exceeds half of it (DGROUP:0x5a0 >> 1), the same for dy; then one Newton step of the square
// root from the estimate max + min / 2: ((dx^2 + dy^2) / e + e) / 2, 1 when e is 0. dx and dy
// are returned through the out parameters [BYTES seg8:0x285a].
std::int16_t distance_cells(std::int16_t x1, std::int16_t y1, std::int16_t x2, std::int16_t y2,
                            std::int16_t& dx, std::int16_t& dy, std::int16_t cells_x = kWorldCells,
                            std::int16_t cells_y = kWorldCells);

class World;
// seg3:0x65e's code-3 table test on pool-8 record rec: word DGROUP:0x3d6c + 0x34·rec (the kind,
// +0x1c of the side table) = 2, a gun class, and word DGROUP:0x3d5a + 0x34·rec (+0x0a, the
// weapon) > 0, so not a FAN (world.md "Key messages", "Suit test") [BYTES
// seg3:0x6a2-0x6b8]. The Y key's pool-8 targets.
bool targetable_hazard(const World& w, int rec);

// ---- the icon records DGROUP:0x57a8 + 0x23·s (world.md "Programs and icons")
struct IconRecord {
    // +0x00 DGROUP:0x57a8 + 0x23s: the passes left of the melt (from 80) or the burn (from 89), 0
    // for none and at activation [BYTES seg7:0x47b4 seg7:0x4ce0].
    std::int16_t effect_countdown = 0;
    std::int16_t flame_frame = 0;  // +0x02 DGROUP:0x57aa: 2 ... 11 while the icon burns, else 0 [BYTES seg7:0x4b39]
    std::int16_t number = 0;     // DGROUP:0x57ae: the global icon number, -1 when unused
    // The pool and record credited with the icon's destruction, read signed; 0xff for none and at
    // activation [BYTES seg7:0x5b21 seg7:0x5b39].
    std::uint8_t killer_pool = 0;  // +0x0a DGROUP:0x57b2
    std::uint8_t killer_rec = 0;   // +0x0b DGROUP:0x57b3
    std::string name;            // DGROUP:0x57b4: the found file name (8.3, at most 13 bytes)
    // +0x19 DGROUP:0x57c1: 1 once the icon has shattered, its picture then four quarters; cleared
    // at activation [BYTES seg7:0x2799 seg13:0x5f35].
    std::int16_t shattered = 0;
    // DGROUP:0x57c3 + k, bytes +0x1b ... +0x1e: the pool-1 record of fragment k after the shatter
    // seg7:0x2768 [BYTES seg7:0x2c84-0x2cb4].
    std::array<std::uint8_t, 4> fragment{};
    // DGROUP:0x57a4 + 0x23s (bytes +0x1f ... +0x22 of record s - 1): now + 4000 at a FIREBALL
    // ignition; no reader (s5-icons-verify.md claim 29) [BYTES seg7:0x4b49 seg7:0x45e5].
    std::uint32_t burn_until = 0;
};
constexpr int kIconRecords = 8;  // pool 0 holds 8 records [BYTES seg9:0x24b5]
constexpr std::int16_t kRaceWave = 6;  // World::kind of a race

// One 32x32 cell of the icon strip DGROUP:0x3a02 at (38·s + 6, 6) [BYTES seg9:0x1d2].
struct IconSlot {
    enum class Kind { kBlack,
                      kIcon,
                      kPlaceholder };
    Kind kind = Kind::kBlack;
    fmt::IconCell cell;  // kIcon: DrawIcon over black
    // kPlaceholder: seg9:0x352(dc, 38s + 6, flag, 32, 6, name) with the name cut by seg9:0x278.
    int flag = 0;
    std::string name;
};
using StripCell = IconSlot;
constexpr int kStripCell = 32, kStripGap = 6;  // 38·N + 6 wide, 44 high [BYTES seg10:0x5b3d]
// The strip x of slot s: 38·s + 6 [BYTES seg9:0x1d2].
constexpr int strip_x(int s) { return (kStripCell + kStripGap) * s + kStripGap; }

// ---- gates DGROUP:0x6678 + 0x1c·p (world.md "Gates")
struct Rect16 {
    std::int16_t l = 0, t = 0, r = 0, b = 0;
};
struct GateRecord {
    // The beam's screen position, the four words DGROUP:0x6670 + 0x1c·p ... 0x6676 before the
    // rectangle: last frame's (+0x6670, +0x6672) and this frame's (+0x6674, +0x6676), written by
    // seg12:0x1776 (work/analysis/m3/s4-draw.md 1.4) [BYTES seg12:0x1a21 seg12:0x1a35
    // seg12:0x1a97 seg12:0x1aa9]. The port's record starts at the rectangle; these four are
    // the port's own fields [DESIGN].
    std::int16_t old_beam_x = 0, old_beam_y = 0, beam_x = 0, beam_y = 0;
    Rect16 beam;               // +0x00 DGROUP:0x6678
    std::int16_t width = 0;    // +0x0a DGROUP:0x6682, 1200
    std::int16_t w0c = 0;      // +0x0c DGROUP:0x6684 [OPEN]
    std::int16_t min_width = 0;  // +0x0e DGROUP:0x6686, 80: the smallest gap between the posts, where a moving gate stops or turns (world.md "Moving gate")
    std::int16_t post = 0;     // +0x10 DGROUP:0x6688 = 2p
    std::int16_t speed = 0;    // +0x12 DGROUP:0x668a: how fast the gate opens (above 0) or closes (below 0), in steps of 8 units, 0 for a still gate; 1 for p = 1, 2 for p = 2 at the placement (world.md "Still gate", "Moving gate")
};
constexpr int kMaxGates = 4;  // DGROUP:0x9318 is at most 4 [BYTES seg9:0x4496-0x44f8]

// ---- the pool-8 side table DGROUP:0x3d50 + 0x34·k as its 0x1a words (hazards.md 3.3). Code
// names the fields through hazard_blocks.h HazardEntry (hazard_entry(w, k)): +0x0a the weapon,
// +0x1c the kind, +0x1e the image slot, +0x2e a place member's angle, +0x30 the class, +0x32
// the special place. The words stay addressable by offset for the ADR 0016 readers (the target
// display, the briefing's phases 8 and 9, the pilots' goal costs).
struct Pool8Entry {
    std::array<std::int16_t, 0x1a> w{};
    std::int16_t& at(int off) { return w[static_cast<std::size_t>(off / 2)]; }
    std::int16_t at(int off) const { return w[static_cast<std::size_t>(off / 2)]; }
};
constexpr int kPool8Max = 80;  // the pool-8 cap [BYTES seg9:0x2563]

// ---- the smoke table DGROUP:0x58bc + 0x14·k, k < 20 (work/analysis/m4/s5-effects.md 2.1,
// verified claims 35, 36). seg7:0x5e04 and seg8:0x124a index it from
// DGROUP:0x58bc with `imul bx, k, 0x14`; seg7:0x5b68 and seg7:0x5d6a fill +0x08 ... +0x10 of the
// same records [BYTES seg8:0x125c-0x1280 seg7:0x5e94-0x5ea8 seg7:0x5c8c-0x5c93 seg7:0x5dcc-0x5df9].
// The routines are src/world/smoke.h. Nothing resets +0x00 ... +0x06 or +0x12 between uses.
struct SmokeRecord {
    std::int16_t sx = 0, sy = 0;          // +0x00/+0x02 DGROUP:0x58bc: this draw's screen point (seg8:0x124a)
    std::int16_t old_x = 0, old_y = 0;    // +0x04/+0x06 DGROUP:0x58c0: the previous draw's, blacked
    std::int16_t x = 0, y = 0;            // +0x08/+0x0a DGROUP:0x58c4: world point
    std::int16_t vx = 0, vy = 0;          // +0x0c/+0x0e DGROUP:0x58c8: velocity per mover call
    std::int16_t counter = -1;            // +0x10 DGROUP:0x58cc: -1 free, 0 at the start, freed at 55
    std::int16_t drawn = 0;               // +0x12 DGROUP:0x58ce: 1 when the last call drew the puff
};
static_assert(sizeof(SmokeRecord) == 0x14, "smoke record 0x14");
constexpr int kSmokeRecords = 20;  // `cmp 0x14` in seg7:0x5b68, 0x5d6a, 0x5e04, seg9:0x6747 [BYTES seg7:0x5c80 seg9:0x675d]
constexpr std::uint16_t kDgSmokeTable = 0x58bc;
using SmokeRecords = std::array<SmokeRecord, kSmokeRecords>;

// ---- special places DGROUP:0x4f2c + 0x10·k, k < 10, DGROUP:0x9344 of them in use: rings of
// hazards round an icon (places.h; hazards.md 3.9) [BYTES seg9:0x3202 seg9:0x4896 seg9:0x10d4].
struct SpecialPlace {
    std::int16_t first = 0;   // +0x0 DGROUP:0x4f2c: first pool-8 record of the place
    std::int16_t end = 0;     // +0x2 DGROUP:0x4f2e: one past its last record
    std::int16_t radius = 0;  // +0x4 DGROUP:0x4f30
    std::int16_t icon = 0;    // +0x6 DGROUP:0x4f32: the place q, whose pool-0 icon the fire permission tests
    std::int16_t type = 0;    // +0x8 DGROUP:0x4f34: places.h PlaceType
    std::int16_t x = 0;       // +0xa DGROUP:0x4f36
    std::int16_t y = 0;       // +0xc DGROUP:0x4f38
    std::int16_t rate = 0;    // +0xe DGROUP:0x4f3a: the turn in 1/8 degree per second frame, signed
};

// The shot slots DGROUP:0x6098 (world.md "Update loop" step 4) are shots.h ShotState.

// A star of seg8:0x190e (DGROUP:0x2398 + 4k, colours DGROUP:0x2f04 + 4k, bytes
// DGROUP:0x91d4 + k, DGROUP:0x91e6 + k, DGROUP:0x91c2 + k) [BYTES seg8:0x190e].
struct Star {
    std::int16_t x = 0, y = 0;
    std::uint32_t colour = 0;  // 0x02bbggrr: palette-relative RGB(0xff, g, b) [BYTES seg8:0x190e]
    std::uint8_t speed = 0;    // DGROUP:0x91d4 + k: rand() % 3 + 1
    std::uint8_t phase = 0;    // DGROUP:0x91e6 + k: rand() % 40
    std::uint8_t on = 0;       // DGROUP:0x91c2 + k: 1
};

// A link slot of the 0x20-byte table DGROUP:0x65cc, DGROUP:0x9300 (the pool-10 allocated
// count, 3 from the load) of them (s4-draw.md 2.5) [BYTES seg12:0x3778 seg9:0x2508]. The link
// weapon that forms one is M4.
struct LinkSlot {
    std::int16_t pool_a = -1, rec_a = 0;  // DGROUP:0x65cc, 0x65ce: end A, pool -1 = none
    std::int16_t pool_b = -1, rec_b = 0;  // DGROUP:0x65d0, 0x65d2: end B
    std::int16_t flight_passes = 0;       // +0x08 DGROUP:0x65d4: the hook's flight count in passes, + 50 when it is far; above 41 it has missed [BYTES seg12:0x32ed seg12:0x333d]
    // ---- words +0x0a ... +0x0e (work/analysis/m4/s7-tether.md 1.1, tether.h)
    // +0x0a DGROUP:0x65d6: the weapon, 2 GRAPPLING HOOK or 15 HANDCUFFS [BYTES seg11:0x957a
    // seg8:0x1e6d seg13:0x74d]; +0x0c DGROUP:0x65d8: no instruction references it; +0x0e
    // DGROUP:0x65da: the hook's swing direction 0/1, toggled by the hit dispatcher and read by
    // seg8:0x1e32, zero at load and never reset [BYTES seg8:0x5f74 seg8:0x5f94 seg8:0x23ee].
    std::int16_t weapon = 0;
    std::int16_t w0c = 0;
    std::int16_t swing = 0;
    // ---- end of those words
    // DGROUP:0x65dc ... 0x65ea: the line's coordinate words, by offset (0x65dc + 2k).
    std::array<std::int16_t, 8> line{};
};
constexpr int kLinkSlots = 3;  // DGROUP:0x9300, pool 10's allocated count from the load [BYTES seg9:0x2508]

// A star of seg8:0x158a's moving pass is the Star above; its table and words:
//   the current count DGROUP:0x9152 (World::star_count), the wanted count DGROUP:0x9154
//   (World::star_wanted), Bright DGROUP:0x8ff2, the toggle DGROUP:0x6ae (s4-draw.md 2.1-2.2).

// ---- the missile table DGROUP:0x66e0 is records.h MissileSlot (Pools::missiles); the
// pod table DGROUP:0x8560 is EffectState::pods (effects.h).


// The values Enter hands to the wave set-up (nav.md "Values handed to the wave set-up").
struct WaveHandover {
    std::string directory;     // DGROUP:0x38c8 ("D:\GAMES\") or a built-in level's name
    std::int16_t demons_gate = 0;  // DGROUP:0x92e8
    std::int16_t race = 0;         // DGROUP:0x94e
    std::int16_t duel = 0;         // DGROUP:0x950
    std::int16_t difficulty = 0;   // DGROUP:0x94a8
    std::int16_t opponent = 0;     // DGROUP:0x94aa
    std::int16_t laps = 0;         // DGROUP:0x9ea0
};

// The selected weapon: the signed byte +0xb8 + word +0x18 (cbw), as seg13:0xc12, seg13:0xc95,
// seg11:0xacc5 and seg11:0x2a60 read it [BYTES seg13:0xc9e seg11:0xacc5]. A slot whose byte lies
// outside the 0x15a-byte record reads -1 [DESIGN: the port's one bound].
std::int8_t selected_weapon(const ShipRecord& s);

// Why the wave start shows the player's weapon picture anew: the wave is the first, or it is the first of a
// restored game, which keeps the weapon slot [BYTES seg9:0x6951-0x695e seg11:0xae9e].
enum class PictureDue : std::uint8_t { kNone,
                                       kFirstWave,
                                       kRestored };

// The state of the wave's modules that the World owns beside its fields (world_parts.h). It is only
// declared here, because the module headers include this one.
struct WorldParts;
struct WorldPartsDelete {
    void operator()(WorldParts* p) const noexcept;
};
std::unique_ptr<WorldParts, WorldPartsDelete> make_world_parts(World& w);

// No constructor written by hand, here or in WorldParts (base/make_zeroed.h).
class World {
public:
    World() = default;
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // Made with the World and alive as long: never null, reset or replaced.
    const std::unique_ptr<WorldParts, WorldPartsDelete> parts = make_world_parts(*this);

    // ---- objects
    Pools pools;              // DGROUP:0x1df8 with the counts DGROUP:0x92ec and DGROUP:0x9406
    PoolRoles roles;          // DGROUP:0x9324, 0x9326, 0x9328, 0x934a
    ShipTable ships{};        // DGROUP:0x7090
    EffectTable effects{};    // DGROUP:0x1e90
    std::int16_t player = 0;      // DGROUP:0x9646
    std::int16_t last_ship = 0;   // DGROUP:0x9316
    // The roster DGROUP:0x6e24 (the block DGROUP:0x95a4 of 0x7c-byte records, records.h
    // RosterRecord) and DGROUP:0x931c, the player's roster index (src/world/roster.h). The
    // highest index DGROUP:0x931a is roster.size() - 1: the port keeps the count in the vector,
    // so its writers (seg14:0x287 = 0, seg14:0xecd + 1, seg10:0x38d6 = 0 with the block freed,
    // seg6:0x967f from header +0x34) size the vector [DESIGN] (roster.h roster_last).
    // seg14:0x0 makes record 0 for the player when DGROUP:0x91f8 <= 1 [BYTES seg14:0x232-0x3f3].
    std::vector<RosterRecord> roster;
    std::int16_t player_roster = 0;  // DGROUP:0x931c [BYTES seg14:0x240 seg9:0x2e8c seg6:0x9d03 seg6:0x9663]
    // DGROUP:0x95b4: seg14:0x2300's best score, -1000 when no record matched; seg14:0xdd6 adds a
    // record only when it is above DGROUP:0x95b2 [BYTES seg14:0x317f seg14:0xde5-0xdec], the best
    // score of seg14:0x3274's search among the known ships (ships.md).
    std::int16_t known_ship_score = 0, new_ship_score = 0;
    // DGROUP:0x11aa, the Plus edition (shell/edition.h `plus`): 0 remaps the weapons through
    // word +0x36 of the weapon table (DGROUP:0x2f8a + 0x50·w) and lets seg14:0x455c reject ships
    // [BYTES seg14:0x33a seg14:0x16e5 seg14:0x4567].
    std::int16_t plus = 0;
    // The 10-byte arrays DGROUP:0xa14d and DGROUP:0xa157 (header +0x174, +0x17e), zeroed with the
    // player's fresh roster record [BYTES seg14:0x3fc-0x410].
    std::array<std::uint8_t, 10> crimes{}, crimes_served{};
    // The dwords DGROUP:0x8e08 + 4i = 1000000 at every seg14:0x1430(i) [BYTES seg14:0x155b] [OPEN: reader].
    std::array<std::uint32_t, 8> d8e08{};
    // The bytes DGROUP:0xa18f ... 0xa192 = 1 and DGROUP:0xa161 = 0xff that seg9:0xc06 sets on
    // every path [BYTES seg9:0xcd7 seg9:0xd33]. The shop's to-do flags DGROUP:0x953e ... 0x9563
    // it clears beside them live in purchases.h Shop (shop()) [DESIGN].
    std::array<std::uint8_t, 4> ba18f{};
    std::uint8_t arrest_crime = 0;
    // The design words seg13:0x33d6 reads, by design index (ship word +0x4e) [DESIGN: the port
    // has no 0xad-byte design table yet; the ship set-up fills the player's design 0].
    std::array<DesignRating, kShipCount> design_ratings{};

    // ---- hand-over and directory
    WaveHandover handover;
    std::int16_t added = 0;       // DGROUP:0x94b0: Enter added the directory's record
    std::int16_t record = 0;      // DGROUP:0x94a2: the current record's index
    std::vector<DirRecord> records;  // DGROUP:0x69f4, beside nav::Records
    DirRecord& dir() {
        if (records.size() <= static_cast<std::size_t>(record)) records.resize(static_cast<std::size_t>(record) + 1);
        return records[static_cast<std::size_t>(record)];
    }
    std::string program_path;     // DGROUP:0x8f7a, INI Path with its '\'
    std::int16_t drive_offset = 0;  // DGROUP:0x94ac

    // ---- settings the set-up reads
    std::int16_t size = 1;        // DGROUP:0x9156 Size
    std::int16_t shift = 3;       // DGROUP:0x9150 = 4 - Size
    std::int16_t W = 0;           // DGROUP:0x90ea
    std::int16_t H = 0;           // DGROUP:0x90ec
    std::int16_t detail = 3;      // DGROUP:0x9208 Detail
    std::int16_t complex = 0;     // DGROUP:0x8ff8 Complex
    std::int16_t meal = 0;        // DGROUP:0x9214: the meal of the time of day, 0 none ... 4; it picks
                                  // the fuel tank's picture (globals.md)
    std::int16_t small_rocks_aliased = 0;  // DGROUP:0x740: 1 once the Size rescale gave the
                                  // small-rock slots 8 and 9 the big rocks' unscaled images, so their
                                  // gap differs (globals.md, shell.md)
    // DGROUP:0x9134 PlayMode, the word's one home. It lasts from wave to wave: New Game's INI value
    // [BYTES seg10:0x847d] or the saved game's [BYTES seg6:0x972d], then what F12, a race, Demon's
    // Gate, a virus and a shift make of it (play_mode.h).
    PlayMode play_mode = PlayMode::kAction;
    std::int16_t player_game = 1; // DGROUP:0x95bc
    std::int16_t restored = 0;    // DGROUP:0x92e4: 1 from a restore to the end of the wave set-up
    // The placement's test at seg9:0x6951 (wave 1 or DGROUP:0x92e4 != 0) for its seg11:0xae94
    // and seg11:0x2f8c calls, kept for the wave start's port of them [DESIGN] [BYTES seg9:0x6951].
    PictureDue picture_due = PictureDue::kNone;
    // seg14:0xd1a's test for the player at the last placement (its local flag [bp-0x54], wave 1
    // or an argument != -1: roster.h purchase_due), so seg16:0x3784(i, 1) ran and with it
    // seg16:0x3468(i, 3)'s sheet build (world.md Ship sheets, Path; C067) [DESIGN: kept for the
    // drawing side's build at the briefing entry] [BYTES seg14:0xd1a seg14:0xd32 seg16:0x38d2].
    bool sheet_due = true;
    std::int16_t star_count = 0;  // DGROUP:0x9152, the stars in the table
    std::int16_t star_wanted = 0; // DGROUP:0x9154, the count by Detail (seg6:0xe36)
    std::int16_t star_base = 0;   // DGROUP:0x9154 before the port's first seg6:0xe36 [DESIGN]
    bool star_base_set = false;
    std::int16_t bright = 0;      // DGROUP:0x8ff2 INI `Bright` (seg8:0x1320's starfield) [OPEN]
    std::int16_t stars_toggle = 0;  // DGROUP:0x6ae, the stars' every-second-call toggle (0 in the image)
    // DGROUP:0x1d30 (left, top, right, bottom): seg2:0xca4's play rectangle, the clip region
    // DGROUP:0x12 and the stars' wrap (s4-draw.md 5) [BYTES seg2:0xd54].
    Rect16 play_rect;
    // DGROUP:0x1e5c: the player's cell inset by 2, written by seg7:0x1208 (DrawGlobals::
    // player_rect, copied here after each player draw by src/hud/wave_win32.cpp); the stars skip
    // it [BYTES seg8:0x17a0]. Zero until the player's sprite draws (M5).
    Rect16 player_cell;

    // ---- the generator and the counts (world.md "Difficulty inputs", "Pool counts")
    std::int16_t wave = 0;        // DGROUP:0x91f8, completed waves
    std::int16_t budget = 0;      // DGROUP:0x932a
    std::int16_t complex_class = 0;  // DGROUP:0x9000: 0, 0, 1, 2, 2 for Complex 0 ... 4 (globals.md)
    std::int16_t kind = 0;        // DGROUP:0x9320 wave kind (6 race, 7 duel)
    std::int16_t course = 0;      // DGROUP:0x9322
    std::int16_t opponents = 0;   // DGROUP:0x9338
    std::int16_t teammates = 0;   // DGROUP:0x9336, how many teammates the wave gets
    std::int16_t score_level = 0; // DGROUP:0x9334 (seg9:0x484c, from the rating DGROUP:0x5078)
    std::uint32_t rating = 0;     // DGROUP:0x5078, the rating (globals.md "Scoring")
    std::uint32_t score = 0;      // DGROUP:0x1e58, the score
    std::int16_t patrol_wanted = 0;  // DGROUP:0x932c: 1 when the wave gets a Patrol officer (ships.md)
    std::int16_t violence_class = 0;  // DGROUP:0x9332: 3 ... 0 for a violence score below 50, 180, 400
                                      // or above (globals.md)
    std::int16_t place_count = 0;  // DGROUP:0x9344, how many special places the wave has
    std::int16_t warrant = -1;    // DGROUP:0x9346: the Terminator warrant's roster index, -1 for none
    std::int16_t violence = 0;    // DGROUP:0x9432, the violence score
    std::int16_t crimes_session = 0;  // DGROUP:0x964a, the session's crime level
    std::int16_t races_won = 0;   // DGROUP:0x967c, the races the player won while icons were left (globals.md)
    std::int16_t w94ca = 0;       // DGROUP:0x94ca
    std::int16_t directory_icons = 0;  // DGROUP:0x94a6, the icons of the wave's directory (core.md)
    std::int16_t w93ac = 0;       // DGROUP:0x93ac
    std::int16_t wa1cd = 0;       // DGROUP:0xa1cd [OPEN meaning]
    std::int16_t wa1cf = 0;       // DGROUP:0xa1cf [OPEN meaning]
    std::array<std::uint8_t, 4> ba193{};  // bytes DGROUP:0xa193 ... 0xa196 [OPEN meaning]
    std::int16_t edition = 0;     // DGROUP:0x920c: -1 registered, 0 limited, 1 trial, 2 35-day, 3 none
    std::int16_t budget_spent = 0;  // DGROUP:0x992: the part of the wave budget DGROUP:0x932a already spent (world.md, ships.md)
    std::int16_t avenger_count = 0;  // DGROUP:0x994: the entries in use of avengers (globals.md, ships.md)
    // DGROUP:0x986 ... 0x990: the opening waves still to be given, one word per wave kind: [2], [3]
    // and [4] kinds 2, 3 and 4 (DGROUP:0x98a, 0x98c, 0x98e), [5] the number of kind-5 waves
    // (DGROUP:0x990); the first wave clears [0], and [1] (DGROUP:0x988) has no known use [OPEN]
    // (hazards.md 1.1).
    std::array<std::int16_t, 6> teaching_waves{};
    std::array<std::int16_t, 5> categories{};  // DGROUP:0x933a, 0x933c, 0x933e, 0x9340, 0x9342
    std::int16_t gates = 0;       // DGROUP:0x9318
    std::int16_t pool4 = 0;       // DGROUP:0x940e (= DGROUP:0x92f4)
    std::int16_t pool2_units = 0; // DGROUP:0x932e
    std::int16_t small_rocks = 0; // DGROUP:0x92ea
    // DGROUP:0x94e2: small rocks + big rocks + blocks + 2 (viruses + guns); computer ships fly
    // slower in a crowded wave (shell.md, pilots.md "The steer").
    std::int16_t crowding = 0;
    std::int16_t race_started = 0;  // DGROUP:0x9eb4 race started
    // The generator's hazard words (hazards.md 1.2): the two gun classes DGROUP:0x4ed4 / 0x4ed6
    // with their counts DGROUP:0x4ee0 / 0x4ee2, the two block classes DGROUP:0x4ee8 / 0x4eea with
    // their counts DGROUP:0x4ee4 / 0x4ee6. A pick that finds no class stores -1; the counts are
    // zeroed before the picks, the classes are not, so a wave without guns or blocks keeps the
    // classes of the last run that picked [BYTES seg9:0x40d1-0x40d8 seg9:0x42ae seg9:0x43ce].
    std::array<std::int16_t, 2> hazard_class{};  // DGROUP:0x4ed4, 0x4ed6: gun classes
    std::array<std::int16_t, 2> gun_counts{};     // DGROUP:0x4ee0, 0x4ee2: gun counts
    std::array<std::int16_t, 2> block_counts{};   // DGROUP:0x4ee4, 0x4ee6: block counts
    std::array<std::int16_t, 2> block_classes{};  // DGROUP:0x4ee8, 0x4eea: block classes
    std::array<std::int16_t, 24> killers{};       // DGROUP:0x4eec, 8 x 3: per team the roster indices of up to
                                                  // three that killed a member, -1 free (globals.md)
    std::array<std::int16_t, 8> avengers{};       // DGROUP:0x4f1c: -team, a roster record, or -120 once consumed
    std::array<std::uint8_t, 13> class_seen{};    // DGROUP:0x1822 + k: gun class k was picked before
    // The hazard class table DGROUP:0x4d90 + 0x14·k (hazard_classes.h): zero (BSS) until the
    // first state-1 load's seg10:0x2ffa fills rows 1-12 (setup.h state1_load), so a process's
    // first generator run finds no class [BYTES seg10:0xa7-0xb4].
    HazardClassTable classes{};
    // The hazard pictures' cache keys DGROUP:0x381a + 6s, s = 0x17 ... 0x1b (hazard_images.h):
    // BSS, zero at the process start and kept across waves and games.
    HazardImageKeys hazard_keys{};

    // ---- icons (world.md "Programs and icons")
    std::array<IconRecord, kIconRecords> icons{};  // DGROUP:0x57a8
    std::array<IconSlot, kIconRecords> strip{};    // DGROUP:0x3a02 cells
    std::int16_t icon_number = 0;   // DGROUP:0x9200
    std::int16_t icons_placed = 0;  // DGROUP:0x9202
    std::int16_t icon_limit = 8;    // DGROUP:0x9204
    std::int16_t icon_tries = 0;    // DGROUP:0x9206
    std::int16_t icons_a = 0;       // DGROUP:0x91fa
    std::int16_t icons_b = 0;       // DGROUP:0x91fc (the icon column exists while not 0)
    std::int16_t icons_c = 0;       // DGROUP:0x91fe (the briefing's and the column's rows)

    // ---- gates, pool-8 table, special places
    std::array<GateRecord, kMaxGates> gate{};
    // The pool-8 mover seg12:0x633e and the gate routine seg12:0x1776 (s4-draw.md 1.2, 1.4):
    std::int16_t beam_index = 0;  // DGROUP:0x9492, the beam brush index; 1 at the placement
    std::int16_t beam_step = 0;   // DGROUP:0x9494, its step; 1 at the placement [BYTES seg9:0x67f4]
    std::int16_t places_toggle = 0;  // DGROUP:0x1c32, seg12:0x7006's 0/1 toggle (0 in the image)
    std::int16_t block_brush_step = 1;  // DGROUP:0xd06, the step of block_brush, +1 or -1 (1 in the image)
    std::int16_t block_brush = 2;  // DGROUP:0xd08, the block brush index, 1 ... 5 and back (2 in the image)
    std::int16_t out_frame = 0;   // DGROUP:0x0d0a, the OUT sign's frame (0 in the image)
    std::uint32_t out_due = 0;    // DGROUP:0x1928, the OUT sign's 400 ms deadline (0 in the image)
    std::int16_t dust_mark_count = 0;  // DGROUP:0x94a0 = (Detail + 1) / 2 + 2, the marks' count
    // DGROUP:0x949a, 0x949c: a gun chose its target, a gun aimed in this pass; DGROUP:0x949e: 1 until
    // the first FAN of the pass has run (hazards.md).
    std::int16_t gun_retargeted = 0, gun_aimed = 0, no_fan_yet = 0;
    std::uint32_t gun_retarget_due = 0;  // DGROUP:0x6988 = now + 1000 when DGROUP:0x949a != 0
    std::uint32_t gun_aim_frame = 0;  // DGROUP:0x666c = frames + 3 or + 8 when DGROUP:0x949c != 0
    std::uint32_t wave_end_due = 0;  // DGROUP:0x1e80 = now + 1000 after the player's passage
    GunWords gun_words{};         // DGROUP:0xd16 and the FAN's dust marks DGROUP:0x6938 (hazard_guns.h)

    // ---- the wave end (src/world/wave_end.h). The pair orientation word (ADR
    // 0015) and DGROUP:0x9436 / 0x9438 are the collision words' (collide.h CollideGlobals
    // orientation, dB, dA), reset at the wave start by flight_hooks.h wave_started.
    // DGROUP:0x1e84, the death deadline of the wave case (seg7:0x6ac): = now at seg7:0x6f7,
    // now + 1500 at seg12:0x2ac1 (the player destroyed in a player game), now + 8000 at
    // seg16:0xacd; due → the history MessageBox and seg6:0x5d58 (shell.md "Wave deadlines").
    // The one store of DGROUP:0x1e84; the shell's state-9 case (seg7:0x1c5) reads it through
    // GameState::bind_scores_due (world/hooks.cpp install_world_hooks).
    std::uint32_t scores_due = 0;
    // DGROUP:0x93a4 = 1: the wave ends into the Hall of Justice (seg12:0x2472, seg12:0x24b1);
    // cleared at seg9:0x6111 [BYTES seg12:0x2472 seg12:0x24b1 seg9:0x6111].
    std::int16_t hall_of_justice = 0;
    // DGROUP:0x93b6: the roster index of the ship that wants the duel in Dodge City (string
    // 629), -1 for none; written by seg12:0x236a and seg9:0x65ab [BYTES seg12:0x236a].
    std::int16_t duel_challenger = -1;
    // DGROUP:0x93b2 = DGROUP:0x9332 at seg9:0x6d82, its only writer; no reader is known [OPEN].
    std::int16_t w93b2 = 0;
    // DGROUP:0x94c4 = 1 and DGROUP:0x9330 = 0 at seg9:0x6d8f / 0x6d95. DGROUP:0x94c4 is 1 while the
    // title's particle scene does not run (shell.md); the meaning of DGROUP:0x9330 is [OPEN].
    std::int16_t scene_off = 0, w9330 = 0;
    // DGROUP:0x9370 / DGROUP:0x9372: the player's captured (+0xd2) and destroyed (+0xd0)
    // counts at the wave start, copied by seg9:0x60bc [BYTES seg9:0x6514 seg9:0x651f].
    std::int16_t captured_at_start = 0, destroyed_at_start = 0;
    // The 8-entry hit history of seg8:0x81f8: frame#/10 of the hit (word DGROUP:0x937a + 2k,
    // the array hit_stamp below), pool (byte DGROUP:0x938a + k) and record (byte DGROUP:0x9392 + k);
    // entry 0 is the newest [BYTES seg8:0x820f seg8:0x8240 seg8:0x8246 seg8:0x824c].
    std::array<std::uint8_t, 8> hit_pool{}, hit_rec{};
    // DGROUP:0x58c, 1 when the command line has to be drawn again, and DGROUP:0x8630, its text
    // (command_line.h).
    std::int16_t command_line_changed = 0;
    std::string command_line;
    // The words of pool 6 that the vanish's end resets, DGROUP:0x66e4 / 0x66ec + 0x1c·rec, are the
    // missile entry's weapon and age (Pools::missile) [BYTES seg7:0x1983 seg7:0x1990].

    // ---- capture, scoring, weapons: the words they share
    // The missile table DGROUP:0x66e0 is Pools::missiles (records.h).
    // The pod table DGROUP:0x8560 is EffectState::pods (effects.h, death.h fill_pod);
    // CollideGlobals::pod_ship stands for its word +0x0a (`rec`), the ship a pod came from.
    // DGROUP:0x6038 + 2r: the icon of pool-1 record r, written by the shatter seg7:0x2768 and read
    // by seg13:0x5f49 [BYTES seg7:0x2c84-0x2cb4 seg13:0x5fb3]. The port keeps 64 [OPEN: the bound].
    std::array<std::int16_t, 64> fragment_icon{};
    // DGROUP:0x9604: the last capture's value (an icon's, or a pod's +0x02), in hundredths; the
    // messages 0x55 and 0x56 format it (seg6:0x1010) [BYTES seg13:0x1af5 seg13:0x1dcd seg3:0xe44].
    std::int16_t capture_value = 0;
    // DGROUP:0x9602: the defenders the last icon capture took over [BYTES seg13:0x1b5e seg13:0x1b97].
    std::int16_t capture_defenders = 0;
    // DGROUP:0x945c / DGROUP:0x945e: icons captured / destroyed over the whole game (seg7:0x5ae8;
    // globals.md, s3-save.md correction 7)
    // [BYTES seg7:0x5b0c seg7:0x5b3d]. The live-icon count DGROUP:0x91fc is icons_b.
    std::int16_t icons_captured = 0, icons_destroyed = 0;
    // DGROUP:0x9498 is Pools::bad_index_count (records.h): the capture's "value < 0" also counts there.
    // DGROUP:0x698c: the fuel tanks' respawn deadline (dword): now + 10000 at a tank touch
    // (seg13:0x1ce8), at a pool-4 destroy (seg12:0x279a) and when the spawner seg12:0x4f4e finds
    // no pending record (seg12:0x514e); the spawner respawns only once now > it, unsigned
    // (s2-capture-verify.md claim 33, CORRECTED) [BYTES seg13:0x1ce8 seg12:0x279a seg12:0x514e
    // seg12:0x5068-0x5074]. The spawner is the race's, not ported [OPEN M6] (tank.h);
    // capture.cpp and effects.cpp's seg12:0x274a both write this word.
    std::uint32_t tank_respawn_due = 0;
    // DGROUP:0x8ffe: the dissolve step, written as a word by seg6:0xdaa from `Detail` (3, 2, 1, 1),
    // read as a byte by seg7:0x3a42 and seg12:0xe5c (capture.h dissolve_step_for) [BYTES seg6:0xe41
    // seg6:0xe4f seg6:0xe5d seg7:0x3a63 seg12:0xe9f]. The star count DGROUP:0x9154 of the same
    // routine is star_wanted.
    std::int16_t dissolve_step = 0;
    // DGROUP:0x5018, the score the SCORE panel last drew, is src/hud/panels.h
    // Panels::State::score_shown [BYTES seg11:0x1bda seg11:0x4ff-0x50b].
    // DGROUP:0x8e28 (dword) = now at every weapon-system use (seg11:0xac86) and at the player's gun
    // (seg11:0x4ff1); DGROUP:0x9432 decays
    // faster 15 s after it (s2-missile.md 0, verified claim 7) [BYTES seg7:0x2190 seg7:0x21d1].
    std::uint32_t player_fired_time = 0;
    // DGROUP:0x9412: the pool-6 in-use count the launcher caps at 10 [BYTES seg11:0x7c2b]; the
    // pool's count lives in Pools (in_use(6)), this is the port's name for the same word when a
    // routine reads it as a global [DESIGN]: readers use pools.in_use(6).
    // The shot loop's words of the pass (DGROUP:0x594, 0x598, 0x5cc, 0x9136) are shots.h
    // ShotState's.
    // DGROUP:0x8690 (dword): when the Strategy player's ship may plan again, now + 7500 at a virused
    // capture of any ship (core.md) [BYTES seg13:0x19e4].
    std::uint32_t strategy_replan_at = 0;
    // DGROUP:0x1318: 1 after a pod of kind 2 (seg13:0x1d81); the effects read it (EffectWords).
    // DGROUP:0x94b2: the pod-2 touch sets DGROUP:0x913e = 1 while it is not 0 [BYTES seg13:0x1d95].
    std::int16_t w1318 = 0, w94b2 = 0;
    // The other words of the tick's deadline block seg7:0x5ce-0x6ac (wave_end.h): DGROUP:0x1e88, when
    // the ambulance visit starts or the other served ship is repaired (set by seg16:0x568);
    // DGROUP:0x951a, not 0 while the view pans or the computer flies the player's ship; DGROUP:0x9516,
    // not 0 for the demo that does not save and restore demogame.sav (formats.md); DGROUP:0xd26, 1
    // once the demo's Navigation pilot reached the last row (nav.md) [BYTES seg7:0x5ce seg7:0x5f3
    // seg7:0x646 seg7:0x67c].
    std::uint32_t visit_due = 0;
    std::int16_t autopilot = 0, demo_restore = 0, demo_pilot_done = 0;
    // ---- link slots (seg12:0x3778)
    std::array<LinkSlot, kLinkSlots> links{};
    std::array<Pool8Entry, kPool8Max> pool8{};
    // The entry hazard_blocks.h hazard_entry hands out for an index outside the 80, zeroed at each
    // such access; writes to it are lost [DESIGN ADR 0016 decision 2].
    Pool8Entry pool8_scratch{};
    std::array<SpecialPlace, 10> places{};
    // The computer pilots' DGROUP words World had no field for (pilot.h PilotGlobals): the
    // call-in deadlines DGROUP:0x1d0a / 0x1d0e / 0x1d12, DGROUP:0x8e2c, the estimate's outputs
    // DGROUP:0x9686 / 0x9688 / 0x968a, DGROUP:0x964c and the greed level DGROUP:0x967e. Their
    // one home; callin.h and roster_build.h read them through the program's links.
    // DGROUP:0x9648's home is relations.h ContactWords::crimes_wave.
    PilotGlobals pilot;
    // DGROUP:0x9742 + 0xad·n, design +0x70: the SHP name seg14:0x1b84 copies from MASTER.SHP +0x0a
    // [BYTES seg14:0x208f-0x209e]; seg3:0x1542 names a ship by it [BYTES seg3:0x1588-0x159c].
    std::array<std::string, kShipCount> design_names{};

    // ---- placement (world.md "Placement")
    std::int16_t placed = 0;      // DGROUP:0x93b0 latch
    std::uint32_t clock = 0;      // DGROUP:0x1e50 at the placement
    std::uint32_t frames = 0;     // DGROUP:0x1e68
    std::uint32_t defender_launch_due = 0;  // DGROUP:0x1e6c = clock + 10000
    std::int16_t burst_count = 0;  // DGROUP:0x9510, the step of the OverThruster's particle burst
    std::int16_t amb_state = 0;   // DGROUP:0x9e49: the ambulance's state 0 ... 10; 10 parked, 0 dispatched
                                  // (core.md "The ambulance")
    std::int16_t tank_mover_on = 0;  // DGROUP:0x9600: the frame runs the fuel tanks' mover
    std::int16_t entry_pending = 0;  // DGROUP:0x9140: a ship waits off the world to enter (world.md)

    // ---- wave start (world.md "Ships at wave start")
    std::vector<Star> stars;      // seg8:0x190e
    std::int16_t wave_event_pending = 0;  // DGROUP:0x913e: not 0 while the next 1500 ms tick is to call
                                          // seg18:0x5cec, the wave's event routine (world.md)
    std::int16_t info_mode = 0;   // DGROUP:0xa76, the left display: 2 target, 3 message, 4 frame rate
    std::int16_t seconds = 0;     // DGROUP:0x934e the wave's seconds (seg11:0x1f1e: frame# / 36; ESC needs > 2)

    // ---- further set-up state (src/world/setup*.cpp)
    std::int16_t strip_slots = 0;  // N of the strip seg10:0x5b30 created (the pool-0 in-use count)
    std::int16_t w9348 = 0;        // DGROUP:0x9348 (race)
    std::int16_t served_ship = -1;  // DGROUP:0x952e, the ship the ambulance is serving, -1 when idle
    // DGROUP:0x9ea2, 0x9ea4, 0x9ea6: the chosen race course's flags per lap, its blocks beside the
    // flags and its guns (globals.md, hazards.md).
    std::int16_t course_flags = 0, course_blocks = 0, course_guns = 0;
    std::int16_t effect_count = 0;  // DGROUP:0x9430 effects in use
    std::int16_t last_effect = 0;  // DGROUP:0x9434 last effect index
    std::int16_t smoke_count = 0;  // DGROUP:0x9456, how many smoke records are live
    std::int16_t inner_demon = 0;  // DGROUP:0x9130: 1 while the Inner Demon subgame (seg18) runs
    std::int16_t w913a = 0;        // DGROUP:0x913a
    std::int16_t w913c = 0;        // DGROUP:0x913c
    // The smoke table DGROUP:0x58bc (smoke.h), the one store of the counters DGROUP:0x58cc +
    // 0x14·k; the placement writes -1 to every counter (smoke.h smoke_place) [BYTES
    // seg9:0x6747-0x675d].
    SmokeRecords smoke{};
    // DGROUP:0x226c + 0x5a k: the pool of entry effect k, -1 free and at the placement.
    std::array<std::int16_t, 4> entry_effect_pools{};
    std::array<std::int16_t, 4> w8e34{};   // DGROUP:0x8e34 + 2 k, -1 at the briefing entry
    // DGROUP:0x8680 + 2 k: the ship the pod dropped by ship k is meant for, -1 for none and at the
    // briefing entry (law.md, ship-contact.md).
    std::array<std::int16_t, 8> pod_recipient{};
    std::array<std::int16_t, 8> hit_stamp{};  // DGROUP:0x937a: lo16(frame# / 10) of the eight newest player hits, cleared by the load
    // The particle burst DGROUP:0x5b28, 10 x 4 entries of 0x16 bytes: the dword (x, y), +0x04
    // (DGROUP:0x5b2c), is (-100, -100) and the age in passes, +0x0c (DGROUP:0x5b34), is 0 at the
    // placement (world.md "The OverThruster's particle burst") [BYTES seg9:0x6624].
    struct Particle {
        std::int16_t x = 0, y = 0, age = 0;
    };
    std::array<Particle, 40> particles{};
    // The race tables per course, zero until the races are ported (M6): bytes DGROUP:0x9eb6 (the
    // race's flags per lap), 0x9eb9 (its hazard blocks, flags included; hazards from 2 gates + this
    // count on get the race marker), 0x9ebc (its gun-class hazards at higher difficulty) and 0x9ebf
    // (its fuel tanks) + course; words DGROUP:0xa120/0xa122 + 4 course, the x and y the race's gate
    // is placed from, and DGROUP:0x9ea8 + 4 course, whose first word is the y the race lines the
    // icons up at (the second is unread) (globals.md, hazards.md, world.md).
    std::array<std::int8_t, 3> race_flag_count{}, race_block_count{}, race_gun_count{}, race_tank_count{};
    std::array<std::int16_t, 6> race_gate{};
    std::array<std::int16_t, 6> race_icon_line{};

    // The far pool-12 record 0 position: the first gate's centre.
    std::int16_t gate_centre_x() const { return pools.rec(kPoolGateCentres, 0).x; }
    std::int16_t gate_centre_y() const { return pools.rec(kPoolGateCentres, 0).y; }
    ObjectRecord& ship_object(int i) { return pools.rec(roles.ships, i); }
    ShipRecord& ship(int i) { return ships[static_cast<std::size_t>(i)]; }
};

// seg13:0x33d6(i) on the World: ship i's rating from its record, pool record, design words and
// roster record (rating.h), stored in ship word +0xd8 (`kill_value`) and returned
// [BYTES seg13:0x366a].
std::int16_t rate_ship(World& w, int i);
// Ship i's roster record (+0xd6), or null for -1 or an index the port does not hold.
const RosterRecord* roster_of(const World& w, int i);
// seg11:0xb09c(on, i) outside the wave frame (the briefing's phase 11): object byte +0x2f = ship
// word +0x0c / 20 or 0 [BYTES seg11:0xb0db-0xb100], then the paste through SpriteLinks::flame_tail
// (seg11:0xb105 on, src/world/player_sheet.h). The steps of flight.cpp `flame`, which needs the
// frame's FlightCtx.
void briefing_flame(World& w, int on, int i);

// The image table DGROUP:0x39e8 as the drawing side keeps it (src/hud/wave_drawing_win32.h
// WaveDrawing::images on its GdiBlitter): the image behind slot n, null when the slot is empty or no
// source is set. The briefing's phase 11 reads the ships' sheets, slots 0x28 + i, through it [BYTES
// seg17:0x2109-0x211a].
void set_slot_images(World& w, std::function<std::shared_ptr<gfx::Surface>(int slot)> f);
std::shared_ptr<gfx::Surface> slot_image(const World& w, int slot);
// Whether a source is set: without one the briefing draws its stand-in outline [DESIGN].
bool slot_images_linked(const World& w);

// The generator DGROUP:0x144c for the routines that have no generator of their caller's: the
// program's, which src/world/hooks.cpp lends to its World (app/app.h App::rng), else one of the
// World's own.
shell::Rng& world_rng(World& w);
void set_world_rng(World& w, shell::Rng& r);

// The one-time log of a guard that meets an index outside its storage: `once` is the site's own
// flag, so each guard logs once per session. The program binds its TODO facility
// (src/world/hooks.cpp); unbound, nothing is logged [DESIGN ADR 0016 decision 2].
using base::GuardTodo;
using base::guard_todo;
using base::LogOnce;
using base::LogOncePerText;
using base::set_guard_todo;

// The world's 16-bit Win16 rectangle tests (USER.PtInRect, USER.IntersectRect, USER.SetRect):
// half-open, signed 16-bit [REF Win16 SDK].
inline bool pt_in_rect(const Rect16& r, std::int16_t x, std::int16_t y) {
    return x >= r.l && x < r.r && y >= r.t && y < r.b;
}
inline bool intersect(const Rect16& a, const Rect16& b) {
    const std::int16_t l = a.l > b.l ? a.l : b.l, r = a.r < b.r ? a.r : b.r;
    const std::int16_t t = a.t > b.t ? a.t : b.t, bt = a.b < b.b ? a.b : b.b;
    return l < r && t < bt;
}
inline Rect16 rect16(int l, int t, int r, int b) {
    return Rect16{lo16(l), lo16(t), lo16(r), lo16(b)};
}

}  // namespace is::world
