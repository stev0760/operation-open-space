// The wave's update (docs/re/world.md "Update loop"; docs/re/timing.md "Wave passes", "Game
// time"): the work of a wave pass and of a wave frame in the original's address order, the ship
// entry seg7:0x1d0c, the rock mover seg7:0x3bae and the calls of the movers this stage does not
// port, each a named stub that cites its address (ADR 0013 decision 8).
//
// ADR 0001: the port runs one pass before every frame and no pass machinery; the pass's
// frame-gated work runs on that pass, the adaptive thresholds (seg7:0x9ed-0xaf7) are not
// ported, and game time counts frames (DGROUP:0x1e68, DGROUP:0x5a8). [DESIGN ADR 0001]
//
// Portable, no Win32. Calls into other parts of the port go through UpdateHost, whose defaults
// do nothing.
#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include "world/capture.h"
#include "world/collide.h"
#include "world/draw.h"
#include "world/flight.h"
#include "world/input.h"
#include "world/shots.h"
#include "world/sprite.h"
#include "world/view.h"
#include "world/visibility.h"
#include "world/world.h"

namespace is::world {

// The movers of seg7:0xcd3-0xd2e that other stages port; mover_address gives each one's address.
enum class Mover : std::uint8_t {
    kViruses,  // pool 9
    kHazards,  // pool 8: gate posts, blocks and guns
    kDefenders,  // pool 2
    kIcons,    // pool 0
    kFragments,  // pool 1, the icon fragments
    kBalls,    // pool DGROUP:0x9328 = 5, SNOWBALLS and FIREBALLS
    kMissiles,  // pool 6, the launched weapons
    k6_73f6,   // seg6:0x73f6 and seg6:0x7c14, the movers of the title's particle scene, also run
    k6_7c14,   //   in the wave frame [OPEN]
    kSmoke,    // the smoke records, while DGROUP:0x9456 > 0
    kHooks,    // pool 10, the tethers' hooks
    kPods,     // pool 11
    kTanks,    // pool 4, while DGROUP:0x9600 != 0
};
const char* mover_address(Mover m);

// The DGROUP words of the pass and the frame beyond WaveGlobals.
struct FrameGlobals {
    std::int16_t overthrust_rearm_count = 0;  // DGROUP:0x17b6: 8 frames, then every OverThruster cooldown falls by 1
    std::uint32_t info_due = 0;         // DGROUP:0x17b8, the information displays' deadline
    std::uint32_t joy_due = 0;          // DGROUP:0x2388, the joystick read's deadline
    std::int16_t frame_cycle = 0;       // DGROUP:0x9142, 0 ... 54; off-screen objects move when it is a multiple of 3
    // DGROUP:0x9430, 0x9434 and 0x9456 are the World's (World::effect_count, last_effect, smoke_count): the pass
    // reads them through UpdateHost::frame_world.
    // DGROUP:0x594, 0x598, 0x5cc and 0x9136, the shot loop's words, are shots.h ShotState's
    // (UpdateHost::shots()).
    std::int16_t entry_pending = 0;     // DGROUP:0x9140: a ship waits off-world (state 100)
    std::int16_t visible_count = 0;     // DGROUP:0x9146, the visibility list's entries
    std::int16_t size_reread = 0;       // DGROUP:0x103c
    std::uint32_t speed_shown = 0;      // DGROUP:0x870c, the end of the speed display
    std::int16_t repeat_request = 0;    // DGROUP:0x9608: the pilot's request message is posted again when its time ends
    std::int16_t info_mode = 2;         // DGROUP:0xa76: 2 target, 3 message, 4 frame rate
    std::int16_t watch_window = 0;      // DGROUP:0x95fc: not 0 while the Ship Watch window exists
    std::uint32_t reentry_due = 0;      // DGROUP:0x6da8, when the ambulance's ship comes back, 0 for none
    std::int16_t frame_toggle = 0;      // DGROUP:0x5d2, 0 and 1 on alternate frames
    std::int16_t tank_mover_on = 0;     // DGROUP:0x9600: the frame runs the fuel tanks' mover
    std::uint32_t music_due = 0;        // DGROUP:0x2384
    std::int16_t duel = 0;              // DGROUP:0x950, the duel's code, 0 for no duel
    std::int16_t race = 0;              // DGROUP:0x94e, the race flag
    std::int16_t player_redraw = 0;     // DGROUP:0x58a: the player's sprite must be drawn again this frame
    std::int16_t dg_588 = 0;            // DGROUP:0x588
    std::int16_t entry_effects_running = 0;  // DGROUP:0x9148, the entry and vanish effects running
    // DGROUP:0x1048: 1 in the image, which gates the 10 s defender block of the pass; F9 stores 0
    // for the rest of the session (cheats.h) [BYTES DGROUP:0x1048 seg11:0x73a9 seg7:0x886].
    std::int16_t defender_launches = 1;
    std::uint32_t defender_launch_due = 0;  // DGROUP:0x1e6c, when the next defender launch falls due
    std::int16_t defenders_allocated = 0;  // DGROUP:0x92f0, the allocated records of pool 2
    std::int16_t launch_warned = 0;     // DGROUP:0x914e: the warning before the next launch has sounded
    std::uint32_t dg_5a4 = 0;           // DGROUP:0x5a4
    std::uint32_t violence_decay_due = 0;  // DGROUP:0x5b8, when the violence score decays next
    std::int16_t collider_pool = 0, collider_rec = 0;  // DGROUP:0x943a, 0x943c: the colliding pool, record
    std::int16_t rock_heat = 0;           // DGROUP:0x9454, the moving rock's signed heat during its response, else 0
};

struct UpdateCtx;

class UpdateHost : public FlightHost {
public:
    // ---- the pass
    virtual void fuel_mass() {}                        // seg11:0x1bcc
    virtual void turn_followup() {}                    // seg11:0x894 [OPEN]
    virtual void radar_refresh() {}                    // seg11:0x3396
    virtual void select_clip() {}                      // SelectClipRgn(DGROUP:0x13dc, DGROUP:0x12)
    // seg7:0x1f38, the command line's draw (hud/command_line.h): the default is the World's
    // small_mover_links().draw_command_line [BYTES seg7:0x7fb].
    virtual void draw_command_line();
    // seg11:0x4e0a(ship), the gun: the default runs shots.h fire on the frame World with
    // shots() and shot_host(); nothing without a World.
    virtual void fire(int ship);
    // seg8:0x9464 and seg8:0x9564, the defenders' 10 s launch and its warning: the defaults run
    // defenders.h launch_defenders / launch_warning on the frame's World [BYTES seg7:0x891 seg7:0x8bc].
    virtual void launch_defenders();
    virtual void launch_warning();
    virtual void decay_violence() {}  // seg7:0x2128, the violence decay (aggression.h; the program's host runs it)
    // seg8:0x3aec(j, i), slot j's sub-step i: the default runs shots.h shot_update on the frame
    // World, 0 without one.
    virtual std::int16_t beam(int i, int j);
    // The shot slots DGROUP:0x6098 and their words (shots.h); the default is the World's
    // shot_state(), without a World this host's own.
    virtual ShotState& shots() { return world ? shot_state(*world) : own_shots_; }
    // The gun's and the shot update's calls out; the default forwards the reset sound (play),
    // seg13:0x4eec, the player's sprite, the thrust step and the brushes and PatBlts on the
    // window DC (blitter(), WaveGraphics::star = DGROUP:0x3b4c).
    virtual ShotHost& shot_host() { return shot_forward_; }
    // The shot context of the frame (the collisions' context, shots(), shot_host(),
    // effects.h effect_state()) runs f; false without a frame World.
    template <typename F>
    bool with_shots(F f);
    virtual void effect(int k) { (void)k; }            // seg8:0x3fbe
    // ---- the frame
    // ISPACE.DLL ordinal 41 as seg11:0x72b2 calls it: fills far DGROUP:0x1e4c and returns the
    // read's result, 0xa7 (JOYERR_UNPLUGGED) for no stick [BYTES seg11:0x72c9 seg11:0x72ce].
    virtual std::uint16_t joy_read() { return 0; }
    // PostMessage(main DGROUP:0x16, msg, key, 0) of a joystick button (seg11:0x7588).
    virtual void post_key(std::uint32_t msg, std::uint16_t key) { (void)msg, (void)key; }
    virtual void inner_demon_frame() {}                // seg16:0x64fa in the Inner Demon subgame
    virtual void size_reread() {}                      // seg10:0x7f88
    virtual void stars(int arg) { (void)arg; }         // seg8:0x158a(0)
    virtual void visibility() {}                       // seg8:0x4e14 [OPEN]
    virtual void repeat_request_message() {}           // seg3:0x6ec(player, 14, +0x58, 2), the pilot's request again
    virtual void show_target_display() {}              // seg7:0x119c(2, 0), when a message's time ends
    virtual void lines() {}                            // seg12:0x3778
    virtual void dissolve(int i) { (void)i; }          // seg7:0x3a42(i)
    virtual void direction_mark(int d) { (void)d; }    // seg13:0x24aa(d)
    // ambulance.h, lightning.h: the ambulance's mover, whether the space it comes back into is free, its
    // return with the served ship, and one frame of the lightning bolt's life.
    virtual void ambulance_move() {}                   // seg16:0xa2
    virtual bool ambulance_reentry_clear() { return false; }  // seg16:0x33a2
    virtual void ambulance_reentry() {}                // seg16:0x3306
    virtual void bolt_frame(int arg) { (void)arg; }    // seg11:0xa9ea(arg)
    virtual void sound_frame() {}                      // seg10:0x7b48 (audio::SoundSystem::frame)
    // seg18:0xd94, the frame call while DGROUP:0x913a or DGROUP:0x913c is not 0 [OPEN M6].
    virtual void seg18_d94() {}
    virtual void mover(Mover m) { (void)m; }           // the movers this stage does not port
    virtual void music_due() {}                        // seg13:0xba04
    virtual void warrant_check() {}                    // seg13:0xb93a, every 300 frames (law.h)
    virtual void entry_step() {}                       // seg7:0x158e, the entry and vanish effects (entry_effect.h)
    virtual void move_debris() {}                      // seg13:0x447a, the torn-off wings (debris.h)
    // ---- the ship entry seg7:0x1d0c
    virtual void ship_entered(int ship) { (void)ship; }  // seg12:0x2556 and seg7:0x13b2(2, 14, i)
    // seg13:0x563c(0, 0), the watch window's W key routine, for a ship but the player's that enters a race or a duel
    // [BYTES seg7:0x1ecf-0x1eee].
    virtual void competitor_entered() {}
    // ---- a race (FlightHost's calls on the frame's World, and what its routines need of the program)
    void race_player_flags() override;         // race.h race_player_flags
    void race_pilot(int ship, int full) override;  // race_pilot.h
    void race_line_up(int ship, std::int16_t from_y) override;  // race.h line_up_ship
    virtual void music(int track, int flag) { (void)track, (void)flag; }  // seg10:0x7480(track, flag)
    // seg11:0x488c(lined): the course on the radar's map, with its walls or without them (hud/course_picture.h).
    virtual void race_map(bool lined) { (void)lined; }
    // seg7:0x1e4e: the player's design word DGROUP:0x9714 + 0xad·n (`captures`) = 1, so the player
    // always captures (core.md "Who captures"); the default writes the frame World's
    // design_ratings[n].captures [BYTES seg7:0x1e4e].
    virtual void set_design_captures(int design, std::int16_t v);
    // ---- the rock mover seg7:0x3bae and the gate posts seg12:0x1776
    // SelectObject(DGROUP:0x13dc, DGROUP:0x3b74[b]) and back: the heated rock's or post's brush.
    // The defaults select the World's wave_graphics heat[b] on blitter()'s window DC,
    // nothing without a World.
    virtual std::uint16_t select_rock_brush(int b);
    virtual void restore_brush(std::uint16_t old);
    // seg8:0x50aa(pool * 256 + rec): the collision test; 0xFFFF for none (core.md "Who tests
    // whom"). The default runs collide.h find_pair on the frame's World (frame_world), 0xffff
    // without one.
    virtual std::uint16_t collide(std::int16_t pool_rec);
    // seg7:0x4014-0x4060: amount = seg8:0x546c(rock mass, extent + 2, &vy, &vx, hit), then
    // seg8:0x5df2(DGROUP:0x934a, rock, hit pool, hit rec, amount), its result ignored
    // (s1-hit.md 4) [BYTES seg7:0x4049 seg7:0x404e seg7:0x4060 seg7:0x4065].
    virtual void rock_hit(int rock, std::uint16_t hit);

