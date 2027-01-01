// The whole chain of a wave's set-up, from the seed of the Enter click to the first frames, replayed on the port
// (set_up_chain.h) against the recordings of oracle/digests/setup-0001.md, and the first frames after it. Skipped without
// work/oracle/setup-0001 or the game's files. Portable.
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "doctest.h"
#include "hud/glint.h"
#include "set_up_chain.h"
#include "world/entry_effect.h"
#include "world/update.h"
#include "world/visibility.h"

using namespace is::world;
using namespace is::test::set_up_chain;
namespace fs = std::filesystem;
namespace hd = is::test::hazard_dump;

TEST_CASE("chain: the first waves of new games from their Enter seeds [ORACLE setup-0001]") {
    check_first_wave({"n1", 0x9cb9, 0x18025436, 0x58ccd032, 0xa4b1});
    check_first_wave({"n2", 0x1e98, 0x6e85733d, 0x7e463119, 0x2695});
    check_first_wave({"n4", 0xf8c8, 0xb0f55fdc, 0xea5c3342, 0x00c7});
    // The digest's S1 of n5 is a sample from the middle of the run, one draw after the seed; the
    // log's next state is the run's end.
    check_first_wave({"n5", 0x612b, 0x9e72f0d1, 0x1f649e34, 0x6922});
    check_first_wave({"n6", 0xcdd6, 0x3b3cdb9c, 0x4b37cec9, 0xd5d3});
    check_first_wave({"n7", 0x398e, 0xe52c35b4, 0xa434e770, 0x418b});
}

TEST_CASE("chain: the first waves of restored games from their Enter seeds [ORACLE setup-0001]") {
    check_first_wave({"r1", 0xd224, 0xedb7f1ed, 0xf4789a17, 0xda31});
    check_first_wave({"r2", 0x6763, 0x63c52f74, 0x5a669a13, 0x6f89});
    check_first_wave({"r3b", 0x147a, 0x540b7cbc, 0x1ff26bff, 0x1c91});
    check_first_wave({"v1", 0x1a21, 0xc8d3c2ee, 0x689a48a7, 0x2235});
    check_first_wave({"v2r2", 0xef32, 0xc76ebaa4, 0x6584f41b, 0xf760});
    check_first_wave({"v3", 0xf888, 0x117a09d7, 0x66cfdaf3, 0x00af});
    check_first_wave({"v4", 0x0272, 0x44efc225, 0x3d5ab4c3, 0x0a98});
    check_first_wave({"v5", 0x0826, 0x1975161f, 0xcfa077ae, 0x102d});
    check_first_wave({"v6", 0x1225, 0x7ec198bb, 0xbf5594d9, 0x1a42});
    check_first_wave({"g1", 0x3f77, 0xda16a406, 0x47c34685, 0x4788});
    check_first_wave({"g2", 0xf891, 0x9a558fe3, 0x285970b0, 0x00b9});
}

TEST_CASE("chain: duels with one opponent from their Enter seeds [ORACLE setup-0001]") {
    check_first_wave({"n3", 0x899e, 0x0c5a5e22, 0x4b6ecaeb, 0x91b2});
    check_first_wave({"r4", 0x56f4, 0xdc84755b, 0xa309d999, 0x5ef5});
}

namespace {

// The words iswr.exe wrote (rb*/poke.txt): the player's roster record 0 as a killer of team 1 in
// wave 3, and as the ship that record 1, made one of team 3, remembers with strength 50.
void poke_killer(World& w) {
    w.killers[3] = 0;
    contact_words(w).killer_waves[3] = 3;
}
void poke_grudge(World& w) {
    REQUIRE(w.roster.size() > 1);
    RosterRecord& r = w.roster[1];
    r.remembered[0] = 0;
    r.memory_kind[0] = 1;
    r.revenge[0] = 50;
    r.team = 3;
}

}  // namespace

