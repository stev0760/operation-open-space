// What the players of waves (wave_player.h) see of a wave: the player's ship and what there is to do. Reads
// the World alone, every record through its check. Portable.
#pragma once

#include <cstdint>

#include "world/world.h"

namespace is::debug {

constexpr int kPoolOfPods = 11;  // structs.md "Wave contents"
constexpr int kNoOrder = 0;      // ShipRecord::order

// What the players of waves have in common.
constexpr int kQuietSeconds = 1;                  // no key at the start of a wave
constexpr std::uint32_t kModeMs = 1000;           // for the mode to change after F12
constexpr std::uint32_t kNeedsEveryMs = 30'000;   // from one look at the ship's needs to the next

// The object is there and in play.
bool in_play(const world::World& w, int pool, int rec);
bool any_in_play(const world::World& w, int pool);

struct OwnShip {
    bool obeys = false;    // it is there, alive and free, and the player's keys reach it
    int order = kNoOrder;
    int mark_pool = -1, mark_rec = -1;
    int fuel = 0;
    int weakest = 0;       // the health of the worse of engine and thrusters
    std::int64_t money = 0;
};
OwnShip own_ship(const world::World& w, std::uint32_t now);

constexpr int kLowFuel = 200;
constexpr int kLowHealth = 30;                  // of 100
constexpr std::int64_t kMoneyForRepairs = 300;  // hundredths of an icon

// A race and Demon's Gate refuse Command mode [BYTES seg11:0x6d7b-0x6d92].
bool flown_by_hand(const world::World& w);

// A ship to attack: in the wave, not the player's, not in the ambulance's hands, and no friend unless
// `any` will do.
bool worth_attacking(const world::World& w, int rec, bool any);
bool any_ship_to_attack(const world::World& w, bool any);

// The player's ship has less than a third of its tank left, by the percents that the races and the duels go by.
bool low_on_fuel(const world::World& w);

// A duel: the ships that the player's has still to beat, in the wave or waiting to enter it.
int opponents_left(const world::World& w);

}  // namespace is::debug
