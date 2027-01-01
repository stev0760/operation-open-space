// The set-up of a race (docs/re/races.md "How a wave becomes a race", "Placement", "Which ships race"): the whole chain
// of a test track's wave, from the seed of the Enter click to the wave's start (set_up_chain.h), against the snapshots of
// oracle/digests/race-0001.md: three courses, each alone, with one and with three competitors, every difficulty, length
// and competitors' speed, and two levels of the rating. Beside every object, ship, roster and directory record the words
// of the race are compared. What the comparison leaves out is set_up_chain.h's: the handles and code pointers, the time
// words, the path that Enter writes and the pilot's name. Skipped without the bulk or the game's files. Portable.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "doctest.h"
#include "set_up_chain.h"
#include "world/draw.h"
#include "world/race.h"
#include "world/race_state.h"
#include "world/update.h"
#include "world/visibility.h"

using namespace is::world;
using namespace is::test::set_up_chain;

namespace {

// A run of the recording: its seeds, and the states after the generator's run at the load and after the whole set-up
// ("state at Q" of race-0001.md). A forced run seeds every srand() with the same number.
constexpr std::uint16_t kForcedSeed = 0x1a21;
constexpr std::uint32_t kForcedFirstRun = 0x6e9def28;  // the generator's run at the load draws the same on every course
Recording forced(const char* run, std::uint32_t after_set_up, std::uint32_t after_first_run = kForcedFirstRun) {
    return {run, kForcedSeed, after_first_run, after_set_up, kForcedSeed, "race-0001"};
}

// The words of the race after the set-up.
void check_race_words(const World& w, const hd::Dump& g) {
    const RaceState& r = w.race;
    CHECK(w.handover.race == g.word(0x94e));
    CHECK(r.course == g.word(0x9322));
    CHECK(r.difficulty == g.word(0x94a8));
    CHECK(r.opponent == g.word(0x94aa));
    CHECK(r.laps == g.word(0x9ea0));
    CHECK(r.flags == g.word(0x9ea2));
    CHECK(r.walls == g.word(0x9ea4));
    CHECK(r.guns == g.word(0x9ea6));
    CHECK(r.phase == g.byte(0x9eb5));
    CHECK(r.phase == kRaceNotShown);
    CHECK(r.started == g.byte(0x9eb4));
    CHECK(r.last_wave == g.word(0x94ca));
    CHECK(r.won == g.word(0x967c));
    CHECK(r.base_handicap == g.word(0x9348));
    CHECK(r.centres_unset == g.word(0x9496));
    for (int i = 0; i < 4; ++i) {
        CAPTURE(i);
        const std::size_t k = static_cast<std::size_t>(i);
        CHECK(r.tank[k] == g.word(0x8e34 + 2 * i));
        if (i <= w.last_ship) CHECK(r.gap[k] == static_cast<std::int32_t>(g.dword(0x8e08 + 4 * i)));
    }
    // The table of the passages is there and empty; the original holds a handle of it.
    CHECK(g.word(0x92e0) != 0);
    CHECK(r.passages.size() == static_cast<std::size_t>(r.laps * r.flags) * kShipCount + 1);
    CHECK(std::count(r.passages.begin(), r.passages.end(), 0u) == static_cast<std::ptrdiff_t>(r.passages.size()));
}

// The wave's start. The snapshot W0 of some runs read the ships in the first frame or after it: the player has come in at
// the gate then, 20 units left of its middle, and has made no step up yet or one of 30.
void check_race_start(Chain& c, const Recording& r) {
    const auto started = read_snapshot(r.dir(), "W0");
    REQUIRE(started);
    REQUIRE_FALSE(started->pools[kPoolShips].empty());
    const ObjectRecord& player = started->pools[kPoolShips][0];
    c.start(r.briefing_seed);
    Differences d = compare_start(c, *started);
    if (player.state == 0) {
        const ObjectRecord& gate = c.w.pools.rec(kPoolGateCentres, 1);
        CHECK(player.x == gate.x - 20);
        const bool at_the_gate = player.y == gate.y || player.y == gate.y - 30;
        CHECK(at_the_gate);
        d.lines.erase(std::remove_if(d.lines.begin(), d.lines.end(), [](const std::string& l) { return l.rfind("ship 0 ", 0) == 0; }),
                      d.lines.end());
    }
    CHECK_MESSAGE(d.lines.empty(), d.text());
    is::test::check_invariants(c.w, true);
}

void check_race(const Recording& r, const Poke& poke = {}) {
    const std::string where = r.title();
    INFO(where);
    const Replay replay = first_wave_of(r, poke);
    if (!replay.chain) return;
    Chain& c = *replay.chain;
    CHECK(c.after_first_run == r.after_first_run);
    CHECK(c.rng.state() == r.after_set_up);
    const Differences d = compare(c.w, *replay.finished);
    CHECK_MESSAGE(d.lines.empty(), d.text());
    check_race_words(c.w, replay.finished->g);
    check_race_start(c, r);
}

}  // namespace

