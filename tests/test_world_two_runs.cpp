// The same game played twice in one process, each time on a World of its own, comes out the same:
// the set-up (new game, load, briefing entry with the wave's ships, wave start) and the frames
// leave nothing behind that the next game reads. The guards' log is not compared: its flags are
// the process's, so a second game says less. The wave's ships come from the original's MASTER
// files (IS_ORIGINAL_DIR); without them the player flies alone. Portable.
#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "briefing/debriefing.h"
#include "doctest.h"
#include "hud/weapons.h"
#include "nav/fs.h"
#include "roster_fakes.h"
#include "shell/rng.h"
#include "world/death.h"
#include "world/design_words.h"
#include "world/effects.h"
#include "world/lightning.h"
#include "world/missile.h"
#include "world/player_tick.h"
#include "world/roster_build.h"
#include "world/setup.h"
#include "world/shift.h"
#include "world/shots.h"
#include "world/tether.h"
#include "world/update.h"
#include "world/visibility.h"
#include "world/weapon_load.h"
#include "world/wildcard.h"

using namespace is::world;
namespace nav = is::nav;

namespace {

class OneIcon : public IconReader {
public:
    int count(const std::string&) override { return 1; }
    std::optional<is::fmt::IconCell> cell(const std::string&, int) override {
        is::fmt::IconCell c;
        c.bgra[33] = 0xffffffffu;
        return c;
    }
};

// The frame's calls out, without a drawing side: the effects and the destroys on the World, as the
// program runs them (src/world/flight_hooks.cpp with_effects).
class PlayHost : public UpdateHost {
public:
    VisibilityGlobals vis;
    EffectHost effect_host;
    template <typename F>
    void with_effects(F run) {
        const EffectWords words{frame_ctx->flight.g.now, frame_ctx->flight.g.autopilot, world->w1318};
        const ViewState& view = frame_ctx->view;
        EffectCtx c{*world, effect_state(*world), words, effect_host, frame_ctx->flight.rng, nullptr, nullptr,
                    [&view](std::int16_t x, std::int16_t y) {
                        const ScreenPoint s = world_to_screen(view, x, y, 0, 0, 0);
                        return Point16{s.x, s.y};
                    },
                    &frame_ctx->f.collider_pool, &frame_ctx->f.collider_rec};
        c.shots = &shots();
        run(c);
    }
    void effect(int k) override {
        with_effects([k](EffectCtx& c) { effect_frame(c, k); });
    }
    const VisibilityGlobals* visible_list() override { return &vis; }
    Blitter* blitter() override { return nullptr; }
    std::int16_t design_kind(int design) override { return design_team(*world, design); }
    void visibility() override {
        ::is::world::visibility(frame_ctx->flight.pools, frame_ctx->view, vis, frame_ctx->flight.rng, VisibilityHost{});
    }
    void destroy(int pool, int rec) override {
        with_effects([&](EffectCtx& c) { object_destroyed(c, pool, rec); });
    }
};

// What a run leaves: the name of each part and its bytes.
using Image = std::vector<std::pair<std::string, std::vector<unsigned char>>>;

// A part without padding, so that equal words are equal bytes.
template <class T>
void add_bytes(std::vector<unsigned char>& out, const T& part) {
    static_assert(std::has_unique_object_representations_v<T>);
    const std::size_t at = out.size();
    out.resize(at + sizeof(T));
    std::memcpy(out.data() + at, &part, sizeof(T));
}
template <class T>
void add(Image& image, const std::string& name, const T& part) {
    image.emplace_back(name, std::vector<unsigned char>{});
    add_bytes(image.back().second, part);
}
template <class T>
void add(Image& image, const std::string& name, const std::vector<T>& parts) {
    image.emplace_back(name, std::vector<unsigned char>{});
    for (const T& part : parts) add_bytes(image.back().second, part);
}

struct Game {
    nav::MemFs fs;
    nav::Walker walker{fs};
    OneIcon icons;
    is::shell::Rng rng;
    is::test::FakeHost roster;
    bool ships = is::test::load_master(roster);
    World w;
    SetupHost host{rng, walker, icons};
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyLatch keys;
    PlayHost play;
    JoyState joy;
    JoyButtons jb;
    UpdateCtx c{FlightCtx{w.pools, w.ships, g, keys, play, rng}, f, view, play, joy, jb};

    explicit Game(std::uint16_t seed) {
        fs.add_drive('D');
        fs.add_dir("D:\\GAMES");
        for (const char* n : {"D:\\GAMES\\ALPHA.EXE", "D:\\GAMES\\BRAVO.EXE", "D:\\GAMES\\CHARLIE.EXE"}) fs.add_file(n);
        host.now = [this] { return g.now; };
        if (ships) host.ship_setup = [this](World& wd) { (void)build_wave_roster(wd, roster, -1); };
        play.world = &w;
        rng.srand(seed);
        roster.r.srand(seed);
        g.now = 1000;
        power_on(w);
        w.W = 1024;
        w.H = 683;
        w.size = 1;
        w.shift = 3;
        w.detail = 3;
        w.complex = 1;
        w.plus = 1;
        w.player_game = 1;
        w.handover.directory = "D:\\GAMES\\";
        w.added = 1;
        w.record = 0;
        w.dir();
        // The weapon table is filled once, as the program fills it once for an edition; what the
        // game writes into it stays.
        if (WeaponWords& words = missile_state(w).words; words.word(kWeaponRadarMissiles, ww::kName) == 0) {
            const is::hud::WeaponTable table(1);
            for (int k = 0; k < kWeaponTableBlocks; ++k) words.block(k) = table.block(k);
        }
        state1_load(w, host);
        new_game(w);
    }

