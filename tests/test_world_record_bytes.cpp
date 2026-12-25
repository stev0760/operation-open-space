// A record's bytes at the original's offsets (src/world/record_bytes.h) and the accessor
// families built on it: inside the record they read and write the members' bytes; outside it a
// read is 0, a write is lost and the record that follows is untouched [DESIGN ADR 0016
// decision 2].
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "base/guard.h"
#include "doctest.h"
#include "world/effects.h"
#include "world/pilot.h"
#include "world/record_bytes.h"
#include "world/records.h"
#include "world/world.h"

using namespace is;
using namespace is::world;

namespace {

// The guard log's lines while in scope; the sink before it is restored at the end.
struct GuardLog {
    std::vector<std::string> lines;
    base::GuardTodo before = base::guard_sink();
    GuardLog() {
        base::set_guard_todo([this](const std::string& what, const char* address) { lines.push_back(what + " " + address); });
    }
    ~GuardLog() { base::set_guard_todo(before); }
    GuardLog(const GuardLog&) = delete;
    GuardLog& operator=(const GuardLog&) = delete;
};

// A record with a neighbour on each side, as the original's tables have them.
template <class Rec>
struct Three {
    std::array<Rec, 3> r{};
    Rec& mid() { return r[1]; }
    bool neighbours_zero() const {
        const auto zero = [](const Rec& x) {
            const auto* p = reinterpret_cast<const unsigned char*>(&x);
            for (std::size_t i = 0; i < sizeof(Rec); ++i)
                if (p[i] != 0) return false;
            return true;
        };
        return zero(r[0]) && zero(r[2]);
    }
};

const int kShipSize = static_cast<int>(sizeof(ShipRecord));

// A record type of one test case alone, so that no other can have used up its guard's one line.
struct OwnRecord {
    std::array<std::uint8_t, 4> b{};
};

}  // namespace

namespace is::world {
template <>
inline constexpr const char* kRecordHome<OwnRecord> = "the record of a test";
}  // namespace is::world

TEST_CASE("record bytes: the bound of each width") {
    CHECK(in_record<ShipRecord>(0, 1));
    CHECK(in_record<ShipRecord>(kShipSize - 1, 1));
    CHECK_FALSE(in_record<ShipRecord>(kShipSize, 1));
    CHECK(in_record<ShipRecord>(kShipSize - 2, 2));
    CHECK_FALSE(in_record<ShipRecord>(kShipSize - 1, 2));
    CHECK(in_record<ShipRecord>(kShipSize - 4, 4));
    CHECK_FALSE(in_record<ShipRecord>(kShipSize - 3, 4));
    CHECK_FALSE(in_record<ShipRecord>(-1, 1));
    CHECK_FALSE(in_record<ShipRecord>(-0x7fffffff - 1, 4));
    CHECK_FALSE(in_record<ShipRecord>(0x7fffffff, 4));
}

TEST_CASE("record bytes: inside the record the bytes are the members'") {
    ShipRecord s{};
    s.fuel = 0x1234;  // +0x1e
    CHECK(record_word(s, 0x1e) == 0x1234);
    CHECK(record_byte(s, 0x1e) == 0x34);
    CHECK(record_byte(s, 0x1f) == 0x12);
    set_record_word(s, 0x1e, std::int16_t{-2});
    CHECK(s.fuel == -2);
    set_record_byte(s, 0x1e, 0x80);
    CHECK(s.fuel == static_cast<std::int16_t>(0xff80 - 0x10000));
    set_record_byte(s, 0x1f, 0x01);
    CHECK(s.fuel == 0x0180);

    set_record_dword(s, 0x84, 0x89abcdefu);  // +0x84 the lock-out time
    CHECK(record_dword(s, 0x84) == 0x89abcdefu);
    CHECK(record_word(s, 0x84) == static_cast<std::int16_t>(0xcdef - 0x10000));
    CHECK(record_word(s, 0x86) == static_cast<std::int16_t>(0x89ab - 0x10000));
    CHECK(record_byte(s, 0x87) == 0x89);

    // The last byte, word and dword of the record are inside it.
    set_record_byte(s, kShipSize - 1, 0x5a);
    CHECK(record_byte(s, kShipSize - 1) == 0x5a);
    set_record_word(s, kShipSize - 2, 0x1122);
    CHECK(record_word(s, kShipSize - 2) == 0x1122);
    set_record_dword(s, kShipSize - 4, 0x01020304u);
    CHECK(record_dword(s, kShipSize - 4) == 0x01020304u);
}

TEST_CASE("record bytes: outside the record a read is 0 and a write is lost") {
    GuardLog log;
    Three<ShipRecord> t;
    ShipRecord& s = t.mid();
    for (int off : {-0x7fffffff - 1, -0x15a, -4, -2, -1, kShipSize, kShipSize + 1, 2 * kShipSize, 0x7fffffff}) {
        CAPTURE(off);
        CHECK(record_byte(s, off) == 0);
        CHECK(record_word(s, off) == 0);
        CHECK(record_dword(s, off) == 0u);
        set_record_byte(s, off, 0xff);
        set_record_word(s, off, std::int16_t{-1});
        set_record_dword(s, off, 0xffffffffu);
        CHECK(record_byte(s, off) == 0);  // still 0 after the writes: nothing kept them
        CHECK(record_word(s, off) == 0);
        CHECK(record_dword(s, off) == 0u);
    }
    // A word or a dword that straddles the record's end is outside as a whole.
    set_record_byte(s, kShipSize - 1, 0x77);
    CHECK(record_word(s, kShipSize - 1) == 0);
    CHECK(record_dword(s, kShipSize - 3) == 0u);
    set_record_word(s, kShipSize - 1, std::int16_t{0x0101});
    set_record_dword(s, kShipSize - 2, 0x02020202u);
    CHECK(record_byte(s, kShipSize - 1) == 0x77);
    CHECK(record_byte(s, kShipSize - 2) == 0);
    CHECK(t.neighbours_zero());
}

