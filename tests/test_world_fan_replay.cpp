// The FAN's push on a ship at rest, replayed row by row: the port's gun routine seg12:0x5636
// (src/world/hazard_guns.cpp fan_push_objects) against the 3331 samples of
// work/oracle/hazards-0004/tf_3/replay.tsv, the player's position and velocity every 20 ms while
// the ship drifts among the seven FANs of a wave with no key pressed (oracle/digests/hazards-0005.md
// "The fan's force on a ship at rest"). The table holds two of the FANs; the other five, the ship's
// heading and its mass come from the watcher files the table was made of. A frame moves the ship by
// its velocity, takes the drag from it on five frames of nine (world.md "Drift and drag") and then
// adds every FAN's push; so a row that spans one frame tells the push. Skipped without the
// recording. Portable.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "doctest.h"
#include "hazard_dump.h"
#include "shell/rng.h"
#include "world/flight.h"
#include "world/hazard_blocks.h"
#include "world/hazard_guns.h"
#include "world/record_bytes.h"
#include "world/shots.h"
#include "world/update.h"
#include "world/visibility.h"
#include "world/world.h"

using namespace is::world;
namespace fs = std::filesystem;
namespace hd = is::test::hazard_dump;

namespace {

constexpr int kFirstFan = 14, kFans = 7;    // the pool-8 records 14 ... 20 of the wave
constexpr std::int16_t kShipDrag = 20;      // the ship's word +0x0e, DGROUP:0x709e in ish-B0.bin

// ---- the recording

// A line of a watcher file: the bytes of a record from an offset on, at the time they changed.
struct Sample {
    int ms = 0;
    std::vector<std::uint8_t> bytes;
    std::int16_t word(std::size_t off) const {
        return off + 1 < bytes.size() ? is::to_i16(static_cast<std::uint32_t>(bytes[off] | (bytes[off + 1] << 8))) : std::int16_t{0};
    }
};

// "08:07:04.581 +4797ms INSPACE DGROUP:0x0038 chg 00 00 ...": the lines of at least `least` bytes.
std::vector<Sample> read_watch(const fs::path& path, std::size_t least) {
    std::vector<Sample> out;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream in(line);
        std::string clock, offset, program, address, kind, byte;
        if (!(in >> clock >> offset >> program >> address >> kind) || (kind != "init" && kind != "chg")) continue;
        if (clock.size() != 12 || clock[2] != ':') continue;
        Sample s;
        s.ms = ((std::atoi(clock.substr(0, 2).c_str()) * 60 + std::atoi(clock.substr(3, 2).c_str())) * 60 +
                std::atoi(clock.substr(6, 2).c_str())) *
                   1000 +
               std::atoi(clock.substr(9, 3).c_str());
        while (in >> byte) s.bytes.push_back(static_cast<std::uint8_t>(std::strtoul(byte.c_str(), nullptr, 16)));
        if (s.bytes.size() >= least) out.push_back(std::move(s));
    }
    return out;
}

// The index of the last sample at or before a time, 0 before the first.
std::size_t sample_at(const std::vector<Sample>& samples, int ms) {
    const auto after = std::upper_bound(samples.begin(), samples.end(), ms, [](int t, const Sample& s) { return t < s.ms; });
    return after == samples.begin() ? 0 : static_cast<std::size_t>(after - samples.begin()) - 1;
}

// A row of replay.tsv: the player's words, and the two FANs' positions the table holds.
struct Row {
    int ms = 0;
    std::int16_t x = 0, y = 0, vx = 0, vy = 0;
};

std::vector<Row> read_rows(const fs::path& path) {
    std::vector<Row> out;
    std::ifstream f(path);
    std::string line;
    std::getline(f, line);  // the names of the columns: t_ms, game_tick_ms, placement, px, py, vx, vy, ...
    while (std::getline(f, line)) {
        std::istringstream in(line);
        std::array<int, 7> v{};
        for (int& cell : v) in >> cell;
        out.push_back({v[0], static_cast<std::int16_t>(v[3]), static_cast<std::int16_t>(v[4]), static_cast<std::int16_t>(v[5]),
                       static_cast<std::int16_t>(v[6])});
    }
    return out;
}