TEST_CASE("race chain: the three courses without competitors [ORACLE race-0001]") {
    for (const Recording& r : {forced("ll-r0", 0xcc522c3a), forced("gp-r0", 0x2d3fd423), forced("sd-r0", 0xb6fdbafd)}) check_race(r);
}

TEST_CASE("race chain: one and three competitors on each course [ORACLE race-0001]") {
    // The digest's state of ll-r3 is a sample one draw before the end; the snapshot P of the run holds the end's.
    for (const Recording& r : {forced("ll-def", 0x38b9a019), forced("ll-r3", 0xe8f51263), forced("gp-def", 0xfcf5c507),
                               forced("gp-r3", 0xc599fc81), forced("sd-def", 0xbfaf6440), forced("sd-r3", 0xce37da0b)})
        check_race(r);
}

TEST_CASE("race chain: the guns of a difficult course and of a dangerous one [ORACLE race-0001]") {
    for (const Recording& r : {forced("ll-d1", 0xf19c9365), forced("ll-d2", 0xf19c9365), forced("gp-d2", 0xf45193a7),
                               forced("sd-d2", 0x419ac7dc)})
        check_race(r);
}

TEST_CASE("race chain: one lap and ten, and the fastest and the slowest competitors [ORACLE race-0001]") {
    for (const Recording& r : {forced("ll-l0", 0x38b9a019), forced("ll-l2", 0x38b9a019), forced("ll-o0", 0x38b9a019),
                               forced("ll-o5", 0x38b9a019), forced("gp-l0", 0xfcf5c507), forced("gp-l2", 0xfcf5c507),
                               forced("gp-o0", 0xfcf5c507), forced("gp-o5", 0xfcf5c507), forced("sd-l0", 0xbfaf6440),
                               forced("sd-l2", 0xbfaf6440), forced("sd-o0", 0xbfaf6440), forced("sd-o5", 0xbfaf6440)})
        check_race(r);
}

TEST_CASE("race chain: a saved game of a higher level [ORACLE race-0001]") {
    for (const Recording& r : {forced("ll-L8", 0x319d7f81, 0xeca9021d), forced("gp-L8d", 0x84e44089, 0xeca9021d)}) check_race(r);
}

TEST_CASE("race chain: the clock's own seeds [ORACLE race-0001]") {
    for (const Recording& r : std::vector<Recording>{{"ll-nat", 0xe5aa, 0x5c4608b2, 0x38db2dc8, 0xed96, "race-0001"},
                                                     {"gp-nat", 0xe7e1, 0xfa517de8, 0x2e23046e, 0xefcf, "race-0001"},
                                                     {"sd-nat", 0xea1f, 0x65516347, 0x628a95f0, 0xf216, "race-0001"}})
        check_race(r);
}

