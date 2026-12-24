// The special places: rings of hazards around an icon (docs/re/hazards.md 3.9, 3.4, 3.5).
// seg9:0x4896 builds them in a new directory's placement, seg12:0x7006 turns them every second
// frame and seg12:0x6ed8 decides whether a member may fire; the revisit's restore
// seg9:0x45a3-0x4677 and the save seg9:0x5ad8-0x5bd2 carry the table through the directory
// record. Portable.
//
// The place table is World::places (DGROUP:0x4f2c + 0x10·p, p < 10, world.h SpecialPlace) with
// its count World::place_count (DGROUP:0x9344). A first ring and its second ring are two entries with
// the same centre. The table is not cleared between waves: the head of seg9:0x4896 clears only
// `first` and `end`, and the save writes all ten entries (ADR 0016 "M5 stage 6 sites").
#pragma once

#include <cstdint>

#include "shell/rng.h"
#include "world/sprite.h"  // ToScreen (seg8:0x29ea)
#include "world/world.h"

namespace is::world {

constexpr int kPlaceEntries = 10;  // DGROUP:0x4f2c ... 0x4fcb, 10 x 16 bytes [BYTES seg9:0x490c]
constexpr int kMaxPlaces = 5;      // `cmp DGROUP:0x9344, 5` [BYTES seg9:0x503b]
// Pool 8's cap after the special places: the trim's and the cap's 40 records [BYTES seg9:0x58cb
// seg9:0x5a32].
constexpr std::int16_t kPool8Cap = 40;

// The place entry's type word +0x8 (DGROUP:0x4f34), as the fire permission reads it (3.5).
// kPlaceGuard and kPlaceGuardQuiet behave alike except for one rand() of kPlaceGuard once its
// icon is gone: with the icon alive a member fires only along the ring's tangent, with the icon
// gone it always fires. kPlaceFaceOut never fires towards the centre [BYTES seg12:0x6f6a-0x6ffb].
enum PlaceType : std::int16_t {
    kPlaceGuard = 0,
    kPlaceGuardQuiet = 1,
    kPlaceFaceOut = 2,
};

// What seg9:0x4896 leaves in the view origin's sign-extended copies DGROUP:0x240c / 0x2410:
// every centre try stores its (x, y) there, so after the routine they hold the last try of the
// last place [BYTES seg9:0x4c80-0x4c85 seg9:0x4cca-0x4ccf]. seg8:0x0 rewrites them at the wave's
// first frame; whether a reader in between sees them is [OPEN] (s6-places.md "Later stages" S3),
// so the caller decides whether to hand them to the view (view.h ViewState::x0l / y0l).
struct PlacesViewCopy {
    bool written = false;  // false when no place was made
    std::int32_t x = 0, y = 0;
};

// seg9:0x4896: the special places of a new directory outside a race, run by the placement
// seg9:0x10d4 after the gate posts (DGROUP:0x94b0 != 0, DGROUP:0x9320 != 6) [BYTES
// seg9:0x1655-0x1664 seg9:0x4896-0x5bdd]. Reads the counts DGROUP:0x933e (categories[2]),
// DGROUP:0x4ee0 / 0x4ee2, the gun classes DGROUP:0x4ed4 / 0x4ed6 and the class table, the level
// DGROUP:0x9334, Detail, Complex, the gates and the gate centres (pool 12). Writes the place
// table and its count, the ring members' x / y (record +4 / +6) and angle (pool-8 entry +0x2e),
// the raised counts, pool 8's growth and its cap of 40, and the directory bytes of all of it.
// Draws rand() at the original's 15 sites in their order (hazards.md 3.9 "The draws in order").
PlacesViewCopy make_special_places(World& w, shell::Rng& rng);

// seg12:0x7006: the formation mover, called by the pool-8 mover seg12:0x633e every second frame
// (world.md "Gates" step 1): each member's angle +0x2e steps by its entry's rate, and its x, y,
// vx and vy follow from the angle, the entry's radius +4 and centre [BYTES seg12:0x7006-0x7255].
// Every record first ... end - 1 of every entry p < DGROUP:0x9344 moves, whatever its state and
// past the in-use count (ADR 0016 "M5 stage 6 sites", decision 3).
void move_places(World& w);

// seg12:0x6ed8(r): whether pool-8 record r may fire now. 1 outside a place; inside, by the
// entry's type, the icon's life (pool-0 record +6 of the entry) and the sign of the dot product
// of the member's heading (DGROUP:0x1050 + 4·frame) with the way to the centre on screen
// (to_screen is seg8:0x29ea). A type-0 place whose icon is gone draws one rand() that changes
// nothing [BYTES seg12:0x6ed8-0x7005]. The blocks' seg12:0x390e and the guns' seg12:0x5636 call it.
bool may_fire(World& w, int r, shell::Rng& rng, const ToScreen& to_screen);

// The revisit's restore of the place table from the directory record (DGROUP:0x94b0 = 0 and
// DGROUP:0x94e = 0), in the generator [BYTES seg9:0x45a3-0x4677]: for each entry p < 10 the
// stale-count guard (a first byte above the allocated pool-8 count DGROUP:0x92fc empties the
// entry in the record, end byte first, for good), then every word sign-extended back, the
// radius as 80·byte; then DGROUP:0x9344 = sext8(+0x264). The gate count +0xad (seg9:0x467a)
// stays with the caller.
void restore_places(World& w);

// The save of the place table into the directory record, the tail of seg9:0x4896 [BYTES
// seg9:0x5ad8-0x5bd2]: all ten entries (the radius as a signed 16-bit division by 80), then
// +0x264 = lo8(count) and DGROUP:0x9344 = count.
void save_places(World& w, std::int16_t count);

// Entry p of the place table, a copy. A p outside 0 ... 9 (a saved count above 10, which only a
// damaged saved game holds) reads a zero entry and logs once [DESIGN ADR 0016 decision 2]
// [BYTES seg9:0x4671-0x4677].
SpecialPlace place_at(const World& w, int p);

// The revisit's member scan of the placement [BYTES seg9:0x1837-0x1866]: the last entry
// p < DGROUP:0x9344 with first <= k < end, or -1. The new directory's scan stops at the first
// such entry instead [BYTES seg9:0x169a-0x16d5]; the two agree while the ranges are disjoint,
// as seg9:0x4896 makes them.
std::int16_t place_of_record(const World& w, int k);

}  // namespace is::world
