// The gate exit seg12:0x2288 with its vanish (seg7:0x13b2 mode 1, seg7:0x158e, the end
// seg7:0x17dc-0x1a02), the 800 award's search, the tick's deadline block seg7:0x5ce-0x707,
// seg9:0x6bc2 / seg9:0x6cc4 and seg9:0x2828's remaining icons (src/world/gate_exit.h,
// wave_end.h).
#include "doctest.h"

#include <algorithm>
#include <string>
#include <vector>

#include "shell/game_state.h"
#include "shell/rng.h"
#include "world/entry_effect.h"
#include "world/gate_exit.h"
#include "world/sprite.h"
#include "world/wave_end.h"
#include "world/world.h"

using namespace is::world;
namespace shell = is::shell;

namespace {

struct GateHost : GateExitHost {
    std::vector<int> sounds;
    std::vector<int> messages;
    std::vector<std::pair<int, int>> removed_list, columns;
    int lines_n = 0, menus = 0;
    void sound(int id, int, int, int) override { sounds.push_back(id); }
    void removed(int pool, int rec) override { removed_list.push_back({pool, rec}); }
    void refresh_object(int pool, int rec) override { columns.push_back({pool, rec}); }
    void message(int, int id) override { messages.push_back(id); }
    void lines() override { ++lines_n; }
    void menu_refresh() override { ++menus; }
    // String 1422 of the game, 43 characters [BYTES ENG_LANG.DLL STRING 89].
    std::string lang(int id) override {
        return id == 1422 ? "Trying To Hide Eh? Well I'll Sniff You Out!" : std::string();
    }
};

// The player (pool 14 record 0) with TRANSFORMER's cell at Size 1: size 33, gap 5, on screen.
struct GateFixture {
    World w;
    RecordingBlitter out;
    shell::Rng rng;
    EntryTable table{};
    std::int16_t entry_effects_running = 0;
    GateHost host;
    struct Hooks : EntryHooks {
        GateFixture* f = nullptr;
        std::vector<int> sounds;
        int ends = 0;
        void sound(int id, int, int, int) override { sounds.push_back(id); }
        void vanished(int pool, int rec) override {
            ++ends;
            GateExitCtx c{f->w, 0, f->host, &f->ec};
            vanish_end(c, pool, rec);
        }
    } hooks;
    EntryContext ec{w.pools, w.ships, table, out, rng, entry_effects_running};

    GateFixture() {
        clear_entries(table);
        rng.srand(4321);
        hooks.f = this;
        ec.hooks = &hooks;
        ec.size_level = 1;
        w.player = 0;
        w.last_ship = 0;
        w.ships[0].alive = 1;  // alive
        w.ships[0].roster_index = -1;
        ObjectRecord& o = w.pools.rec(kPoolShips, 0);
        o.size = 33;
        o.gap = 5;
        o.on_screen = 1;
        o.scr_x = 495;
        o.scr_y = 325;
        o.src_dc = 0x50;
    }
    ObjectRecord& player() { return w.pools.rec(kPoolShips, 0); }
    void exit_player() {
        GateExitCtx c{w, 50000, host, &ec};
        gate_exit(c, kPoolShips, 0);
    }
};

}  // namespace

