// The virused ship (docs/re/hazards.md 2.5, work/analysis/m5/s5-viruses.md section 5 with
// s5-viruses-verify.md claims 29-43 and Omissions 6, 7 and 11): the hand-back of control by the
// think's re-plan, the clean-up that brings it forward, the hazard step skipped while PlayMode = 2,
// and the ESC / 'R' exit of seg11:0x6b72-0x6c67 (viruses.h key_up_exit). The capture's own branch
// is tests/test_world_capture.cpp's.
#include <array>
#include <cstdint>
#include <vector>

#include "doctest.h"
#include "shell/rng.h"
#include "world/capture.h"
#include "world/collide.h"
#include "world/flight.h"
#include "world/pilot.h"
#include "world/pilot_think.h"
#include "world/viruses.h"
#include "world/world.h"

using namespace is::world;

namespace {

struct Msg {
    int to = 0, pool = 0, rec = 0, code = 0;
    bool operator==(const Msg& o) const { return to == o.to && pool == o.pool && rec == o.rec && code == o.code; }
};

class TestHost : public PilotHost {
public:
    std::vector<Msg> msgs;
    std::int16_t design_word(int, int) override { return 0; }
    std::int16_t relation(int, int) override { return 0; }
    std::int16_t strength(int, int) override { return 100; }
    std::int16_t team_word(int, int) override { return 0; }
    void message(int to, int pool, int rec, int code) override { msgs.push_back({to, pool, rec, code}); }
    std::int16_t call_in(int, int, int) override { return 1; }
    void target(int, int, int) override {}
    std::int16_t visible(int, int) override { return 0; }
    std::int16_t weapon_system(int) override { return 0; }
    void gun(int) override {}
    void thrust(int, int) override {}
    void reactions(int) override {}
    void defenders_return(int) override {}
    void capture_command(int) override {}
    void watch_ship(int) override {}
    void watch_tail() override {}
    std::int16_t ship_anim() override { return 0; }
    void steal_text(int, int, int) override {}
};

// The player (ship 0) and a computer ship (1), both going for rock 0, which is in play.
struct Rig {
    World w;
    WaveGlobals g;
    PilotGlobals pg;
    is::shell::Rng rng;
    TestHost host;
    PilotCtx c{w.pools, w.ships, g, w, pg, rng, host};

    Rig() {
        g.now = 100000;
        g.player = 0;
        g.last_ship = 1;
        g.gates = 1;
        g.detail = 3;
        g.game_frames = 2000;
        w.last_ship = 1;
        for (int p = 0; p < kPoolCount; ++p)
            if (w.pools.exists(p)) w.pools.set_in_use(p, 0);
        w.pools.set_in_use(kPoolShips, 2);
        w.pools.set_in_use(kPoolRocks, 1);
        w.pools.rec(kPoolRocks, 0).x = 9000;
        w.pools.rec(kPoolRocks, 0).y = 9000;
        w.pools.rec(kPoolRocks, 0).mass = 1400;
        for (int i = 0; i < 2; ++i) {
            Pilot P = pilot(w.ships, i);
            P.claim_pool(-1);
            P.claim_rec(-1);
            P.called_for(-1);
            P.goal_pool(kPoolRocks);
            P.goal_rec(0);
            P.goal_act(2);
            P.goal_app(2);
            P.est_pool(kPoolRocks);
            P.est_rec(0);
            P.est_act(2);
            P.est_app(2);
            P.replan_at(g.now + 100000u);
            w.ships[static_cast<std::size_t>(i)].alive = 1;
            w.ships[static_cast<std::size_t>(i)].engine_health = 80;
            ObjectRecord& o = w.pools.rec(kPoolShips, i);
            o.x = static_cast<std::int16_t>(4000 + 1000 * i), o.y = 4000, o.extent = 264, o.mass = 160;
        }
    }
    ShipRecord& s(int i) { return w.ships[static_cast<std::size_t>(i)]; }
    bool said_a4() const {
        for (const Msg& m : host.msgs)
            if (m == Msg{0, 7, 0, 0xa4}) return true;
        return false;
    }
};

}  // namespace