TEST_CASE("chain: the avengers of the generator's roster blocks [ORACLE setup-0001] [BYTES seg9:0x3331-0x3576]") {
    check_first_wave({"rb0", 0x847a, 0x35c244c8, 0x0549d5a4, 0x8c96});  // the control: no block draws
    const auto rb1 = check_first_wave({"rb1", 0xa549, 0x830772b1, 0xcf0c3644, 0xad93}, poke_killer);
    // Its first snapshot of state 1 was read between the last ship's draw and the repaint's seed:
    // the 116 draws of 18 stars and 2 resident ships.
    if (rb1) CHECK(rb1->rng.state() == 0xcfc0c577);
    check_first_wave({"rb2", 0xc922, 0x80b3c933, 0xaccdd749, 0xd135}, poke_grudge);
    check_first_wave({"rb3", 0x24ff, 0x592a1c4e, 0xa07fffec, 0x2d20}, [](World& w) {
        poke_killer(w);
        poke_grudge(w);
    });
}

TEST_CASE("chain: the waves after a gate from the repaint's seeds [ORACLE setup-0001]") {
    // Two revisits of one directory.
    check_gate_run({"g1", 0x3f77, 0xda16a406, 0x47c34685, 0x4788},
                   {{"D", "R1-", 0xbb1c, 0x65d09a11, 0xbb53}, {"R1-D", "R2-", 0x4b83, 0x10d57925, 0x4ba0}});
    // A revisit of the directory of the game's earlier waves, then a duel.
    check_gate_run({"g2", 0xf891, 0x9a558fe3, 0x285970b0, 0x00b9},
                   {{"D", "R1-", 0x6acb, 0x4199505c, 0x6b12}, {"R1-D", "R2-", 0xed9f, 0x3d1cb6d2, 0xedc1}});
}

TEST_CASE("chain: a game restored again in one run of the program gets the same ships, each with its sheet [BYTES seg10:0x47 seg16:0x3477-0x34a9]") {
    const Recording r{"v4", 0x0272, 0x44efc225, 0x3d5ab4c3, 0x0a98};
    Replay replay = first_wave_of(r);
    if (!replay.chain) return;
    Chain& c = *replay.chain;
    auto before = read_snapshot(r.dir(), "N");
    REQUIRE(before);
    // The state a wave leaves: the generator's, and per ship the object's size words, the design
    // and the roster's words of the sheet.
    const auto ships = [&c] {
        std::vector<std::array<int, 6>> out;
        for (int i = 0; i <= c.w.last_ship; ++i) {
            const ObjectRecord& o = c.w.ship_object(i);
            const int index = c.w.ship(i).roster_index;
            const RosterRecord* const record = index >= 0 ? &c.w.roster.at(static_cast<std::size_t>(index)) : nullptr;
            out.push_back({o.size, o.gap, o.extent, record != nullptr ? record->shp : -1,
                           record != nullptr ? record->size : -1, c.w.ship(i).anim_last});
        }
        return out;
    };
    // The second and the third restore: the class table is filled in both, as in no first one. The
    // objects of the wave before are taken away, because the gate's place is drawn again while it
    // meets the hazards that lie in the pool from that wave.
    std::vector<std::vector<std::array<int, 6>>> seen;
    std::vector<std::uint32_t> states;
    for (int restore = 0; restore < 2; ++restore) {
        c.w.pools = Pools{};
        c.take(*before, *replay.finished);
        c.first_wave(r.enter_seed);
        seen.push_back(ships());
        states.push_back(c.rng.state());
    }
    CHECK(states[0] == states[1]);
    CHECK(seen[0] == seen[1]);
    REQUIRE(seen[0].size() > 1);
    for (const auto& ship : seen[0]) {
        CHECK(ship[0] > 0);
        CHECK(ship[2] == ship[0] * 8);
    }
}

