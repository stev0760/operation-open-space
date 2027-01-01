// Test helper: a World from the snapshots of the original's memory (hazard_dump.h): the words of
// DGROUP that a wave's set-up reads before anything writes them, the ship records, the roster and
// the directory records. Portable and header-only.
#pragma once

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

#include "hazard_dump.h"
#include "world/record_bytes.h"
#include "world/relations.h"
#include "world/roster_build.h"
#include "world/world.h"

namespace is::test {

// The bytes of a bulk file, none when it is absent.
inline std::vector<std::uint8_t> file_bytes(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

// The Rec-sized records of a block, in order.
template <class Rec>
std::vector<Rec> records_from(const std::vector<std::uint8_t>& block) {
    std::vector<Rec> out(block.size() / sizeof(Rec));
    for (std::size_t i = 0; i < out.size(); ++i)
        for (std::size_t off = 0; off < sizeof(Rec); ++off)
            world::set_record_byte(out[i], static_cast<int>(off), block[i * sizeof(Rec) + off]);
    return out;
}

// The words a game carries into the next wave's set-up, from a snapshot taken before it.
inline void game_words_from(world::World& w, const hazard_dump::Dump& n) {
    w.wave = n.word(0x91f8);
    w.rating = n.dword(0x5078);
    w.score = n.dword(0x1e58);
    w.restored = n.word(0x92e4);
    w.player = n.word(0x9646);
    w.last_ship = n.word(0x9316);
    w.player_roster = n.word(0x931c);
    w.kind = n.word(0x9320);
    w.race.course = n.word(0x9322);
    w.opponents = n.word(0x9338);
    w.teammates = n.word(0x9336);
    w.budget_spent = n.word(0x992);
    w.warrant = n.word(0x9346);
    w.violence = n.word(0x9432);
    w.crimes_session = n.word(0x964a);
    w.violence_class = n.word(0x9332);
    w.patrol_wanted = n.word(0x932c);
    w.race.last_wave = n.word(0x94ca);
    w.w93ac = n.word(0x93ac);
    w.directory_icons = n.word(0x94a6);
    w.race.won = n.word(0x967c);
    for (std::size_t i = 0; i < w.teaching_waves.size(); ++i) w.teaching_waves[i] = n.word(0x986 + 2 * static_cast<int>(i));
    for (std::size_t c = 0; c < w.class_seen.size(); ++c) w.class_seen[c] = n.byte(0x1822 + static_cast<int>(c));
    for (std::size_t k = 0; k < 2; ++k) {
        const int o = 2 * static_cast<int>(k);
        w.hazard_class[k] = n.word(0x4ed4 + o);
        w.gun_counts[k] = n.word(0x4ee0 + o);
        w.block_counts[k] = n.word(0x4ee4 + o);
        w.block_classes[k] = n.word(0x4ee8 + o);
    }
    constexpr int kStride = static_cast<int>(world::kShipRecordSize);  // DGROUP:0x7090 + 0x15a·i
    for (int i = 0; i < world::kShipCount; ++i)
        for (int off = 0; off < kStride; off += 2)
            world::set_ship_w(w.ships[static_cast<std::size_t>(i)], off, lo16(n.word(0x7090 + kStride * i + off)));
    w.program_path = n.cstr(0x8f7a);
}

// What Enter hands over (nav.md "Values handed to the wave set-up"), from a snapshot taken after it.
inline void handover_from(world::World& w, const hazard_dump::Dump& b) {
    w.handover.directory = b.cstr(0x38c8);
    w.handover.race = b.word(0x94e);
    w.handover.duel = b.word(0x950);
    w.race.difficulty = b.word(0x94a8);
    w.race.opponent = b.word(0x94aa);
    w.race.laps = b.word(0x9ea0);
    w.handover.demons_gate = b.word(0x92e8);
    w.added = b.word(0x94b0);
    w.record = b.word(0x94a2);
    w.dir();
}

// The settings and the screen the set-up reads: the INI's keys as the original holds them.
inline void settings_from(world::World& w, const hazard_dump::Dump& n) {
    w.size = n.word(0x9156);
    w.shift = n.word(0x9150);
    w.detail = n.word(0x9208);
    w.complex = n.word(0x8ff8);
    w.meal = n.word(0x9214);
    w.edition = n.word(0x920c);
    w.plus = n.word(0x11aa);
    w.W = n.word(0x90ea);
    w.H = n.word(0x90ec);
    w.star_count = n.word(0x9152);
}

// The tables between the ships' roster records: the killers and their waves, the victims' designs,
// the player's crimes and the teams' 8 x 8 table.
inline void roster_tables_from(world::World& w, const hazard_dump::Dump& n) {
    for (std::size_t i = 0; i < w.killers.size(); ++i) w.killers[i] = n.word(0x4eec + 2 * static_cast<int>(i));
    world::ContactWords& cw = world::contact_words(w);
    for (std::size_t i = 0; i < cw.killer_waves.size(); ++i) cw.killer_waves[i] = n.word(0x4fd0 + 2 * static_cast<int>(i));
    for (std::size_t i = 0; i < cw.victim_designs.size(); ++i)
        cw.victim_designs[i] = n.word(0x6b10 + 2 * static_cast<int>(i));
    for (std::size_t i = 0; i < w.crimes.size(); ++i) {
        w.crimes[i] = n.byte(0xa14d + static_cast<int>(i));
        w.crimes_served[i] = n.byte(0xa157 + static_cast<int>(i));
    }
    world::RosterWords& rw = world::roster_words(w);
    for (std::size_t i = 0; i < rw.team_table.size(); ++i) rw.team_table[i] = n.word(0x3824 + 2 * static_cast<int>(i));
}

// The directory records DGROUP:0x69f4 from their block.
inline void directories_from(world::World& w, const std::vector<std::uint8_t>& block) {
    w.records.assign(block.size() / world::kDirRecordSize, world::DirRecord{});
    for (std::size_t i = 0; i < w.records.size(); ++i)
        std::copy_n(block.begin() + static_cast<std::ptrdiff_t>(i * world::kDirRecordSize), world::kDirRecordSize,
                    w.records[i].b.begin());
}

}  // namespace is::test