struct Recording {
    std::vector<Row> rows;
    int start = 0;                  // the time of the first row
    std::vector<Sample> ship, ship_tail;  // the player's object from +0x00 and from +0x38
    std::array<std::vector<Sample>, kFans> fans{};
};

// ---- the port's gun routine on one FAN and the ship

class ListHost : public UpdateHost {
public:
    VisibilityGlobals vis;
    ShotState slots;
    std::uint16_t collide(std::int16_t) override { return 0xffffu; }
    Blitter* blitter() override { return nullptr; }
    const VisibilityGlobals* visible_list() override { return &vis; }
    ShotState& shots() override { return slots; }
};

struct Rig {
    World w;
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyLatch keys;
    JoyState joy;
    JoyButtons jb;
    is::shell::Rng rng;
    ListHost host;
    GunHost guns;
    GunWords words;
    UpdateCtx c{FlightCtx{w.pools, w.ships, g, keys, host, rng, w.play_mode, w.race}, f, view, host, joy, jb};

    Rig() {
        host.world = &w;
        g.ship_pool = kPoolShips;
        w.kind = 4;
        view.play_w = 1024;
        view.play_h = 683;
        w.pools.set_in_use(kPoolShips, 1);
        w.pools.resize(kPoolGatePosts, 1);
        w.pools.set_in_use(kPoolGatePosts, 1);
        w.gun_retarget_due = 0xffffffffu;
        host.vis.count = 1;
        host.vis.pool[0] = kPoolShips;
        host.vis.rec[0] = 0;
    }
    // What the FAN `fan` does to the velocity of a ship at (x, y) of mass `mass`.
    VelocityStep push(const Sample& fan, std::int16_t weapon, const Row& ship, std::int16_t mass) {
        ObjectRecord& F = w.pools.rec(kPoolGatePosts, 0);
        for (std::size_t off = 0; off + 1 < fan.bytes.size(); off += 2) set_record_word(F, static_cast<int>(off), fan.word(off));
        F.fixed = 1;
        hazard_entry(w, 0).weapon() = weapon;
        hazard_entry(w, 0).kind() = kHazardKindGun;
        ObjectRecord& S = w.pools.rec(kPoolShips, 0);
        S = ObjectRecord{};
        S.x = ship.x;
        S.y = ship.y;
        S.mass = mass;
        if (F.state == 0) move_gun_hazard(c, w, words, guns, 0);
        return {S.vx, S.vy};
    }
};

// The integrator's step on one axis (seg8:0x1b54).
std::int16_t moved(std::int16_t p, std::int16_t v) {
    const std::int16_t q = is::add16(p, v);
    return q > 25600 ? std::int16_t{0} : q < 0 ? std::int16_t{25600}
                                               : q;
}

// ---- the replay

// What a row shows against the port's push.
enum class Verdict {
    kAgrees,
    kSampledInside,  // the sample fell after the frame's move and before its push
    kContact,        // the ship's square met a FAN's: the collision's response is in the change
    kJump,           // a bounce off another object, more than 20 on an axis
    kOther,
};

struct Tally {
    int frames = 0;       // the rows that span one frame
    int near = 0;         // ... with a FAN on screen within its reach
    int agrees_far = 0;
    int agrees = 0, sampled_inside = 0, contact = 0, jump = 0;
    int agrees_without_push = 0;  // the control
    std::vector<int> other;       // the rows left, by their t_ms
};

struct Change {
    int x = 0, y = 0;
};
bool operator==(const Change& a, const Change& b) { return a.x == b.x && a.y == b.y; }

class Replay {
public:
    explicit Replay(const Recording& r) : r_(r) {}