TEST_CASE("seg12:0x2288: the player through the gate starts a mode-1 vanish of 29 frames at Size 1") {
    GateFixture f;
    f.exit_player();
    CHECK(f.w.ships[0].w2e == 1);          // [BYTES seg12:0x239c]
    CHECK(f.player().vanish_state == 1);            // [BYTES seg7:0x14b2]
    CHECK(f.player().alt_dc != 0);         // seg12:0x2556's private buffer
    CHECK(f.w.ships[0].no_turn == 1);      // [BYTES seg7:0x14e5]
    CHECK(f.hooks.sounds == std::vector<int>{0x27});  // HYPER [BYTES seg7:0x13f2]
    CHECK(f.host.sounds.empty());
    CHECK(f.entry_effects_running == 1);
    CHECK(vanish_frames(33, 1) == 29);
    int frames = 0;
    while (f.hooks.ends == 0 && frames < 100) {
        entry_step(f.ec);
        ++frames;
    }
    CHECK(frames == 29);
    CHECK(f.player().state == 1);        // [BYTES seg7:0x18b7]
    CHECK(f.player().vanish_state == 0xff);       // [BYTES seg7:0x19d1]
    CHECK(f.player().alt_dc == 0);       // seg12:0x26a4
    CHECK(f.w.ships[0].no_turn == 0);    // the tail [BYTES seg7:0x1adc]
    CHECK(f.entry_effects_running == 0);
    CHECK(f.host.columns.size() == 1);   // seg7:0x65aa
    CHECK(f.host.lines_n == 1);          // seg12:0x3778
    CHECK(f.w.score == 0);               // no award for pool 14
    // The cloak edge: a second call while +0x2e > 0 plays nothing and takes no slot.
    f.player().vanish_state = 1;
    f.exit_player();
    CHECK(f.hooks.sounds.size() == 1);
}

TEST_CASE("seg12:0x2288: an off-screen object gets state 1, seg7:0x2080 and 0x27") {
    GateFixture f;
    f.player().on_screen = 0;
    f.exit_player();
    CHECK(f.player().state == 1);
    CHECK(f.player().alt_dc == 0);
    CHECK(f.host.sounds == std::vector<int>{0x27});
    CHECK(f.host.removed_list.size() == 1);
}

TEST_CASE("seg12:0x2288: a pool-5 object and a dead ship") {
    GateFixture f;
    f.w.roles.pool5 = 5;
    GateExitCtx c{f.w, 0, f.host, &f.ec};
    gate_exit(c, 5, 0);
    CHECK(f.w.pools.rec(5, 0).vanish_state == 0xff);
    CHECK(f.host.sounds == std::vector<int>{0x27});
    gate_exit(c, 5, 0);  // +0x2e != 0: nothing
    CHECK(f.host.sounds.size() == 1);
    struct DeadHost : GateExitHost {
        int destroyed = 0;
        void destroy(int, int) override { ++destroyed; }
    } dh;
    f.w.ships[0].alive = 0;
    GateExitCtx d{f.w, 0, dh, &f.ec};
    gate_exit(d, kPoolShips, 0);
    CHECK(dh.destroyed == 1);
    CHECK(f.player().vanish_state == 0);
}

TEST_CASE("seg12:0x2288: the pair note DGROUP:0x93b6") {
    GateFixture f;
    f.w.last_ship = 1;
    ShipRecord& p = f.w.ships[0];
    p.order = 2;
    p.order_by = 0;
    p.order_pool = 14;
    p.order_rec = 1;
    f.w.ships[1].roster_index = 5;
    f.w.pools.rec(14, 1).state = 0;
    f.exit_player();
    CHECK(f.w.duel_challenger == 5);
}

TEST_CASE("seg7:0x18f1: the 800 award is one search over the hit history (correction 15)") {
    GateFixture f;
    World& w = f.w;
    w.frames = 1000;  // DGROUP:0x1e68 / 10 = 100
    w.hit_stamp = {95, 90, 85, 0, 0, 0, 0, 0};
    w.hit_pool = {3, 0, 0, 0, 0, 0, 0, 0};
    w.hit_rec = {1, 2, 2, 0, 0, 0, 0, 0};
    CHECK(award_entry(w, 0, 2) == 1);
    CHECK(award_entry(w, 3, 1) == 0);
    CHECK(award_entry(w, 0, 3) == -1);
    // A stale entry first ends the search.
    const auto stamps = w.hit_stamp;
    w.hit_stamp[0] = 50;
    CHECK(award_entry(w, 0, 2) == -1);
    // An entry from the future (frames lower than its word) fails the 32-bit window too.
    w.hit_stamp[0] = 120;
    CHECK(award_entry(w, 0, 2) == -1);
    w.hit_stamp = stamps;
    // The vanish end of icon 2: 800 once, 0x73 and message 0x70 once each.
    ObjectRecord& icon = w.pools.rec(0, 2);
    icon.vanish_state = 1;
    GateExitCtx c{w, 0, f.host, &f.ec};
    vanish_end(c, 0, 2);
    CHECK(w.score == 800u);
    CHECK(f.host.sounds == std::vector<int>{0x73});
    CHECK(f.host.messages == std::vector<int>{0x70});
    CHECK(icon.state == 1);
    CHECK(icon.vanish_state == 0xff);
    // seg8:0x81f8 pushes the newest entry first.
    push_hit(w, 9, 4);
    CHECK(w.hit_stamp[0] == 100);
    CHECK(w.hit_pool[0] == 9);
    CHECK(w.hit_rec[0] == 4);
    CHECK(w.hit_stamp[1] == 95);
}