    // ---- the drawing the frame does itself
    // The World whose pools the frame moves: the gates' records, the stars, the link slots and
    // the pool-8 table live there, not in FlightCtx. The default is the member `world` when its
    // pools are `pools`, else null;
    // with null the frame calls stars(), lines() and mover(kHazards) instead [DESIGN].
    virtual World* frame_world(Pools& pools);
    // The window's Blitter for the draws beside seg8:0xb76 (the beam, the stars); the default
    // is the World's wave_blitter(), null without a World. With null the frame calls stars() and draws
    // no beam.
    virtual Blitter* blitter() { return world ? wave_blitter(*world) : nullptr; }
    // The list of the frame's visibility pass (DGROUP:0x507c / 0x50e0, count DGROUP:0x9146);
    // the default is the World's last_visibility(), null without a World.
    virtual const VisibilityGlobals* visible_list() { return world ? last_visibility(*world) : nullptr; }
    // seg12:0x1d79-0x1dc3: seg8:0x546c(post mass, extent + 2, &vy, &vx, hit), then
    // seg8:0x5df2(8, r, hit pool, hit rec, amount), its result ignored (s1-hit.md 4)
    // [BYTES seg12:0x1da9 seg12:0x1dae seg12:0x1dbe seg12:0x1dc3].
    virtual void post_hit(int rec, std::uint16_t hit);
    // seg12:0x2288(pool, rec): a ship passes the gate, the gate exit [OPEN: not read].
    virtual void gate_passed(int pool, int rec) { (void)pool, (void)rec; }
    // seg2:0x170e, the menu refresh (the program's: hud/defender_menu.h); the default does nothing.
    virtual void menu_refresh() {}
    // seg13:0x2f30(k), the command line's text (player_tick.h ship_goal_text), after the gate test
    // has sent a ship on through the gate. k is the ship's place in the visibility list, which the
    // original passes where the ship's number belongs [BYTES seg12:0x218e seg12:0x21c9]. The default
    // runs it on the frame's context.
    virtual void gate_hand_on(int k);
    // seg12:0x3778's erase and its seg7:0x2080 call (draw.h LinkHooks); null draws nothing.
    virtual LinkHooks* link_hooks() { return nullptr; }
    // seg8:0x1320, the Bright starfield [OPEN].
    virtual void bright_stars(int arg) { (void)arg; }