TEST_CASE("virused ship: no hand-back before the deadline while the goal is in play [BYTES seg4:0x3b1-0x3e8]") {
    Rig r;
    r.w.play_mode = PlayMode::kVirusedAction;
    r.g.player_game = 0;
    r.w.strategy_replan_at = r.g.now + 7500u;
    think(r.c, 0);
    CHECK(r.w.play_mode == PlayMode::kVirusedAction);
    CHECK(r.g.player_game == 0);
    CHECK(!r.said_a4());
}

TEST_CASE("virused ship: the re-plan hands control back: 2 -> 0 with DGROUP:0x95bc = 1, line 0xa4 (verified claims 33, 34) [BYTES seg4:0x4a4-0x4e8]") {
    Rig r;
    r.w.play_mode = PlayMode::kVirusedAction;
    r.g.player_game = 0;
    r.w.player_game = 0;  // the World's word turns with the frame's, for the readers between frames
    r.w.strategy_replan_at = r.g.now + 100u;
    pilot(r.w.ships, 0).replan_at(r.g.now - 1u);  // the 15 s of +0x94 have passed
    think(r.c, 0);
    CHECK(r.w.play_mode == PlayMode::kAction);
    CHECK(r.g.player_game == 1);
    CHECK(r.w.player_game == 1);
    CHECK(r.w.strategy_replan_at == 0u);
    CHECK(r.said_a4());
}

TEST_CASE("virused ship: Command mode 3 -> 1 with DGROUP:0x95bc = 1; the demo's 4 -> 1 keeps it [BYTES seg4:0x5d2-0x5e4]") {
    Rig r;
    r.w.play_mode = PlayMode::kVirusedCommand;
    r.g.player_game = 0;
    pilot(r.w.ships, 0).replan_at(r.g.now - 1u);
    think(r.c, 0);
    CHECK(r.w.play_mode == PlayMode::kCommand);
    CHECK(r.g.player_game == 1);
    CHECK(r.said_a4());
    Rig q;
    q.w.play_mode = PlayMode::kVirusedDemo;
    q.g.player_game = 0;
    q.w.player_game = 0;
    pilot(q.w.ships, 0).replan_at(q.g.now - 1u);
    think(q.c, 0);
    CHECK(q.w.play_mode == PlayMode::kCommand);
    CHECK(q.g.player_game == 0);
    CHECK(q.w.player_game == 0);
    CHECK(q.said_a4());
}

TEST_CASE("virused ship: the goal leaving play brings the hand-back forward [BYTES seg4:0x3c1-0x3e8]") {
    Rig r;
    r.w.play_mode = PlayMode::kVirusedAction;
    r.g.player_game = 0;
    r.w.pools.rec(kPoolRocks, 0).state = 1;  // the rock it was sent at broke
    think(r.c, 0);
    CHECK(r.w.play_mode == PlayMode::kAction);
    CHECK(r.said_a4());
}

TEST_CASE("virused ship: an Engine below 40 after 7.5 s zeroes +0x94 (verified claim 32) [BYTES seg4:0x107-0x136]") {
    Rig r;
    r.w.play_mode = PlayMode::kVirusedAction;
    r.g.player_game = 0;
    r.w.strategy_replan_at = r.g.now - 1u;
    r.s(0).engine_health = 40;  // not below 40: nothing
    think(r.c, 0);
    CHECK(r.w.play_mode == PlayMode::kVirusedAction);
    r.s(0).engine_health = 39;
    think(r.c, 0);
    CHECK(r.w.play_mode == PlayMode::kAction);
    CHECK(r.said_a4());
    // Before the 7.5 s (DGROUP:0x8690 not below now, unsigned) the Engine does not matter.
    Rig q;
    q.w.play_mode = PlayMode::kVirusedAction;
    q.g.player_game = 0;
    q.w.strategy_replan_at = q.g.now;
    q.s(0).engine_health = 10;
    think(q.c, 0);
    CHECK(q.w.play_mode == PlayMode::kVirusedAction);
}