TEST_CASE("seg7:0x181e: a vanishing ship with word +0x2e = 2 keeps its buffer and gets 0xfe") {
    GateFixture f;
    f.w.ships[0].w2e = 2;
    f.player().vanish_state = 1;
    GateExitCtx c{f.w, 1000, f.host, &f.ec};
    vanish_end(c, kPoolShips, 0);
    CHECK(f.player().vanish_state == 0xfe);
    CHECK(f.player().state == 0);
    CHECK(f.host.columns.empty());
}

TEST_CASE("seg7:0x1847: the player's vanished target is a whole notice of the command line in Command mode [BYTES seg7:0x1847-0x1890 seg10:0xa365]") {
    const auto after_vanish = [](PlayMode mode, std::int16_t goal_act, std::int16_t goal_pool = kPoolShips, std::int16_t goal_rec = 1) {
        GateFixture f;
        f.w.pools.resize(kPoolShips, 2);
        f.w.pools.set_in_use(kPoolShips, 2);
        f.w.last_ship = 1;
        f.w.play_mode = mode;
        f.w.ships[1].w2e = 2;
        f.w.ships[0].goal_pool = goal_pool;
        f.w.ships[0].goal_rec = goal_rec;
        f.w.ships[0].goal_act = goal_act;
        GateExitCtx c{f.w, 1000, f.host, &f.ec};
        vanish_end(c, kPoolShips, 1);
        return f.w.command_line;
    };
    CHECK(after_vanish(PlayMode::kCommand, 1) == "Trying To Hide Eh? Well I'll Sniff You Out!");
    CHECK(after_vanish(PlayMode::kCommand, 2).empty());
    CHECK(after_vanish(PlayMode::kCommand, 1, kPoolShips, 2).empty());  // another ship
    CHECK(after_vanish(PlayMode::kCommand, 1, kPoolIcons, 1).empty());  // an icon of the same number
    CHECK(after_vanish(PlayMode::kAction, 1).empty());
}

namespace {

struct EndHost : WaveEndHost {
    std::vector<std::string> calls;
    void music(int code, int arg) override { calls.push_back("music " + std::to_string(code) + " " + std::to_string(arg)); }
    void reset_sounds() override { calls.push_back("reset"); }
    void close_watch_windows() override { calls.push_back("watch"); }
    void close_hud() override { calls.push_back("hud"); }
    void black_client() override { calls.push_back("black"); }
    void debriefing_started() override { calls.push_back("debrief"); }
    void history_box() override { calls.push_back("box"); }
    void save_lastgame() override { calls.push_back("lastgame"); }
};

struct EndFixture {
    World w;
    shell::GameState s;
    EndHost host;
    WaveEndCtx c{w, s, host, nullptr};
    EndFixture() {
        w.player = 0;
        w.ships[0].alive = 1;
        w.ships[0].roster_index = -1;
        w.wave = 1;
        s.set(shell::kWave);
        s.pass(10000);  // DGROUP:0x1e50 = 10000
    }
};

}  // namespace

TEST_CASE("seg7:0x610: nothing armed, or DGROUP:0x1e80 not yet due, runs the wave pass") {
    EndFixture f;
    CHECK(wave_deadlines(f.c) == DeadlineResult::kContinue);
    f.w.wave_end_due = 10001;
    CHECK(wave_deadlines(f.c) == DeadlineResult::kContinue);
    CHECK(f.w.wave_end_due == 10001u);
    CHECK(f.s.state() == shell::kWave);
}