namespace {

// Every launched weapon of every ship whose picture's slot holds another weapon's graphic, or none.
// Weapon 22 has no slot of its own, and a sheet of animation 4 is not rendered from its request.
std::vector<std::string> wrong_weapon_pictures(Chain& c) {
    std::vector<std::string> out;
    const WeaponWords& words = missile_state(c.w).words;
    for (int i = 0; i <= c.w.last_ship; ++i) {
        const ShipRecord& ship = c.w.ship(i);
        for (int k = 0; k < ship.slots; ++k) {
            const int weapon = ship_sb(ship, pw::kWeapon0 + k);
            if (words.word(weapon, ww::kKind) == 0 || words.word(weapon, ww::kAnim) == 4 || weapon == 22) continue;
            const int slot = words.word(weapon, ww::kSlot);
            const auto held = c.roster.graphic_in.find(slot);
            const bool right = slot >= 0 && image_slot(c.roster.images, slot) != kDcNone && held != c.roster.graphic_in.end() &&
                               held->second == words.word(weapon, ww::kGraphic);
            if (!right) out.push_back("ship " + std::to_string(i) + ", weapon " + std::to_string(weapon) + ", slot " + std::to_string(slot));
        }
    }
    return out;
}

}  // namespace

TEST_CASE("chain: a second game's weapons show their own pictures, not those the last game's slots held [BYTES seg10:0x51 seg10:0x5367-0x5389]") {
    // After v3 and after g2 the ship that buys weapon 9 in g2's wave finds the word of the game before.
    const std::vector<Recording> firsts = {{"v3", 0xf888}, {"g2", 0xf891}};
    const std::vector<Recording> seconds = {{"n1", 0x9cb9}, {"r1", 0xd224}, {"r2", 0x6763}, {"r3b", 0x147a}, {"v1", 0x1a21}, {"v2r2", 0xef32}, {"v3", 0xf888}, {"v4", 0x0272}, {"v5", 0x0826}, {"v6", 0x1225}, {"g1", 0x3f77}, {"g2", 0xf891}, {"rb1", 0xa549}, {"rb2", 0xc922}};
    for (const Recording& first : firsts)
        for (const Recording& second : seconds) {
            Replay replay = first_wave_of(first);
            if (!replay.chain) return;
            Chain& c = *replay.chain;
            const fs::path dir = second.dir();
            auto before = read_snapshot(dir, "N");
            const auto entered = read_snapshot(dir, "B0");
            REQUIRE(before);
            REQUIRE(entered);
            complete_roster(*before);
            c.w.pools = Pools{};
            c.take(*before, *entered);
            c.first_wave(second.enter_seed);
            const std::vector<std::string> wrong = wrong_weapon_pictures(c);
            const std::string said = std::string(first.name) + " then " + second.name + (wrong.empty() ? "" : ": " + wrong.front());
            CHECK_MESSAGE(wrong.empty(), said);
        }
}

namespace {

// ---- the first frames, C16

// The cells of the target display and of the icon column, whose glints draw numbers. No glint is on
// the screen, which draws none.
class IconCells {
public:
    // Every recording has the wave's first target, icon 1, in the target display and one row of the
    // column for each icon.
    IconCells(const World& w, is::shell::Rng& rng) : w_(w), rng_(rng), column_(static_cast<std::size_t>(w.icons_c)) {}
    // seg13:0x58dc(0, 0) and seg7:0x64ac(0, 0, -1), once a frame each [BYTES seg13:0x67fd-0x681c].
    void frame() {
        cell(target_, 1);
        for (std::size_t i = 0; i < column_.size(); ++i) cell(column_[i], static_cast<int>(i));
    }

private:
    struct NoPixels final : is::hud::CellPixels {
        bool black(int, int) const override { return false; }
        void set(int, int, is::hud::Colour) override {}
    };
    void cell(is::hud::Glint& glint, int icon) {
        const ObjectRecord& o = w_.pools.rec(kPoolIcons, icon);
        is::hud::CellInputs in;
        in.rec = icon;
        in.detail = w_.detail;
        in.obj.state = o.state;
        in.motion.vx = o.vx;
        in.motion.vy = o.vy;
        if (!is::hud::plan_cell(in, glint.count).glint) return;
        NoPixels none;
        is::hud::move_glint(glint, in.motion, {}, none, [this] { return rng_.rand(); });
    }

