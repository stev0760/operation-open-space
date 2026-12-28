// The calls out of a World's modules (src/world/world_parts.h, WorldLinks and ProgramHosts): each
// World has its own slots and its own hosts over them, and a routine or a host's default calls
// through the World it is given, never through another.
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "doctest.h"
#include "shell/game_state.h"
#include "shell/rng.h"
#include "world/commands.h"
#include "world/fuel_balls.h"
#include "world/hazard_guns.h"
#include "world/reactions.h"
#include "world/wave_end.h"
#include "world/world_parts.h"

using namespace is::world;

namespace {

using Calls = std::vector<std::string>;

// Two Worlds whose slots note the calls under their own name.
struct Two {
    World a;
    World b;
    Calls calls;
    std::function<void()> note(const World& w, const std::string& what) {
        return [this, line = (&w == &a ? "a " : "b ") + what] { calls.push_back(line); };
    }
    // The calls since the last time.
    Calls taken() { return std::exchange(calls, {}); }
};

// `accessor` gives each World the slots its `member` holds.
template <class Slots>
void check_own(World& a, World& b, Slots& (*accessor)(World&), Slots WorldLinks::* member) {
    CHECK(&accessor(a) == &(a.parts->links.*member));
    CHECK(&accessor(b) == &(b.parts->links.*member));
}

}  // namespace

TEST_CASE("links: every struct of slots is each World's own") {
    World a;
    World b;
    check_own(a, b, ambulance_links, &WorldLinks::ambulance);
    check_own(a, b, callin_links, &WorldLinks::callin);
    check_own(a, b, cheat_links, &WorldLinks::cheats);
    check_own(a, b, command_links, &WorldLinks::commands);
    check_own(a, b, defender_mover_links, &WorldLinks::defender_mover);
    check_own(a, b, effect_links, &WorldLinks::effects);
    check_own(a, b, icon_effect_links, &WorldLinks::icon_effects);
    check_own(a, b, key_links, &WorldLinks::keys);
    check_own(a, b, lightning_links, &WorldLinks::lightning);
    check_own(a, b, missile_links, &WorldLinks::missiles);
    check_own(a, b, sprite_links, &WorldLinks::sprites);
    check_own(a, b, player_tick_links, &WorldLinks::player_tick);
    check_own(a, b, attitude_links, &WorldLinks::attitude);
    check_own(a, b, shift_links, &WorldLinks::shift);
    check_own(a, b, tether_links, &WorldLinks::tethers);
    check_own(a, b, small_mover_links, &WorldLinks::small_movers);
    check_own(a, b, virus_links, &WorldLinks::viruses);
    check_own(a, b, visit_links, &WorldLinks::visit);
    check_own(a, b, wildcard_links, &WorldLinks::wildcard);
    check_own(a, b, hall_entry_slot, &WorldLinks::hall_entry);
    check_own(a, b, debrief_entry_slot, &WorldLinks::debrief_entry);
    CHECK(&key_links(std::as_const(a)) == &key_links(a));
    CHECK(&sprite_links(std::as_const(a)) == &sprite_links(a));
}

TEST_CASE("links: a slot that stands alone is filled in one World only") {
    Two t;
    CollideGlobals tables;
    set_pool5_tables(t.a, [&tables] { return &tables; });
    CHECK(pool5_tables(t.a) == &tables);
    CHECK(pool5_tables(t.b) == nullptr);

    set_target_shown_source(t.a, [] {
        TargetShownWords s;
        s.icon_column = true;
        return s;
    });
    CHECK(target_shown(t.a, 0, 3));
    CHECK_FALSE(target_shown(t.b, 0, 3));

    set_slot_images(t.a, [&t](int slot) -> std::shared_ptr<is::gfx::Surface> {
        t.calls.push_back("a image " + std::to_string(slot));
        return nullptr;
    });
    CHECK(slot_images_linked(t.a));
    CHECK_FALSE(slot_images_linked(t.b));
    CHECK(slot_image(t.a, 5) == nullptr);
    CHECK(slot_image(t.b, 6) == nullptr);
    CHECK(t.taken() == Calls{"a image 5"});

    // The weapon's picture, through seg12:0x6d64.
    set_weapon_image(t.a, [&t](int w) { t.calls.push_back("a weapon " + std::to_string(w)); });
    for (World* w : {&t.a, &t.b}) {
        missile_state(*w).words.set_word(10, ww::kKind, 1);
        w->ship(0).slots = 1;
        CHECK(load_weapon_program(*w, 0, 10).added);
    }
    CHECK(static_cast<bool>(weapon_image(t.a)));
    CHECK_FALSE(static_cast<bool>(weapon_image(t.b)));
    CHECK(t.taken() == Calls{"a weapon 10"});

    // The purchases: the slot, else the fallback, which gives the ship the design's tank.
    World* bought = nullptr;
    set_purchase_pass(t.a, [&bought](World& w, int, int) { bought = &w; });
    for (World* w : {&t.a, &t.b}) {
        w->design_ratings[0].tank = 900;
        purchase_pass(*w, 0, 1);
    }
    CHECK(bought == &t.a);
    CHECK(t.a.ship(0).fuel == 0);
    CHECK(t.b.ship(0).fuel == 900);
}

