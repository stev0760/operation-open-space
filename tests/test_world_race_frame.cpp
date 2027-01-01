// A frame of a race as the wave runs it (src/world/update.h): the calls of the race's own routines in it, at their places
// (docs/re/races.md "The start", "The wall pass"; world.md "Update loop"). What each of them does is tested beside it.
// Portable, no bulk.
#include <cstddef>
#include <cstdint>
#include <vector>

#include "doctest.h"
#include "race_world.h"
#include "world/sprite.h"
#include "world/tether.h"
#include "world/update.h"

using namespace is::world;
using is::test::RaceWorld;

namespace {

constexpr PenId kRedPen = 0x301;

// A race of two that runs, the player at the line and his competitor out on the course, on a screen that keeps the calls.
struct Frame {
    RaceWorld r{0, 2, 5};
    RecordingBlitter out;

    Frame() {
        r.host.out = &out;
        tether_state(r.w).pens = {kRedPen, 0x302, 0x303, 0x304};
        r.g.now = 200000;
        r.put(0, 12980, 5500);
        r.put(1, 19000, 5500);
        for (int i = 0; i < 2; ++i) {
            ShipRecord& s = r.w.ship(i);
            s.roster_index = -1, s.engine_health = s.gun_health = s.thruster_health = s.special_health = 100;
            r.w.ship_object(i).mass = 300;
            r.w.ship_object(i).owner_pool = r.w.ship_object(i).held_pool = -1;
        }
    }
    void fly() {
        r.g.now += 28;
        wave_frame(r.c);
    }
    // Where the first call of the kind stands, past the end for none.
    template <class Wanted>
    std::size_t first(Wanted wanted) const {
        std::size_t k = 0;
        while (k < out.calls.size() && !wanted(out.calls[k])) ++k;
        return k;
    }
};

}  // namespace

TEST_CASE("race frame: the finish line before the movers and the walls behind them, once a frame [BYTES seg7:0xcb4-0xcbb seg7:0xd2e]") {
    Frame f;
    f.fly();
    CHECK(f.r.w.race.finish_line.drawn == 1);
    CHECK(f.r.w.race.lines[7].frames_left > 0);  // from (9000, 6000) to (19500, 6000), in the view
    const std::size_t line = f.first([](const BlitCall& c) { return c.op == BlitCall::kPatBlt && c.w == 2 && c.rop == kWhiteness; });
    const std::size_t walls = f.first([](const BlitCall& c) { return c.op == BlitCall::kSelectPen && c.pen == kRedPen; });
    CHECK(line < walls);
    CHECK(walls < f.out.calls.size());
    // A wall's count goes down by one a frame.
    const int left = f.r.w.race.lines[7].frames_left;
    f.fly();
    CHECK(f.r.w.race.lines[7].frames_left == left - 1);
    // Another wave has neither.
    Frame other;
    other.r.w.kind = other.r.g.wave_kind = 3;
    other.fly();
    CHECK(other.r.w.race.finish_line.drawn == 0);
    CHECK(other.r.w.race.lines[7].frames_left == 0);
}

TEST_CASE("race frame: every ship but the player's that comes in at the gate steps the watch on, in a race and in a duel [BYTES seg7:0x1ecf-0x1eee]") {
    struct Row {
        int race = 0, duel = 0, ship = 0, steps = 0;
    };
    for (const Row& k : {Row{2, 0, 1, 1}, Row{0, 2, 1, 1}, Row{0, 0, 1, 0}, Row{2, 0, 0, 0}}) {
        CAPTURE(k.race);
        CAPTURE(k.duel);
        CAPTURE(k.ship);
        Frame f;
        f.r.f.race = static_cast<std::int16_t>(k.race);
        f.r.f.duel = static_cast<std::int16_t>(k.duel);
        f.r.f.entry_pending = 1;
        f.r.w.ship_object(k.ship).state = 100;
        f.fly();
        CHECK(f.r.w.ship_object(k.ship).state == 0);
        CHECK(f.r.host.competitors == k.steps);
    }
}
