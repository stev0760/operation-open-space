#include "world/state_digest.h"

#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

#include "base/index.h"
#include "world/collide.h"
#include "world/damage.h"
#include "world/input.h"
#include "world/update.h"
#include "world/view.h"
#include "world/world.h"
#include "world/world_parts.h"

namespace is::world {

namespace {

// ---- the hash

// FNV-1a's start and prime of 64 bits, with a step for a word of eight bytes and not for each byte: a
// digest runs over some 90 KB in every frame, and a step a byte takes three to five times as long. The
// product carries upwards alone, so each step folds its high half into the low one. For a given word a
// step is one to one in the state, and for a given state in the word: two rows of values that differ in
// one word give two states, which only the cut to 32 bits at the end can make equal
// [DESIGN ADR 0018 decision 5].
class StateHash {
public:
    std::uint32_t digest() const { return static_cast<std::uint32_t>(state_); }

    // Two values and more, from the left to the right.
    template <class First, class Second, class... Rest>
    void put(const First& first, const Second& second, const Rest&... rest) {
        put(first);
        put(second);
        (put(rest), ...);
    }

    // A number, a truth value or an enumeration goes in by its value. Any other type goes in as its
    // bytes, which only a record whose bytes are all values may do: one of 16-bit words, say. A
    // record with a pad byte, a string or a vector fails the assertion and gets a put of its own
    // below, which names its fields. The assertion does not see a handle, an id of the drawing side
    // or a pointer among the fields: such a record gets a put of its own too.
    template <class T>
    void put(const T& value) {
        if constexpr (std::is_enum_v<T>) {
            put(static_cast<std::underlying_type_t<T>>(value));
        } else if constexpr (std::is_same_v<T, bool>) {
            word(value ? 1u : 0u);
        } else if constexpr (std::is_integral_v<T>) {
            word(static_cast<std::make_unsigned_t<T>>(value));
        } else {
            put_bytes(value);
        }
    }
    // The elements one by one, but for numbers, which are all values and go in together.
    template <class T, std::size_t N>
    void put(const std::array<T, N>& values) {
        if constexpr (std::is_integral_v<T> && !std::is_same_v<T, bool>) {
            put_bytes(values);
        } else {
            for (const T& value : values) put(value);
        }
    }
    // The number of the elements first, so that what follows cannot stand for one of them.
    template <class T>
    void put(const std::vector<T>& values) {
        word(values.size());
        for (const T& value : values) put(value);
    }
    void put(const std::string& text);

    // ---- the records that do not go in as their bytes. The size beside each one's fields is the same
    // for every build; a record with a string, a vector or a word as wide as a pointer has none.

    void put(const DirRecord& r) { put_bytes(r.b); }
    void put(const WaveHandover& h) {
        put(h.directory, h.demons_gate, h.race, h.duel);
    }
    void put(const IconRecord& r) {
        put(r.effect_countdown, r.flame_frame, r.number, r.killer_pool, r.killer_rec, r.name, r.shattered, r.fragment,
            r.burn_until);
    }
    void put(const IconSlot& s) { put(s.kind, s.cell.bgra, s.flag, s.name); }
    void put(const Star& s);
    void put(const DesignRating& r);
    void put(const DesignBody& b);
    void put(const DebrisEntry& e);
    void put(const CollideGlobals& c);
    void put(const FrameGlobals& f);
    void put(const ViewState& v);
    void put(const VisitState& v);
    // The frame's words, with the race's state bytes and its skid, which stand among them in the flight part.
    void put_frame_words(const WaveGlobals& g, const RaceState& r);

private:
    void word(std::uint64_t value) {
        state_ = (state_ ^ value) * 0x100000001b3u;
        state_ ^= state_ >> 32;
    }