TEST_CASE("race chain: the program's own directory is a race with its icons in a row [ORACLE race-0001] [BYTES seg9:0x3a0c-0x3cba seg9:0x1ef6-0x1fbb]") {
    // The run wrote the path of the row E:\\TOOLS\\ into INI `Path`'s word. Enter hands over no race: the generator draws
    // one at the load and another in the briefing's entry, whose course, laps and competitors stand.
    check_race(forced("pathrace", 0xdf433bca, 0x25124c6c), [](World& w) {
        w.program_path = "TOOLS\\";
        w.handover.race = 0;
        w.race.difficulty = w.race.opponent = w.race.laps = 0;
    });
}

namespace {

// The wave of a race from its start on, without a key pressed and without pilots: the frame's ships stand on the screen as
// the sprite routine puts them, and the race display's call of every 9th frame steps the countdown.
class RaceHost final : public UpdateHost {
public:
    RaceHost(World& w, Blitter& out, ImageSlotTable& images) : out_(out), images_(images) { world = &w; }

    struct Heard {
        std::uint32_t frame = 0;
        int id = 0, a = 0, b = 0, mode = 0;
        bool operator==(const Heard& o) const {
            return frame == o.frame && id == o.id && a == o.a && b == o.b && mode == o.mode;
        }
    };
    std::vector<Heard> heard;   // from the first step of the countdown on
    std::vector<std::pair<std::uint32_t, CountdownShown>> shown;
    std::vector<std::pair<std::uint32_t, bool>> maps;

    void play(int id) override {
        if (counting_) heard.push_back({frame(), id, 0, 0, 0});
    }
    void sound(int id, int a, int b, int mode) override {
        if (counting_) heard.push_back({frame(), id, a, b, mode});
    }
    void music(int track, int flag) override { heard.push_back({frame(), -track, flag, 0, 0}); }
    void race_map(bool lined) override { maps.emplace_back(frame(), lined); }
    void race_display_tick() override {
        counting_ = world->race.started == 0;
        const CountdownShown step = step_countdown(*frame_ctx, *world);
        counting_ = false;
        if (step.what != CountdownShown::What::kNothing) shown.emplace_back(frame(), step);
    }
    void draw_sprite(std::int16_t pool_rec, int kind, int slot, int masked) override {
        SpriteGlobals s;
        s.player = world->player;
        s.play_w = world->W;
        s.play_h = world->H;
        s.served_ship = world->served_ship;
        s.amb_state = world->amb_state;
        const auto to_screen = [this](std::int16_t x, std::int16_t y) {
            const ScreenPoint at = world_to_screen(frame_ctx->view, x, y, world->kind, world->race.phase, 0);
            return Point16{at.x, at.y};
        };
        ::is::world::draw_sprite(world->pools, pool_rec, static_cast<std::int16_t>(kind), image_slot(images_, slot),
                                 static_cast<std::int16_t>(masked), s, to_screen, out_);
    }
    void player_sprite() override { pin_player(*world); }
    Blitter* blitter() override { return &out_; }
    const VisibilityGlobals* visible_list() override { return &seen_; }
    void visibility() override {
        ::is::world::visibility(frame_ctx->flight.pools, frame_ctx->view, seen_, frame_ctx->flight.rng, VisibilityHost{});
    }

private:
    std::uint32_t frame() const { return frame_ctx->flight.g.game_frames; }
    Blitter& out_;
    ImageSlotTable& images_;
    VisibilityGlobals seen_;
    bool counting_ = false;
};

// The frames of a wave at a recording's pace: a ship comes in every 5000 ms, and `frames_between` are the frames in that
// time.
struct RaceFlight {
    WaveGlobals g;
    FrameGlobals f;
    KeyLatch keys;
    JoyState joy;
    JoyButtons buttons;
    RaceHost host;
    UpdateCtx c;
    std::uint32_t frames_between = 0;