    // The briefing entry and the wave start.
    void start() {
        enter_briefing(w, host);
        start_wave(w, host);
        load_weapon_program(w, w.player, kWeaponRadarMissiles);
        load_weapon_program(w, w.player, kWeaponWildcard);
        w.ship(w.player).weapon_slot = 1;
        g.player = w.player;
        g.last_ship = w.last_ship;
        g.gates = w.gates;
        g.wave_kind = w.kind;
        g.served_ship = w.served_ship;
        g.amb_state = w.amb_state;
        f.entry_pending = 1;
        f.defenders_allocated = w.pools.allocated(kPoolDefenders);
        view.play_w = w.W;
        view.play_h = w.H;
        view.shift = w.shift;
        keys.key_down(is::shell::kVkSpace, false);
        keys.key_down(kVkUp, false);
    }

    // `frames` frames with the player flying, firing and launching; then the WILDCARD DEFENSE and
    // the player's resource pack.
    void fly(int frames) {
        for (int i = 0; i < frames; ++i) {
            g.now += 28;
            wave_pass(c, false);
            wave_frame(c);
            if (i % 40 == 20) fire_weapon_system(w, g, rng);
        }
        wildcard(w, g, missile_state(w).words, rng, linked_wildcard_host(), g.ship_pool, w.player);
        play.frame_ctx = &c;
        play.with_effects([this](EffectCtx& ec) { drop_pod(ec, w.player, 1); });
        play.frame_ctx = nullptr;
    }

    // Adds the game's state to m; `when` stands in every name.
    void picture(Image& m, const std::string& when) {
        const std::size_t first = m.size();
        for (int p = 0; p < kPoolCount; ++p) {
            std::vector<ObjectRecord> records;
            for (int r = 0; r < w.pools.records(p); ++r) records.push_back(w.pools.rec(p, r));
            add(m, "pool " + std::to_string(p), records);
        }
        add(m, "ships", w.ships);
        add(m, "roster", w.roster);
        add(m, "effects", w.effects);
        add(m, "missile entries", w.pools.missiles);
        add(m, "shot slots", shot_state(w).words);
        add(m, "shots' sub-step", shot_state(w).substep);
        add(m, "gun slots", shot_state(w).gun_slots);
        add(m, "barrel heads", shot_state(w).heads);
        add(m, "stack word of the shot test", shot_state(w).stack_1e);
        add(m, "muzzle tables", shot_state(w).muzzle);
        add(m, "defender entries", defender_table(w).e);
        add(m, "defenders' reversal", defender_table(w).reverse_at);
        add(m, "pods", effect_state(w).pods);
        add(m, "pieces", effect_state(w).pieces);
        add(m, "colour offset", effect_state(w).colour_offset);
        add(m, "sound point", std::array<std::int16_t, 2>{effect_state(w).sound_x, effect_state(w).sound_y});
        std::vector<std::int16_t> words;
        for (int k = 0; k < kWeaponTableBlocks; ++k)
            for (int off = -4; off < 0x4c; off += 2) words.push_back(missile_state(w).words.word(k, off));
        add(m, "weapon words", words);
        add(m, "the player's tick", std::array<std::uint32_t, 2>{static_cast<std::uint16_t>(player_tick_state(w).chase_pace),
                                                               player_tick_state(w).virus_goal_frame});
        add(m, "team table", roster_words(w).team_table);
        add(m, "Enforcers", roster_words(w).enforcer_shp);
        add(m, "roster words", std::array<std::int16_t, 3>{roster_words(w).mode, roster_words(w).first, roster_words(w).score_slot});
        add(m, "PlayMode kept", shift_words(w).saved_mode);
        add(m, "bolt", bolt_state(w).pending);
        add(m, "rope pen", tether_state(w).pen_phase);
        add(m, "relations at the start", is::briefing::relations_snapshot(w).start_attitudes);
        for (int n = 0; n < kShipCount; ++n) {
            const DesignWordSet& d = design_words(w, n);
            add(m, "design " + std::to_string(n), std::array<std::int16_t, 4>{d.cell_side, d.wing_band, d.barrel0_x, d.flame_radius});
        }
        add(m, "score", w.score);
        std::vector<std::int16_t> draws;  // where the generator stands
        is::shell::Rng ahead = rng;
        for (int k = 0; k < 4; ++k) draws.push_back(static_cast<std::int16_t>(ahead.rand()));
        add(m, "next draws", draws);
        for (std::size_t k = first; k < m.size(); ++k) m[k].first = when + ": " + m[k].first;
    }
};

Image play_game(std::uint16_t seed) {
    Game game(seed);
    Image image;
    game.start();
    game.picture(image, "the first wave's start");
    game.fly(120);
    // A later wave of the same game, with the budget for computer ships and defenders.
    game.w.wave = 6;
    game.w.score_level = 5;
    game.w.score = 30000;
    game.w.rating = 30000;
    game.start();
    game.fly(200);
    game.picture(image, "the end");
    return image;
}

}  // namespace

TEST_CASE("two runs: the same game on a second World comes out the same") {
    const Image first = play_game(37816);
    const Image other = play_game(4711);  // another game in between
    CHECK(other != first);
    const Image second = play_game(37816);
    REQUIRE(first.size() == second.size());
    for (std::size_t k = 0; k < first.size(); ++k) {
        CAPTURE(first[k].first);
        CHECK(first[k].first == second[k].first);
        CHECK(first[k].second == second[k].second);
    }
}