    // ---- the collisions (collide.h, damage.h)
    // seg13:0xb5a-0xcf9 for an on-screen ship i (work/analysis/m4/s2-capture.md 1a, verified
    // claims 5-10): DGROUP:0x943c = i, DGROUP:0x943a = DGROUP:0x9324, the pair finder; on a hit
    // the response always, then the touch seg13:0x16ac for a hit object with `capturable` (+0x53)
    // != 0 and ship byte +0xea = 0, or for a kind-6 missile (dead code in a normal wave), else the
    // dispatcher; then, hit or not, the weapon tail seg13:0xc95-0xcf6 (weapons 24 ... 26).
    void ship_collide(int ship) override;
    // seg18:0x551a(DGROUP:0x9324, i) (weapons 0x18 and 0x1a, every frame) and seg18:0x59ec
    // (weapons 0x19 and 0x1a, frame# & 7 = 0 with Enter or Z down, any ship i) [BYTES seg13:0xca6
    // seg13:0xcb7 seg13:0xcbf-0xcf1]: the "noble forces" bodies are [OPEN].
    virtual void seg18_551a(int pool, int ship) { (void)pool, (void)ship; }
    virtual void seg18_59ec(int pool, int ship) { (void)pool, (void)ship; }

    // ---- the touch routine's calls out (capture.h CaptureHost)
    // The default forwards erase (blitter()), the first dissolve step (dissolve()), the sounds
    // (sound(), play()), the messages (collide_host().message), lang(), weapon_word() and the
    // team (design_kind); the M5/M6 routines stay CaptureHost's stubs.
    virtual CaptureHost& capture_host() { return capture_forward_; }
    // seg10:0x744c(id) (src/audio play) [DESIGN: the Win32 host plays it].
    virtual void play(int id) { (void)id; }
    // An ENG_LANG string (LoadString), "" by default.
    virtual std::string lang(int id) { return (void)id, std::string{}; }
    // W(w)+off of the weapon table DGROUP:0x2f54: +0x24 through collide_host().weapon_end(w),
    // any other word from collide.h weapon_word (the World's mutable copy); 0
    // without a World.
    virtual std::int16_t weapon_word(int w, int off) {
        if (!world) return 0;
        return off == ww::kEnd ? collide_host().weapon_end(*world, w) : ::is::world::weapon_word(*world, w, off);
    }