TEST_CASE("links: the program's objects are known to one World only") {
    World a;
    World b;
    CHECK(&systems_host(a) == &a.parts->hosts.no_systems);
    CHECK(&systems_host(b) == &b.parts->hosts.no_systems);
    SystemsHost systems;
    set_systems_host(a, &systems);
    CHECK(&systems_host(a) == &systems);
    CHECK(&systems_host(b) == &b.parts->hosts.no_systems);
    set_systems_host(a, nullptr);
    CHECK(&systems_host(a) == &a.parts->hosts.no_systems);

    RecordingBlitter out;
    VisibilityGlobals list;
    set_wave_blitter(a, &out);
    set_last_visibility(a, &list);
    CHECK(wave_blitter(a) == &out);
    CHECK(wave_blitter(b) == nullptr);
    CHECK(last_visibility(a) == &list);
    CHECK(last_visibility(b) == nullptr);

    // A frame's host asks its World; without one it has neither.
    UpdateHost host;
    CHECK(host.blitter() == nullptr);
    CHECK(host.visible_list() == nullptr);
    host.world = &b;
    CHECK(host.blitter() == nullptr);
    CHECK(host.visible_list() == nullptr);
    host.world = &a;
    CHECK(host.blitter() == &out);
    CHECK(host.visible_list() == &list);
}

TEST_CASE("links: a World draws from its own generator until a program lends one") {
    World a;
    World b;
    CHECK(&world_rng(a) == &a.parts->own_rng);
    CHECK(&world_rng(b) == &b.parts->own_rng);
    CHECK(world_rng(a).state() == 1u);  // DGROUP:0x144c at the start
    is::shell::Rng program;
    set_world_rng(a, program);
    CHECK(&world_rng(a) == &program);
    CHECK(&world_rng(b) == &b.parts->own_rng);

    // The four places that draw without a generator of their caller's.
    CHECK(&linked_callin_host(a).rng() == &program);
    CHECK(&linked_cheat_host(a).rng() == &program);
    CHECK(&linked_callin_host(b).rng() == &b.parts->own_rng);
    CHECK(&linked_cheat_host(b).rng() == &b.parts->own_rng);
    is::shell::Rng ahead;
    WorldPurchaseHost buys_a(a);
    WorldPurchaseHost buys_b(b);
    CHECK(buys_a.rand() == ahead.rand());
    CHECK(program.state() == ahead.state());
    CHECK(world_rng(b).state() == 1u);
    CHECK(buys_b.rand() == is::shell::Rng{}.rand());
    CHECK(program.state() == ahead.state());

    // A bolt seeds the generator with the time (seg11:0xa4b5) and draws its shape from it.
    const auto strike = [](World& w, std::uint32_t now) {
        obj(w, kPoolShips, 0).charge = 100;
        CHECK(lightning_strike_on(w, now, kPoolShips, 0, kPoolRocks, 0) == StrikeOutcome::kStruck);
        return world_rng(w).state();
    };
    for (World* w : {&a, &b}) {
        w->roles.ships = kPoolShips;
        w->pools.set_in_use(kPoolShips, 1);
        w->pools.set_in_use(kPoolRocks, 1);
        obj(*w, kPoolRocks, 0).x = 4000;
    }
    const std::uint32_t before_b = world_rng(b).state();
    const std::uint32_t left_a = strike(a, 1234);
    CHECK(left_a == program.state());
    CHECK(left_a != ahead.state());
    CHECK(world_rng(b).state() == before_b);
    CHECK(strike(b, 1234) == left_a);
    CHECK(a.parts->own_rng.state() == 1u);
}