TEST_CASE("seg7:0x610: DGROUP:0x1e80 due with the player alive goes to state 2 through seg9:0x6bc2") {
    EndFixture f;
    f.w.wave_end_due = 10000;  // not above now
    f.w.play_mode = PlayMode::kVirusedAction;
    f.s.deadlines().debrief_nav = 5;
    CHECK(wave_deadlines(f.c) == DeadlineResult::kEndPass);
    CHECK(f.s.state() == shell::kDebriefing);
    CHECK(f.w.wave_end_due == 0u);
    CHECK(f.w.play_mode == PlayMode::kCommand);                 // [BYTES seg7:0x6e4]
    CHECK(f.s.deadlines().debrief_nav == 0u);  // DGROUP:0x1e74
    CHECK(f.w.scene_off == 1);
    CHECK(f.host.calls == std::vector<std::string>{"music -1 1", "reset", "watch", "hud", "black",
                                                   "lastgame", "debrief"});
}

TEST_CASE("seg7:0x610: DGROUP:0x1e80 due with the player dead arms DGROUP:0x1e84 = now") {
    EndFixture f;
    f.w.wave_end_due = 9000;
    f.w.ships[0].alive = 0;
    CHECK(wave_deadlines(f.c) == DeadlineResult::kEndPass);
    CHECK(f.w.scores_due == 10000u);
    CHECK(f.w.wave_end_due == 0u);
    CHECK(f.s.state() == shell::kWave);
    CHECK(f.host.calls.empty());
}

TEST_CASE("seg7:0x652: a virused player's arrest goes to state 8, and the pass after the Hall ends the game") {
    struct HallHost final : EndHost {
        const shell::GameState* s = nullptr;
        std::vector<int> states;  // the state at each entry of the Hall
        void hall_of_justice(World&) override { states.push_back(s->state()); }
    } host;
    EndFixture f;
    host.s = &f.s;
    WaveEndCtx c{f.w, f.s, host, nullptr};
    f.w.player_game = 0;  // DGROUP:0x95bc, as a virus leaves it [BYTES seg13:0x1905-0x19bc]
    f.w.play_mode = PlayMode::kVirusedCommand;
    f.w.hall_of_justice = 1;
    f.w.wave_end_due = 10000;
    CHECK(wave_deadlines(c) == DeadlineResult::kEndPass);
    CHECK(f.s.state() == shell::kJustice);  // [BYTES seg7:0x659]
    CHECK(host.states == std::vector<int>{shell::kJustice});
    CHECK(f.w.wave_end_due == 10000u);  // [BYTES seg7:0x667]
    CHECK(f.w.hall_of_justice == 1);
    // The Hall's last phase goes back to state 1 and clears the flag (law.md "The state-8 frame").
    f.w.hall_of_justice = 0;
    f.s.set(shell::kWave);
    CHECK(wave_deadlines(c) == DeadlineResult::kEndPass);
    CHECK(host.states.size() == 1);
    CHECK(f.w.wave_end_due == 0u);
    CHECK(f.s.state() == shell::kGameOver);          // seg9:0xd6c [BYTES seg7:0x68f]
    CHECK(f.s.requested() == shell::kIntro);  // [BYTES seg7:0x694]
}

TEST_CASE("seg7:0x6ac: DGROUP:0x1e84 due: the trial's history box, state 5, then GAME OVER") {
    EndFixture f;
    f.w.scores_due = 10000;
    f.w.edition = 0;  // the limited trial
    CHECK(wave_deadlines(f.c) == DeadlineResult::kEndPass);
    CHECK(f.host.calls == std::vector<std::string>{"box"});
    CHECK(f.w.scores_due == 0u);
    CHECK(f.s.state() == shell::kHighScores);
    CHECK(f.s.deadlines().scores_end == 44000u);
    // The box stayed up 5.7 min with DGROUP:0x1e50 sampled before it: the next pass ends state 5
    // and GAME OVER follows for 25 s [ORACLE core-0001].
    f.s.pass(10000 + 342000);
    CHECK(f.s.state() == shell::kGameOver);
    CHECK(f.s.change_pending());
    f.s.change_step(10000 + 342000);
    CHECK(f.s.state() == shell::kGameOver);
    f.s.set_suspended(false);
    CHECK(f.s.pass(10000 + 342000 + 24999));
    f.s.pass(10000 + 342000 + 25000);
    CHECK(f.s.requested() == shell::kIntro);
    // A registered edition shows no box.
    EndFixture r;
    r.w.scores_due = 10000;
    r.w.edition = 2;
    wave_deadlines(r.c);
    CHECK(r.host.calls.empty());
    CHECK(r.s.state() == shell::kHighScores);
}

