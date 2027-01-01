// The flight role's hook points (flight_hooks.cpp, Win32 only): the state-1 frame hook that runs
// the wave pass and frame of update.h, state 1's route_input (the router seg11:0x6aa8 and the
// key switch seg11:0x6b64), and the key latch fed from the main window's WM_KEYDOWN / WM_KEYUP
// (ADR 0013 decision 6). The other roles bind their parts here; until a World is bound the
// frame hook only runs the previous state-1 frame hook.
#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include "world/damage.h"
#include "world/input.h"
#include "world/state_digest.h"
#include "world/update.h"
#include "world/view.h"

namespace is::app {
struct App;
// Installs the hooks (main.cpp, after install_briefing_hooks).
void install_flight_hooks(App& app);
}  // namespace is::app

namespace is::world {

class World;
class RescaleHost;

// The wave's World (the set-up's owner binds it; nullptr unbinds). Binding copies the wave's
// counts into the flight globals at the next frame.
void bind_flight_world(World* w);
// The HUD's target codes, Ctrl+T and zoom tail (KeyActions::target_code, toggle_manual_target,
// zoom_changed); the switch's posts, speed and rescale steps stay the flight role's.
void set_key_actions(KeyActions* actions);

// The calls of the default UpdateHost that other parts of the port implement (src/hud's
// integration fills them); an empty slot keeps the logging stub. Each names the
// original's routine.
struct WaveLinks {
    std::function<void(std::int16_t pool_rec, int kind, int slot, int masked)> draw_sprite;  // seg8:0xb76
    std::function<void()> player_sprite;   // seg7:0x1208
    std::function<void()> visibility;      // seg8:0x4e14
    std::function<void(int)> dissolve;     // seg7:0x3a42(i)
    std::function<void()> radar_refresh;   // seg11:0x3396
    std::function<void()> fuel_mass;       // seg11:0x1bcc
    std::function<void()> turn_followup;   // seg11:0x894
    std::function<void(int)> direction_mark;  // seg13:0x24aa(d)
    std::function<void(int)> stars;        // seg8:0x158a(arg)
    std::function<void()> lines;           // seg12:0x3778
    std::function<void()> select_clip;     // SelectClipRgn(DGROUP:0x13dc, DGROUP:0x12) at seg7:0x84a
    // The image table DGROUP:0x39e8 of the effects' and the debris' drawing
    // (seg8:0x3fbe, seg13:0x447a, seg13:0x4710); null draws nothing.
    std::function<const ImageSlotTable*()> images;
    // seg7:0x119c(2, 0), the information display back to the target at the end of the speed or
    // message display [BYTES seg7:0xbe5].
    std::function<void()> info_target;
    // seg13:0x675e's HUD part at the ship mover's head (hud/wave_win32.h pictures_tick) [BYTES
    // seg13:0x15].
    std::function<void()> pictures;
    // DGROUP:0x95fc != 0, the Ship Watch window (hud/watch.h watch_exists): the frame's
    // FrameGlobals::watch_window, which gates seg13:0x24aa(2) [BYTES seg7:0xc52-0xc5b].
    std::function<bool()> watch_window;
    // seg2:0x170e, the menu refresh (hud/defender_menu.h) after a capture with defenders, a
    // gate's vanish and an entry effect [BYTES seg13:0x1ba6 seg7:0x19fa seg7:0x1ae1].
    std::function<void()> menu_refresh;
    // ---- a race and a duel
    // seg11:0x4108, every 9th frame of a race: the race display on the left panel (hud/race_display.h).
    std::function<void(UpdateCtx&, World&)> race_display_tick;
    // seg11:0x488c(lined), the course on the radar's map, and seg10:0x8b1c for a destroyed course gun
    // (hud/course_picture.h).
    std::function<void(World&, bool lined)> race_map;
    std::function<void(World&, int rec)> course_gun_gone;
    // seg13:0x563c(0, 0), the Ship Watch at the entry of a ship but the player's (hud/watch.h).
    std::function<void()> competitor_entered;
};
WaveLinks& wave_links();
// Runs f on the context of the wave frame that is running, or between two frames (a key, the repaint of a panel) on one
// made for the call; nothing without a World.
void with_frame_ctx(const std::function<void(UpdateCtx&, World&)>& f);
// WaveLinks::menu_refresh; an empty slot does nothing.
void run_menu_refresh();
// DGROUP:0xa6c's owner (the radar, src/hud/radar.h): the key switch reads the zoom through it,
// so KeyState::zoom only carries the value into seg11:0x6b64.
void set_zoom_source(std::function<std::int32_t()> zoom);
// The wave start (seg9:0x60bc): the latch's `pressed` bits are cleared (KeyLatch::clear_pressed).
void wave_started();

// DGROUP:0x59a: the wave frames of the last full second (the wave tick's count, seg7:0xadc), for
// the B display's ACTUAL line (the HUD's host reads it, hud/hud_host_win32.cpp).
int frame_rate_actual();

// The collisions' calls into the HUD: the message display seg3:0x6ec and the
// in-use counts seg7:0x2080; an empty slot logs once. The destroy handlers (seg12:0x274a,
// seg16:0x8e4) and the wing debris (DGROUP:0x9176) are the world's own (effects.h, debris.h) and
// run on the program's World without a link.
struct CollideLinks {
    std::function<void(int ship, int pool, int rec, int code)> message;  // seg3:0x6ec
    std::function<void(int pool, int rec)> in_use;                       // seg7:0x2080
    // seg7:0x233c's crack and seg7:0x2768's fragment bitmaps and pictures on the
    // strip DC DGROUP:0x3a02 (src/hud/wave_win32.cpp) (collide.h CrackPlan, FragmentPlan).
    std::function<void(const CrackPlan&)> icon_crack;
    std::function<void(int r, std::int16_t side)> fragment_bitmap;
    std::function<void(const FragmentPlan&)> fragment_pictures;
};
CollideLinks& collide_links();
// seg12:0x274a(pool, rec), the generic destroy handler (effects.h object_destroyed), on the
// program's World with the flight role's words (the gate exit's dead ship).
void destroy_object(int pool, int rec);
// The collision DGROUP words (collide.h CollideGlobals) and the auto-repair's words of the
// program. wave_started() (seg9:0x60bc) resets the pair orientation (ADR 0015 decision 1) and
// the repair deadline, which the placement seg9:0x6624 clears with the frame count
// [BYTES seg9:0x6689 seg9:0x668d].
CollideGlobals& collide_globals();
// seg11:0x1d7c on the bound World, for the status tick's StatusHooks::auto_repair (src/hud).
void repair_tick();

// The Size change on the program's World (world/rescale.h): the program's
// RescaleHost (src/hud/rescale_host_win32.cpp, the image table, the Blitter and the builders); null:
// Ctrl +/- and the reread log once. The key switch's Ctrl +/- (seg11:0x7207, seg11:0x7266) runs
// seg10:0x9a2a through it, the wave frame's DGROUP:0x103c path (seg7:0xb7a) and the dialogs'
// callers (seg10:0x7f58, seg10:0x8409) run seg10:0x7f88 through program_size_reread.
void set_rescale_host(RescaleHost* host);
void program_size_reread();
// seg10:0x522(0) and seg10:0x1fb2 at the head of a game's state-1 entry, on the program's World and RescaleHost
// (world/rescale.h reset_game_images).
void program_reset_game_images();
// seg9:0x23e4-0x2418 (the load's DGROUP:0x92e2 reread) and seg9:0xd38-0xd5c (seg9:0xc06's logo
// strip at Size != 1) on the program's World and RescaleHost (world/rescale.h load_size_reread,
// new_game_logo); without a host the reread still sets Size and the shift from the INI.
void program_load_size_reread(int ini_size);
void program_new_game_logo();
// seg9:0x94ba and seg7:0x233c(0, i, 0) on the program's World with the flight role's collision
// words, for the rescale's reload path [BYTES seg10:0x9fb3 seg10:0x9fbf-0x9fd7].
void program_icon_overlays();
void program_icon_crack(int i);

// ---- The computer pilots on the program's World
// The HUD's calls the pilots (pilot_think.h PilotHost), the contact routines (collide.h
// CollideHost) and the attitude change (relations.h AttitudeOut) make; src/hud/hooks.cpp fills
// them, an empty slot does nothing (a visibility test reads 0, the marks -1).
struct PilotLinks {
    std::function<void(int ship, int pool, int rec)> set_target;  // seg3:0xf4
    std::function<bool(int pool, int rec)> visible;              // seg3:0x0
    std::function<void()> weapon_display;                        // seg11:0x2f8c
    std::function<void()> manual_target;                         // DGROUP:0xa62 = 1
    std::function<void()> info_paint;                            // PostMessage(DGROUP:0xa7c, WM_PAINT, 0, 0L)
    // DGROUP:0x6e54 / 0x6e52: the left display's mark 0 (the player's target), which seg3:0xf4
    // writes [BYTES seg3:0x122 seg3:0x128] and seg4:0x8626 compares [BYTES seg4:0x8b55-0x8b63].
    std::function<void(std::int16_t& pool, std::int16_t& rec)> mark0;
    // seg13:0x6890(i)'s display part: seg13:0x58dc(0, 2) when the left display's mark
    // (DGROUP:0x6e18 / 0x6e16 + 0x1e·DGROUP:0xa76) is (ship pool, i) [BYTES seg13:0x68da-0x68f6];
    // the IS_SMART row seg13:0x6450 and the right display seg13:0x50b0 need windows the port
    // does not have (DGROUP:0x95fe, 0x95fc = 0).
    std::function<void(int ship)> watch_ship;
    // seg4:0x702e's text: LoadString(DGROUP:0x9212, id), the pilot name DGROUP:0x380c and the
    // name +0x0a of MASTER.SHP record n (pilot_orders.h revenge_recall).
    std::function<std::string(int id)> lang;
    std::function<std::string()> pilot;
    std::function<std::string(int n)> shp_name;
    // ---- The watch windows (src/hud/watch.h)
    // seg13:0x50b0(0, 0) at seg13:0x675e's tail [BYTES seg13:0x67f2-0x67fa] (hud::watch_tail).
    std::function<void()> watch_tail;
    // DGROUP:0x95fe != 0, the IS_SMART window (hud::smart_exists).
    std::function<bool()> smart_window;
    // seg13:0x6870-0x6881: DGROUP:0x95fa = n and PostMessage(main, 0x9b4) (hud::all_ships_notice).
    std::function<void(int n)> all_ships_notice;
};
PilotLinks& pilot_links();
// seg4:0x78(ship), the think, on the program's PilotCtx (the demo give-up of seg3:0x1d0a calls
// it from src/hud/activity.cpp through hud::WatchLinks::think).
void program_think(int ship);

// The flight role's state, for the other roles' hooks.
WaveGlobals& flight_globals();
FrameGlobals& frame_globals();
ViewState& flight_view();
// All of it, for the state log (state_digest.h).
FlightWords flight_words();

// seg8:0x0 for the set-up's SetupHost::recentre: the view from the World's player.
void recentre_view(World& w);
// seg8:0x29ea with the current view, for the sprite routine's ToScreen.
ScreenPoint flight_to_screen(std::int16_t x, std::int16_t y);
// The same point as a Point16 (sprite.h ToScreen).
inline Point16 flight_to_point16(std::int16_t x, std::int16_t y) {
    const ScreenPoint p = flight_to_screen(x, y);
    return Point16{p.x, p.y};
}

// The latch feed (wndproc.cpp): WM_KEYDOWN, WM_KEYUP, WM_SYSKEYDOWN and WM_SYSKEYUP with their
// wParam and lParam (bit 30: the key was down before) [DESIGN ADR 0013 decision 6].
void feed_key(std::uint32_t msg, std::uintptr_t wparam, std::intptr_t lparam);
// The resume seg2:0xa06's counterpart for the latch: the keys GetAsyncKeyState reads up are
// released (KeyLatch::release_unheld) [DESIGN ADR 0013 decision 6].
void release_unheld_keys();

}  // namespace is::world
