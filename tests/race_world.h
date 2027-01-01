// Test helper: the World of a race with its course on it, as the set-up leaves it (src/world/race_course.h), a frame's
// context on it and a host that keeps what the race's routines call out with. Portable and header-only.
#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "shell/rng.h"
#include "world/race_course.h"
#include "world/race_state.h"
#include "world/update.h"
#include "world/world.h"

namespace is::test {

// A sound with its place: seg10:0x754a's four arguments.
struct PlacedSound {
    int id = 0, a = 0, b = 0, mode = 0;
    bool operator==(const PlacedSound& o) const { return id == o.id && a == o.a && b == o.b && mode == o.mode; }
};

class RaceCalls final : public world::UpdateHost {
public:
    std::vector<int> played;            // seg10:0x744c
    std::vector<PlacedSound> sounds;    // seg10:0x754a
    std::vector<std::pair<int, int>> tracks;
    std::vector<bool> maps;             // seg11:0x488c, with the walls or without them
    std::vector<PlacedSound> messages;  // seg3:0x6ec: the code, its recipient, and the sender's pool and record
    int player_sprites = 0;
    int competitors = 0;            // seg13:0x563c(0, 0), the watch's step for a ship that has come in
    world::Blitter* out = nullptr;  // the wave's screen, when a test looks at it

    RaceCalls() { collide_.calls = this; }
    world::Blitter* blitter() override { return out; }
    void competitor_entered() override { ++competitors; }
    void play(int id) override { played.push_back(id); }
    void sound(int id, int pool, int rec, int mode) override { sounds.push_back({id, pool, rec, mode}); }
    void music(int track, int flag) override { tracks.emplace_back(track, flag); }
    void race_map(bool lined) override { maps.push_back(lined); }
    void player_sprite() override { ++player_sprites; }
    world::CollideHost& collide_host() override { return collide_; }

private:
    class Messages final : public world::CollideHost {
    public:
        RaceCalls* calls = nullptr;
        void message(int ship, int pool, int rec, int code) override { calls->messages.push_back({code, ship, pool, rec}); }
    };
    Messages collide_;
};

struct RaceWorld {
    world::World w;
    shell::Rng rng;
    world::WaveGlobals g;
    world::FrameGlobals f;
    world::KeyLatch keys;
    world::JoyState joy;
    world::JoyButtons buttons;
    world::ViewState view;
    RaceCalls host;
    world::UpdateCtx c;

    // A race that runs on the course, all ships past the line-up and at rest where no flag and no line counts.
    RaceWorld(int course, int ships, int laps)
        : c{world::FlightCtx{w.pools, w.ships, g, keys, host, rng, w.play_mode, w.race}, f, view, host, joy, buttons} {
        using namespace world;
        host.world = &w;
        host.frame_ctx = &c;
        w.kind = kRaceWave;
        w.player_game = g.player_game = 1;
        w.player = g.player = 0;
        w.last_ship = g.last_ship = static_cast<std::int16_t>(ships - 1);
        w.gates = g.gates = 1;
        g.wave_kind = w.kind;
        set_size(1);
        const RaceCourse& on = race_course(course);
        RaceState& r = w.race;
        r.course = static_cast<std::int16_t>(course);
        r.laps = static_cast<std::int16_t>(laps);
        r.flags = on.flags;
        r.walls = static_cast<std::int16_t>(on.posts - on.flags);
        r.opponent = 2;  // "Similar", with the recordings' "Normal" course
        r.base_handicap = 2;
        r.tank.fill(-1);
        r.gap.fill(kGapNone);
        r.started = 1;
        r.make_passages();
        place_course(on);
        w.pools.resize(kPoolShips, static_cast<std::int16_t>(ships));
        w.pools.set_in_use(kPoolShips, static_cast<std::int16_t>(ships));
        for (int i = 0; i < ships; ++i) {
            w.ship(i).alive = 1;
            w.ship_object(i).extent = 264;
            w.ship_object(i).size = 33;
            w.ship(i).goal_pool = kPoolGatePosts;
            w.ship(i).goal_rec = 2;
            put(i, 3000, 23000);
        }
    }
    RaceWorld(const RaceWorld&) = delete;
    RaceWorld& operator=(const RaceWorld&) = delete;

    // The play area of the recordings at Size 0, 1 or 2, which is what the flag test reads of the view.
    void set_size(std::int16_t size) {
        w.size = g.size = size;
        w.shift = view.shift = static_cast<std::int16_t>(4 - size);
        w.W = view.play_w = 1024;
        w.H = view.play_h = 683;
    }
    void put(int ship, int x, int y, int vx = 0, int vy = 0) {
        world::ObjectRecord& o = w.ship_object(ship);
        o.x = static_cast<std::int16_t>(x);
        o.y = static_cast<std::int16_t>(y);
        o.vx = static_cast<std::int16_t>(vx);
        o.vy = static_cast<std::int16_t>(vy);
    }
    // Ship `ship` at its flag's place and `past` units on, seen from the flag before it.
    void put_past_flag(int ship, int past) {
        const world::RaceCourse& on = world::race_course(w.race.course);
        const int flag = w.ship(ship).checkpoint;
        const world::CourseEntry &here = on.entry(flag), &before = on.entry(flag > 0 ? flag - 1 : on.flags - 1);
        const int dx = here.x - before.x, dy = here.y - before.y;
        const int length = world::magnitude(dx, dy);
        put(ship, here.x + dx * past / length, here.y + dy * past / length);
    }
    // Ship `ship` in the strip behind the finish line, flying right.
    void put_on_line(int ship) {
        const world::RaceCourse& on = world::race_course(w.race.course);
        put(ship, on.gate_x + 1000, on.line_top + 500, 100);
    }
    void at_frame(std::uint32_t frame) { g.game_frames = frame; }

private:
    void place_course(const world::RaceCourse& on) {
        using namespace world;
        w.pools.resize(kPoolGatePosts, static_cast<std::int16_t>(on.posts + 2));
        w.pools.set_in_use(kPoolGatePosts, static_cast<std::int16_t>(on.posts + 2));
        for (int k = 0; k < on.posts; ++k) {
            ObjectRecord& post = w.pools.rec(kPoolGatePosts, k + 2);
            post.x = on.entry(k).x;
            post.y = on.entry(k).y;
            post.race_status = static_cast<std::uint8_t>(on.entry(k).link + 2);
        }
        w.pools.resize(kPoolGateCentres, 2);
        w.pools.set_in_use(kPoolGateCentres, 2);
        for (int k = 0; k < 2; ++k) {
            w.pools.rec(kPoolGateCentres, k).x = on.gate_x;
            w.pools.rec(kPoolGateCentres, k).y = static_cast<std::int16_t>(on.gate_y - (k == 0 ? 150 : 0));
        }
        w.pools.resize(kPool4, on.tanks);
        w.pools.set_in_use(kPool4, on.tanks);
    }
};

}  // namespace is::test
