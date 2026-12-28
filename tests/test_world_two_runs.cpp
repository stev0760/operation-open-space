// The same game played twice in one process, each time on a World of its own, comes out the same:
// the set-up (new game, load, briefing entry with the wave's ships, wave start) and the frames
// leave nothing behind that the next game reads. Two games at once, each with the slots of its
// World's links bound to itself, do not reach each other either. The guards' log is not compared:
// its flags are the process's, so a second game says less. The wave's ships come from the
// original's MASTER files (IS_ORIGINAL_DIR); without them the player flies alone. Portable.
#include <algorithm>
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
#include "gfx/ship_flame.h"
#include "hud/weapons.h"
#include "nav/fs.h"
#include "roster_fakes.h"
#include "shell/rng.h"
#include "world/death.h"
#include "world/design_words.h"
#include "world/effects.h"
#include "world/fuel_balls.h"
#include "world/icon_effects.h"
#include "world/lightning.h"
#include "world/missile.h"
#include "world/player_tick.h"
#include "world/relations.h"
#include "world/rock_images.h"
#include "world/roster.h"
#include "world/roster_build.h"
#include "world/setup.h"
#include "world/shift.h"
#include "world/ship_entry.h"
#include "world/shots.h"
#include "world/tether.h"
#include "world/update.h"
#include "world/visibility.h"
#include "world/weapon_load.h"
#include "world/wildcard.h"
#include "world/world_parts.h"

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
// program runs them (src/world/flight_runtime_win32.h with_effects).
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
    std::vector<std::string> calls;  // the calls that came through this game's slots
    int frames_flown = 0;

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
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    void note(const char* what, int a = 0, int b = 0, int k = 0) {
        calls.push_back(std::string(what) + " " + std::to_string(a) + " " + std::to_string(b) + " " + std::to_string(k));
    }

    // Binds slots of the World's links to this game, as the program's install functions bind them
    // to the program (src/world/flight_hooks.cpp, src/hud): each call is noted, and what a slot does
    // to a World it does to this one.
    void bind() {
        MissileLinks& m = missile_links(w);
        m.sound = [this](int id, int pool, int rec, int) { note("the missiles' sound", id, pool, rec); };
        m.destroy = [this](int pool, int rec) {
            note("a missile's end", pool, rec);
            if (play.frame_ctx) play.destroy(pool, rec);  // null when another game's frame calls here
        };
        m.to_screen = [this](std::int16_t x, std::int16_t y) {
            const ScreenPoint s = world_to_screen(view, x, y, 0, 0, 0);
            return Point16{s.x, s.y};
        };
        m.ship_touched = [this](int ship) { note("a ship touched", ship); };
        m.seg13_4eec = [this](int ship, int v) {
            note("seg13:0x4eec", ship, v);
            seg13_4eec(w.ship(ship), static_cast<std::int16_t>(v));
        };
        set_purchase_pass(w, [this](World& wd, int ship, int mode) {
            note("the purchases", ship, mode);
            purchase_pass_fallback(wd, ship);
        });
        set_pool5_tables(w, [this]() -> CollideGlobals* {
            note("the pool-5 tables");
            return &play.collide_globals();
        });
        set_weapon_image(w, [this](int weapon) { note("a weapon's picture", weapon); });
        icon_effect_links(w).draw = [this](const IconPlan& p) { note("an icon's picture", static_cast<int>(p.index())); };
        effect_links(w).break_source = [this](int pool, int rec) {
            note("a break-up's source", pool, rec);
            return BreakSource{};
        };
        attitude_links(w).message = [this](int to, int, int rec, int code) { note("a message", to, rec, code); };
        PlayerTickLinks& t = player_tick_links(w);
        t.callins = [this] { note("the call-ins"); };
        t.claim_reset = [this] { note("the claims"); };
        t.cloak_guess = [this] { note("the hunters' guess"); };
        t.ship_defenders_tick = [this] { ship_defenders_tick(w, defender_table(w)); };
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

    // n frames with the player flying, firing and launching.
    void frames(int n) {
        for (int i = 0; i < n; ++i, ++frames_flown) {
            g.now += 28;
            wave_pass(c, false);
            wave_frame(c);
            if (frames_flown % 40 == 20) fire_weapon_system(w, g, rng);
        }
    }

    // What the frames of a first wave do not reach by themselves: the player's purchases, the
    // picture of a weapon he gets and an icon set on fire.
    void rare_calls() {
        purchase_pass(w, w.player, 1);
        load_weapon_program(w, w.player, 10);  // REAR-DEPLOYED MINES
        icon_ignite(c, w, 0);
    }

    // n frames, then the WILDCARD DEFENSE and the player's resource pack.
    void fly(int n) {
        frames_flown = 0;
        frames(n);
        wildcard(w, g, missile_state(w).words, rng, linked_wildcard_host(w), g.ship_pool, w.player);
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
        std::vector<char> text;
        for (const std::string& call : calls) {
            text.insert(text.end(), call.begin(), call.end());
            text.push_back('\n');
        }
        add(m, "calls", text);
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

// A first wave of 240 frames with the World's links bound to the game.
Image play_bound(std::uint16_t seed) {
    Game game(seed);
    Image image;
    game.bind();
    game.start();
    game.frames(120);
    game.rare_calls();
    game.frames(120);
    game.picture(image, "the end");
    return image;
}

void check_equal(const Image& a, const Image& b) {
    REQUIRE(a.size() == b.size());
    for (std::size_t k = 0; k < a.size(); ++k) {
        CAPTURE(a[k].first);
        CHECK(a[k].first == b[k].first);
        CHECK(a[k].second == b[k].second);
    }
}

}  // namespace

TEST_CASE("two runs: the same game on a second World comes out the same") {
    const Image first = play_game(37816);
    const Image other = play_game(4711);  // another game in between
    CHECK(other != first);
    const Image second = play_game(37816);
    check_equal(first, second);
}

TEST_CASE("two runs: two games flown in turn, each with its own calls bound, come out as each alone") {
    const Image first = play_bound(37816);
    const Image other = play_bound(4711);
    CHECK(other != first);
    Game a(37816);
    Game b(4711);
    a.bind();
    b.bind();
    a.start();
    b.start();
    for (int turn = 0; turn < 12; ++turn) {
        if (turn == 6) {
            a.rare_calls();
            b.rare_calls();
        }
        a.frames(20);
        b.frames(20);
    }
    Image left_a;
    Image left_b;
    a.picture(left_a, "the end");
    b.picture(left_b, "the end");
    check_equal(first, left_a);
    check_equal(other, left_b);
    const auto count = [](const Game& game, const std::string& what) {
        return std::count_if(game.calls.begin(), game.calls.end(), [&](const std::string& s) { return s.rfind(what, 0) == 0; });
    };
    for (const char* what : {"the purchases", "the pool-5 tables", "a weapon's picture", "an icon's picture", "seg13:0x4eec",
                             "the call-ins", "the claims"}) {
        CAPTURE(what);
        CHECK(count(a, what) > 0);
    }
    if (a.ships) {  // without the original's files the player's ship launches nothing
        CHECK(count(a, "the missiles' sound") > 0);
        CHECK(count(a, "a missile's end") > 0);
    }
}

TEST_CASE("two runs: a game without a program is not reached by the calls of one that has bound its own") {
    const Image alone = play_game(37816);
    Game bound(4711);
    bound.bind();
    bound.start();
    bound.frames(40);
    const std::vector<std::string> before = bound.calls;
    const Image beside = play_game(37816);
    CHECK(bound.calls == before);
    check_equal(alone, beside);
}

namespace {

// The words that the World's modules keep beside its own fields, by name: none of them is made anew
// with a game or a wave, so what one leaves is there in the next.
Image module_words(World& w) {
    Image m;
    const Shop& s = shop(w);
    add(m, "to-do flags", std::array<std::uint8_t, 5>{s.basic, s.wing, s.refuel, s.double_guns, s.new_body});
    add(m, "weapons bought", s.bought);
    add(m, "weapons sold", s.sold);
    add(m, "powerups", s.powerup);
    add(m, "UNIFY", s.unify);
    add(m, "bill", std::array<std::int32_t, 4>{s.cost, s.credit, s.sold_total, s.weapons});
    add(m, "served ship's life", s.alive);
    const AmbulanceState& a = ambulance_state(w);
    add(m, "ambulance", std::array<std::int16_t, 10>{a.lift_step, a.spin, a.lift, a.cooldown, a.spin_step, a.tick, a.pickup_dist,
                                                     a.busy, a.w9596, a.pickup_size});
    add(m, "ambulance's distance and cell", std::array<std::int16_t, 2>{a.dist, a.frame});
    add(m, "ambulance's last heading", a.prev_heading);
    add(m, "ambulance's deadline", a.due);
    add(m, "re-entry's deadline", a.reentry_due);
    const ContactWords& c = contact_words(w);
    add(m, "kills", c.killer_waves);
    add(m, "victims", c.victim_designs);
    add(m, "arrest", std::array<std::uint32_t, 3>{c.arrest_frame, static_cast<std::uint16_t>(c.arrest_wave), c.current_crime});
    add(m, "hits", std::array<std::uint32_t, 4>{static_cast<std::uint16_t>(c.hits_dealt), static_cast<std::uint16_t>(c.hits_taken),
                                                c.damage_dealt, c.damage_taken});
    add(m, "crimes of the wave", c.crimes_wave);
    add(m, "arrest officer", law_words(w).arrest_officer);
    add(m, "steering", steer_state(w).steers);
    add(m, "seg4:0x4a24's words", steer_state(w).w8e3c);
    add(m, "tab slot", steer_state(w).tab_slot);
    add(m, "viruses' clock", virus_state(w).recharge_due);
    const DefenderMoverState& d = defender_mover_state(w);
    add(m, "defender mover", std::array<std::uint32_t, 4>{static_cast<std::uint16_t>(d.steer), d.steer_due,
                                                          static_cast<std::uint16_t>(d.step5), d.mark});
    add(m, "defender entries", defender_table(w).e);
    add(m, "defenders' reversal", defender_table(w).reverse_at);
    add(m, "cheats", cheat_state(w));
    const CommandWords& r = command_words(w);
    add(m, "request", std::array<std::uint32_t, 6>{static_cast<std::uint16_t>(r.req_order), static_cast<std::uint16_t>(r.req_pool),
                                                   static_cast<std::uint16_t>(r.req_rec), static_cast<std::uint16_t>(r.req_by),
                                                   r.req_time, r.reply_due});
    add(m, "virus request", r.virus_ask);
    add(m, "ambulance calls", r.ambulance_wave);
    add(m, "weapon words", missile_state(w).words);
    const BoltState& b = bolt_state(w);
    add(m, "bolt", std::array<std::int16_t, 4>{b.pending, b.flashed, b.src_pool, b.src_rec});
    add(m, "bolt's branches", b.shape.branches.size());
    const EffectState& e = effect_state(w);
    add(m, "sound point", std::array<std::int16_t, 2>{e.sound_x, e.sound_y});
    add(m, "demo death", e.demo_death);
    add(m, "pods", e.pods);
    add(m, "pieces", e.pieces);
    add(m, "pieces' sources", e.piece_src);
    add(m, "colour offset", std::array<std::uint32_t, 3>{static_cast<std::uint16_t>(e.colour_offset),
                                                         static_cast<std::uint16_t>(e.colour_offset_step), e.colour_offset_time});
    const ShotState& t = shot_state(w);
    add(m, "shot slots", t.words);
    add(m, "shots' counts", std::array<std::int16_t, 4>{t.gun_slots, t.defender_slots, t.last_update_result, t.stack_1e});
    add(m, "shots' sub-step", t.substep);
    add(m, "barrel heads", t.heads);
    add(m, "muzzle tables", t.muzzle);
    const TetherState& k = tether_state(w);
    add(m, "tethers", std::array<std::int16_t, 3>{k.pen_phase, k.impulse_t, k.impulse_h});
    add(m, "chase pace", player_tick_state(w).chase_pace);
    add(m, "virus as goal", player_tick_state(w).virus_goal_frame);
    const RosterWords& o = roster_words(w);
    add(m, "Enforcers", o.enforcer_shp);
    add(m, "roster build", std::array<std::int16_t, 2>{o.mode, o.first});
    add(m, "team table", o.team_table);
    add(m, "kept score", o.score_slot);
    add(m, "roster bytes outside the block", roster_side(w).size());
    add(m, "shift's latch", shift_words(w).latch);
    add(m, "PlayMode kept", shift_words(w).saved_mode);
    add(m, "shield's direction", shield_direction(w));
    const SizeSession& z = size_session(w);
    add(m, "Size", std::array<std::int16_t, 7>{z.quick, z.reread_at_load, z.reload_ran, z.dialog, z.resizing, z.refused, z.refused_ini});
    const VisitState& v = visit_state(w);
    add(m, "visit", std::array<int, 5>{v.phase, v.weapon, v.speed, v.index, static_cast<int>(v.text.size())});
    add(m, "relations at the start", is::briefing::relations_snapshot(w).start_attitudes);
    for (int n = 0; n < kShipCount; ++n) {
        add(m, "design words", design_words(w, n));
        const DesignBody& y = design_body(w, n);
        add(m, "design bodies", std::array<std::int8_t, 4>{y.wing_band, y.barrel_x, y.barrel_y, y.known});
    }
    return m;
}

// Every one of those words with its bytes 1 (the team table, which the wave start copies, with
// another value), as if a game had written them all.
void write_module_words(World& w) {
    const auto ones = [](auto& part) {
        static_assert(std::is_trivially_copyable_v<std::remove_reference_t<decltype(part)>>);
        std::memset(static_cast<void*>(&part), 1, sizeof part);
    };
    ones(shop(w));
    AmbulanceState& a = ambulance_state(w);
    a.lift_step = a.spin = a.frame = a.lift = a.dist = a.cooldown = a.spin_step = a.tick = a.pickup_dist = 1;
    a.prev_heading = a.busy = a.w9596 = a.pickup_size = 1;
    a.due = a.reentry_due = 1;
    ones(contact_words(w));
    ones(law_words(w));
    ones(steer_state(w));
    ones(virus_state(w));
    ones(defender_mover_state(w));
    ones(defender_table(w));
    ones(cheat_state(w));
    ones(command_words(w));
    ones(missile_state(w));
    BoltState& b = bolt_state(w);
    b.pending = b.flashed = b.src_pool = b.src_rec = 1;
    b.shape.branches.resize(3);
    ones(effect_state(w));
    ones(shot_state(w));
    ones(tether_state(w));
    ones(player_tick_state(w));
    ones(roster_words(w));
    roster_words(w).team_table.fill(2);
    roster_side(w)[{200, 0x7a}] = 1;
    ones(shift_words(w));
    ones(shield_direction(w));
    ones(size_session(w));
    VisitState& v = visit_state(w);
    v.phase = 48, v.weapon = 5, v.speed = 9, v.index = 1, v.text = "X";
    ones(is::briefing::relations_snapshot(w));
    ones(design_store(w));
}

// The names of the words that `step` changes in a World where all are written. The step's draws do
// not depend on what the game drew before.
template <class Step>
std::string changed_by(Game& game, Step step) {
    game.rng.srand(1);
    write_module_words(game.w);
    const Image before = module_words(game.w);
    step(game);
    const Image after = module_words(game.w);
    std::string names;
    for (std::size_t k = 0; k < before.size(); ++k)
        if (before[k].second != after[k].second && names.find(before[k].first) == std::string::npos)
            names += (names.empty() ? "" : ", ") + before[k].first;
    return names;
}

}  // namespace

// The program has one World for its whole run: a second game starts on what the first one left.
TEST_CASE("two runs: the steps into a second game on one World change these words of the modules and no other") {
    Game game(37816);
    game.start();
    game.fly(120);
    game.w.wave = 6;  // the first game ends in a later wave, which has defenders
    game.w.score_level = 5;
    game.w.score = 30000;
    game.w.rating = 30000;
    game.start();
    game.fly(40);
    CHECK(changed_by(game, [](Game& g) { state1_load(g.w, g.host); }) == "defender entries");
    CHECK(changed_by(game, [](Game& g) { new_game(g.w); }) == "to-do flags, weapons bought, weapons sold");
    CHECK(changed_by(game, [](Game& g) { enter_briefing(g.w, g.host); }) ==
          std::string("served ship's life, ambulance's distance and cell, re-entry's deadline, virus request, shot slots, "
                      "virus as goal, ") +
              (game.ships ? "Enforcers, roster build, " : "") + "PlayMode kept" + (game.ships ? ", design words, design bodies" : ""));
    CHECK(changed_by(game, [](Game& g) { start_wave(g.w, g.host); }) == "crimes of the wave, relations at the start");
}

namespace {

// The pictures of a World's first wave on a Blitter of its own: the load's images and brushes, the
// sheets of two ships with their flames, a later wave that keeps one sheet and moves its slot, the
// flame's paste and the wing cut.
void draw_first_wave(RecordingBlitter& out) {
    World w;
    w.size = 1;
    w.shift = 3;
    w.last_ship = 1;
    ImageSlotTable images{};
    std::int16_t small_rocks_aliased = 0;
    build_wave_images(w, out, images, small_rocks_aliased);
    refresh_shot_brushes(w, out);
    is::gfx::FlameBitmap lit;
    lit.cell = 9;
    lit.dirs = 5;
    lit.width = 45;
    lit.height = 18;
    lit.px.assign(45u * 18u, 40);
    const is::gfx::FlameHeadings flame = is::gfx::flame_headings(lit, 9);
    const SheetRenderer render = [](const SheetRequest& q, SheetPixels& px) {
        const SheetGeometry g = sheet_geometry(66, 33, q.gap_word, q.mode, q.scale);
        px.w = g.w;
        px.h = g.h;
        px.index.assign(static_cast<std::size_t>(g.w) * g.h, static_cast<std::uint8_t>(q.graphic_id));
        px.source_height = 33;
        return true;
    };
    WeaponWords words;
    PlaceSheetCtx c{out, images, w, words, render, {}, &flame, 0, 3, 0};
    for (int i = 0; i < 2; ++i) {
        ShipRecord& s = w.ship(i);
        s.design_index = static_cast<std::int16_t>(i);
        s.roster_index = -1;
        s.has_flame = 1;
        w.design_ratings[static_cast<std::size_t>(i)].special = -1;
        w.ship_object(i).size = 33;
        w.ship_object(i).gap = 5;
        DesignSheetSource src;
        src.graphic_id = 20 + i;
        src.body_flame_radius = 5;
        set_design_sheet_source(w, i, src);
        place_ship_sheet(c, i, true);
    }
    ShipSlotCache& cache = ship_slot_cache(w);
    const std::uint16_t kept = cache.words(w, images, 1);
    cache.free(w, out, images, 0);
    cache.set_words(w, images, 0, kept);
    cache.set_words(w, images, 1, kDcNone);
    place_ship_sheet(c, 0, false);
    ship_flame_tail(w, out, images, 0, 1, w.ship(0), w.ship_object(0));
    wing_cut_ship(w, &out, &images, 0, true, 33, 5, 5, 0, false);
}

}  // namespace

TEST_CASE("two runs: the pictures of a second World are made and drawn as the first's") {
    RecordingBlitter first;
    RecordingBlitter second;
    draw_first_wave(first);
    draw_first_wave(second);
    CHECK(first.brushes.size() > 20u);
    CHECK(second.calls == first.calls);
    CHECK(second.deleted == first.deleted);
    CHECK(second.deleted_brushes == first.deleted_brushes);
    REQUIRE(second.brushes.size() == first.brushes.size());
    for (std::size_t k = 0; k < first.brushes.size(); ++k) {
        CHECK(second.brushes[k].id == first.brushes[k].id);
        CHECK(second.brushes[k].colorref == first.brushes[k].colorref);
        CHECK(second.brushes[k].rows == first.brushes[k].rows);
    }
    REQUIRE(second.images.size() == first.images.size());
    for (std::size_t k = 0; k < first.images.size(); ++k) {
        CAPTURE(k);
        CHECK(second.images[k].id == first.images[k].id);
        CHECK(second.images[k].graphic == first.images[k].graphic);
        CHECK(second.images[k].name == first.images[k].name);
        CHECK(second.images[k].pixels == first.images[k].pixels);
    }
}