    const World& w_;
    is::shell::Rng& rng_;
    is::hud::Glint target_;
    std::vector<is::hud::Glint> column_;
};

// The frame's calls out that draw a number or read the list of what is on the screen, on the
// chain's own pictures.
class FrameHost final : public UpdateHost {
public:
    FrameHost(World& w, Blitter& out, ImageSlotTable& images, is::shell::Rng& rng)
        : out_(out), images_(images), cells_(w, rng) {
        world = &w;
    }
    void watch_refresh() override { cells_.frame(); }
    // The sprite routine places each object on the screen, which the pair search reads.
    void draw_sprite(std::int16_t pool_rec, int kind, int slot, int masked) override {
        SpriteGlobals s;
        s.player = world->player;
        s.play_w = world->W;
        s.play_h = world->H;
        s.served_ship = world->served_ship;
        s.amb_state = world->amb_state;
        const ViewState& view = frame_ctx->view;
        const auto to_screen = [&view](std::int16_t x, std::int16_t y) {
            const ScreenPoint at = world_to_screen(view, x, y, 0, 0, 0);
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
    // The ship that comes through the gate appears block by block, ten a frame.
    void ship_entered(int ship) override {
        EntryContext c = entry();
        entry_buffer(c, kPoolShips, ship);
        entry_start(c, 2, kPoolShips, ship);
    }
    void entry_step() override {
        EntryContext c = entry();
        ::is::world::entry_step(c);
    }

private:
    EntryContext entry() {
        return EntryContext{world->pools, world->ships, entries_, out_, frame_ctx->flight.rng,
                            frame_ctx->f.entry_effects_running, world->size, kPoolShips, world->player};
    }
    Blitter& out_;
    ImageSlotTable& images_;
    IconCells cells_;
    VisibilityGlobals seen_;
    EntryTable entries_{};
};

// The wave of a chain from its start on, with no key pressed.
struct Flight {
    WaveGlobals g;
    FrameGlobals f;
    KeyLatch keys;
    JoyState joy;
    JoyButtons buttons;
    FrameHost host;
    UpdateCtx c;

    explicit Flight(Chain& chain)
        : host(chain.w, chain.roster.blit, chain.roster.images, chain.rng),
          c{FlightCtx{chain.w.pools, chain.w.ships, g, keys, host, chain.rng, chain.w.play_mode, chain.w.race}, f, chain.view, host, joy, buttons} {
        const World& w = chain.w;
        g.now = 100000;
        g.player = w.player;
        g.last_ship = w.last_ship;
        g.gates = w.gates;
        g.wave_kind = w.kind;
        g.served_ship = w.served_ship;
        g.amb_state = w.amb_state;
        g.size = w.size;
        g.detail = w.detail;
        f.entry_pending = 1;
        f.defenders_allocated = w.pools.allocated(kPoolDefenders);
    }
    void frame() {
        g.now += 27;
        wave_pass(c, false);
        wave_frame(c);
    }
};

// `frames` frames of a recorded wave from the second seed of its start (setup-0001.md, S5): each
// leaves the generator at a state the 5 ms log holds, and moves the view as the watcher saw it: to
// the gate with the first, then 30 units up with each, the ship's own drift.
void check_first_frames(const Recording& r, int frames) {
    const std::string where = r.title();
    INFO(where);
    const Replay replay = first_wave_of(r);
    if (!replay.chain) return;
    Chain& c = *replay.chain;
    const fs::path dir = r.dir();
    const auto started = read_snapshot(dir, "W0");
    REQUIRE(started);
    c.start(r.briefing_seed);
    c.w.play_rect = rect16(started->g.word(0x1d30), started->g.word(0x1d32), started->g.word(0x1d34), started->g.word(0x1d36));
    c.w.star_wanted = started->g.word(0x9154);

    std::vector<std::uint32_t> log = hd::read_rand_changes(dir / "ish-chg.txt");
    log.erase(log.begin(), std::find(log.begin(), log.end(), std::uint32_t{r.briefing_seed}));
    std::size_t seen = 0;
    for (std::size_t k = 1; k < log.size() && k < 5; ++k)
        if (log[k] <= 0xffff) seen = k;
    REQUIRE(seen > 0);

    const std::int16_t x = c.view.x0, y = c.view.y0;
    c.rng.set_state(log[seen]);
    Flight flight(c);
    for (int k = 1; k <= frames; ++k) {
        CAPTURE(k);
        flight.frame();
        is::test::check_invariants(c.w, true);
        // The log's next states, in the frames' order.
        const auto next = std::find(log.begin() + static_cast<std::ptrdiff_t>(seen) + 1, log.end(), c.rng.state());
        CHECK(next != log.end());
        if (next == log.end()) return;
        seen = static_cast<std::size_t>(next - log.begin());
        CHECK(c.view.x0 == x - 20);
        CHECK(c.view.y0 == y + 150 - 30 * (k - 1));
    }
    // The wave flies on without its recording: the rocks meet, and the ships that wait come in.
    for (int k = 0; k < 400; ++k) {
        CAPTURE(k);
        flight.frame();
        is::test::check_invariants(c.w, true);
        c.roster.blit.calls.clear();
    }
}

}  // namespace

TEST_CASE("chain: the first frames draw and move the view as the recording's [ORACLE setup-0001]") {
    // Two computer ships of v6 and of rb0 think in the second frame (their words +0x30 count seven
    // thinks in the snapshot W1), and the harness has no pilots. r3b and g2 part from the recording a
    // second into the wave, where the harness's 27 ms a frame need not be the recording's clock.
    const struct {
        Recording game;
        int frames = 0;
    } games[] = {
        {{"n1", 0x9cb9, 0x18025436, 0x58ccd032, 0xa4b1}, 50},
        {{"n2", 0x1e98, 0x6e85733d, 0x7e463119, 0x2695}, 50},
        {{"n4", 0xf8c8, 0xb0f55fdc, 0xea5c3342, 0x00c7}, 50},
        {{"n5", 0x612b, 0x9e72f0d1, 0x1f649e34, 0x6922}, 50},
        {{"n6", 0xcdd6, 0x3b3cdb9c, 0x4b37cec9, 0xd5d3}, 50},
        {{"n7", 0x398e, 0xe52c35b4, 0xa434e770, 0x418b}, 50},
        {{"r1", 0xd224, 0xedb7f1ed, 0xf4789a17, 0xda31}, 50},
        {{"r2", 0x6763, 0x63c52f74, 0x5a669a13, 0x6f89}, 50},
        {{"r3b", 0x147a, 0x540b7cbc, 0x1ff26bff, 0x1c91}, 38},
        {{"v1", 0x1a21, 0xc8d3c2ee, 0x689a48a7, 0x2235}, 50},
        {{"v2r2", 0xef32, 0xc76ebaa4, 0x6584f41b, 0xf760}, 50},
        {{"v3", 0xf888, 0x117a09d7, 0x66cfdaf3, 0x00af}, 50},
        {{"v4", 0x0272, 0x44efc225, 0x3d5ab4c3, 0x0a98}, 50},
        {{"v5", 0x0826, 0x1975161f, 0xcfa077ae, 0x102d}, 50},
        {{"v6", 0x1225, 0x7ec198bb, 0xbf5594d9, 0x1a42}, 1},
        {{"g1", 0x3f77, 0xda16a406, 0x47c34685, 0x4788}, 50},
        {{"g2", 0xf891, 0x9a558fe3, 0x285970b0, 0x00b9}, 40},
        {{"rb0", 0x847a, 0x35c244c8, 0x0549d5a4, 0x8c96}, 1},
    };
    for (const auto& g : games) check_first_frames(g.game, g.frames);
}
