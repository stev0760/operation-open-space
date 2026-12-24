// A record's bytes at the original's offsets: the one door to them. Portable.
//
// The records of records.h are standard layout with every member at its original offset (the
// static_asserts there and in records.cpp), so a record's object representation is the
// original's image, and a field that has no member yet is reached by its offset through these.
//
// An offset outside the record reads 0 and loses the write, logged once per record type
// [DESIGN ADR 0016 decision 2]: the original has no bound there and reaches the record that
// follows.
#pragma once

#include <cstdint>
#include <type_traits>

#include "base/arith16.h"
#include "base/guard.h"
#include "world/records.h"

namespace is::world {

// Where the original keeps the records of a type, for the guard's log line.
template <class Rec>
inline constexpr const char* kRecordHome = "a record";
template <>
inline constexpr const char* kRecordHome<ShipRecord> = "DGROUP:0x7090";
template <>
inline constexpr const char* kRecordHome<ObjectRecord> = "DGROUP:0x1df8";
template <>
inline constexpr const char* kRecordHome<RosterRecord> = "DGROUP:0x6e24";

// Whether `width` bytes at `off` lie inside a record of type Rec.
template <class Rec>
constexpr bool in_record(int off, int width) {
    return off >= 0 && off <= static_cast<int>(sizeof(Rec)) - width;
}

namespace record_detail {

template <class Rec>
void outside() {
    static_assert(std::is_standard_layout_v<Rec> && std::is_trivially_copyable_v<Rec>,
                  "a record is a plain image of the original's bytes");
    base::guard_todo_site("an offset outside the record reads 0 and loses the write", kRecordHome<Rec>);
}
template <class Rec>
const unsigned char* bytes(const Rec& r) {
    return reinterpret_cast<const unsigned char*>(&r);
}
template <class Rec>
unsigned char* bytes(Rec& r) {
    return reinterpret_cast<unsigned char*>(&r);
}

}  // namespace record_detail

// The byte at `off`.
template <class Rec>
std::uint8_t record_byte(const Rec& r, int off) {
    if (!in_record<Rec>(off, 1)) {
        record_detail::outside<Rec>();
        return 0;
    }
    return record_detail::bytes(r)[off];
}
template <class Rec>
void set_record_byte(Rec& r, int off, std::uint8_t v) {
    if (!in_record<Rec>(off, 1)) {
        record_detail::outside<Rec>();
        return;
    }
    record_detail::bytes(r)[off] = v;
}
// The byte at `off` to read and write in place. Outside the record it is a scratch byte, 0 at
// each such call.
template <class Rec>
std::uint8_t& record_byte_ref(Rec& r, int off) {
    if (!in_record<Rec>(off, 1)) {
        static std::uint8_t scratch = 0;
        record_detail::outside<Rec>();
        scratch = 0;
        return scratch;
    }
    return record_detail::bytes(r)[off];
}

// The word at `off`, low byte first, signed.
template <class Rec>
std::int16_t record_word(const Rec& r, int off) {
    if (!in_record<Rec>(off, 2)) {
        record_detail::outside<Rec>();
        return 0;
    }
    const unsigned char* p = record_detail::bytes(r) + off;
    return to_i16(static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8));
}
template <class Rec>
void set_record_word(Rec& r, int off, std::int16_t v) {
    if (!in_record<Rec>(off, 2)) {
        record_detail::outside<Rec>();
        return;
    }
    const std::uint16_t u = static_cast<std::uint16_t>(v);
    unsigned char* p = record_detail::bytes(r) + off;
    p[0] = static_cast<unsigned char>(u & 0xffu);
    p[1] = static_cast<unsigned char>(u >> 8);
}

// The dword at `off`, low word first.
template <class Rec>
std::uint32_t record_dword(const Rec& r, int off) {
    if (!in_record<Rec>(off, 4)) {
        record_detail::outside<Rec>();
        return 0;
    }
    const unsigned char* p = record_detail::bytes(r) + off;
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}
template <class Rec>
void set_record_dword(Rec& r, int off, std::uint32_t v) {
    if (!in_record<Rec>(off, 4)) {
        record_detail::outside<Rec>();
        return;
    }
    unsigned char* p = record_detail::bytes(r) + off;
    p[0] = static_cast<unsigned char>(v & 0xffu);
    p[1] = static_cast<unsigned char>((v >> 8) & 0xffu);
    p[2] = static_cast<unsigned char>((v >> 16) & 0xffu);
    p[3] = static_cast<unsigned char>(v >> 24);
}

}  // namespace is::world
