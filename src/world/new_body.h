// A ship's new body, seg16:0x5f78 (docs/re/core.md "Purchases (seg16:0x3784)"): the repair of system 3
// calls it for a ship whose body the ambulance replaces, whether the ship was on fire or the body was
// bought (purchases.h repair_system). It gives the ship's design record another MASTER.SHP record and
// makes again what the wave's placement made from the old one: the design words, the object's and the
// flight words, the sheet with its sizes, the flame strip and the muzzle tables. The team, the
// weapons and the powerups stay the ship's own. Portable, no Win32.
#pragma once

#include <cstdint>
#include <functional>

namespace is::fmt {
struct BodyRecord;
struct MasterBod;
struct MasterShp;
struct ShipRecord;
}  // namespace is::fmt

namespace is::world {

class World;
struct PlaceSheetCtx;

// The strings and sheet words that seg14:0x1b84 leaves in design record `design` from SHP record `shp`
// and its body: the name +0x70 (World::design_names) and what the sheet build and the flame read
// (ship_entry.h DesignSheetSource; `body` null: the ship's scheme bytes alone) [BYTES
// seg14:0x1baa-0x1bb8 seg14:0x1c43 seg14:0x1ea8-0x1ead seg14:0x208f-0x209e seg14:0x1d55-0x1d69
// seg14:0x1ed6-0x1f09 seg14:0x1c7f-0x1c88]. Nothing for a design outside 0 ... 7.
void set_design_names_and_sheet(World& w, int design, const fmt::ShipRecord& shp, const fmt::BodyRecord* body);

// What a new body needs besides the World.
struct NewBodyCtx {
    World& w;
    const fmt::MasterShp& ships;   // far DGROUP:0x6e20 with DGROUP:0x95aa records, as seg14:0x3eda loaded it
    const fmt::MasterBod& bodies;  // far DGROUP:0x6e1c
    std::uint32_t now = 0;         // GetCurrentTime, for seg14:0x1b84's lock-out +0x84
    std::function<void(int id)> preload_sound = {};  // seg10:0x754a(id, 0, 0, 5)
    // The drawing side (ship_entry.h); null: the ship's words alone, on the size of its last sheet
    // [DESIGN]. Its `new_body` stays 0: that flag keeps the placement's own build from running, and this
    // build is the new body's.
    PlaceSheetCtx* sheet = nullptr;
};

// seg16:0x5f78(ship, shp), cdecl [BYTES seg16:0x5f78-0x614b]: SHP record `shp` becomes the ship's body.
//  - The sheet's image slot is freed, the roster record takes `shp` in its word +0x00, and
//    seg14:0x1b84 fills the ship's design record from it.
//  - `fuel` becomes 40 times roster byte +0x1c [BYTES seg16:0x5fdc-0x5fe6]. That byte is not the new
//    body's tank but the ship's own fuel at the last wave end (at first the tank of the body it
//    entered the game with), so a new body is not full, and a ship that ended the last wave dry gets
//    none. A fault of the original, kept.
//  - Both wings are on, whatever the body: seg14:0x1b84 has cleared them for a body without Pull-off
//    Wings, and this sets them after it [BYTES seg16:0x5fea-0x5ff0].
//  - The sheet seg14:0x11a8 with the weapons' pictures, the object's size, gap and extent, the last
//    row, the muzzle radii, the flame anchor and strip, and the three muzzle tables, as the
//    placement's tail makes them (roster_build.h ship_tail_sizes, ship_entry.h ship_sheet_flame).
//    seg14:0x0's cut of a restored game's lost wings is not here.
// An `shp` outside MASTER.SHP, DGROUP:0x95aa for a name that no record has, reads a zero record with
// body 0, as seg15:0x2a08's search does [DESIGN ADR 0016 decision 2]. A ship without a roster record
// (an Enforcer) would write 0x7c bytes before the roster block, where the original faults: it keeps
// the body it has [DESIGN ADR 0016 decision 4] [BYTES seg16:0x5f9d-0x5fb0].
void new_body(NewBodyCtx& c, int ship, int shp);

}  // namespace is::world