    Tally run() {
        for (std::size_t n = 1; n < r_.rows.size(); ++n) row(n);
        return tally_;
    }

private:
    // The changes one FAN can have made in the frame that ends at `ms`: from its sample then and
    // from the ones beside it, because the watchers read one record after the other and the FANs
    // of a place move.
    struct FanWork {
        std::vector<Change> changes;
        bool near = false, touches = false;
    };
    FanWork fan_work(int fan, int ms, const Row& before, const Row& after, std::int16_t mass, std::int16_t ship_extent) {
        FanWork out;
        const std::vector<Sample>& samples = r_.fans[static_cast<std::size_t>(fan)];
        const std::size_t now = sample_at(samples, ms);
        const std::size_t first = now > 0 ? now - 1 : 0, last = std::min(now + 1, samples.size() - 1);
        for (std::size_t k = first; k <= last; ++k) {
            const Sample& s = samples[k];
            const std::int16_t fan_x = s.word(0x04), fan_y = s.word(0x06), extent = s.word(0x20);
            std::int16_t dx = 0, dy = 0;
            const bool blows = s.word(0x18) == 0 && s.word(0x1a) != 0;
            const VelocityStep v = rig_.push(s, kWeapon[static_cast<std::size_t>(fan)], after, mass);
            const Change change{v.vx, v.vy};
            if (std::find(out.changes.begin(), out.changes.end(), change) == out.changes.end()) out.changes.push_back(change);
            if (blows && distance_cells(after.x, after.y, fan_x, fan_y, dx, dy) < kFanReach) out.near = true;
            for (const Row* at : {&before, &after})
                if (at->x < fan_x + extent + kTouch && fan_x < at->x + ship_extent + kTouch && at->y < fan_y + extent + kTouch &&
                    fan_y < at->y + ship_extent + kTouch)
                    out.touches = true;
        }
        return out;
    }

    // Whether the FANs' changes can add up to `left`.
    static bool adds_up(const std::array<FanWork, kFans>& work, std::size_t fan, const Change& left) {
        if (fan == work.size()) return left == Change{};
        return std::any_of(work[fan].changes.begin(), work[fan].changes.end(), [&](const Change& c) {
            return adds_up(work, fan + 1, {left.x - c.x, left.y - c.y});
        });
    }

    void row(std::size_t n) {
        const Row &before = r_.rows[n - 1], &after = r_.rows[n];
        if (moved(before.x, before.vx) != after.x || moved(before.y, before.vy) != after.y) return;
        ++tally_.frames;
        const int ms = r_.start + after.ms;
        const std::int16_t mass = mass_at(ms), heading = heading_at(ms);
        const Dv drag = drift_dv(heading, kShipDrag, mass_at(r_.start + before.ms), before.vx, before.vy, false);
        const Dv turned = drift_dv(heading_at(r_.start + before.ms), kShipDrag, mass, before.vx, before.vy, false);
        const std::array<Change, 3> drags = {Change{}, Change{drag.dx, drag.dy}, Change{turned.dx, turned.dy}};
        const Change change{after.vx - before.vx, after.vy - before.vy};
        const auto less = [&change](const Change& d) { return Change{change.x - d.x, change.y - d.y}; };

        std::array<FanWork, kFans> work{};
        bool near = false, touches = false;
        for (int fan = 0; fan < kFans; ++fan) {
            work[static_cast<std::size_t>(fan)] = fan_work(fan, ms, before, after, mass, r_.ship.front().word(0x20));
            near = near || work[static_cast<std::size_t>(fan)].near;
            touches = touches || work[static_cast<std::size_t>(fan)].touches;
        }
        const bool agrees = std::any_of(drags.begin(), drags.end(), [&](const Change& d) { return adds_up(work, 0, less(d)); });
        const bool no_push = std::any_of(drags.begin(), drags.end(), [&](const Change& d) { return less(d) == Change{}; });
        if (!near) {
            if (agrees) ++tally_.agrees_far;
            return;
        }
        ++tally_.near;
        if (no_push) ++tally_.agrees_without_push;
        switch (judge(n, change, agrees, no_push, touches)) {
        case Verdict::kAgrees: ++tally_.agrees; break;
        case Verdict::kSampledInside: ++tally_.sampled_inside; break;
        case Verdict::kContact: ++tally_.contact; break;
        case Verdict::kJump: ++tally_.jump; break;
        case Verdict::kOther: tally_.other.push_back(after.ms); break;
        }
    }

