// What the wave's drawing side keeps for the program's whole run, and what its four files share
// (wave_win32.cpp, ship_sheets_win32.cpp, roster_host_win32.cpp, rescale_host_win32.cpp). The other
// parts of the program use wave_win32.h. Win32 only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

#include "app/todo_once.h"
#include "gfx/gfx.h"
#include "gfx/ship_flame.h"
#include "gfx/ship_quick.h"
#include "hud/radar.h"
#include "hud/status.h"
#include "world/draw.h"
#include "world/entry_effect.h"
#include "world/hazard_images.h"
#include "world/input.h"
#include "world/player_sheet.h"
#include "world/rescale.h"
#include "world/sprite_win32.h"
#include "world/visibility.h"
#include "world/world.h"

namespace is::hud {

// The missing parts' log lines: one object for the four files, so that a text two of them log
// appears once (wave_win32.cpp).
extern app::TodoOncePerText wave_todo_once;

// The program's calls out of the drawing, each made beside its class.
std::unique_ptr<world::DissolveHooks> make_dissolve_hooks();  // wave_win32.cpp
std::unique_ptr<world::SystemsHost> make_systems_host();      // wave_win32.cpp
std::unique_ptr<world::EntryHooks> make_entry_hooks();        // wave_win32.cpp
std::unique_ptr<world::RescaleHost> make_rescale_host();      // rescale_host_win32.cpp

// HudModule::wave. No constructor written by hand (module_win32.h).
struct WaveDrawing {
    std::unique_ptr<world::GdiBlitter> blit;  // install_wave makes it, release_wave lets it go
    world::ImageSlotTable images{};           // DGROUP:0x39e8
    Radar radar;
    world::DrawGlobals draw;
    world::VisibilityGlobals visible;
    StatusState status;
    gfx::ImagePtr strip_image;    // the strip image bound as draw.strip_dc
    world::EntryTable entries{};  // DGROUP:0x221c, the entry effects (world/entry_effect.h)
    // The player's last sheet build (seg16:0x3468 keeps the sheet of a later wave, build_player_sheet)
    // and the ship sheet of the rescale's ship block (ProgramRescaleHost::ship_sheet) [DESIGN].
    world::SheetBuild last_build;
    // Design word +0x04 (DGROUP:0x96d6 + 0xad·n) for designs 0 ... 7: seg14:0x0's store
    // (build_player_sheet) and the rescale's tail (world/rescale.h RescaleHost::flame_radius_of); the
    // flame anchors seg10:0x16ba read it [BYTES seg14:0xc42-0xc68 seg10:0xa015-0xa035].
    std::array<std::int16_t, world::kShipCount> flame_radius{};
    // Inside seg14:0x0's per-ship loop: the purchase host's seg14:0x11a8 (hud/visit_hooks.cpp
    // ProgramPurchaseHost::on_build_sheet) is ship_entry.h ship_sheet_build, which the host's
    // purchases() runs right after the pass, so the pass builds nothing itself [DESIGN].
    bool roster_building = false;
    std::array<world::DcId, 64> fragment_dc{};  // DGROUP:0x4e94 + 2r, pool-1 record r's picture
    world::DcId cracks = world::kDcNone;        // "CRACKS" (DGROUP:0xb8b)
    world::DcId piece = world::kDcNone;         // "piece" (DGROUP:0xb92)
    std::int16_t tank_made_for = -1;            // DGROUP:0x17c0, the DGROUP:0x9214 of slot 4's image
    HWND resize_dialog = nullptr;               // DGROUP:0x934c, "Resizing graphics" (rescale_host_win32.cpp)

    std::unique_ptr<world::DissolveHooks> dissolve_hooks = make_dissolve_hooks();
    std::unique_ptr<world::SystemsHost> systems_host = make_systems_host();
    std::unique_ptr<world::EntryHooks> entry_hooks = make_entry_hooks();
    std::unique_ptr<world::RescaleHost> rescale_host = make_rescale_host();
};
WaveDrawing& wave_drawing();

// ---- wave_win32.cpp
bool wave_ready();            // the wave's Blitter and the surface are there
std::int16_t enhance_word();  // DGROUP:0x8fe8, INI `Enhance`
world::DcId strip_dc();       // DGROUP:0x3a02, the icon strip

// ---- ship_sheets_win32.cpp
bool render_sheet(const world::SheetRequest& req, world::SheetPixels& px);  // ISPACE.DLL ordinal 2
bool render_quick(const world::QuickRequest& q, gfx::QuickCells& cells);    // ISPACE.DLL ordinal 17
world::DcId anim4_sheet(int k, int pool, int id, int n);                    // seg10:0x4412
void weapon_image(int wpn);                                                 // seg10:0x533a
std::optional<std::int16_t> hazard_image(world::World& wd, const world::HazardImageRequest& r);  // seg10:0x18b0
void build_player_sheet(world::World& wd);                                  // seg16:0x3468(player, 3)
void make_logo_strip();                                                     // seg10:0x39a8(1), slot 5
void make_def_image();                                                      // seg10:0x464a, slot 0
void make_flag_image();                                                     // seg10:0x49d4, slot 0x1e
void make_virus_cells();                                                    // seg10:0x58ce(1), slot 0x16
// seg10:0x7032's 16 headings of the flame at `size_level` on the palette in force; false for none.
bool flame_headings_now(int size_level, gfx::FlameHeadings& out);

// ---- roster_host_win32.cpp
void roster_build(world::World& wd, int mode);  // seg14:0x0(mode)
// What the HUD keeps of the ship's design (the player's panels, the rescale's flame anchor) after its new
// body (world/new_body.h).
void ship_body_changed(int ship);

}  // namespace is::hud
#endif
