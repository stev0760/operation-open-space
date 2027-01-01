// A race course's record file, `RacePath` + name + ".rac": 66-byte records with no header, one for each ship that has
// raced there (docs/re/formats.md "Race records", races.md "Race records"). Portable; the caller moves the bytes.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace is::fmt {

constexpr std::size_t kRaceRecordSize = 0x42;
constexpr std::size_t kRaceRecordShip = 20;    // bytes of the ship's name with its NUL
constexpr std::size_t kRaceRecordHolder = 10;  // bytes of a holder's name with its NUL
// The original keeps a file's length in a signed word, so a table is this long at most [BYTES seg6:0x8bf1-0x8c00]
// [DESIGN: the rest of a longer file is not read].
constexpr std::size_t kRaceRecordsMost = 0x7fff / kRaceRecordSize;

// The categories c and the slots s of a time.
constexpr int kRaceBestLap = 0, kRaceFiveLaps = 1, kRaceTenLaps = 2;
constexpr int kRaceCategories = 3;
constexpr int kRaceSlotPlayer = 0, kRaceSlotAny = 1;
constexpr int kRaceSlots = 2;

// One ship's record. It keeps the file's bytes, so that what the original left behind a name's NUL is written back as it
// was read.
class RaceRecord {
public:
    RaceRecord() = default;                                        // all zero
    explicit RaceRecord(std::string_view ship);                     // a new one of this ship
    explicit RaceRecord(const std::array<std::uint8_t, kRaceRecordSize>& bytes) : bytes_(bytes) {}

    // +0x00: the design's name, the record's key.
    std::string ship() const;
    // +0x14 + 10c: who set the category's last improved time, for both slots.
    std::string holder(int category) const;
    // +0x32 + 4c + 2s, in wave frames, 0 for none; 0 for a category or a slot that does not exist.
    std::uint16_t best(int category, int slot) const;
    // Whether `frames` takes the place of the time that stands there: one that is lower, or any where none stands. 0
    // frames is no time [BYTES seg6:0x8d5f-0x8d8a].
    bool improves(int category, int slot, std::uint16_t frames) const;
    // The time and its holder [BYTES seg6:0x8d8c-0x8dee]. The original copies a name of any length into the holder's 10
    // bytes, over the next holder or the times; here it is cut to 9 characters [DESIGN ADR 0016 decision 2].
    void set_best(int category, int slot, std::uint16_t frames, std::string_view holder_name);

    const std::array<std::uint8_t, kRaceRecordSize>& bytes() const { return bytes_; }

private:
    std::string text(std::size_t at, std::size_t size) const;
    void put_text(std::size_t at, std::size_t size, std::string_view s);

    std::array<std::uint8_t, kRaceRecordSize> bytes_{};
};

// The file as a table: as many records as its length holds; what is left behind the last one is dropped [BYTES
// seg6:0x8be5-0x8c06].
std::vector<RaceRecord> read_race_records(const std::vector<std::uint8_t>& file);
// The table as a file, its records and nothing else [BYTES seg6:0x8e63-0x8e73].
std::vector<std::uint8_t> write_race_records(const std::vector<RaceRecord>& table);

// The index of the ship's record, which is added at the end when the table has none [BYTES seg6:0x8cc0-0x8d5a].
std::size_t race_record_of(std::vector<RaceRecord>& table, std::string_view ship);

}  // namespace is::fmt
