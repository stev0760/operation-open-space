#include "formats/race_records.h"

#include <algorithm>

namespace is::fmt {

namespace {

constexpr std::size_t kHoldersAt = 0x14, kTimesAt = 0x32;

bool has_time(int category, int slot) {
    return category >= 0 && category < kRaceCategories && slot >= 0 && slot < kRaceSlots;
}
std::size_t holder_at(int category) { return kHoldersAt + kRaceRecordHolder * static_cast<std::size_t>(category); }
std::size_t time_at(int category, int slot) { return kTimesAt + 2 * static_cast<std::size_t>(kRaceSlots * category + slot); }

// A name as the record can hold it, its NUL left room for.
std::string_view cut_to(std::string_view s, std::size_t size) { return s.substr(0, size - 1); }

}  // namespace

RaceRecord::RaceRecord(std::string_view ship) { put_text(0, kRaceRecordShip, ship); }

std::string RaceRecord::text(std::size_t at, std::size_t size) const {
    std::string s;
    for (std::size_t k = at; k < at + size && bytes_[k] != 0; ++k) s += static_cast<char>(bytes_[k]);
    return s;
}

// lstrcpy: the text and its NUL; the bytes behind it stay as they were.
void RaceRecord::put_text(std::size_t at, std::size_t size, std::string_view s) {
    std::size_t k = at;
    for (const char c : cut_to(s, size)) bytes_[k++] = static_cast<std::uint8_t>(c);
    bytes_[k] = 0;
}

std::string RaceRecord::ship() const { return text(0, kRaceRecordShip); }

std::string RaceRecord::holder(int category) const {
    return has_time(category, 0) ? text(holder_at(category), kRaceRecordHolder) : std::string();
}

std::uint16_t RaceRecord::best(int category, int slot) const {
    if (!has_time(category, slot)) return 0;
    const std::size_t at = time_at(category, slot);
    return static_cast<std::uint16_t>(bytes_[at] | bytes_[at + 1] << 8);
}

bool RaceRecord::improves(int category, int slot, std::uint16_t frames) const {
    if (frames == 0 || !has_time(category, slot)) return false;
    const std::uint16_t stands = best(category, slot);
    return stands == 0 || frames < stands;
}

void RaceRecord::set_best(int category, int slot, std::uint16_t frames, std::string_view holder_name) {
    if (!has_time(category, slot)) return;
    const std::size_t at = time_at(category, slot);
    bytes_[at] = static_cast<std::uint8_t>(frames & 0xff);
    bytes_[at + 1] = static_cast<std::uint8_t>(frames >> 8);
    put_text(holder_at(category), kRaceRecordHolder, holder_name);
}

std::vector<RaceRecord> read_race_records(const std::vector<std::uint8_t>& file) {
    std::vector<RaceRecord> table;
    const std::size_t count = std::min(file.size() / kRaceRecordSize, kRaceRecordsMost);
    for (std::size_t r = 0; r < count; ++r) {
        std::array<std::uint8_t, kRaceRecordSize> bytes{};
        for (std::size_t k = 0; k < bytes.size(); ++k) bytes[k] = file[r * kRaceRecordSize + k];
        table.emplace_back(bytes);
    }
    return table;
}

std::vector<std::uint8_t> write_race_records(const std::vector<RaceRecord>& table) {
    std::vector<std::uint8_t> file;
    file.reserve(table.size() * kRaceRecordSize);
    for (const RaceRecord& r : table) file.insert(file.end(), r.bytes().begin(), r.bytes().end());
    return file;
}

std::size_t race_record_of(std::vector<RaceRecord>& table, std::string_view ship) {
    const std::string_view key = cut_to(ship, kRaceRecordShip);
    for (std::size_t r = 0; r < table.size(); ++r)
        if (table[r].ship() == key) return r;
    table.emplace_back(key);
    return table.size() - 1;
}

}  // namespace is::fmt