TEST_CASE("seg12:0x26a4 for every allocated record of pools 0 to 14, where a wave is left") {
    struct BufferHost : WaveEndHost {
        std::vector<std::pair<int, int>> freed;
        void free_buffer(int pool, int rec) override { freed.push_back({pool, rec}); }
    } host;
    World w;
    for (int p = 0; p < kPoolCount; ++p) w.pools.set_allocated(p, 0);
    w.pools.set_allocated(kPoolIcons, 2);
    w.pools.set_allocated(kPoolShips, 3);
    w.pools.create_inner_demon_pools();
    w.pools.set_allocated(15, 1);  // a record above the loop's last pool [BYTES seg10:0x292]
    free_wave_buffers(w, host);
    CHECK(host.freed == std::vector<std::pair<int, int>>{{kPoolIcons, 0}, {kPoolIcons, 1}, {kPoolShips, 0}, {kPoolShips, 1}, {kPoolShips, 2}});
    // A count above the pool's block stops at the block.
    REQUIRE(w.pools.records(kPoolIcons) > 0);
    host.freed.clear();
    w.pools.set_allocated(kPoolShips, 0);
    w.pools.set_allocated(kPoolIcons, static_cast<std::int16_t>(w.pools.records(kPoolIcons) + 5));
    free_wave_buffers(w, host);
    CHECK(static_cast<int>(host.freed.size()) == w.pools.records(kPoolIcons));
}

TEST_CASE("seg9:0x2f82: the remaining icons pack into the directory slots") {
    World w;
    w.wave = 1;
    for (int k = 0; k < 8; ++k) w.pools.rec(0, k).state = 1;
    w.pools.rec(0, 1).state = 0;
    w.pools.rec(0, 1).damage = 11;
    w.pools.rec(0, 1).flame = 0xff;  // heat < 0
    w.pools.rec(0, 4).state = 0;
    w.pools.rec(0, 4).damage = 22;
    w.pools.rec(0, 4).capturable = 2;
    DirRecord& d = w.dir();
    d.set_byte(0x1c8 + 5, 7);
    d.set_word(0x1d2 + 10, 99);
    pack_remaining_icons(w);
    CHECK(d.word(0x1d2) == 11);
    CHECK(d.byte(0x1c8) == 2);
    CHECK(d.word(0x1d4) == 22);
    CHECK(d.byte(0x1c9) == 1);
    CHECK(d.byte(0x1c8 + 5) == 0);
    CHECK(d.word(0x1d2 + 10) == 0);
}

TEST_CASE("seg9:0x2cdb: the wave end writes credit / 10 and resources into the roster") {
    EndFixture f;
    f.w.roster.resize(1);
    f.w.ships[0].roster_index = 0;
    f.w.ships[0].credit.set(0x62345u);  // 0x62345 > 0x4fff6: capped
    f.w.ships[0].resources = 321;
    wave_into_directory(f.c);
    CHECK(f.w.roster[0].credit10 == 0x4fff6 / 10);
    CHECK(f.w.roster[0].resources == 321);
    CHECK(f.w.ships[0].credit.get() == 0x4fff6u);
    CHECK(f.w.player_roster == 0);
}

TEST_CASE("seg9:0x2e64: the wave end puts out the flame of every ship, with a roster record or without [BYTES seg9:0x2e5c-0x2e78]") {
    struct FlameHost : EndHost {
        std::vector<int> out;
        void flame_off(int ship) override { out.push_back(ship); }
    } host;
    EndFixture f;
    WaveEndCtx c{f.w, f.s, host, nullptr};
    f.w.last_ship = 2;
    f.w.roster.resize(1);
    f.w.ships[1].roster_index = 0;
    f.w.ships[2].roster_index = -1;
    wave_into_directory(c);
    CHECK(host.out == std::vector<int>{0, 1, 2});
    host.out.clear();
    f.w.wave = 0;  // the load's call
    wave_into_directory(c);
    CHECK(host.out.empty());
}