    RaceFlight(Chain& chain, std::uint32_t frames)
        : host(chain.w, chain.roster.blit, chain.roster.images),
          c{FlightCtx{chain.w.pools, chain.w.ships, g, keys, host, chain.rng, chain.w.play_mode, chain.w.race}, f, chain.view, host, joy, buttons},
          frames_between(frames) {
        const World& w = chain.w;
        g.player = w.player;
        g.last_ship = w.last_ship;
        g.gates = w.gates;
        g.wave_kind = w.kind;
        g.served_ship = w.served_ship;
        g.amb_state = w.amb_state;
        g.size = w.size;
        g.detail = w.detail;
        f.entry_pending = 1;
        f.race = w.handover.race;
    }
    void frame() {
        g.now = (g.game_frames + 1) * 5000u / frames_between;
        wave_pass(c, false);
        wave_frame(c);
        host.world->frames = g.game_frames;  // what the program hands back after each frame
    }
    // Flies until `done` or the frame `last`; the frame it stands in.
    template <class Done>
    std::uint32_t fly_until(World& w, std::uint32_t last, Done done) {
        while (g.game_frames < last && !done()) {
            frame();
            is::test::check_invariants(w, true);
        }
        return g.game_frames;
    }
};

struct Point {
    int x = 0, y = 0;
    bool operator==(const Point& o) const { return x == o.x && y == o.y; }
};
std::ostream& operator<<(std::ostream& out, const Point& p) { return out << "(" << p.x << ", " << p.y << ")"; }
Point place_of(World& w, int ship) { return {w.ship_object(ship).x, w.ship_object(ship).y}; }

}  // namespace

TEST_CASE("race chain: the line-up, the countdown and the gun at the recording's frames [ORACLE race-0001]") {
    const Recording r = forced("ll-def", 0x38b9a019);
    const Replay replay = first_wave_of(r);
    if (!replay.chain) return;
    World& w = replay.chain->w;
    replay.chain->start(r.briefing_seed);
    RaceFlight flight(*replay.chain, 202);
    // The computer ship stops 1440 units above the gate, the player 640 further up, both with their noses to the right;
    // then the course shows.
    CHECK(flight.fly_until(w, 1000, [&w] { return w.race.phase == kRaceRuns; }) == 279);
    CHECK(place_of(w, 0) == Point{12980, 4870});
    CHECK(place_of(w, 1) == Point{12964, 5500});
    for (int i = 0; i < 2; ++i) {
        CHECK(w.ship_object(i).frame == 4);
        CHECK(w.ship_object(i).vx == 0);
        CHECK(w.ship_object(i).vy == 0);
    }
    CHECK(flight.fly_until(w, 1000, [&w] { return w.race.started != 0; }) == 423);
    CHECK(w.race.countdown == 17);
    for (const std::size_t i : {std::size_t{0}, std::size_t{1}}) {
        CHECK(w.race.start[i] == 423);
        CHECK(w.race.crossing[i] == 423);
        CHECK(w.race.crossing_before[i] == 423);
        CHECK(w.race.best_lap[i] == 0);
    }
    // No ship has moved between, and the player's flag test has made his first flag and no lap of the set-up's words.
    CHECK(place_of(w, 0) == Point{12980, 4870});
    CHECK(place_of(w, 1) == Point{12964, 5500});
    CHECK(w.ship(0).checkpoint == 0);
    CHECK(w.ship(0).laps == 0);
    // The watcher read the count "1" at 386, a frame early: the calls come every 9th frame. Every count stops what is
    // heard first, and "GO" has no sound of its own.
    using Heard = RaceHost::Heard;
    const int height = w.H, width = w.W;
    CHECK(flight.host.heard == std::vector<Heard>{{279, 0x14}, {315, 0x6e}, {315, 0x75, -80, height / 2, 4}, {351, 0x6e}, {351, 0x75, width + 40, height / 2, 4}, {387, 0x6e}, {387, 0x75, width / 2, height / 2, 4}, {414, 0x6e}, {423, 0x6e}, {423, -4, 1}, {423, 0x1f}});
    CHECK(flight.host.maps == std::vector<std::pair<std::uint32_t, bool>>{{279, true}});
    using What = CountdownShown::What;
    std::vector<std::pair<std::uint32_t, What>> shown;
    for (const auto& step : flight.host.shown) shown.emplace_back(step.first, step.second.what);
    CHECK(shown == std::vector<std::pair<std::uint32_t, What>>{{315, What::kThree}, {351, What::kTwo}, {387, What::kOne}, {414, What::kGo}, {423, What::kErase}});
    // Right of the line, which stands 350 units right of the gate's right post: gate 13000, ship 12980 on the screen's
    // middle, 25 pixels of Size 0 further right.
    for (const auto& step : flight.host.shown) {
        CHECK(step.second.x == width / 2 + 2 * (20 / 16) + 50);
        CHECK(step.second.y == height / 2 + w.ship_object(0).size / 4);
    }
}