    // The collision routines' calls out; the default forwards sound(), destroy() (the
    // destroy), the flame-off (flight.h ship_touched) and the erase (blitter()) and leaves the
    // rest to CollideHost's defaults.
    virtual CollideHost& collide_host() { return forward_; }
    // The collision DGROUP words; the default is this host's own.
    virtual CollideGlobals& collide_globals() { return collide_globals_; }
    // ---- The cloak, the shield and the small movers (pools 1, 4 and 11)
    // seg11:0x4c72(i), seg11:0x4b00(i) and seg3:0x332e(ids) from the ship mover: input.h
    // cloak_toggle, shield_toggle and strategy_notice on the frame World with systems_host();
    // 0 without a frame World.
    std::int16_t cloak_toggle(int ship) override;
    std::int16_t shield_toggle(int ship) override;
    void strategy_notice(std::uint32_t ids) override;
    // seg11:0x6544-0x65a2: the player's OverThruster burst away from pool-8 record +0x08 under the
    // computer pilot; when that record is a FAN that pulls, the command line says so
    // (command_line.h). Nothing without a frame World.
    void command_mode_line() override;
    // The image table DGROUP:0x39e8; the default is small_mover_links().images (null: none).
    virtual const ImageSlotTable* images();
    // seg12:0xe5c(i) and seg12:0x129e(pool, rec), the pickup dissolves (tank.h, pods.h) on the
    // frame World, drawn with blitter() and images().
    virtual void tank_dissolve(int rec);
    virtual void pod_dissolve(int pool, int rec);
    // DGROUP:0x4e94 + 2r != 0: pool-1 record r has its own bitmap; and seg7:0x32d0's draw of it:
    // SelectObject(DGROUP:0x9288, DGROUP:0x4e94[r]), seg8:0xb76(pool_rec, 3, DGROUP:0x9288, 0),
    // the old bitmap back [BYTES seg7:0x333d-0x3388]. The defaults use small_mover_links().
    virtual bool fragment_has_bitmap(int r);
    virtual void draw_fragment(std::int16_t pool_rec, int r);

