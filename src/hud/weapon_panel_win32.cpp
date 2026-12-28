// The right IS_INFO panel's weapon in the program: its sheet and composed picture, Tab, the weapon
// keys ahead of the flight role's router, and the watch over the panel's line. Win32 only: the host
// build compiles this file empty.
#ifdef _WIN32
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>

#include "app/app.h"
#include "assets/asset_store.h"
#include "gfx/gfx.h"
#include "hud/gdi_canvas.h"
#include "hud/hud.h"
#include "hud/hud_screen_win32.h"
#include "hud/program_win32.h"
#include "hud/wave_win32.h"
#include "hud/weapons.h"
#include "shell/game_state.h"
#include "world/flight_hooks.h"
#include "world/hooks.h"
#include "world/input.h"
#include "world/missile.h"
#include "world/pilot.h"
#include "world/player_sheet.h"
#include "world/shift.h"
#include "world/world.h"

namespace is::hud {

using app::g;

namespace {

// The sheet DGROUP:0x39e8[W(w)-4] of seg11:0x2ff6. seg10:0x533a (MISSILE's, at the end of
// seg14:0x11a8) renders it into a slot 0x30 ... 0x38; while links().weapon_sheet_slot is unset or
// gives no image, the HUD renders the same call itself: seg10:0x6ee6(k, W(w)-2, "", 2, 0x63,
// W+0x1a, W+0x1c, 1, 0, 0xc, 0xc, 0, sel) is the ship renderer (gfx/ship_sheet.h) with gap 99,
// four headings (w5 = 1), schemes 12 / 12, mode 0 and the scale flag of Size >= 2
// (s2-display-verify.md claims 14-16) [BYTES seg10:0x53e3-0x5409 seg10:0x5426-0x5461]
// [OPEN: a stop-gap that duplicates seg10:0x533a; links().weapon_sheet_slot is bound to the
// world's W(w)-4 (wave_win32.cpp), so it runs only for a weapon the sheet build skipped]. W(w)+0x06 = 4's
// loader seg10:0x4412 is ship_sheets_win32.cpp anim4_sheet (M4 s5 WEAPONS): this stop-gap reaches it only
// for a weapon the world gave no slot. The quick renderer (sel = 1) is [OPEN]; so is
// seg10:0x6308's rescale at Size 0.
gfx::ImagePtr weapon_sheet(const WeaponTable& t, int wpn, const WeaponPicture& p, int size_level) {
    if (wpn == 0x18) return world::slot_image(world::current(), p.sheet_slot);  // the player's own sheet
    if (links().weapon_sheet_slot) {
        const int k = links().weapon_sheet_slot(wpn);
        if (k >= 0)
            if (gfx::ImagePtr im = world::slot_image(world::current(), k)) return im;
    }
    if (!g.store || !g.gfx) return nullptr;
    const int id = t.word(wpn, world::ww::kGraphic);
    if (t.word(wpn, world::ww::kAnim) == 4) {
        app::log_todo("the animation-4 sheet of a weapon the world gave no slot", "seg10:0x4412");
        return nullptr;
    }
    // Rendered at each seg11:0x2f8c on the palette in force, as seg10:0x533a renders at each
    // sheet build [DESIGN].
    const int scale = world::sheet_scale_flag(size_level, 0, 0);
    gfx::ImagePtr im;
    try {
        im = render_weapon_sheet(*g.gfx, g.store->sprite(static_cast<std::uint16_t>(id)), id, scale);
        app::log("hud: weapon " + std::to_string(wpn) + " sheet of graphic " + std::to_string(id) + ": " +
                 (im ? std::to_string(im->width()) + " x " + std::to_string(im->height()) : std::string("none")) +
                 " (the HUD's seg10:0x533a)");
    } catch (const std::exception& x) {
        app::log("hud: weapon sheet " + std::to_string(id) + ": " + x.what());
    }
    return im;
}

}  // namespace

// seg11:0x2f8c: DeleteObject(DGROUP:0x5040); when the player's slot word +0x18 != 0,
// DGROUP:0x5040 = seg11:0x2ff6(the slot's weapon byte); PostMessage(DGROUP:0xa7e, WM_PAINT)
// [BYTES seg11:0x2f9a-0x2fe8]. The composed picture is hud/weapons.h compose_weapon_picture on
// the canvas (M4 s2 DISPLAY).
void weapon_picture_refresh() {
    HudScreen& screen = hud_screen();
    if (!screen.canvas) return;
    screen.canvas->set_image(Img::kWeapon, nullptr);  // seg11:0x2f9a-0x2faa
    world::World& wd = world::current();
    if (wd.player >= 0 && wd.player < world::kShipCount) {
        const world::ShipRecord& r = wd.ship(wd.player);
        const int slot = r.weapon_slot;
        // seg11:0x2fb6 tests slot != 0 only; the range test is the port's bound [DESIGN].
        if (slot > 0 && slot < static_cast<int>(r.weapon.size())) {
            const int wpn = static_cast<std::int8_t>(r.weapon[static_cast<std::size_t>(slot)]);
            const WeaponTable table(wd.edition);
            WeaponPictureInputs in;
            in.size_level = wd.size;  // DGROUP:0x9156
            in.player = wd.player;
            if (links().weapon_sheet_slot) in.sheet_slot = links().weapon_sheet_slot(wpn);
            // w = 0x18's roster bytes +0x7a / +0x7b are not kept by the port [OPEN].
            const WeaponPicture p = weapon_picture(table, wpn, in);
            if (p.kind == WeaponPicture::Kind::kGraphic && g.gfx) {
                try {
                    screen.canvas->set_image(Img::kWeapon, g.gfx->load_graphic(p.graphic, 0, -1));
                } catch (const std::exception& x) {
                    app::log("hud: weapon picture " + std::to_string(p.graphic) + ": " + x.what());
                }
            } else if (p.kind == WeaponPicture::Kind::kComposed && g.gfx) {
                if (p.overlay != 0) {  // seg10:0x6c02(G, 0, -1); a failed load leaves G = 0
                    try {
                        screen.canvas->set_image(Img::kWeaponOverlay, g.gfx->load_graphic(p.overlay, 0, -1));
                    } catch (const std::exception& x) {
                        app::log("hud: weapon overlay " + std::to_string(p.overlay) + ": " + x.what());
                    }
                }
                screen.canvas->set_image(Img::kWeaponSheet, weapon_sheet(table, wpn, p, wd.size));
                compose_weapon_picture(*screen.canvas, p);
                screen.canvas->set_image(Img::kWeaponOverlay, nullptr);  // G deleted (DeleteObject) [BYTES seg11:0x3340]
                screen.canvas->set_image(Img::kWeaponSheet, nullptr);    // the slot's DC stays
                app::log("hud: seg11:0x2ff6 weapon " + std::to_string(wpn) + ": " +
                         std::to_string(screen.canvas->width(Img::kWeapon)) + " x " +
                         std::to_string(screen.canvas->height(Img::kWeapon)) + " from (" + std::to_string(p.sx) +
                         ", " + std::to_string(p.sy) + ") " + std::to_string(p.cell));
            }
        }
    }
    if (screen.hud) screen.hud->info().invalidate(kInfoWeapon);  // seg11:0x2fe8
}

void weapon_panel_repaint() {
    if (hud_screen().hud) hud_screen().hud->info().invalidate(kInfoWeapon);
}

namespace {

// seg11:0xadf0 then seg11:0x2f8c on the program's World [BYTES seg11:0x71e4 seg11:0x71e7].
void tab_key() {
    world::World& wd = world::current();
    const int p = wd.player;
    if (p < 0 || p >= world::kShipCount) return;
    world::ShipRecord& r = wd.ship(p);
    // The ship byte +0xb8 + j; the record ends at 0x15a, the port's bound [DESIGN].
    const auto byte = [&r](int j) {
        const int off = world::pw::kWeapon0 + j;
        return off >= 0 && off < 0x15a ? int{world::ship_sb(r, off)} : 0;
    };
    const TabSelection t = tab_select(r.weapon_slot, r.slots, byte, wd.play_mode);
    r.weapon_slot = static_cast<std::int16_t>(t.slot);
    hud_screen().tab_slot = static_cast<std::int16_t>(t.tab_slot);
    if (t.clear_charge && wd.pools.records(wd.roles.ships) > p) wd.ship_object(p).charge = 0;
    app::log("hud: Tab seg11:0xadf0: slot " + std::to_string(t.slot));
    weapon_picture_refresh();
}

}  // namespace

// The weapon keys of the key switch seg11:0x6b64 (hud/weapons.h weapon_key) ahead of the flight
// role's route_wave: WM_KEYUP VK_RETURN / 'Z' and WM_KEYDOWN VK_TAB, VK_RETURN, 'Z'. Returns
// false for any other message, which goes on (ESC's WM_KEYUP to the briefing hook) [DESIGN: the
// HUD's wrapper of route_input; the gate and the demo filter are seg11:0x6b64's].
bool weapon_keys(const shell::GameState& s, const shell::Input& in) {
    if (s.state() != shell::kWave) return false;
    if (in.msg != shell::kWmKeyUp && in.msg != 0x100) return false;
    world::World& wd = world::current();
    if (world::flight_globals().inner_demon != 0) return false;  // seg18:0xd4e, as route_wave [OPEN]
    HudScreen& screen = hud_screen();
    if (!screen.weapon_remap_read) {  // seg11:0xb306's strings 2900 / 2901 [BYTES seg6:0x178d seg6:0x179f]
        screen.weapon_remap_read = true;
        screen.weapon_remap = world::KeyRemap::from_strings(lang_text(2900), lang_text(2901));
    }
    const std::uint16_t key = screen.weapon_remap.map(static_cast<std::uint16_t>(in.wparam));  // seg11:0x6aa8
    // WM_KEYUP 'P' after the remap: seg11:0x6d19 + seg11:0x6d44 -> seg11:0x6dc4, the latch
    // DGROUP:0x1032 (world/shift.h); the key gate lets it through the lock-out (input.cpp) [BYTES
    // seg11:0x6d44-0x6d46 seg11:0x6dc4-0x6dd3] (M5 s3 integrate, ENTRY binding 2).
    if (in.msg == shell::kWmKeyUp && key == 'P') {
        world::shift_key_up(wd);
        return true;
    }
    const int p = wd.player;
    if (p < 0 || p >= world::kShipCount) return false;
    WeaponKeyState ks;
    const std::int16_t pstate = wd.pools.records(wd.roles.ships) > p ? wd.ship_object(p).state : std::int16_t{0};
    ks.gated = wd.ships[static_cast<std::size_t>(p)].lockout.get() > s.now() || pstate != 0;
    ks.player_game = wd.player_game;  // DGROUP:0x95bc
    ks.play_mode = wd.play_mode;
    ks.weapon = world::selected_weapon(wd.ship(p));  // the signed byte +0xb8 + slot
    switch (weapon_key(in.msg, key, ks)) {
    case WeaponKey::kNone: return false;
    case WeaponKey::kIgnored: return true;
    case WeaponKey::kTab: tab_key(); return true;
    case WeaponKey::kFire:
        if (links().weapon_system)
            links().weapon_system();  // seg11:0xac86
        else
            app::log_todo("the weapon system", "seg11:0xac86");
        return true;
    }
    return false;
}

// The launcher's PostMessage(DGROUP:0xa7e, WM_PAINT) after the count or fuel change [BYTES
// seg11:0x7e9a-0x7ea6] (s2-display-verify.md claims 19-21): the port repaints the weapon panel
// after the frame in which the line's inputs changed [DESIGN: until MISSILE's launch calls the
// panel; a launch that leaves the line as it was repaints nothing, which looks the same since
// seg11:0x238e blacks and redraws the panel whole].
void weapon_line_watch() {
    HudScreen& screen = hud_screen();
    if (!screen.hud) return;
    const WeaponView v = screen.host.weapon();
    WeaponView& last = screen.weapon_line;
    if (screen.weapon_line_seen && (v.name_id != last.name_id || v.count != last.count || v.counted != last.counted ||
                                    v.no_count != last.no_count))
        screen.hud->info().invalidate(kInfoWeapon);
    last = v;
    screen.weapon_line_seen = true;
}

}  // namespace is::hud
#endif