TEST_CASE("links: the host over a World's slots calls that World's") {
    Two t;
    for (World* w : {&t.a, &t.b}) {
        const auto note = [&t, w](const char* what) { return t.note(*w, what); };
        ambulance_links(*w).play = [n = note("ambulance")](int) { n(); };
        callin_links(*w).play = [n = note("call-in")](int) { n(); };
        callin_links(*w).message = [n = note("message")](int, int, int, int) { n(); };
        sprite_links(*w).ship_entered = [n = note("entered")](int) { n(); };
        cheat_links(*w).race_finish = note("race finish");
        lightning_links(*w).bk_mode = [n = note("lightning")](int) { n(); };
        missile_links(*w).touch = [n = note("touch")](int, std::int16_t) { n(); };
        shift_links(*w).weapon_slot = note("shift");
        tether_links(*w).command = [n = note("tether")](int) { n(); };
        wildcard_links(*w).fruit_image = [n = note("fruit")](int) { return n(), std::int16_t{27}; };
    }
    t.a.design_ratings[2].team = 5;
    const auto call_all = [&t](World& w) {
        linked_ambulance_host(w).play(1);
        CallInHost& c = linked_callin_host(w);
        c.play(1);
        c.message(0, 14, 1, 2);
        c.entered(1);
        CheatHost& k = linked_cheat_host(w);
        k.race_finish();
        k.play(1);  // its own slot is empty: the call-in's
        program_law_host(w).message(0, 14, 1, 2);
        linked_lightning_host(w).bk_mode(2);
        linked_missile_host(w).touch(1, 0);
        linked_shift_host(w).weapon_slot();
        linked_tether_host(w).command(0x69);
        CHECK(linked_wildcard_host(w).fruit_image(0x295) == 27);
        return t.taken();
    };
    CHECK(call_all(t.a) == Calls{"a ambulance", "a call-in", "a message", "a entered", "a race finish", "a call-in", "a message",
                                 "a lightning", "a touch", "a shift", "a tether", "a fruit"});
    CHECK(call_all(t.b) == Calls{"b ambulance", "b call-in", "b message", "b entered", "b race finish", "b call-in", "b message",
                                 "b lightning", "b touch", "b shift", "b tether", "b fruit"});

    // What a host does on its World without a slot.
    CHECK(linked_callin_host(t.a).team(2) == 5);
    CHECK(linked_callin_host(t.b).team(2) == 0);
    linked_callin_host(t.a).called_in() = 3;
    CHECK(linked_callin_host(t.a).called_in() == 3);
    CHECK(linked_callin_host(t.b).called_in() == 0);
    set_purchase_pass(t.a, [n = t.note(t.a, "purchases")](World&, int, int) { n(); });
    linked_callin_host(t.a).purchases(0);
    linked_callin_host(t.b).purchases(0);
    CHECK(t.taken() == Calls{"a purchases"});
    for (World* w : {&t.a, &t.b}) {
        missile_state(*w).words.set_word(22, ww::kKind, 1);
        w->ship(1).slots = 1;
    }
    linked_cheat_host(t.b).load_weapon(1, 22);
    CHECK(t.a.ship(1).slots == 1);
    CHECK(t.b.ship(1).slots == 2);
}