    // The frame's context while the movers run (set by wave_frame, move_rocks, move_gate).
    UpdateCtx* frame_ctx = nullptr;
    // The World of the frames this host serves (frame_world, shots, weapon_word, blitter,
    // visible_list and the small movers' slots), set once by whoever makes the host (the program's:
    // install_flight_hooks); null in a test without one.
    World* world = nullptr;

    UpdateHost() {
        forward_.u = this;
        capture_forward_.u = this;
        shot_forward_.u = this;
    }
    UpdateHost(const UpdateHost&) = delete;
    UpdateHost& operator=(const UpdateHost&) = delete;

private:
    class Forward final : public CollideHost {
    public:
        UpdateHost* u = nullptr;
        void sound(int id, int pool, int rec, int mode) override { u->sound(id, pool, rec, mode); }
        void destroy(int pool, int rec) override { u->destroy(pool, rec); }
        void flame_off(int ship) override;
        void erase(int x, int y, int w, int h) override;
        void puff(int pool, int rec, int arg) override { u->puff(pool, rec, arg); }
    };
    class CaptureForward final : public CaptureHost {
    public:
        UpdateHost* u = nullptr;
        void erase(int x, int y, int w, int h) override;
        void dissolve(int rec) override { u->dissolve(rec); }
        void sound(int id, int pool, int rec, int mode) override { u->sound(id, pool, rec, mode); }
        void play(int id) override { u->play(id); }
        void message(int ship, int pool, int rec, int code) override {
            u->collide_host().message(ship, pool, rec, code);
        }
        std::string lang(int id) override { return u->lang(id); }
        std::int16_t weapon_word(const World&, int w, int off) override { return u->weapon_word(w, off); }
        std::int16_t team(int design) override { return u->design_kind(design); }
        void crime_report(int ship, int code) override { u->collide_host().crime_report(ship, code); }
        // The rivals' call for Pirates seg13:0xadbe(ship, 3, 0x69) (callin.h through the
        // collision host).
        void call_in(int ship, int kind, int msg) override { (void)u->collide_host().call_in(ship, kind, msg); }
        // The touch's first dissolve step of a tank (seg13:0x1cd8) and of a pod or pool-6 record
        // (seg13:0x1f59).
        void tank_dissolve(int rec) override { u->tank_dissolve(rec); }
        void pod_dissolve(int pool, int rec) override { u->pod_dissolve(pool, rec); }
        void menu_refresh() override { u->menu_refresh(); }  // seg2:0x170e [BYTES seg13:0x1ba6]
    };
    class ShotForward final : public ShotHost {
    public:
        UpdateHost* u = nullptr;
        void play(int id) override { u->play(id); }
        void seg13_4eec(int ship, int arg) override;
        void player_sprite() override { u->player_sprite(); }
        void thrust_step(int mode, int ship) override;
        void select_brush(int n) override;
        void patblt(std::int16_t x, std::int16_t y, std::int16_t w, std::int16_t h, std::uint32_t rop) override;
    };
    Forward forward_;
    CaptureForward capture_forward_;
    ShotForward shot_forward_;
    CollideGlobals collide_globals_;
    ShotState own_shots_;
};

// The drawing side's parts of the small movers and of the pass (src/hud/wave_win32.cpp fills them;
// an empty slot draws nothing).
struct SmallMoverLinks {
    std::function<const ImageSlotTable*()> images;          // DGROUP:0x39e8
    std::function<bool(int r)> fragment_has_bitmap;         // DGROUP:0x4e94 + 2r != 0
    std::function<void(std::int16_t pool_rec, int r)> draw_fragment;  // seg7:0x333d-0x3388
    std::function<void()> draw_command_line;                // seg7:0x1f38
};
SmallMoverLinks& small_mover_links(World& w);

// What the pass and the frame touch.
struct UpdateCtx {
    FlightCtx flight;
    FrameGlobals& f;
    ViewState& view;
    UpdateHost& host;
    JoyState& joy;
    JoyButtons& joy_buttons;
};

// The collision context of the frame on World w: the host's collision words and calls, the
// frame's view, visibility list, rand() and DGROUP:0x943a / 0x943c / 0x9454.
CollideCtx frame_collide_ctx(UpdateCtx& c, World& w);

// The frame's context on the host while a mover runs; a nested scope keeps the outer one (the
// small movers, called directly by tests as by wave_frame).
struct MoverScope {
    UpdateHost& h;
    UpdateCtx* prev = nullptr;
    MoverScope(UpdateHost& host, UpdateCtx& c) : h(host), prev(host.frame_ctx) {
        if (!prev) h.frame_ctx = &c;
    }
    ~MoverScope() { h.frame_ctx = prev; }
    MoverScope(const MoverScope&) = delete;
    MoverScope& operator=(const MoverScope&) = delete;
};

template <typename F>
bool UpdateHost::with_shots(F f) {
    if (!frame_ctx) return false;
    World* w = frame_world(frame_ctx->flight.pools);
    if (!w) return false;
    CollideCtx x = frame_collide_ctx(*frame_ctx, *w);
    ShotCtx sc{x, shots(), shot_host(), effect_state(*w)};
    f(sc);
    return true;
}

// The wave pass (seg7:0x7fe-0x993) before a due frame. `max_rate` is FrameRateSet above 1000,
// where the original's threshold is 0 and the turn follow-up waits for frames % 3 = 0.
void wave_pass(UpdateCtx& c, bool max_rate);
// The wave frame (seg7:0x9ce-0x118d).
void wave_frame(UpdateCtx& c);
// seg7:0x1d0c: the first off-world ship whose time has come enters at a gate.
void ship_entry(UpdateCtx& c);
// seg7:0x3bae: the rock mover.
void move_rocks(UpdateCtx& c);

// ---- the gates (work/analysis/m3/s4-draw.md 1); the pool-8 mover seg12:0x633e that
// calls them is hazard_blocks.h move_hazard_pool.

// seg12:0x1776(p) [BYTES seg12:0x1776-0x1f75]: gate p's posts 2p, 2p + 1: the beam brush
// index, the moving gate, the posts through seg8:0xb76 from slot 1 (heat <= 2, SRCCOPY) or
// slot 2 under DGROUP:0x3b74 (MERGECOPY), the beam (r1 only: the erase of the old position,
// then PATCOPY with DGROUP:0x3b88[index]), the OUT sign flash, the collisions and the passage.
// seg7:0x375a: the OverThruster's particle burst DGROUP:0x5b28 (flight.h BurstEntry), run at the
// end of every wave frame's pass while DGROUP:0x9510 < 50: groups of four particles start at the
// burst's ship (DGROUP:0x9512 / 0x9514) one per call, fly with turning steps for (Detail + 7)·4
// calls and are PATCOPY'd 2 x 2 with the shot brushes DGROUP:0x3b4c [BYTES seg7:0x375a-0x3a41].
void particle_burst(UpdateCtx& c);

void move_gate(UpdateCtx& c, World& w, int p);
// seg12:0x1f7a(p) [BYTES seg12:0x1f7a-0x2285]: the first listed object of `state` 0 whose square
// (x, y, x + extent, y + extent) meets gate p's beam rectangle, not pool 7, mass not 0xdac, a
// ship only after its dword +0x88 + 300 (the player) or + 3000, and byte +0x2e != 1 unless a
// ship with word +0x2e = 2: pool << 8 | rec, else 0xffff. A computer ship on its way to the
// gate stops and gets its AI words on the way.
std::uint16_t gate_test(UpdateCtx& c, World& w, int p);

}  // namespace is::world