    Verdict judge(std::size_t n, const Change& change, bool agrees, bool no_push, bool touches) const {
        if (agrees) return Verdict::kAgrees;
        if (touches) return Verdict::kContact;
        if (std::abs(change.x) > 20 || std::abs(change.y) > 20) return Verdict::kJump;
        // The push came after the sample: the ship then moves on by another velocity than the
        // sample's.
        const Row& after = r_.rows[n];
        const bool moves_on = n + 1 < r_.rows.size() && moved(after.x, after.vx) == r_.rows[n + 1].x &&
                              moved(after.y, after.vy) == r_.rows[n + 1].y;
        return no_push && !moves_on ? Verdict::kSampledInside : Verdict::kOther;
    }

    std::int16_t heading_at(int ms) const { return r_.ship[sample_at(r_.ship, ms)].word(0x28); }
    std::int16_t mass_at(int ms) const { return r_.ship_tail[sample_at(r_.ship_tail, ms)].word(0x44 - 0x38); }

    static constexpr int kTouch = 16;  // two cells: the squares are the samples', not the frame's
    // The weapon words of the seven records (ish-B0.bin, DGROUP:0x3d5a + 0x34·r).
    static constexpr std::array<std::int16_t, kFans> kWeapon = {-1, -1, -3, -3, -3, -3, -1};

    const Recording& r_;
    Rig rig_;
    Tally tally_;
};

}  // namespace

TEST_CASE("fan: the recorded ship is pushed as the port pushes it, row by row [ORACLE hazards-0005] [BYTES seg12:0x58fb-0x5a87]") {
    const fs::path dir = hd::run_dir("tf_3", "hazards-0004");
    Recording r;
    r.rows = read_rows(dir / "replay.tsv");
    r.ship = read_watch(dir / "watch-p14_0_0.txt", 0x38);
    r.ship_tail = read_watch(dir / "watch-p14_0_1.txt", 0x10);
    bool whole = !r.rows.empty() && !r.ship.empty() && !r.ship_tail.empty();
    for (int k = 0; k < kFans; ++k) {
        r.fans[static_cast<std::size_t>(k)] = read_watch(dir / ("watch-p8_" + std::to_string(kFirstFan + k) + "_0.txt"), 0x38);
        whole = whole && !r.fans[static_cast<std::size_t>(k)].empty();
    }
    if (!whole) {
        MESSAGE("work/oracle/hazards-0004/tf_3 absent: skipped");
        return;
    }
    r.start = r.ship.front().ms;
    CHECK(r.rows.size() == 3331u);

    const Tally t = Replay(r).run();
    const std::string said = std::to_string(t.frames) + " rows of one frame, " + std::to_string(t.near) + " with a FAN in reach: " +
                             std::to_string(t.agrees) + " agree, " + std::to_string(t.sampled_inside) + " sampled inside a frame, " +
                             std::to_string(t.contact) + " in contact, " + std::to_string(t.jump) + " jumps, " +
                             std::to_string(t.other.size()) + " left; without the push " + std::to_string(t.agrees_without_push);
    MESSAGE(said);
    CHECK(t.frames == 3265);
    CHECK(t.near == 1832);
    CHECK(t.agrees == 1767);
    CHECK(t.sampled_inside == 9);
    CHECK(t.contact == 53);
    CHECK(t.jump == 1);
    // A knock of (-4, -1) by something else, and a row that lacks the one unit of the farthest
    // FAN's push, whose `on_screen` word the watchers read 20 ms apart from the ship.
    CHECK(t.other == std::vector<int>{47006, 52384});
    // Out of every FAN's reach the drag alone explains the change but for the ten rows of the ship's
    // braking before the first placement and four of a knock at 18.7 s.
    CHECK(t.agrees_far == t.frames - t.near - 14);
}