TEST_CASE("links: a host's default calls through the World it is given") {
    Two t;
    VisibilityGlobals list;
    RecordingBlitter out_a;
    RecordingBlitter out_b;
    set_last_visibility(t.a, &list);
    set_wave_blitter(t.a, &out_a);
    set_wave_blitter(t.b, &out_b);
    for (World* w : {&t.a, &t.b}) {
        const auto note = [&t, w](const char* what) { return t.note(*w, what); };
        MissileLinks& m = missile_links(*w);
        m.touch = [n = note("touch")](int, std::int16_t) { n(); };
        m.to_screen = [n = note("to screen")](std::int16_t x, std::int16_t y) { return n(), Point16{x, y}; };
        m.seg13_4eec = [n = note("seg13:0x4eec")](int, int) { n(); };
        m.fuel_ball = [n = note("fuel ball")](int, int, int, int) { n(); };
        m.ring_of_death = [n = note("ring")](int, int) { n(); };
        m.tether_use = [n = note("tether")](int, int, int) { n(); };
        m.lightning = [n = note("lightning")](int, int) { n(); };
        m.wildcard = [n = note("wildcard")](int, int) { n(); };
        m.pool5_shot = [n = note("pool-5 shot")](int, int, int, int, int) { n(); };
        virus_links(*w).shown = [n = note("shown")](int, int) { return n(), true; };
        hall_entry_slot(*w) = note("the Hall");
    }
    SteerHost steer;
    steer.touch(t.b, 1, 0x100);
    CHECK(steer.to_screen(t.b, 8, 9).y == 9);
    steer.seg13_4eec(t.b, 1, 5);
    steer.fuel_ball(t.b, 14, 1, 30, 5);
    steer.ring_of_death(t.b, 14, 1);
    steer.tether_use(t.b, 14, 1, 2);
    steer.lightning(t.a, 14, 1);
    steer.wildcard(t.a, 14, 1);
    CHECK(t.taken() == Calls{"b touch", "b to screen", "b seg13:0x4eec", "b fuel ball", "b ring", "b tether", "a lightning", "a wildcard"});
    CommandHost{}.seg13_4eec(t.b, 1, 5);
    GunHost gun;
    gun.ball(t.b, 8, 2, 3, 30, 5);
    for (const int weapon : {1, 2, 3, 13, 15}) gun.other_weapon(t.a, weapon, 8, 2);
    CHECK(t.taken() == Calls{"b seg13:0x4eec", "b pool-5 shot", "a ring", "a tether", "a lightning", "a wildcard", "a tether"});
    VirusHost virus;
    CHECK(virus.shown(t.b, 9, 1));
    CHECK(&virus.lightning(t.a) == &linked_lightning_host(t.a));
    CHECK(&virus.lightning(t.b) == &linked_lightning_host(t.b));
    WaveEndHost{}.hall_of_justice(t.b);
    CHECK(t.taken() == Calls{"b shown", "b the Hall"});
    hall_entry_slot(t.b) = nullptr;
    WaveEndHost{}.hall_of_justice(t.b);  // nothing without a slot
    CHECK(t.taken().empty());
    CHECK(MissileHost{}.visible(t.a) == &list);
    CHECK(MissileHost{}.visible(t.b) == nullptr);
    WildcardHost{}.erase(t.b, 10, 20, 30, 40);
    CHECK(out_a.calls.empty());
    REQUIRE(out_b.calls.size() == 1u);
    CHECK(out_b.calls[0].op == BlitCall::kPatBlt);
    linked_wildcard_host(t.a).erase(t.a, 1, 2, 3, 4);  // without a slot the default
    CHECK(out_a.calls.size() == 1u);
}

TEST_CASE("links: the commands' entry points run on the World they are given") {
    Two t;
    for (World* w : {&t.a, &t.b})
        command_links(*w).with_ctx = [n = t.note(*w, "command")](const std::function<void(CommandCtx&)>&) { n(); };
    const std::vector<std::function<void(World&)>> entries = {
        [](World& w) { command_ctrl_h(w, 1); },
        [](World& w) { command_alt_h(w, 1); },
        [](World& w) { command_challenge(w, 1); },
        [](World& w) { command_capture(w, 1); },
        [](World& w) { command_defenders_return(w, 1); },
        [](World& w) { command_request_reply(w); },
        [](World& w) { command_send_defenders(w, 1, 14, 2); },
        [](World& w) { command_reactions(w, 1); },
        // Ctrl+H and Alt+H through the ambulance's decode (ambulance.h).
        [](World& w) { linked_ambulance_host(w).ctrl_h(1); },
        [](World& w) { linked_ambulance_host(w).alt_h(1); },
    };
    for (std::size_t k = 0; k < entries.size(); ++k) {
        CAPTURE(k);
        entries[k](t.b);
        CHECK(t.taken() == Calls{"b command"});
        entries[k](t.a);
        CHECK(t.taken() == Calls{"a command"});
    }
}