TEST_CASE("seg9:0x2872: the end of a wave posts the race's times first, the load's call for wave 0 none [BYTES seg9:0x2872-0x29c5 seg9:0x2aee]") {
    struct PostHost : EndHost {
        void post_race_records() override { calls.push_back("race"); }
        void meal_check() override { calls.push_back("meal"); }
    } host;
    EndFixture f;
    WaveEndCtx c{f.w, f.s, host, nullptr};
    wave_into_directory(c);
    REQUIRE(host.calls.size() >= 2);
    CHECK(host.calls[0] == "race");
    CHECK(host.calls[1] == "meal");
    CHECK(std::count(host.calls.begin(), host.calls.end(), "race") == 1);
    host.calls.clear();
    f.w.wave = 0;
    wave_into_directory(c);
    CHECK(host.calls.empty());
}

TEST_CASE("seg9:0x2b5d: the wave end writes the damaged ship into the roster [ORACLE core-0001 core-0003]") {
    // The user's bug: wave 2 came back with full systems, ammo and fuel. The wave end
    // must run roster_from_ship for the ship.
    EndFixture f;
    f.w.roster.resize(1);
    ShipRecord& s = f.w.ships[0];
    s.roster_index = 0;
    s.engine_health = 39, s.gun_health = 9, s.thruster_health = 39, s.special_health = 1;  // core-0001's carry-over
    s.fuel = 1209;                                  // core-0003: roster byte 30
    wave_into_directory(f.c);
    const RosterRecord& r = f.w.roster[0];
    CHECK(r.systems[0] == 39);
    CHECK(r.systems[1] == 9);
    CHECK(r.systems[2] == 39);
    CHECK(r.systems[3] == 1);
    CHECK(r.fuel40 == 30);
    CHECK(f.host.calls.back() == "lastgame");  // seg9:0x31f0's seg6:0x885c(0, 0)
}

TEST_CASE("seg9:0x6bc2: the end of a race gives a computer winner the icons, fills the tanks and drops the passages [BYTES seg9:0x6be3-0x6c59 seg9:0x6cee-0x6d1b]") {
    EndFixture f;
    World& w = f.w;
    w.kind = kRaceWave;
    w.last_ship = 1;
    w.pools.set_in_use(kPoolIcons, 3);
    w.ships[0].goal_pool = kPoolGateCentres;
    w.ships[1].roster_index = -1;
    w.ships[1].design_index = 1;
    w.ships[1].goal_pool = kPoolIcons;
    w.design_ratings[0].tank = 1320;
    w.design_ratings[1].tank = 840;
    w.ships[0].fuel = 1190;
    w.race.laps = 5;
    w.race.flags = 8;
    w.race.make_passages();
    w.race.set_passage(0, 0, 0, 500);
    w.wave_end_due = 10000;
    CHECK(wave_deadlines(f.c) == DeadlineResult::kEndPass);
    CHECK(w.ships[1].captured == 3);
    CHECK(w.ships[1].resources == 300);
    CHECK(w.ships[0].captured == 0);
    CHECK(w.ships[0].fuel == 1320);
    CHECK(w.ships[1].fuel == 840);
    CHECK(w.race.passages.empty());
    // In any other wave nothing of it happens.
    EndFixture other;
    other.w.last_ship = 1;
    other.w.pools.set_in_use(kPoolIcons, 3);
    other.w.ships[1].roster_index = -1;
    other.w.ships[0].fuel = 1190;
    other.w.design_ratings[0].tank = 1320;
    other.w.wave_end_due = 10000;
    CHECK(wave_deadlines(other.c) == DeadlineResult::kEndPass);
    CHECK(other.w.ships[1].captured == 0);
    CHECK(other.w.ships[0].fuel == 1190);
}
