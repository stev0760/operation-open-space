// What the HUD's hooks keep for the program's whole run, the HUD's host, and what the five files of the
// hooks share (hooks.cpp, message_host_win32.cpp, hud_host_win32.cpp, weapon_panel_win32.cpp,
// visit_hooks.cpp). The other parts of the program use program.h and wave_win32.h. Win32 only.
#pragma once

#ifdef _WIN32
#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <string>

#include "formats/ships.h"
#include "gfx/gfx.h"
#include "hud/design.h"
#include "hud/gdi_canvas.h"
#include "hud/host.h"
#include "hud/hud.h"
#include "hud/messages.h"
#include "hud/race_display.h"
#include "hud/scrollbar_win32.h"
#include "hud/target.h"
#include "hud/weapons.h"
#include "shell/game_state.h"
#include "world/input.h"

namespace is::world {
class World;
}

namespace is::hud {

// The slot's answer, or `fallback` while the slot is empty.
template <class T, class F, class... A>
T slot_or(const F& f, T fallback, A... a) {
    if (f) return f(a...);
    return fallback;
}

// The player's design as the panels read it (hud/design.h), from the MASTER.SHP record the
// world set-up flies (INI MainShip, the first record when it is missing) and its MASTER.BOD
// body, with the ship-path rule of app/ship_dir.h. The world set-up does not
// hand the HUD its design record yet (seg14:0x1b84 and seg14:0x21ea-0x21f6 are the world's,
// M5), so the HUD reads the same two records itself [DESIGN].
struct PlayerDesign {
    bool found = false;
    DesignPanels panels;
    fmt::ShipRecord shp;   // the two records, for the player's sheet (ship_sheets_win32.cpp)
    fmt::BodyRecord body;
};

// hud::Host for the program: the shell's globals from app::g, the rest from the World and links(). The
// bodies are in hud_host_win32.cpp.
class AppHost final : public Host {
public:
    int state() const override;
    shell::PlayArea area() const override;
    shell::Box view() const override;
    bool border() const override;
    std::uint32_t now() const override;
    std::string lang(int id) override;
    bool monochrome() const override;
    void log(const std::string& s) override;
    void seed_rng() override;
    int rand() override;
    bool race() const override;
    bool inner_demon() const override;
    bool autopilot() const override;
    int player() const override;
    int ship_pool() const override;
    int served_ship() const override;
    int amb_state() const override;
    bool blink() const override;
    std::uint32_t score() const override;
    bool score_alt() const override;
    bool god_mode() const override;
    std::uint32_t wave_ticks() const override;
    void set_wave_seconds(int s) override;
    ShipView ship(int i) const override;
    WeaponView weapon() const override;
    void message(int ship, int id) override;
    int frame_rate_set() const override;
    int frame_rate_actual() const override;
    int attitude(int a, int b) const override;
    bool target_ok(int p, int r) const override;
    int target_kind(int p, int r) const override;
    static TargetValidity validity();
    void bump_bad_index() override;
    std::string target_title() const override;
    std::string target_name() const override;
    std::string target_affiliation() const override;
    std::string message_sender() const override;
    std::string message_line1() const override;
    std::string message_line2() const override;
    bool cell(int p, int r, CellInputs& out) const override;
    bool gate_picture() override;
    bool fragment(int k) override;
    void cell_drawn() override;
    int game_mode() const override;
    void draw_race(Canvas& c) override;
    int player_target_pool() const override;
    int player_target_rec() const override;
    int next_target() override;
    void set_target(int s, int p, int r) override;
    void refresh_object(int p, int r);
    Point screen_point(int p, int r) const override;
    Point player_point() const override;
    int direction16(int dx, int dy) const override;
    int in_use(int p) const override;
    int distance(int pa, int ra, int pb, int rb) const override;
    bool targetable_hazard(int r) const override;
    int ships_in_use() const override;
    bool watch_window() const override;
    void draw_mark2() override;
    void demo_mark() override;
    void pin_player() override;
    void draw_player() override;
    void command_line_changed() override;
    void draw_command_line() override;
    void radar() override;
    void radar_centre() override;
    int info_mode() const override;
    void set_info_mode(int m) override;

private:
    static world::World& w();
    void log_once(const std::string& what);
    std::string target_title_, target_name_, target_affiliation_;  // DGROUP:0x9628, 0x8718, 0x960a (the fallback's)
    gfx::ImagePtr gate_image_;  // graphic 500, the exit gate's picture
    bool gate_failed_ = false;
    mutable std::unique_ptr<WeaponTable> table_;  // DGROUP:0x2f54
    mutable int table_edition_ = 0;
    std::set<std::string> logged_;
    static void run(const std::function<void()>& f);
};

// The hosts' makers, each beside its class.
std::unique_ptr<MessageHost> make_message_host();       // message_host_win32.cpp
std::unique_ptr<world::KeyActions> make_key_actions();  // hooks.cpp

// HudModule::screen. No constructor written by hand (module_win32.h).
struct HudScreen {
    std::unique_ptr<GdiCanvas> canvas;  // install_hud_hooks makes it
    PlayerDesign design;
    std::function<gfx::ImagePtr(int)> fragment_images;  // set_fragment_images (wave_win32.h)
    // The dispatcher's words (DGROUP:0x8740, 0x8768, 0x87b8, 0x8db0, 0x1cb0 ... 0x1cb6).
    MessageState message;
    std::unique_ptr<MessageHost> message_host = make_message_host();
    AppHost host;
    std::unique_ptr<world::KeyActions> key_actions = make_key_actions();
    std::unique_ptr<ScrollBar> scroll;  // install_hud_hooks makes it
    std::unique_ptr<Hud> hud;           // install_hud_hooks makes it
    bool load_failed = false;           // the HUD's bitmaps did not load: no second try before the next wave entry
    // DGROUP:0x9524, the slot seg11:0xadf0 keeps (no other reader ported) [BYTES seg11:0xae08
    // seg11:0xae55].
    std::int16_t tab_slot = 0;
    bool weapon_remap_read = false;
    world::KeyRemap weapon_remap;  // strings 2900 and 2901, read at the wave's first key (weapon_keys)
    WeaponView weapon_line;        // the weapon panel's line after the last frame (weapon_line_watch)
    bool weapon_line_seen = false;
};
HudScreen& hud_screen();

// ---- hud_host_win32.cpp
// Where the race display stands; without a canvas while the left display does not exist.
RaceScreen race_screen();

// ---- message_host_win32.cpp
std::string lang_text(int id);        // LoadString(DGROUP:0x9212, id)
std::string ship_design_name(int i);  // seg3:0x1542(0, 14, i, buf, 0)
std::string ship_pilot_name(int i);   // seg17:0x8e60(i, buf)
void post_message_now(int recipient, int pool, int rec, int code);  // seg3:0x6ec

// ---- weapon_panel_win32.cpp
bool weapon_keys(const shell::GameState& s, const shell::Input& in);
void weapon_line_watch();

}  // namespace is::hud
#endif
