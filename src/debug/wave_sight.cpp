#include "debug/wave_sight.h"

#include <algorithm>
#include <cstddef>

#include "shell/frame_scheduler.h"
#include "world/record_checks.h"

namespace is::debug {

namespace {

using world::World;

constexpr int kAmbulanceParked = 10;  // World::amb_state

}  // namespace

bool in_play(const World& w, int pool, int rec) {
    return world::rec_ok(w.pools, pool, rec) && rec < w.pools.in_use(pool) && w.pools.rec(pool, rec).state == 0;
}

bool any_in_play(const World& w, int pool) {
    for (int rec = 0; rec < w.pools.in_use(pool); ++rec)
        if (in_play(w, pool, rec)) return true;
    return false;
}

OwnShip own_ship(const World& w, std::uint32_t now) {
    OwnShip own;
    if (!world::ship_ok(w.player)) return own;
    const world::ShipRecord& s = w.ships[static_cast<std::size_t>(w.player)];
    const bool in_wave = in_play(w, w.roles.ships, w.player) && s.alive != 0;
    const bool locked = !shell::tick_reached(now, s.lockout.get());
    const bool fetched = w.amb_state != kAmbulanceParked && w.served_ship == w.player;
    own.obeys = in_wave && !locked && !fetched && w.player_game != 0;
    own.order = s.order;
    own.mark_pool = s.target_pool;
    own.mark_rec = s.target_rec;
    own.fuel = s.fuel;
    own.weakest = std::min(s.engine_health, s.thruster_health);
    own.money = std::int64_t{s.credit.get_signed()} + s.resources;
    return own;
}

bool flown_by_hand(const World& w) { return w.kind == world::kRaceWave || w.handover.demons_gate != 0; }

bool worth_attacking(const World& w, int rec, bool any) {
    if (!world::ship_ok(rec) || rec == w.player || !world::ship_ok(w.player) || !in_play(w, w.roles.ships, rec))
        return false;
    const world::ShipRecord& s = w.ships[static_cast<std::size_t>(rec)];
    return s.alive != 0 && s.held_by_ambulance == 0 && (any || s.attitude[static_cast<std::size_t>(w.player)] <= 0);
}

bool any_ship_to_attack(const World& w, bool any) {
    for (int i = 0; i <= w.last_ship; ++i)
        if (worth_attacking(w, i, any)) return true;
    return false;
}

}  // namespace is::debug
