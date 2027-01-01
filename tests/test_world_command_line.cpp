// The command line DGROUP:0x8630 (src/world/command_line.h) and what the wave's update does with it
// (src/world/update.h): the bound, the notices, the FAN's line, the pass's draw and the gate's hand-on.
#include <string>
#include <vector>

#include "doctest.h"
#include "shell/rng.h"
#include "world/command_line.h"
#include "world/hazard_blocks.h"
#include "world/hazard_guns.h"
#include "world/player_tick.h"
#include "world/shift.h"
#include "world/update.h"
#include "world/world.h"

using namespace is::world;

namespace {

class LineHost : public UpdateHost {
public:
    std::vector<std::string> calls;
    void draw_command_line() override { calls.push_back("1f38"); }
    void fuel_mass() override { calls.push_back("1bcc"); }
    void select_clip() override { calls.push_back("clip"); }
    std::string lang(int id) override {  // [BYTES ENG_LANG.DLL STRING 33] ids 515, 516
        return id == 515 ? "Being Sucked By A Fan!" : id == 516 ? "I've Got To Escape!"
                                                                : "";
    }
};

struct Rig {
    World w;
    WaveGlobals g;
    FrameGlobals f;
    ViewState view;
    KeyLatch keys;
    LineHost host;
    is::shell::Rng rng;
    JoyState joy;
    JoyButtons jb;
    UpdateCtx c{FlightCtx{w.pools, w.ships, g, keys, host, rng, w.play_mode, w.race}, f, view, host, joy, jb};

    Rig() {
        host.world = &w;
        g.now = 50000;
        g.player_game = 1;
        w.pools.set_in_use(kPoolShips, 1);
        w.pools.rec(kPoolShips, 0).state = 1;  // no gun, no 50 ms block
        f.defender_launches = 0;
    }
};

}  // namespace

TEST_CASE("The command line holds 79 characters [DESIGN ADR 0016 decision 2]") {
    CHECK(held_command_line(std::string(79, 'a')) == std::string(79, 'a'));
    CHECK(held_command_line(std::string(80, 'a')) == std::string(79, 'a'));
    CHECK(loaded_40(std::string(39, 'b')) == std::string(39, 'b'));
    CHECK(loaded_40(std::string(40, 'b')) == std::string(39, 'b'));
    World w;
    command_line_notice(w, std::string(100, 'c'));
    CHECK(w.command_line == std::string(79, 'c'));
    CHECK(w.command_line_changed == 1);
}

TEST_CASE("The pass draws a changed command line before its first step, not while the view travels [BYTES seg7:0x7e1-0x7fe]") {
    Rig r;
    r.g.turned = 1;
    wave_pass(r.c, false);
    CHECK(r.host.calls == std::vector<std::string>{"1bcc", "clip"});  // unchanged: no draw
    r.host.calls.clear();
    r.w.command_line_changed = 1;
    wave_pass(r.c, false);
    CHECK(r.host.calls == std::vector<std::string>{"1f38", "1bcc", "clip"});
    r.host.calls.clear();
    r.g.autopilot = 1;  // DGROUP:0x951a
    wave_pass(r.c, false);
    CHECK(r.host.calls == std::vector<std::string>{"1bcc", "clip"});
}

TEST_CASE("The player's burst away from a FAN that pulls writes the command line [BYTES seg11:0x651c-0x65a2]") {
    Rig r;
    MoverScope scope(r.host, r.c);
    ShipRecord& p = r.w.ship(0);
    ObjectRecord& o = r.w.pools.rec(kPoolShips, 0);
    r.w.play_mode = PlayMode::kCommand;
    o.on_screen = 1;
    o.mass = 50;
    p.est_pool = 8;
    p.est_rec = 5;
    p.est_app = 5;
    p.thrust = 60;
    p.drag = 10;
    p.thruster_health = 100;
    hazard_entry(r.w, 5).weapon() = kFanSucks;
    const auto burst = [&] {
        p.fuel = 500;
        p.overthrust_cool = 0;
        r.g.overthrust_requested = 1;
        r.w.command_line = "You Are Approaching FAN.";
        r.w.command_line_changed = 0;
        thrust(r.c.flight, 0, 0);
        return r.w.command_line_changed != 0;
    };
    CHECK(burst());
    CHECK(r.w.command_line == "Being Sucked By A Fan!I've Got To Escape!");  // no space between the two
    hazard_entry(r.w, 5).weapon() = kFanBlows;
    CHECK_FALSE(burst());
    CHECK(r.w.command_line == "You Are Approaching FAN.");
    hazard_entry(r.w, 5).weapon() = kFanSucks;
    p.est_app = 2;  // not flying away from it
    CHECK_FALSE(burst());
    p.est_app = 5;
    p.est_pool = 3;
    CHECK_FALSE(burst());
    p.est_pool = 8;
    p.est_rec = 80;  // past the table: reads 0 [DESIGN ADR 0016 decision 2]
    CHECK_FALSE(burst());
    p.est_rec = 5;
    r.w.play_mode = PlayMode::kAction;
    CHECK_FALSE(burst());
    r.w.play_mode = PlayMode::kVirusedAction;
    CHECK_FALSE(burst());
}

TEST_CASE("The gate's hand-on rebuilds the line for a ship at the player's place in the list [BYTES seg12:0x218e seg12:0x21c9]") {
    Rig r;
    MoverScope scope(r.host, r.c);
    r.w.play_mode = PlayMode::kCommand;
    int built = 0;
    player_tick_links(r.w).activity_text = [&](int a, int ship, int mode) {
        ++built;
        CHECK(a == 100);
        CHECK(ship == 0);
        CHECK(mode == 1);
        return std::string("You Are Leaving The Wave.");
    };
    r.host.gate_hand_on(1);
    CHECK(built == 0);
    r.host.gate_hand_on(0);
    CHECK(built == 1);
    CHECK(r.w.command_line == "You Are Leaving The Wave.");
    CHECK(r.w.command_line_changed == 1);
}
