// A ship's new body (new_body.h).
#include "world/new_body.h"

#include <cstddef>

#include "base/arith16.h"
#include "base/guard.h"
#include "formats/ships.h"
#include "world/player_sheet.h"
#include "world/record_checks.h"
#include "world/roster.h"
#include "world/roster_build.h"
#include "world/ship_entry.h"
#include "world/shots.h"
#include "world/world.h"

namespace is::world {

namespace {

fmt::ShipRecord ship_record(const fmt::MasterShp& ships, int shp) {
    if (shp >= 0 && static_cast<std::size_t>(shp) < ships.records.size()) return ships.records[static_cast<std::size_t>(shp)];
    base::guard_todo_site("a new body that no MASTER.SHP record names reads a zero record", "seg16:0x35c6");
    return {};
}

const fmt::BodyRecord* body_record(const fmt::MasterBod& bodies, const fmt::ShipRecord& shp) {
    return shp.body < bodies.records.size() ? &bodies.records[shp.body] : nullptr;
}

// seg14:0x1b84's two mode-5 preloads: the ship's hit sound, a positive id, and the shield's
// [BYTES seg14:0x1e22-0x1e2d seg14:0x1f9f-0x1fb9].
void preload_body_sounds(const NewBodyCtx& c, const fmt::ShipRecord& shp, const fmt::BodyRecord* body) {
    if (!c.preload_sound) return;
    if (to_i16(shp.hit_sound) > 0) c.preload_sound(to_i16(shp.hit_sound));
    if (body != nullptr && (body->flags & fmt::kBodyShield) != 0) c.preload_sound(5);
}

// seg14:0x1b84(ship, n, R, shp) [BYTES seg16:0x5fc3-0x5fd4].
void fill_design(NewBodyCtx& c, int ship, int shp) {
    const fmt::ShipRecord record = ship_record(c.ships, shp);
    const fmt::BodyRecord* body = body_record(c.bodies, record);
    design_fill_portable(c.w, ship, record, c.bodies, c.now);
    set_design_names_and_sheet(c.w, c.w.ship(ship).design_index, record, body);
    preload_body_sounds(c, record, body);
}

}  // namespace

void set_design_names_and_sheet(World& w, int design, const fmt::ShipRecord& shp, const fmt::BodyRecord* body) {
    if (design < 0 || design >= kShipCount) return;
    w.design_names[static_cast<std::size_t>(design)] = shp.name;  // +0x70 = SHP +0x0a
    DesignSheetSource src;
    src.colour_a = shp.byte_07;  // +0x18
    src.colour_b = shp.byte_08;  // +0x1a
    if (body != nullptr) {
        src.graphic_id = body->bitmap_id;  // +0x36 = BOD +0x21
        src.file = body->bitmap_file;      // +0x84 = BOD +0x23
        src.flame = flame_design(shp.flags, body->flags, body->byte_19);
        src.body_flame_radius = body->byte_19;
    }
    set_design_sheet_source(w, design, src);
}

void new_body(NewBodyCtx& c, int ship, int shp) {
    World& w = c.w;
    if (!ship_ok(ship) || !rec_ok(w.pools, w.roles.ships, ship)) return;  // apply_purchases checks both
    ShipRecord& S = w.ship(ship);
    RosterRecord* roster = roster_at(w, S.roster_index);
    if (roster == nullptr) {
        base::guard_todo_site("the new body of a ship without a roster record: it keeps the one it has", "seg16:0x5fb0");
        return;
    }
    // seg10:0x552(0x28 + ship, 1) [BYTES seg16:0x5f87-0x5f90].
    if (c.sheet != nullptr) ship_slot_cache(w).free(w, c.sheet->out, c.sheet->images, ship);
    roster->shp = static_cast<std::int16_t>(shp);  // [BYTES seg16:0x5fb0]
    fill_design(c, ship, shp);
    S.fuel = static_cast<std::int16_t>(40 * roster->fuel40);  // `mul byte`, unsigned [BYTES seg16:0x5fdc-0x5fe6]
    S.wing1 = 1;                                              // [BYTES seg16:0x5fec]
    S.wing0 = 1;                                              // [BYTES seg16:0x5ff0]
    if (c.sheet != nullptr) (void)ship_sheet_build(*c.sheet, ship, true);  // seg14:0x11a8 [BYTES seg16:0x5ff7]
    ship_tail_sizes(w, ship, ship_sheet_height(w, ship));                  // [BYTES seg16:0x6005-0x60ff]
    if (c.sheet != nullptr) (void)ship_sheet_flame(*c.sheet, ship);  // seg10:0x5d3c, object +0x3a [BYTES seg16:0x6106 seg16:0x613f]
    // seg10:0x1460, seg10:0x1620, seg10:0x1502 [BYTES seg16:0x610f seg16:0x6118 seg16:0x6121].
    fill_muzzles(shot_state(w), S.design_index, design_words_from_world(w, S.design_index));
}

}  // namespace is::world