TEST_CASE("links: a routine calls through its own World") {
    Two t;
    for (World* w : {&t.a, &t.b}) {
        const auto note = [&t, w](const char* what) { return t.note(*w, what); };
        effect_links(*w).release = [n = note("release")](DcId) { n(); };
        icon_effect_links(*w).release = note("icon images");
        sprite_links(*w).todo = [n = note("todo")](const std::string&, const char*) { n(); };
        sprite_links(*w).flame_tail = [n = note("flame")](int, int) { n(); };
        key_links(*w).watch = [n = note("watch")](bool, bool) { n(); };
        attitude_links(*w).info_mode = [n = note("info mode")] { return n(), std::int16_t{0}; };
        small_mover_links(*w).draw_fragment = [n = note("fragment")](std::int16_t, int) { n(); };
        small_mover_links(*w).fragment_has_bitmap = [n = note("bitmap")](int) { return n(), true; };
        small_mover_links(*w).images = [n = note("images")]() -> const ImageSlotTable* { return n(), nullptr; };
        w->last_ship = 1;
        w->ship(0).target_rec = 1;
    }
    EffectState& st = effect_state(t.b);
    st.piece_src[1] = 0x31;
    st.piece_src_owned[1] = true;
    release_piece_sources(t.b, st);
    release_icon_images(t.b);
    sheet_todo(t.b, "x", "seg14:0x11a8");
    build_sheet_program(t.b, 0);  // nothing to draw on: a todo
    shield_render_program(t.b, 0);
    briefing_flame(t.b, 0, 0);
    CHECK(t.taken() == Calls{"b release", "b icon images", "b todo", "b todo", "b todo", "b flame"});

    WaveGlobals g;
    g.player_game = 1;
    KeyState ks;
    KeyActions act;
    key_message(t.b, kWmKeyDown, 'W', g, 0, 0, false, false, ks, act);
    attitude_change(t.b, 1, 0, 5, 10, 0, -1);  // seg13:0x2714 toward the player, whose target ship 1 is
    CHECK(t.taken() == Calls{"b watch", "b info mode"});

    // A frame's host draws the small movers through its World, nothing without one.
    UpdateHost host;
    host.draw_fragment(0x100, 0);
    CHECK_FALSE(host.fragment_has_bitmap(0));
    CHECK(host.images() == nullptr);
    CHECK(t.taken().empty());
    host.world = &t.b;
    host.draw_fragment(0x100, 0);
    CHECK(host.fragment_has_bitmap(0));
    CHECK(host.images() == nullptr);
    CHECK(t.taken() == Calls{"b fragment", "b bitmap", "b images"});
}

TEST_CASE("links: the tethers' entry points wait for the World and the globals their slots name") {
    World a;
    World b;
    WaveGlobals g;
    RecordingBlitter out;
    int asked = 0;
    std::vector<std::string> log;
    set_guard_todo([&log](const std::string& what, const char*) { log.push_back(what); });
    tether_links(a).globals = [&] { return ++asked, &g; };
    tether_use_program(a, 14, 0, 2);
    tether_follow_program(a, 0, 0);
    tether_throw_program(a, 0);
    CHECK(hook_meets_program(a, 4, 0, 0) == 0);
    set_guard_todo(nullptr);
    CHECK(log.size() <= 4u);  // one line for each routine, none when a test before this one has used the flag up
    CHECK(asked == 4);
    CHECK(tether_state(a).pen_phase == 0);

    // A hook of ship 0 misses (Tp = -1): it changes in the World that its slot names.
    tether_links(a).world = [&a] { return &a; };
    tether_links(a).blitter = [&out] { return &out; };
    tether_links(a).play_size = [] { return std::make_pair(std::int16_t{640}, std::int16_t{480}); };
    for (World* w : {&a, &b}) {
        w->pools.rec(10, 0).state = 0;
        w->pools.rec(14, 0).held_pool = 10;
        w->links[0].pool_b = 14;  // slot 0: held by ship 0
        w->links[0].rec_b = 0;
    }
    CHECK(hook_meets_program(a, -1, 0, 0) == 1);
    CHECK(a.pools.rec(10, 0).state == 1);
    CHECK(a.pools.rec(14, 0).held_pool == -1);
    CHECK(b.pools.rec(10, 0).state == 0);
    CHECK(b.pools.rec(14, 0).held_pool == 10);

    // seg12:0x3778's hooks: each World's own object, its words from the slots.
    auto* hooks_a = static_cast<TetherLinkHooks*>(program_link_hooks(a));
    auto* hooks_b = static_cast<TetherLinkHooks*>(program_link_hooks(b));
    CHECK(hooks_a != hooks_b);
    CHECK(hooks_a->out == &out);
    CHECK(hooks_a->pools == &a.pools);
    CHECK(hooks_a->play_w == 640);
    CHECK(hooks_b->out == nullptr);
    CHECK(hooks_b->pools == nullptr);
    CHECK(hooks_b->play_w == 0);
}
