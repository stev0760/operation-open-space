// The Size change's program side (world/rescale.h RescaleHost): the "Resizing graphics" dialog and the
// builders of every image the change frees. Win32 only: the host build compiles this file empty.
#ifdef _WIN32
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <string>
#include <vector>

#include "app/app.h"
#include "app/game_ini.h"
#include "assets/asset_store.h"
#include "formats/ships.h"
#include "gfx/ship_flame.h"
#include "gfx/ship_quick.h"
#include "gfx/surface.h"
#include "hud/wave_drawing_win32.h"
#include "hud/wave_win32.h"
#include "hud/weapons.h"
#include "settings/settings.h"
#include "world/damage.h"
#include "world/design_words.h"
#include "world/effects.h"
#include "world/flight_hooks.h"
#include "world/hazard_images.h"
#include "world/hooks.h"
#include "world/icon_mover.h"
#include "world/missile.h"
#include "world/player_sheet.h"
#include "world/pods.h"
#include "world/rescale.h"
#include "world/rock_images.h"
#include "world/ship_entry.h"
#include "world/shots.h"
#include "world/smoke.h"
#include "world/sprite_win32.h"
#include "world/tank.h"
#include "world/tether.h"
#include "world/world.h"

namespace is::hud {

using app::g;

namespace {

// ---- the Size change's drawing side (world/rescale.h RescaleHost)

// Ship i's sheet slot 0x28 + i read back into the port's copy (world/player_sheet.h sheet_copy)
// after a pass that changed the slot's image: the copy stands for the slot's DC as drawn, which
// the flame strip seg10:0x5d3c and ordinal 15's cut read [DESIGN ADR 0016 decision 3].
void resync_sheet_copy(int i) {
    const world::SheetPixels* c = world::sheet_copy(world::current(), i);
    if (c == nullptr) return;
    WaveDrawing& wave = wave_drawing();
    const world::DcId dc = wave.images[static_cast<std::size_t>(world::kShipImageSlotBase + i)];
    const std::shared_ptr<gfx::Surface> im = dc == world::kDcNone ? nullptr : wave.blit->image(dc);
    if (!im || im->empty()) return;
    im->flush();
    world::SheetPixels px;
    px.w = im->width();
    px.h = im->height();
    px.source_height = c->source_height;
    px.index.resize(static_cast<std::size_t>(px.w) * px.h);
    for (int y = 0; y < px.h; ++y)
        for (int x = 0; x < px.w; ++x) px.index[static_cast<std::size_t>(y) * px.w + x] = im->at(x, y);
    world::set_sheet_copy(world::current(), i, px);
}

// The "Resizing graphics" dialog DGROUP:0x934c: CreateDialog(ENG_LANG.DLL, DIALOG 101, main,
// seg9:0x90fe), whose WM_INITDIALOG with DGROUP:0x9518 = 1 puts string 2269 into control 114 and
// centres it on the screen [BYTES seg10:0x9a76-0x9a9a] [BYTES ENG_LANG.DLL DIALOG 101] [BYTES
// ENG_LANG.DLL STRING 142] id 2269. Nothing pumps messages before the pass ends, as in the
// original, so it may stay unpainted.
INT_PTR CALLBACK resize_dialog_proc(HWND h, UINT msg, WPARAM, LPARAM) {
    if (msg != WM_INITDIALOG) return FALSE;
    std::string text;
    try {
        if (g.store) text = g.store->find_string(2269).value_or("");
    } catch (const std::exception& x) {
        // `text` stays empty, and the dialog shows without its line.
        app::log_caught_once(std::string("hud: string 2269: ") + x.what());
    }
    SetDlgItemTextA(h, 114, text.c_str());
    RECT r{};
    GetWindowRect(h, &r);
    const int x = (GetSystemMetrics(SM_CXSCREEN) - (r.right - r.left)) / 2;
    const int y = (GetSystemMetrics(SM_CYSCREEN) - (r.bottom - r.top)) / 2;
    SetWindowPos(h, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    return TRUE;
}

class ProgramRescaleHost final : public world::RescaleHost {
public:
    world::Blitter* blitter() override { return wave_ready() ? wave_drawing().blit.get() : nullptr; }
    world::ImageSlotTable* images() override { return &wave_drawing().images; }
    std::int16_t screen_state() override { return static_cast<std::int16_t>(g.game.state()); }  // DGROUP:0x90f4
    std::int16_t enhance() override { return enhance_word(); }                                 // DGROUP:0x8fe8
    // DGROUP:0x103c = 1 (world/update.h FrameGlobals::size_reread).
    void set_size_reread() override { world::frame_globals().size_reread = 1; }
    void beep() override { MessageBeep(0); }  // [BYTES seg10:0x9a6c-0x9a6e]
    bool open_dialog() override {
        if (!g.store) return false;
        WaveDrawing& wave = wave_drawing();
        try {
            const std::vector<std::uint8_t> t = g.store->dialog_template(101, {}, DS_NOFAILCREATE);
            wave.resize_dialog = CreateDialogIndirectParamW(g.instance, reinterpret_cast<const DLGTEMPLATE*>(t.data()),
                                                            g.main, resize_dialog_proc, 0);
        } catch (const std::exception& x) {
            app::log_caught(std::string("hud: the Resizing graphics dialog: ") + x.what());
            wave.resize_dialog = nullptr;
        }
        return wave.resize_dialog != nullptr;
    }
    // The dialog is no modal one and does not pass the dialog door, so its end is told here. The paint that it
    // leaves finds DGROUP:0x8f64 = 0 and is the one left out; the 0x978 that the caller posts next then draws
    // the screen, which the end of the change has blacked [BYTES seg10:0xa0c6-0xa103].
    void close_dialog() override {
        WaveDrawing& wave = wave_drawing();
        g.repaint_flag.clear();
        if (wave.resize_dialog) DestroyWindow(wave.resize_dialog);
        wave.resize_dialog = nullptr;
        app::modal_closed(g.main);
    }
    void post_main(std::uint32_t msg) override {
        if (!app::post(static_cast<UINT>(msg))) app::log("hud: the rescale's post failed");
    }
    void write_ini(const char* key, int value) override { app::ini_set_int(key, value); }  // [BYTES seg10:0xa07b-0xa0ba]
    int ini_size() override { return g.ini ? g.ini->get_int(settings::kGameSection, "Size", 1) : 1; }  // [BYTES seg10:0x7fa0]
    void images_changed() override {
        WaveDrawing& wave = wave_drawing();
        // The strip DC DGROUP:0x3a02 is slot 13 (strip_dc keeps WaveDrawing::draw.strip_dc), the
        // gate DC and the exit sign follow slot 1 and Size (rock_images.h refresh_wave_graphics),
        // and each sheet copy its slot's image. DGROUP:0x3a38 is read from the table at every frame
        // (wave_win32.cpp draw_context) [DESIGN ADR 0016 decision 3].
        wave.draw.strip_dc = wave.images[world::kIconStripSlot];
        if (!wave_ready()) return;
        world::refresh_wave_graphics(*wave.blit, wave.images, world::wave_graphics(world::current()),
                                     world::current().size);
        for (int i = 0; i < world::kShipCount; ++i) resync_sheet_copy(i);
    }
    void fill_weapon_words() override {
        world::World& wd = world::current();
        ::is::hud::fill_weapon_words(wd.edition, world::missile_state(wd).words);
        app::log("hud: seg10:0x1fb2 weapon words for edition " + std::to_string(wd.edition));
    }
    // After the load's seg10:0x522(1) (world/rescale.h load_size_reread): the strip binding goes,
    // so strip_dc() binds the briefing's new strip into slot 13, and the gate DC and the sheet
    // copies follow the empty table [DESIGN ADR 0016 decision 3].
    void slots_freed() override {
        WaveDrawing& wave = wave_drawing();
        wave.strip_image = nullptr;
        wave.draw.strip_dc = world::kDcNone;
        images_changed();
    }
    void todo(const std::string& what, const char* address) override { wave_todo_once(what, address); }
    world::DcId* fragment_word(int i) override {  // DGROUP:0x4e94 + 2i
        WaveDrawing& wave = wave_drawing();
        return i >= 0 && i < static_cast<int>(wave.fragment_dc.size())
                   ? &wave.fragment_dc[static_cast<std::size_t>(i)]
                   : nullptr;
    }
    // seg10:0x5c42 after slot 0x22's free: the strip DGROUP:0x3a2c made again at f =
    // gfx::flame_cell(Size) [BYTES seg10:0x5c4f-0x5cf2 seg10:0x9b95].
    void flame_cells() override {
        WaveDrawing& wave = wave_drawing();
        world::FlameStrip& st = world::flame_strip(world::current());
        if (st.dc != world::kDcNone && wave.blit) wave.blit->delete_image(st.dc);
        st.dc = world::kDcNone;
        st.w = st.h = 0;  // the free: seg10:0x5c42 makes it again
        world::flame_strip_create(st, gfx::flame_cell(world::current().size));
    }
    // seg14:0x11a8(i) into the freed slot 0x28 + i at the new Size with `Quick` 0 [BYTES
    // seg10:0x9e0d-0x9e15]: ship i's kept request (player_sheet.h sheet_request) with the new
    // `sel`, scale flag and Size, DGROUP:0x95a6 = 0 in a wave (globals.md), the object's or the
    // roster's side and gap [BYTES seg14:0x12f5-0x134d] and the weapon images [BYTES
    // seg14:0x13f3-0x1425]. The port renders the player's sheet only; another ship logs once (M5).
    void ship_sheet(int i) override {
        WaveDrawing& wave = wave_drawing();
        world::World& wd = world::current();
        const world::SheetRequest* rq = world::sheet_request(wd, i);
        if (!wave_ready() || rq == nullptr || i < 0 || i >= world::kShipCount || wd.pools.records(wd.roles.ships) <= i) {
            wave_todo_once("seg14:0x11a8 for a ship without a sheet request", "seg10:0x9e10");
            return;
        }
        world::SheetRequest req = *rq;
        req.sel = world::sheet_sel(world::quick_word(wd), g.game.state(), wd.frames, i, wd.player);
        req.scale = world::sheet_scale_flag(wd.size, 0, req.sel);
        req.size_level = wd.size;
        req.shp_loaded = false;
        world::ShipRecord& s = wd.ship(i);
        world::ObjectRecord& o = wd.ship_object(i);
        const world::SheetBuild b = world::build_ship_sheet(wd, *wave.blit, wave.images, s, i, req, render_sheet);
        if (b.rendered) {
            if (b.to_object) {
                o.size = b.side;
                o.gap = b.gap;
            } else if (s.roster_index >= 0 && static_cast<std::size_t>(s.roster_index) < wd.roster.size()) {
                world::RosterRecord& r = wd.roster[static_cast<std::size_t>(s.roster_index)];
                r.size = static_cast<std::uint8_t>(b.side);
                r.gap = static_cast<std::uint8_t>(b.gap);
            }
            if (i == wd.player) wave.last_build = b;
            // The slot's last build for the next placement's kept path and the tail's height
            // and flame (ship_entry.h) [DESIGN].
            world::set_last_build(wd, i, b);
        }
        world::build_weapon_sheets(wd, *wave.blit, wave.images, wd.pools, world::missile_state(wd).words, s,
                                   world::weapon_sheet_sel(world::quick_word(wd), g.game.state(), wd.frames), wd.size,
                                   render_sheet, anim4_sheet);
        app::log("hud: seg10:0x9a2a's seg14:0x11a8 for ship " + std::to_string(i) + " at Size " +
                 std::to_string(wd.size) + ": " + (b.rendered ? "rendered" : "none"));
    }
    // seg8:0x2cd8(i, wing) with DGROUP:0x92e4 = 1 (World::restored, set by the caller): the head
    // (damage.h wing_tear_head) in a wave, where DGROUP:0x95a6 = 0, so design +0x3c is
    // recomputed, no taunts, and ordinal 15 with flag 0, so no debris and no sound [BYTES
    // seg8:0x2cea-0x2d27 seg8:0x2d96 seg8:0x343d-0x3482] (O5).
    void wing_cut(int i, int wing) override {
        WaveDrawing& wave = wave_drawing();
        world::World& wd = world::current();
        if (i < 0 || i >= world::kShipCount || wd.pools.records(wd.roles.ships) <= i) return;
        world::ShipRecord& S = wd.ship(i);
        const int cut = world::wing_tear_head(wd, S, wing, world::flight_globals().now, 0, wd.size);
        const world::ObjectRecord& o = wd.ship_object(i);
        world::wing_cut_ship(wd, wave.blit.get(), &wave.images, i, cut != 0, o.size,
                             world::design_words(wd, S.design_index).wing_band, o.gap, o.frame, false);
    }
    void weapon_image(int wpn) override { hud::weapon_image(wpn); }  // seg10:0x533a [BYTES seg10:0x9f28]
    std::int16_t hazard_image(std::int16_t b, std::int16_t a, std::int16_t key, int fan, int cls,
                              std::int16_t keep) override {  // seg10:0x18b0 [BYTES seg10:0x9eba]
        if (!wave_ready()) return keep;
        world::HazardImageRequest r;
        r.graphic_b = b;
        r.graphic_a = a;
        r.image_key = key;
        r.fan = fan != 0;
        r.cls = static_cast<std::int16_t>(cls);
        return hud::hazard_image(world::current(), r).value_or(keep);
    }
    // ---- seg10:0x9568's builders after their slots' free, at Size 1 [BYTES seg10:0x9572-0x9668]
    void gate_images() override {
        WaveDrawing& wave = wave_drawing();
        if (wave_ready())
            world::build_gate_images(*wave.blit, wave.images, world::wave_graphics(world::current()),
                                     world::current().size);
    }
    // seg10:0x58ce(1), slot 0x16, the virus cells (world/viruses.h) [BYTES seg10:0x959d]; the
    // rescale freed the slot just before (the intro keeps its logo cells in its own canvas,
    // intro/intro.h kCredits).
    void logo_cells() override { make_virus_cells(); }
    // seg10:0x464a, slot 0, the DEF sheet [BYTES seg10:0x9644-0x9651].
    void def_image() override { make_def_image(); }
    void tank_image() override {
        WaveDrawing& wave = wave_drawing();
        if (wave_ready())
            world::build_tank_image(*wave.blit, wave.images, world::current().meal, wave.tank_made_for,
                                    world::current().size);
    }
    void smoke_image() override {
        WaveDrawing& wave = wave_drawing();
        if (wave_ready()) world::build_smoke_image(*wave.blit, wave.images, world::current().size);
    }
    void logo_strip() override { make_logo_strip(); }  // seg10:0x39a8(1), slot 5
    void rock_images() override {
        WaveDrawing& wave = wave_drawing();
        if (wave_ready())
            world::build_rock_images(*wave.blit, wave.images, world::current().small_rocks_aliased,
                                     world::current().size);
    }
    void effect_images() override {
        WaveDrawing& wave = wave_drawing();
        if (wave_ready()) world::build_effect_images(*wave.blit, wave.images, enhance_word(), world::current().size);
    }
    void pod_image() override {
        WaveDrawing& wave = wave_drawing();
        if (wave_ready()) world::build_pod_image(*wave.blit, wave.images, world::current().size);
    }
    void race_image() override { make_flag_image(); }
    void hook_sheet() override {
        WaveDrawing& wave = wave_drawing();
        if (wave_ready())
            world::load_hook_sheet(*wave.blit, wave.images, world::current().pools, world::current().size, render_sheet);
    }
    // The rest of the reload path [BYTES seg10:0x9f68-0x9fd7]: seg10:0x5b30's strip unscaled, bound
    // as slot 13 (strip_dc), then seg9:0x94ba and seg7:0x233c(0, i, 0) on the program's World.
    void icon_strip() override {
        world::rebuild_icon_strip();
        if (wave_ready()) strip_dc();
    }
    void icon_overlays() override { world::program_icon_overlays(); }
    void icon_crack(int i) override { world::program_icon_crack(i); }
    // ---- the design-word tail [BYTES seg10:0x9fd9-0xa078]
    std::int16_t* flame_radius_of(int n) override {
        return n >= 0 && n < world::kShipCount ? &wave_drawing().flame_radius[static_cast<std::size_t>(n)] : nullptr;
    }
    void barrel_table(int n) override {  // seg10:0x1502(n) (shots.h fill_muzzles_twin)
        world::fill_muzzles_twin(world::shot_state(world::current()), n, world::design_words_from_world(world::current(), n));
    }
    // seg10:0x5d3c(i) from ship i's sheet as drawn, with design +0x2a and +0x04 (seg10:0x16ba)
    // [BYTES seg10:0x5d3c-0x6263 seg10:0x5e30]; the flame bitmap seg10:0x7032 at the new Size
    // [BYTES seg10:0x7071-0x708f]. The flame words of ship i's design are the design fill's
    // (ship_entry.h design_sheet_source), the player's design records without one.
    void flame_strip(int i) override {
        world::World& wd = world::current();
        if (!wave_ready()) return;
        if (i < 0 || i >= world::kShipCount || wd.pools.records(wd.roles.ships) <= i) return;
        const world::SheetPixels* c = world::sheet_copy(wd, i);
        if (c == nullptr) return;
        const world::ShipRecord& s = wd.ship(i);
        const world::ObjectRecord& o = wd.ship_object(i);
        const int n = s.design_index;
        if (n < 0 || n >= world::kShipCount) return;
        world::FlameDesign fd;
        if (const world::DesignSheetSource* src = world::design_sheet_source(wd, n)) {
            fd = src->flame;
        } else {
            fmt::ShipRecord shp;
            fmt::BodyRecord body;
            if (i != wd.player || !player_design_records(shp, body)) return;
            fd = world::flame_design(shp.flags, body.flags, body.byte_19);
        }
        WaveDrawing& wave = wave_drawing();
        try {
            const int f = gfx::flame_cell(wd.size);
            const gfx::FlameHeadings fh = gfx::flame_headings(
                gfx::rescaled_flame_bitmap(
                    gfx::flame_bitmap_for(g.store->sprite(gfx::kFlameGraphic), g.gfx->palettes(), g.gfx->palette()),
                    wd.size),
                f);
            if (!fh.ok()) return;
            world::FlameStrip& st = world::flame_strip(wd);
            world::flame_strip_create(st, fh.f);
            const world::FlameAnchors a =
                world::flame_anchors(world::design_words(wd, n).cell_side,
                                     wave.flame_radius[static_cast<std::size_t>(n)], wd.size);
            world::build_flame_strip(st, fh, i, *c, o.size, o.gap, fd, a, s.has_flame);
            world::upload_flame_strip(*wave.blit, st);
        } catch (const std::exception& x) {
            app::log_caught(std::string("hud: the rescale's flame strip: ") + x.what());
        }
    }
};

}  // namespace

std::unique_ptr<world::RescaleHost> make_rescale_host() { return std::make_unique<ProgramRescaleHost>(); }

}  // namespace is::hud
#endif