TEST_CASE("race chain: four ships line up one above the other [ORACLE race-0002]") {
    const Recording r = forced("ll-r3", 0xe8f51263);
    const Replay replay = first_wave_of(r);
    if (!replay.chain) return;
    World& w = replay.chain->w;
    replay.chain->start(r.briefing_seed);
    RaceFlight flight(*replay.chain, 197);
    const std::uint32_t shown = flight.fly_until(w, 2000, [&w] { return w.race.phase == kRaceRuns; });
    CHECK(shown == 666);
    CHECK(flight.fly_until(w, 2000, [&w] { return w.race.started != 0; }) == 810);
    CHECK(place_of(w, 0) == Point{12980, 3580});
    for (int i = 1; i < 4; ++i) {
        CHECK(w.ship_object(i).frame == 4);
        const int above = w.ship_object(i).y - w.ship_object(i - 1).y;
        CHECK(above >= 610);
        CHECK(above <= 670);
    }
}

namespace {

// The wave on a play area of another size and at another `Size`, its pictures scaled from the recording's Size 1.
void show_at(Chain& chain, WaveGlobals& g, std::int16_t width, std::int16_t height, std::int16_t size) {
    World& w = chain.w;
    for (int pool = 0; pool < kStartupPools; ++pool)
        for (int i = 0; i < w.pools.records(pool); ++i) {
            ObjectRecord& o = w.pools.rec(pool, i);
            o.size = static_cast<std::int16_t>((o.size << size) >> w.size);
            o.gap = static_cast<std::int16_t>((o.gap << size) >> w.size);
        }
    w.W = chain.view.play_w = width;
    w.H = chain.view.play_h = height;
    w.size = g.size = size;
    w.shift = chain.view.shift = static_cast<std::int16_t>(4 - size);
}

// The places of a line of four ships above a gate, the player's first: 3360, 2720, 2080 and 1440 units above it, where a
// climb by 30 units a frame has come to when it ends.
constexpr std::array<int, 4> kPlacesAboveGate = {3420, 2760, 2130, 1500};

// The line-up of four ships on a course from the wave's start to the gun, with `meddle` between every two frames. Every
// ship comes to its place, or stands at most `slack` units off it, and points to the right, and the gun comes at the frame
// that the recording's 1024 x 683 pixels at Size 1 give it.
void check_line_up(const Recording& r, int slack, const std::function<void(Chain&, RaceFlight&)>& meddle) {
    const Replay replay = first_wave_of(r);
    if (!replay.chain) return;
    Chain& chain = *replay.chain;
    World& w = chain.w;
    chain.start(r.briefing_seed);
    RaceFlight flight(chain, 197);
    const std::uint32_t gun = flight.fly_until(w, 2000, [&] {
        meddle(chain, flight);
        return w.race.started != 0;
    });
    CHECK(gun == 810);
    const ObjectRecord& gate = w.pools.rec(kPoolGateCentres, 1);
    for (int i = 0; i < 4; ++i) {
        CAPTURE(i);
        CHECK(w.ship_object(i).state == 0);
        CHECK(std::abs(gate.y - w.ship_object(i).y - kPlacesAboveGate[static_cast<std::size_t>(i)]) <= slack);
        CHECK(w.ship_object(i).frame == 4);
    }
    // Inside the course, below its upper wall.
    int top = gate.y;
    for (int k = 2; k < w.pools.in_use(kPoolGatePosts); ++k) top = std::min<int>(top, w.pools.rec(kPoolGatePosts, k).y);
    CHECK(w.ship_object(0).y > top);
}

const std::array<Recording, 2> kFourShips = {forced("ll-r3", 0xe8f51263), forced("sd-r3", 0xce37da0b)};

}  // namespace

