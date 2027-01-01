// Layout checks of src/world/records.h: every field of the object record, the effect entry and
// the ship record at the offset structs.md gives it (docs/re/structs.md "Object record (0x70
// bytes)", "Effect table", "Ship records"). The API itself is header-only.
#include "world/records.h"

#include <cstddef>
#include <type_traits>

namespace is::world {
namespace {

static_assert(std::is_standard_layout<ObjectRecord>::value, "offsetof needs standard layout");
static_assert(std::is_standard_layout<EffectEntry>::value, "offsetof needs standard layout");
static_assert(std::is_standard_layout<ShipRecord>::value, "offsetof needs standard layout");
static_assert(std::is_standard_layout<MissileSlot>::value, "offsetof needs standard layout");

#define IS_AT(T, f, off) static_assert(offsetof(T, f) == (off), #T "::" #f " at " #off)

// Object record [BYTES see records.h per field].
IS_AT(ObjectRecord, scr_x, 0x0);
IS_AT(ObjectRecord, scr_y, 0x2);
IS_AT(ObjectRecord, x, 0x4);
IS_AT(ObjectRecord, y, 0x6);
IS_AT(ObjectRecord, old_scr_x, 0x8);
IS_AT(ObjectRecord, old_scr_y, 0xa);
IS_AT(ObjectRecord, vx, 0xc);
IS_AT(ObjectRecord, vy, 0xe);
IS_AT(ObjectRecord, src_x, 0x10);
IS_AT(ObjectRecord, src_y, 0x12);
IS_AT(ObjectRecord, walled_x, 0x14);
IS_AT(ObjectRecord, walled_y, 0x16);
IS_AT(ObjectRecord, state, 0x18);
IS_AT(ObjectRecord, on_screen, 0x1a);
IS_AT(ObjectRecord, collided, 0x1c);
IS_AT(ObjectRecord, damage, 0x1e);
IS_AT(ObjectRecord, extent, 0x20);
IS_AT(ObjectRecord, size, 0x22);
IS_AT(ObjectRecord, gap, 0x24);
IS_AT(ObjectRecord, angle, 0x26);
IS_AT(ObjectRecord, frame, 0x28);
IS_AT(ObjectRecord, w2a, 0x2a);
IS_AT(ObjectRecord, max_damage, 0x2c);
IS_AT(ObjectRecord, vanish_state, 0x2e);
IS_AT(ObjectRecord, flame, 0x2f);
IS_AT(ObjectRecord, held_slot, 0x30);
IS_AT(ObjectRecord, own_slot, 0x31);
IS_AT(ObjectRecord, owner_pool, 0x32);
IS_AT(ObjectRecord, owner_rec, 0x34);
IS_AT(ObjectRecord, held_pool, 0x36);
IS_AT(ObjectRecord, held_rec, 0x38);
IS_AT(ObjectRecord, src_dc, 0x3a);
IS_AT(ObjectRecord, alt_dc, 0x3c);
IS_AT(ObjectRecord, alt_bitmap, 0x3e);
IS_AT(ObjectRecord, alt_old_bitmap, 0x40);
IS_AT(ObjectRecord, hit_sound, 0x42);
IS_AT(ObjectRecord, mass, 0x44);
IS_AT(ObjectRecord, radar_brush, 0x46);
IS_AT(ObjectRecord, blast_size, 0x48);
IS_AT(ObjectRecord, image_slot, 0x4a);
IS_AT(ObjectRecord, radar_color, 0x4c);
IS_AT(ObjectRecord, charge, 0x50);
IS_AT(ObjectRecord, race_status, 0x51);
IS_AT(ObjectRecord, course_turn, 0x52);
IS_AT(ObjectRecord, capturable, 0x53);
IS_AT(ObjectRecord, fixed, 0x54);
IS_AT(ObjectRecord, near_miss, 0x55);
IS_AT(ObjectRecord, on_damage, 0x5e);
IS_AT(ObjectRecord, radar_draw, 0x62);
IS_AT(ObjectRecord, on_destroy, 0x66);
IS_AT(ObjectRecord, cool_at, 0x6a);
IS_AT(ObjectRecord, alt_old_palette, 0x6e);

// Effect entry.
IS_AT(EffectEntry, frame, 0x0);
IS_AT(EffectEntry, end, 0x2);
IS_AT(EffectEntry, step, 0x4);
IS_AT(EffectEntry, pool, 0x6);
IS_AT(EffectEntry, rec, 0x8);
IS_AT(EffectEntry, type, 0xa);
IS_AT(EffectEntry, side, 0xc);
IS_AT(EffectEntry, brush, 0xe);
IS_AT(EffectEntry, start, 0x10);

// Ship record; DGROUP:0x7090 + offset for record 0.
IS_AT(ShipRecord, countdown, 0x0);
IS_AT(ShipRecord, thrusting, 0x2);
IS_AT(ShipRecord, w04, 0x4);
IS_AT(ShipRecord, est_pool, 0x6);
IS_AT(ShipRecord, est_rec, 0x8);
IS_AT(ShipRecord, guns, 0xa);
IS_AT(ShipRecord, thrust, 0xc);
IS_AT(ShipRecord, drag, 0xe);
IS_AT(ShipRecord, shield_step, 0x10);
IS_AT(ShipRecord, spin, 0x12);
IS_AT(ShipRecord, turn, 0x14);
IS_AT(ShipRecord, turn_acc, 0x16);
IS_AT(ShipRecord, weapon_slot, 0x18);
IS_AT(ShipRecord, w1a, 0x1a);
IS_AT(ShipRecord, thrust_mult, 0x1c);
IS_AT(ShipRecord, fuel, 0x1e);
IS_AT(ShipRecord, w20, 0x20);
IS_AT(ShipRecord, w22, 0x22);
IS_AT(ShipRecord, barrels, 0x24);
IS_AT(ShipRecord, engine_health, 0x26);
IS_AT(ShipRecord, gun_health, 0x28);
IS_AT(ShipRecord, thruster_health, 0x2a);
IS_AT(ShipRecord, special_health, 0x2c);
IS_AT(ShipRecord, w2e, 0x2e);
IS_AT(ShipRecord, thinks, 0x30);
IS_AT(ShipRecord, goal_pool, 0x32);
IS_AT(ShipRecord, goal_rec, 0x34);
IS_AT(ShipRecord, est_act, 0x36);
IS_AT(ShipRecord, goal_act, 0x38);
IS_AT(ShipRecord, est_app, 0x3a);
IS_AT(ShipRecord, goal_app, 0x3c);
IS_AT(ShipRecord, target_pool, 0x3e);
IS_AT(ShipRecord, target_rec, 0x40);
IS_AT(ShipRecord, w42, 0x42);
IS_AT(ShipRecord, hit_stamps, 0x44);
IS_AT(ShipRecord, design_index, 0x4e);
IS_AT(ShipRecord, sprite_slot, 0x50);
IS_AT(ShipRecord, order, 0x52);
IS_AT(ShipRecord, order_pool, 0x54);
IS_AT(ShipRecord, order_rec, 0x56);
IS_AT(ShipRecord, order_by, 0x58);
IS_AT(ShipRecord, anim_step, 0x5a);
IS_AT(ShipRecord, anim_last, 0x5b);
IS_AT(ShipRecord, anim_frame, 0x5c);
IS_AT(ShipRecord, allies, 0x5d);
IS_AT(ShipRecord, enemies, 0x5e);
IS_AT(ShipRecord, weapon_class, 0x5f);
IS_AT(ShipRecord, overthrust_cool, 0x60);
IS_AT(ShipRecord, no_cap, 0x61);
IS_AT(ShipRecord, attitude, 0x62);
IS_AT(ShipRecord, revenge, 0x72);
IS_AT(ShipRecord, w82, 0x82);
IS_AT(ShipRecord, lockout, 0x84);
IS_AT(ShipRecord, entry_time, 0x88);
IS_AT(ShipRecord, gun_interval, 0x8c);
IS_AT(ShipRecord, flame_until, 0x90);
IS_AT(ShipRecord, replan_at, 0x94);
IS_AT(ShipRecord, order_until, 0x98);
IS_AT(ShipRecord, next_talk_at, 0x9c);
IS_AT(ShipRecord, last_shot_frame, 0xa0);
IS_AT(ShipRecord, goal_since, 0xa4);
IS_AT(ShipRecord, goal_since2, 0xa8);
IS_AT(ShipRecord, wing0, 0xac);
IS_AT(ShipRecord, wing1, 0xad);
IS_AT(ShipRecord, weapon_count, 0xae);
IS_AT(ShipRecord, weapon, 0xb8);
IS_AT(ShipRecord, grudge, 0xc2);
IS_AT(ShipRecord, weapon_wait, 0xca);
IS_AT(ShipRecord, slots, 0xcb);
IS_AT(ShipRecord, gun_wait, 0xcc);
IS_AT(ShipRecord, called_for, 0xcd);
IS_AT(ShipRecord, resources, 0xce);
IS_AT(ShipRecord, destroyed, 0xd0);
IS_AT(ShipRecord, captured, 0xd2);
IS_AT(ShipRecord, wait2, 0xd4);
IS_AT(ShipRecord, roster_index, 0xd6);
IS_AT(ShipRecord, kill_value, 0xd8);
IS_AT(ShipRecord, laps, 0xda);
IS_AT(ShipRecord, credit, 0xdc);
IS_AT(ShipRecord, barrel0_alive, 0xe0);
IS_AT(ShipRecord, barrel1_alive, 0xe1);
IS_AT(ShipRecord, tumbling, 0xe2);
IS_AT(ShipRecord, shot_row, 0xe3);
IS_AT(ShipRecord, has_flame, 0xe4);
IS_AT(ShipRecord, has_pull_off_wings, 0xe5);
IS_AT(ShipRecord, anim_wrap, 0xe6);
IS_AT(ShipRecord, has_cloak, 0xe7);
IS_AT(ShipRecord, cloaked, 0xe8);
IS_AT(ShipRecord, has_shield, 0xe9);
IS_AT(ShipRecord, shielded, 0xea);
IS_AT(ShipRecord, no_turn, 0xeb);
IS_AT(ShipRecord, alive, 0xec);
IS_AT(ShipRecord, one_shot, 0xed);
IS_AT(ShipRecord, memory_kind, 0xee);
IS_AT(ShipRecord, events, 0xf6);
IS_AT(ShipRecord, fight, 0x13e);
IS_AT(ShipRecord, reaction, 0x146);
IS_AT(ShipRecord, held_by_ambulance, 0x147);
IS_AT(ShipRecord, checkpoint, 0x148);
IS_AT(ShipRecord, claim_rec, 0x149);
IS_AT(ShipRecord, guess_x, 0x14a);
IS_AT(ShipRecord, guess_y, 0x14c);
IS_AT(ShipRecord, guess_time, 0x14e);
IS_AT(ShipRecord, last_toggle_frame, 0x152);
IS_AT(ShipRecord, refresh_at, 0x156);

IS_AT(MissileSlot, target_pool, 0x00);
IS_AT(MissileSlot, target_rec, 0x02);
IS_AT(MissileSlot, weapon, 0x04);
IS_AT(MissileSlot, w06, 0x06);
IS_AT(MissileSlot, launcher_pool, 0x08);
IS_AT(MissileSlot, launcher_rec, 0x0a);
IS_AT(MissileSlot, age, 0x0c);
IS_AT(MissileSlot, steer_delay, 0x0e);
IS_AT(MissileSlot, alt_pool, 0x10);
IS_AT(MissileSlot, alt_rec, 0x12);
IS_AT(MissileSlot, mode, 0x14);
IS_AT(MissileSlot, anim, 0x16);
IS_AT(MissileSlot, w18, 0x18);
IS_AT(MissileSlot, lock, 0x1a);

#undef IS_AT

}  // namespace
}  // namespace is::world