TEST_CASE("record bytes: the roster record's byte at every offset, inside and outside") {
    GuardLog log;
    const int size = static_cast<int>(sizeof(RosterRecord));
    for (int off = -2 * size; off < 3 * size; ++off) {
        CAPTURE(off);
        Three<RosterRecord> t;
        RosterRecord& r = t.mid();
        CHECK(record_byte(r, off) == 0);
        set_record_byte(r, off, 0xa5);
        const bool inside = off >= 0 && off < size;
        CHECK(record_byte(r, off) == (inside ? 0xa5 : 0));
        // The write reached the byte at `off` and no other, or no byte at all.
        const auto* p = reinterpret_cast<const unsigned char*>(&r);
        int written = 0;
        for (int k = 0; k < size; ++k) written += p[k] != 0;
        CHECK(written == (inside ? 1 : 0));
        if (inside) CHECK(p[off] == 0xa5);
        CHECK(t.neighbours_zero());
    }
    // One line for the record type, whatever the number of accesses (none if an earlier test case
    // of this run used the flag up; that the line comes at all is the last case's to show).
    CHECK(log.lines.size() <= 1);
}

TEST_CASE("record bytes: the ship record's accessors share the bound") {
    GuardLog log;
    Three<ShipRecord> t;
    ShipRecord& s = t.mid();
    // Inside: the accessors agree with each other and with the members.
    set_ship_w(s, 0x1e, std::int16_t{0x0102});
    CHECK(s.fuel == 0x0102);
    CHECK(ship_w(s, 0x1e) == 0x0102);
    CHECK(ship_b(s, 0x1e) == 0x02);
    set_ship_sb(s, 0x1e, std::int8_t{-1});
    CHECK(ship_sb(s, 0x1e) == -1);
    set_ship_b(s, 0x1f, 0xff);
    CHECK(ship_b(s, 0x1f) == 0xff);
    CHECK(s.fuel == -1);
    set_ship_d(s, 0x84, 0xdeadbeefu);
    CHECK(ship_d(s, 0x84) == 0xdeadbeefu);
    set_ship_b(s, 0x1e, 0);
    set_ship_w(s, 0x1e, 0);
    set_ship_d(s, 0x84, 0);

    // Outside: a run's index far past the eight ships (pilot.h's runs take a ship number j).
    for (int off : {-1, kShipSize, pw::kFight0 + 0x40, pw::kGrudge0 + 300, kShipSize + 0x1e}) {
        CAPTURE(off);
        CHECK(ship_b(s, off) == 0);
        CHECK(ship_sb(s, off) == 0);
        CHECK(ship_w(s, off) == 0);
        CHECK(ship_d(s, off) == 0u);
        set_ship_b(s, off, 0xff);
        set_ship_sb(s, off, std::int8_t{-1});
        set_ship_w(s, off, std::int16_t{-1});
        set_ship_d(s, off, 0xffffffffu);
    }
    CHECK(t.neighbours_zero());
    const auto zero = [](const ShipRecord& x) {
        const auto* p = reinterpret_cast<const unsigned char*>(&x);
        for (std::size_t i = 0; i < sizeof x; ++i)
            if (p[i] != 0) return false;
        return true;
    };
    CHECK(zero(s));
}

TEST_CASE("record bytes: the object record's words share the bound") {
    GuardLog log;
    Three<ObjectRecord> t;
    ObjectRecord& o = t.mid();
    o.x = 0x0456;  // +0x04
    CHECK(record_word(o, 0x04) == 0x0456);
    set_record_word(o, 0x04, lo16(0x10789));
    CHECK(o.x == 0x0789);
    const int size = static_cast<int>(sizeof(ObjectRecord));
    for (int off : {-2, -1, size - 1, size, size + 4}) {
        CAPTURE(off);
        CHECK(record_word(o, off) == 0);
        set_record_word(o, off, -1);
    }
    CHECK(o.x == 0x0789);
    CHECK(t.neighbours_zero());
}

TEST_CASE("record bytes: a guard logs once per record type, with the table's address") {
    GuardLog log;
    ShipRecord s{};
    PodRecord p{};
    (void)record_byte(s, -1);
    (void)record_word(s, 0x7000);
    set_record_dword(s, -8, 1);
    (void)record_word(p, 0x34);
    (void)record_word(p, 0x33);
    int ship = 0, pod = 0;
    for (const std::string& l : log.lines) {
        if (l.find("DGROUP:0x7090") != std::string::npos) ++ship;
        if (l.find("DGROUP:0x8560") != std::string::npos) ++pod;
    }
    // At most once each: an earlier test case of this run may already have logged the ship's.
    CHECK(ship <= 1);
    CHECK(pod <= 1);
    CHECK(record_word(p, 0x32) == 0);  // the last word of a zeroed pod record, inside it
    // A type that nothing has used before: no line inside the record, then exactly one.
    OwnRecord own;
    set_record_byte(own, 3, 7);
    CHECK(record_byte(own, 3) == 7);
    const auto own_lines = [&log] {
        return std::count(log.lines.begin(), log.lines.end(), "an offset outside the record reads 0 and loses the write the record of a test");
    };
    CHECK(own_lines() == 0);
    CHECK(record_byte(own, 4) == 0);
    CHECK(own_lines() == 1);
    set_record_byte(own, -1, 7);
    CHECK(own_lines() == 1);
}