TEST_CASE("race chain: four ships line up alike in every window and at every Size [DESIGN ADR 0019 decision 5]") {
    struct Screen {
        std::int16_t width = 0, height = 0, size = 0;
    };
    // The play areas of screens of 640 x 480, 800 x 600 and 1920 x 1080 pixels.
    for (const Recording& r : kFourShips)
        for (const Screen& s : {Screen{640, 395, 2}, Screen{800, 515, 2}, Screen{640, 395, 0}, Screen{1920, 995, 2}}) {
            CAPTURE(std::string(r.name));
            CAPTURE(s.width);
            CAPTURE(s.size);
            check_line_up(r, 0, [&s](Chain& chain, RaceFlight& flight) {
                if (flight.g.game_frames == 0) show_at(chain, flight.g, s.width, s.height, s.size);
            });
        }
}

TEST_CASE("race chain: a change of Size in the line-up moves no ship from its place [DESIGN ADR 0019 decision 5]") {
    for (const Recording& r : kFourShips)
        for (const std::uint32_t at : {20u, 230u, 300u, 640u, 700u}) {
            CAPTURE(std::string(r.name));
            CAPTURE(at);
            // The pictures of the old scale stand for a frame, and a ship can touch one: it is off the steps of 30 units then.
            check_line_up(r, 45, [at](Chain& chain, RaceFlight& flight) {
                if (flight.g.game_frames == at) show_at(chain, flight.g, 640, 395, 2);
                if (flight.g.game_frames == at + 60) show_at(chain, flight.g, 640, 395, 0);
            });
        }
}

TEST_CASE("race chain: the gun comes for the ships that are left when the last one is destroyed in the line-up [DESIGN ADR 0019 decision 5]") {
    for (const Recording& r : kFourShips)
        for (const std::uint32_t at : {600u, 660u}) {  // on its way up, and turning to the right
            CAPTURE(std::string(r.name));
            CAPTURE(at);
            const Replay replay = first_wave_of(r);
            if (!replay.chain) return;
            World& w = replay.chain->w;
            replay.chain->start(r.briefing_seed);
            RaceFlight flight(*replay.chain, 197);
            REQUIRE(flight.fly_until(w, at, [] { return false; }) == at);
            REQUIRE(w.race.phase == kRaceNotShown);
            w.ship(3).alive = 0;
            w.ship_object(3).state = 1;
            // The others stand in line: the count starts with the display's next call, every 9th frame.
            const std::uint32_t first = (at / 9 + 1) * 9;
            CHECK(flight.fly_until(w, 2000, [&w] { return w.race.phase == kRaceRuns; }) == first);
            CHECK(flight.fly_until(w, 2000, [&w] { return w.race.started != 0; }) == first + 16 * 9);
            CHECK(place_of(w, 2).y == w.pools.rec(kPoolGateCentres, 1).y - kPlacesAboveGate[2]);
        }
}