    template <class T>
    void put_bytes(const T& record) {
        static_assert(std::is_trivially_copyable_v<T> && std::has_unique_object_representations_v<T>,
                      "a record of values alone goes in as its bytes");
        static_assert(!std::is_pointer_v<T>, "an address is no value");
        std::array<std::uint64_t, (sizeof(T) + 7) / 8> words{};
        std::memcpy(words.data(), &record, sizeof(T));
        for (const std::uint64_t& each : words) word(each);
    }

    std::uint64_t state_ = 0xcbf29ce484222325u;
};

void StateHash::put(const std::string& text) {
    word(text.size());
    for (const char c : text) word(static_cast<std::uint8_t>(c));
}

void StateHash::put(const Star& s) {
    static_assert(sizeof(Star) == 12, "a field was added: put it in the digest");
    put(s.x, s.y, s.colour, s.speed, s.phase, s.on);
}

void StateHash::put(const DesignRating& r) {
    static_assert(sizeof(DesignRating) == 48, "a field was added: put it in the digest");
    put(r.shot_div, r.armor4a, r.armor5a, r.armor4b, r.armor5b, r.tank, r.turn_base, r.special, r.captures, r.cloak);
    put(r.repair, r.shield, r.hit_sound, r.mass, r.team, r.own_index, r.in_use, r.armor, r.radar_brush, r.blast);
    put(r.wrap, r.pull_off_wings);
}

void StateHash::put(const DesignBody& b) {
    static_assert(sizeof(DesignBody) == 4, "a field was added: put it in the digest");
    put(b.wing_band, b.barrel_x, b.barrel_y, b.known);
}

// Without `dc`, `mask` and `gdi`, the strip's ids on the drawing side.
void StateHash::put(const DebrisEntry& e) {
    static_assert(sizeof(DebrisEntry) == 0x22, "a field was added: put it in the digest");
    put(e.x, e.y, e.sx, e.sy, e.vx, e.vy, e.counter, e.end, e.extent, e.w20);
}

// Without `pool5_scratch`, what a guard gives out.
void StateHash::put(const CollideGlobals& c) {
    static_assert(sizeof(CollideGlobals) == 2012, "a field was added: put it in the digest");
    put(c.orientation, c.a_pool, c.b_pool, c.a_rec, c.b_rec, c.eA, c.eB, c.mA, c.mB);
    put(c.Bvx, c.Bvy, c.Avx, c.Avy, c.Ax, c.Ay, c.Bx, c.By, c.dB, c.dA);
    put(c.hit_pool, c.hit_rec, c.hit_time, c.bounce_sound, c.hit_alerts, c.god_mode, c.shp_loaded, c.screen_state);
    put(c.ba198, c.w8e30, c.left_mode, c.square, c.box, c.other, c.meet, c.pool5, c.pod_ship);
}

void StateHash::put_frame_words(const WaveGlobals& g, const RaceState& r) {
    static_assert(sizeof(WaveGlobals) == 988, "a field was added: put it in the digest");
    put(g.now, g.player, g.ship_pool, g.rock_pool, g.pool5, g.last_ship, g.gates, g.player_game, g.wave_kind);
    put(r.started, r.phase, g.arrow_keys_turn, g.cycle, g.think_cycle, g.weapon_choice_due, g.inner_demon);
    put(g.velocity_divisor, g.autopilot, g.served_ship, g.amb_state, g.served_alive, g.dg_913a, g.dg_913c);
    put(g.overthrust_requested, g.turned, g.shake_vx, g.shake_vy, g.braking, g.detail, g.size, g.demons_gate);
    put(g.crowding, g.joystick, g.joy_overthrust, g.joy_thrust, g.joy_fire, g.joy_left, g.joy_right, r.skid_due);
    put(g.burst_count, g.burst_pool, g.burst_rec, g.burst, g.body_anim, g.game_frames, g.frames);
}

void StateHash::put(const FrameGlobals& f) {
    static_assert(sizeof(FrameGlobals) == 80, "a field was added: put it in the digest");
    put(f.overthrust_rearm_count, f.info_due, f.joy_due, f.frame_cycle, f.entry_pending, f.visible_count);
    put(f.size_reread, f.speed_shown, f.repeat_request, f.info_mode, f.watch_window, f.reentry_due, f.frame_toggle);
    put(f.tank_mover_on, f.music_due, f.duel, f.race, f.player_redraw, f.dg_588, f.entry_effects_running);
    put(f.defender_launches, f.defender_launch_due, f.defenders_allocated, f.launch_warned, f.dg_5a4);
    put(f.violence_decay_due, f.collider_pool, f.collider_rec, f.rock_heat);
}

void StateHash::put(const ViewState& v) {
    static_assert(sizeof(ViewState) == 72, "a field was added: put it in the digest");
    put(v.play_w, v.play_h, v.shift, v.x0, v.y0, v.x1, v.y1, v.x0l, v.y0l, v.active, v.active_count);
    put(v.shake_x, v.shake_y, v.cam_x, v.cam_y, v.pan_dx, v.pan_dy);
}

void StateHash::put(const VisitState& v) {
    put(v.phase, v.descent, v.fast, v.left_on, v.left_mode, v.clicked, v.saved_phase, v.wings_refit, v.w959a);
    put(v.w9662, v.demon, v.transfer_due, v.tick_due, v.weapon, v.power, v.blank_w, v.blank_p, v.text);
    put(v.index, v.lines, v.pen_x, v.pen_y, v.cur_x, v.cur_y, v.type_due, v.s4, v.start_y, v.end_y, v.pos10);
    put(v.speed, v.flag, v.flag_prev, v.descent_due, v.pad_off, v.pad_max, v.monitor_saved, v.strip_saved, v.lay);
}

// ---- the parts, each from the World's members in the order of their declarations. What no part
// reads: the World's program_path, a path of the machine, and pool8_scratch; of its modules the
// drawing side's pictures and plans (wave_graphics, icon_plans, sheets), the program's calls (links,
// hosts), the generator a program replaces (own_rng) and the guards' records (scratch).

// An object's src_dc, alt_dc and alt_bitmap go in with its record: they are the numbers the Blitter
// counts its images by (sprite.h next_free_id), the same in every run of one script, and no handles.
void put_objects(StateHash& h, const World& w) {
    const Pools& pools = w.pools;
    for (int pool = 0; pool < kPoolCount; ++pool) {
        const int records = pools.records(pool);
        h.put(pools.allocated(pool), pools.in_use(pool), records);
        for (int rec = 0; rec < records; ++rec) h.put(pools.rec(pool, rec));
    }
    h.put(pools.missiles, pools.bad_index_count, w.roles);
}

void put_ships(StateHash& h, const World& w) { h.put(w.ships, w.player, w.last_ship); }

// Without the pieces' sources and the brushes, the drawing side's ids.
void put_effects(StateHash& h, const World& w) {
    static_assert(sizeof(EffectState) == 4060, "a field was added: put it in the digest");
    const EffectState& e = w.parts->effects;
    h.put(w.effects, w.effect_count, w.last_effect, w.entry_effect_pools);
    h.put(e.sides, e.sound_x, e.sound_y, e.demo_death, e.pods, e.pieces);
    h.put(e.colour_offset, e.colour_offset_step, e.colour_offset_time);
}

// The first or the second four of a race's table with a value for each ship.
template <std::size_t Half>
std::array<std::int16_t, 4> half_of(const std::array<std::int16_t, kShipCount>& t) {
    return {t[4 * Half], t[4 * Half + 1], t[4 * Half + 2], t[4 * Half + 3]};
}

// The settings, what the set-up decided and the wave's own words.
void put_wave(StateHash& h, const World& w) {
    h.put(w.plus, w.drive_offset, w.size, w.shift, w.W, w.H, w.detail, w.complex, w.meal, w.small_rocks_aliased);
    h.put(w.play_mode, w.player_game, w.restored, w.picture_due, w.sheet_due, w.star_count, w.star_wanted);
    h.put(w.star_base, w.star_base_set, w.bright, w.stars_toggle, w.play_rect, w.player_cell);
    h.put(w.wave, w.budget, w.complex_class, w.kind, w.race.course, w.opponents, w.teammates, w.score_level, w.rating);
    h.put(w.score, w.patrol_wanted, w.violence_class, w.place_count, w.warrant, w.violence, w.crimes_session);
    h.put(w.race.won, w.race.last_wave, w.directory_icons, w.w93ac, w.wa1cd, w.wa1cf, w.ba193, w.edition, w.budget_spent);
    h.put(w.avenger_count, w.teaching_waves, w.categories, w.gates, w.pool4, w.pool2_units, w.small_rocks);
    h.put(w.crowding, w.race.started);
    h.put(w.wave_end_due, w.scores_due, w.hall_of_justice, w.duel_challenger, w.w93b2, w.scene_off, w.w9330);
    h.put(w.captured_at_start, w.destroyed_at_start, w.hit_pool, w.hit_rec, w.command_line_changed, w.command_line);
    h.put(w.capture_value, w.capture_defenders, w.tank_respawn_due, w.dissolve_step, w.player_fired_time);
    h.put(w.strategy_replan_at, w.w1318, w.w94b2, w.visit_due, w.autopilot, w.demo_restore, w.demo_pilot_done);
    h.put(w.placed, w.clock, w.frames, w.defender_launch_due, w.burst_count, w.amb_state, w.tank_mover_on);
    h.put(w.entry_pending, w.wave_event_pending, w.info_mode, w.seconds, w.race.base_handicap, w.served_ship);
    h.put(w.inner_demon, w.w913a, w.w913c, half_of<0>(w.race.tank), w.pod_recipient, w.hit_stamp);
}

void put_roster(StateHash& h, const World& w) {
    const WorldParts& p = *w.parts;
    h.put(w.roster, w.player_roster, w.known_ship_score, w.new_ship_score, w.crimes, w.crimes_served, w.race.gap);
    h.put(w.ba18f, w.arrest_crime, w.design_ratings, w.killers, w.avengers, w.design_names);
    h.put(p.roster, p.designs.words, p.designs.bodies, p.relations_at_start);
}

void put_directories(StateHash& h, const World& w) {
    h.put(w.handover, w.race.difficulty, w.race.opponent, w.race.laps, w.added, w.record, w.records);
}

void put_icons(StateHash& h, const World& w) {
    h.put(w.icons, w.strip, w.icon_number, w.icons_placed, w.icon_limit, w.icon_tries, w.icons_a, w.icons_b, w.icons_c);
    h.put(w.fragment_icon, w.icons_captured, w.icons_destroyed, w.strip_slots);
}

// What a race keeps beside the words that go in with the other parts. Nothing sets these before the first race, and
// they then stay out, so that the log of a run without one does not change with them. RaceState::timed is left out: a
// ship's finish, which alone sets it, changes `start` too.
void put_race(StateHash& h, const RaceState& race) {
    static_assert(sizeof(WallLine) == 10 && sizeof(FinishLineDrawn) == 8, "a field was added: put it in the digest");
    const auto digest_of_all = [](const RaceState& r) {
        StateHash own;
        own.put(r.countdown, r.place, r.crossing_before, r.best_lap, r.passages, r.flag_distance, half_of<1>(r.tank));
        own.put(r.lines, r.flicker_until, r.hit_flag, r.hits, r.centres_unset, r.finish_line, r.place_line);
        return own.digest();
    };
    const std::uint32_t now = digest_of_all(race);
    if (now != digest_of_all(RaceState{})) h.put(now);
}

// The gates, the blocks and guns of pool 8 with their classes, the places, the links, the smoke, the
// particles, the stars and the race on its course.
void put_scenery(StateHash& h, const World& w) {
    h.put(w.hazard_class, w.gun_counts, w.block_counts, w.block_classes, w.class_seen, w.classes, w.hazard_keys);
    h.put(w.gate, w.beam_index, w.beam_step, w.places_toggle, w.block_brush_step, w.block_brush, w.out_frame, w.out_due);
    h.put(w.dust_mark_count, w.gun_retargeted, w.gun_aimed, w.no_fan_yet, w.gun_retarget_due, w.gun_aim_frame);
    h.put(w.gun_words, w.links, w.pool8, w.places, w.stars, w.smoke_count, w.smoke, w.particles);
    h.put(w.race.flags, w.race.walls, w.race.guns, w.race.start, w.race.crossing);
    put_race(h, w.race);
}

// Without the ropes' pens, the drawing side's ids, and what the shots' accessor gives out for a slot
// outside the table.
void put_shots(StateHash& h, const World& w) {
    static_assert(sizeof(ShotState) == 3404, "a field was added: put it in the digest");
    const ShotState& s = w.parts->shots;
    h.put(s.words, s.gun_slots, s.defender_slots, s.substep, s.last_update_result, s.heads, s.stack_1e, s.muzzle);
    for (int k = 0; k < kWeaponTableBlocks; ++k) h.put(w.parts->missiles.words.block(k));
    const BoltState& b = w.parts->bolt;
    h.put(b.pending, b.flashed, b.src_pool, b.src_rec, b.shape.main, b.shape.branches, b.shape.subs);
    static_assert(sizeof(TetherState) == 14, "a field was added: put it in the digest");
    const TetherState& t = w.parts->tethers;
    h.put(t.pen_phase, t.impulse_t, t.impulse_h);
}

void put_pilots(StateHash& h, const World& w) {
    const WorldParts& p = *w.parts;
    const PilotGlobals& g = w.pilot;
    h.put(g.pirate_due, g.knight_due, g.due_1d12, g.callin_frame, g.attacked, g.capture_gate, g.hunter_head_on);
    h.put(g.crimes_wave, g.called_in, g.greed, g.taunt);
    static_assert(sizeof(CommandWords) == 36, "a field was added: put it in the digest");
    const CommandWords& c = p.commands;
    h.put(c.req_order, c.req_pool, c.req_rec, c.req_by, c.req_time, c.reply_due, c.virus_ask, c.ambulance_wave);
    static_assert(sizeof(ContactWords) == 140, "a field was added: put it in the digest");
    const ContactWords& k = p.contacts;
    h.put(k.killer_waves, k.victim_designs, k.arrest_frame, k.arrest_wave, k.hits_dealt, k.hits_taken);
    h.put(k.damage_dealt, k.damage_taken, k.crimes_wave, k.current_crime);
    static_assert(sizeof(DefenderMoverState) == 20, "a field was added: put it in the digest");
    const DefenderMoverState& m = p.defender_mover;
    h.put(m.steer, m.steer_due, m.step5, m.mark, m.next_ox, m.next_oy);
    static_assert(sizeof(PlayerTickState) == 8, "a field was added: put it in the digest");
    h.put(p.player_tick.chase_pace, p.player_tick.virus_goal_frame);
    static_assert(sizeof(DefenderTable) == 1192, "a field was added: put it in the digest");
    static_assert(sizeof(SteerGlobals) == 18, "a field was added: put it in the digest");
    h.put(p.defenders.e, p.defenders.reverse_at, p.steer.steers, w.race.handicap, p.steer.tab_slot, p.law, p.viruses);
}

void put_modules(StateHash& h, const World& w) {
    const WorldParts& p = *w.parts;
    h.put(p.cheats, p.shift);
    static_assert(sizeof(SizeSession) == 14, "a field was added: put it in the digest");
    const SizeSession& s = p.size_session;
    h.put(p.shield_direction, s.quick, s.reread_at_load, s.reload_ran, s.dialog, s.resizing, s.refused, s.refused_ini);
    h.put(p.roster_side.size());
    for (const auto& [place, value] : p.roster_side) h.put(place.first, place.second, value);
}

// The latch by its own readers: a key more or less changes one of 512 truth values, packed 32 to a word.
void put_keys(StateHash& h, const KeyLatch& latch) {
    std::uint32_t down = 0;
    std::uint32_t pressed = 0;
    for (int vk = 0; vk < KeyLatch::kKeys; ++vk) {
        const auto key = static_cast<std::uint16_t>(vk);
        down = (down << 1) | (latch.down(key) ? 1u : 0u);
        pressed = (pressed << 1) | (latch.pressed(key) ? 1u : 0u);
        if (vk % 32 == 31) h.put(down, pressed);
    }
}

void put_flight(StateHash& h, const FlightWords& f, const RaceState& race) {
    h.put_frame_words(f.wave, race);
    h.put(f.frame, f.view, f.keys);
    put_keys(h, f.latch);
    h.put(f.collide, f.repair, f.debris, f.stick, f.stick_buttons);
}

// The ambulance's served_alive and sold are the shop's alive and sold_total. Without the shop's two
// windows.
void put_visit(StateHash& h, const World& w) {
    const Shop& s = w.parts->shop;
    h.put(s.basic, s.wing, s.refuel, s.double_guns, s.bought, s.powerup, s.new_body, s.sold, s.unify, s.cost);
    h.put(s.credit, s.alive, s.sold_total, s.weapons);
    const AmbulanceState& a = w.parts->ambulance;
    h.put(a.lift_step, a.spin, a.frame, a.lift, a.dist, a.cooldown, a.spin_step, a.tick, a.pickup_dist);
    h.put(a.prev_heading, a.busy, a.w9596, a.pickup_size, a.due, a.reentry_due);
    h.put(w.parts->visit);
}

using PutPart = void (*)(StateHash&, const World&);
std::uint32_t digest_of(PutPart put_part, const World& w) {
    StateHash h;
    put_part(h, w);
    return h.digest();
}

}  // namespace

WorldDigest digest(const World& w, const FlightWords& f) {
    WorldDigest d{};
    const auto at = [&d](DigestPart part) -> std::uint32_t& { return d[static_cast<std::size_t>(part)]; };
    at(DigestPart::kRandom) = w.parts->links.rng->state();
    at(DigestPart::kObjects) = digest_of(put_objects, w);
    at(DigestPart::kShips) = digest_of(put_ships, w);
    at(DigestPart::kEffects) = digest_of(put_effects, w);
    at(DigestPart::kWave) = digest_of(put_wave, w);
    at(DigestPart::kRoster) = digest_of(put_roster, w);
    at(DigestPart::kDirectories) = digest_of(put_directories, w);
    at(DigestPart::kIcons) = digest_of(put_icons, w);
    at(DigestPart::kScenery) = digest_of(put_scenery, w);
    at(DigestPart::kShots) = digest_of(put_shots, w);
    at(DigestPart::kPilots) = digest_of(put_pilots, w);
    at(DigestPart::kModules) = digest_of(put_modules, w);
    StateHash flight;
    put_flight(flight, f, w.race);
    at(DigestPart::kFlight) = flight.digest();
    at(DigestPart::kVisit) = digest_of(put_visit, w);
    return d;
}

WaveSummary summary(const World& w) {
    WaveSummary s;
    s.wave = w.wave;
    s.seconds = w.seconds;
    s.score = w.score;
    if (w.player >= 0 && w.player < kShipCount) s.credit = credit_of(w.ships[ix(w.player)]);
    s.violence = w.violence;
    for (const ShipRecord& ship : w.ships) s.ships_alive += ship.alive != 0 ? 1 : 0;
    s.icons_left = w.icons_b;
    s.icons_captured = w.icons_captured;
    s.icons_destroyed = w.icons_destroyed;
    s.roster = static_cast<int>(w.roster.size());
    s.directories = static_cast<int>(w.records.size());
    return s;
}

}  // namespace is::world