TEST_CASE("virused ship: a computer ship's re-plan changes no PlayMode and says nothing [BYTES seg4:0x4a4-0x4b1]") {
    Rig r;
    r.w.play_mode = PlayMode::kVirusedAction;
    r.g.player_game = 0;
    pilot(r.w.ships, 1).replan_at(r.g.now - 1u);
    think(r.c, 1);
    CHECK(r.w.play_mode == PlayMode::kVirusedAction);
    CHECK(r.g.player_game == 0);
    CHECK(!r.said_a4());
}

TEST_CASE("virused ship: PlayMode 2 skips every ship's hazard step, so a nearby virus is not dodged (Port plan item 6) [BYTES seg4:0x86d-0x878]") {
    // A computer ship on screen with a virus on screen 100 cells away: with PlayMode 0 the hazard
    // step makes the virus its estimate (activity 3); with PlayMode 2 the estimate stays.
    auto run = [](PlayMode mode) {
        Rig r;
        r.w.play_mode = mode;
        r.w.pools.set_in_use(kPool9, 1);
        ObjectRecord& v = r.w.pools.rec(kPool9, 0);
        v.x = 5800, v.y = 4000, v.on_screen = 1, v.state = 0, v.mass = 360, v.extent = 296;
        r.w.pools.rec(kPoolShips, 1).on_screen = 1;
        think(r.c, 1);
        Pilot P = pilot(r.w.ships, 1);
        return std::array<int, 3>{P.est_pool(), P.est_rec(), P.est_act()};
    };
    CHECK(run(PlayMode::kAction) == std::array<int, 3>{kPool9, 0, 3});
    CHECK(run(PlayMode::kVirusedAction) == std::array<int, 3>{kPoolRocks, 0, 2});
}

TEST_CASE("virused ship: ESC and 'R' while DGROUP:0x95bc = 0 end the game; ESC in a player game asks (verified claim 36) [BYTES seg11:0x6b72-0x6c67]") {
    // The demo or a virused player (DGROUP:0x95bc = 0): ESC or 'R' end the game at once.
    CHECK(key_up_exit(0x1b, 0, 0, 0, 0, 0, 0) == KeyUpExit::kGameOver);
    CHECK(key_up_exit(0x52, 0, 0, 0, 0, 0, 0) == KeyUpExit::kGameOver);
    CHECK(key_up_exit(0x52, 0, 2, 0, 0, 0, 50) == KeyUpExit::kGameOver);
    // A player game: ESC posts 0x991 once the wave has run more than 2 s, else nothing; 'R' goes on.
    CHECK(key_up_exit(0x1b, 1, 2, 0, 0, 0, 3) == KeyUpExit::kAbort);
    CHECK(key_up_exit(0x1b, 1, 2, 0, 0, 0, 2) == KeyUpExit::kHeld);
    CHECK(key_up_exit(0x52, 1, 2, 0, 0, 0, 50) == KeyUpExit::kNone);
    // Other keys go on.
    CHECK(key_up_exit(0x20, 0, 0, 0, 0, 0, 0) == KeyUpExit::kNone);
    CHECK(key_up_exit(0x41, 1, 0, 0, 0, 0, 0) == KeyUpExit::kNone);
    // A race: ESC with DGROUP:0x9eb5 = 0, DGROUP:0x9eb4 != 0 and DGROUP:0x38c9 != ':' ends the race,
    // whatever DGROUP:0x95bc; 'R' does not, and a failed race test falls to the rules above.
    CHECK(key_up_exit(0x1b, 1, 6, 0, 1, 0, 0) == KeyUpExit::kRaceEnd);
    CHECK(key_up_exit(0x1b, 0, 6, 0, 1, 'A', 0) == KeyUpExit::kRaceEnd);
    CHECK(key_up_exit(0x52, 0, 6, 0, 1, 0, 0) == KeyUpExit::kGameOver);
    CHECK(key_up_exit(0x1b, 1, 6, 1, 1, 0, 9) == KeyUpExit::kAbort);
    CHECK(key_up_exit(0x1b, 1, 6, 0, 0, 0, 9) == KeyUpExit::kAbort);
    CHECK(key_up_exit(0x1b, 1, 6, 0, 1, ':', 9) == KeyUpExit::kAbort);
}
