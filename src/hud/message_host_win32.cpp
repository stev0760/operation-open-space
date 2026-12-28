// The program's side of the message dispatcher seg3:0x6ec (hud/messages.h): the names of the wave's
// ships, the host, and the call itself (post_message_now). Win32 only: the host build compiles this
// file empty.
#ifdef _WIN32
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <memory>
#include <set>
#include <string>
#include <utility>

#include "app/app.h"
#include "app/game_ini.h"
#include "app/store_string.h"
#include "audio/audio.h"
#include "base/guard.h"
#include "hud/hud.h"
#include "hud/hud_screen_win32.h"
#include "hud/messages.h"
#include "hud/program_win32.h"
#include "hud/target.h"
#include "hud/watch.h"
#include "settings/settings.h"
#include "shell/rng.h"
#include "world/commands.h"
#include "world/flight_hooks.h"
#include "world/hazard_blocks.h"
#include "world/hooks.h"
#include "world/pilot.h"
#include "world/relations.h"
#include "world/roster.h"
#include "world/roster_build.h"
#include "world/world.h"

namespace is::hud {

using app::g;

std::string lang_text(int id) { return app::store_string(id, "hud: "); }

// ---- M5 s3 integrate: the names of the wave's ships

// seg3:0x1542(0, 14, i, buf, 0) for a ship: lstrcpy(buf, design +0x70 of ship i's design), the
// SHP name (World::design_names) [BYTES seg3:0x1582-0x159c]; mode 0 adds no article [BYTES
// seg3:0x19b8-0x1a1d] (read for the integration; no verifier has checked it).
std::string ship_design_name(int i) {
    world::World& wd = world::current();
    if (i < 0 || i >= world::kShipCount) {
        // A ship record outside the eight (seg3:0xf4's defender owner word DGROUP:0x5306 + 0x24k
        // for an owner pool other than 0) reads past DGROUP:0x7090 in the original; the port names
        // nothing and logs once [DESIGN ADR 0016 decision 2].
        static base::LogOnce once;
        world::guard_todo(once, "a target's ship record outside the eight names no design", "seg3:0x2f0");
        return {};
    }
    const int n = wd.ship(i).design_index;
    return n >= 0 && n < world::kShipCount ? wd.design_names[static_cast<std::size_t>(n)] : std::string();
}

// seg17:0x8e60(i, buf) for the HUD's lines: world/roster.h ship_pilot_name with string 788 from the
// language module; a zero divisor is logged once [DESIGN ADR 0016].
std::string ship_pilot_name(int i) {
    world::World& wd = world::current();
    if (i < 0 || i >= world::kShipCount) return {};
    const world::ShipRecord& S = wd.ship(i);
    const world::ShipPilotName n = world::ship_pilot_name(wd, S, i, S.roster_index < 0 ? lang_text(788) : std::string());
    if (n.zero_divisor) {
        static base::LogOnce once;
        world::guard_todo(once, "seg17:0x8e60's divisor c + 3 = 0 gives 0", "seg17:0x8ee3");
    }
    return n.text;
}

namespace {

// seg3:0x6ec's surroundings for the program (messages.h): the World, the flight role's frame
// words DGROUP:0x870c / 0x9608 / 0xa76, the left IS_INFO panel and the sound engine.
class AppMessageHost final : public MessageHost {
public:
    int player() const override { return w().player; }
    std::uint32_t now() const override { return g.game.now(); }  // DGROUP:0x1e50
    int width() const override { return g.area.w; }               // DGROUP:0x90ea
    bool race() const override { return w().handover.race != 0; }  // DGROUP:0x94e
    // DGROUP:0x380c is INI ThePlayer after the game-start command (src/dialogs session); the HUD
    // reads the INI key, the same text [DESIGN].
    std::string pilot() const override {
        try {
            if (g.ini) return g.ini->get_string(settings::kGameSection, "ThePlayer", "", 0x1e);
        } catch (const std::exception&) {
        }
        return {};
    }
    std::string lang(int id) override { return lang_text(id); }
    int rand() override { return g.rng.rand(); }  // seg5:0xdc
    int ship_goal_pool(int rec) const override {
        return rec >= 0 && rec < world::kShipCount ? w().ship(rec).goal_pool : -1;
    }
    int ship_est_pool(int rec) const override {
        return rec >= 0 && rec < world::kShipCount ? w().ship(rec).est_pool : -1;
    }
    // A ship's word (the death lines' killer, 0x49's goal, 0x20's order words) (M5 s3 integrate,
    // CONTACT binding 5).
    int ship_word(int rec, int off) const override {
        return rec >= 0 && rec < world::kShipCount ? world::ship_w(w().ship(rec), off) : -1;
    }
    void set_sender(int pool, int rec) override {  // DGROUP:0x6e70 / 0x6e72
        if (Hud* h = hud()) {
            h->info().mark(1).rec = rec;
            h->info().mark(1).pool = pool;
        }
    }
    int info_mode() const override { return w().info_mode; }
    // seg7:0x119c(m, 0). The flight role keeps its own copy of DGROUP:0xa76 for the frame and
    // writes it back after the frame (world/flight_hooks.cpp sync_out), so both are set.
    void set_info_mode(int m) override { switch_info_mode(m); }
    bool info_exists() const override { return hud() && hud()->info().exists(); }
    void info_flash() override {
        if (Hud* h = hud()) h->info().flash();
    }
    // seg3:0x1542(0, pool, rec, ..., 0) for the dispatcher's senders 7 and 2 (core.md "Names":
    // 347 "Ambulance", 154 "Defender"). A ship's name (pool 14) is the ship track's [OPEN].
    std::string name(int pool, int rec) override {
        if (pool == 7) return cut_name_code(lang_text(0x15b));
        if (pool == 2) return cut_name_code(lang_text(0x9a));
        if (pool == world::kPoolShips) return ship_design_name(rec);  // [BYTES seg3:0x1582-0x159c] (M5 s3 integrate)
        // The other pools of %D (core.md "Names"): 152 "Icon" cut by 2 and the index for pool 0,
        // 892 for pool 1, 153 "Rock" for pool 3, 170 "Virus" for pool 9, 585 "Exit Gate" for pool
        // 12; the articles of seg3:0x1542's mode argument are not added [OPEN] [BYTES seg3:0x15ce
        // seg3:0x15e4 seg3:0x16ab seg3:0x16c6 seg3:0x16e6 seg3:0x16f8 seg3:0x1747 seg3:0x1772]
        // (M5 s3 integrate).
        if (pool == 0) return icon_label(lang_text(0x98), rec);
        if (pool == 1) return cut_name_code(lang_text(kStringIconFragment));
        if (pool == 3) return cut_name_code(lang_text(0x99));
        if (pool == 9) return cut_name_code(lang_text(0xaa));
        if (pool == 12) return gate_label(lang_text(kStringExitGate));
        // Pool 4 by DGROUP:0x9214: 155 "Fuel Tank", 235, 236, then by the record's word +0x26
        // 237 / 238 and 241 / 242; another value names nothing [BYTES seg3:0x1777-0x1815]
        // (read for the integration; no verifier has checked it).
        if (pool == 4) {
            const int v = w().meal;
            const bool a0 = rec >= 0 && rec < w().pools.records(4) && w().pools.rec(4, rec).angle == 0;
            const int id = v == 0 ? 0x9b : v == 1 ? 0xeb : v == 2 ? 0xec : v == 3 ? (a0 ? 0xed : 0xee)
                                                                           : v == 4 ? (a0 ? 0xf1 : 0xf2) : -1;
            return id < 0 ? std::string() : cut_name_code(lang_text(id));
        }
        // Pool 8: the kind's name (world/hazard_blocks.h hazard_name_id) by LoadString, then
        // seg3:0x1ae6's cut of the code [BYTES seg3:0x1817-0x184c seg3:0x186c-0x189c
        // seg3:0x19a4-0x19b5] (M5 s6 IMAGES).
        if (pool == 8 && rec >= 0 && rec < world::kPool8Max) {
            const world::HazardEntryView e = world::hazard_entry(std::as_const(w()), rec);
            const std::int16_t id = world::hazard_name_id(e.kind(), e.class_id(), w().classes);
            if (id >= 0) return cut_name_code(lang_text(id));
        }
        if (logged_.insert(1000 + pool).second)
            app::log_todo("seg3:0x1542 for a name of pool " + std::to_string(pool), "seg3:0x1542");
        return {};
    }
    void set_end(std::uint32_t t) override {
        world::FrameGlobals& f = world::frame_globals();
        f.speed_shown = t;  // DGROUP:0x870c
        f.repeat_request = 0;  // DGROUP:0x9608
    }
    void sound(int id) override {  // seg10:0x744c
        const int r = g.sound->play(id);
        app::log("sound 0x" + hex(id) + " seg10:0x744c (seg3:0x6ec) -> " + std::to_string(r));
    }
    // DGROUP:0x9604 / 0x9602 and seg13:0x218a, the capture's (links(), M4 s2 DISPLAY).
    int capture_value() const override { return slot_or(links().capture_value, 0); }
    int capture_defenders() const override { return slot_or(links().capture_defenders, 0); }
    // seg13:0x218a(design word DGROUP:0x970a of ship rec) (M5 s3 integrate).
    std::string team_name(int ship) override {
        if (links().team_name) return links().team_name(ship);
        if (ship < 0 || ship >= world::kShipCount) return {};
        return app::ini_team_name(world::design_team(w(), w().ship(ship).design_index));
    }
    int attitude(int a, int b) const override { return world::relation(w(), a, b); }  // seg13:0x2688
    std::string taunt() const override { return w().pilot.taunt; }                  // DGROUP:0x8d38
    // %D's seg3:0x1542(code in {0, 2, 4, 7}, pool, rec, buf, code) with its articles (activity.h
    // object_name) [BYTES seg10:0xa754 seg10:0xa787 seg10:0xa7ba] (M5 s4 integrate, WATCH
    // binding 11): ships-0005's "I'M DEFENDING THE SKY TALON (YOU)."
    std::string object_name(int pool, int rec, int code) override {
        const int up = code == 0 || code == 2 || code == 4 || code == 7 ? 1 : 0;
        return program_object_name(up, pool, rec, code);
    }
    // ---- M5 s4 integrate: the commands' replies (COMMANDS binding B5)
    int mark_pool() const override { return hud() ? hud()->info().mark(0).pool : -1; }  // DGROUP:0x6e54
    int mark_rec() const override { return hud() ? hud()->info().mark(0).rec : -1; }    // DGROUP:0x6e52
    int request_order() const override { return world::command_words(world::current()).req_order; }  // DGROUP:0x964e
    int request_pool() const override { return world::command_words(world::current()).req_pool; }    // DGROUP:0x9650
    int request_rec() const override { return world::command_words(world::current()).req_rec; }      // DGROUP:0x9652
    void set_request_end() override {
        world::FrameGlobals& f = world::frame_globals();
        f.speed_shown = 0;  // DGROUP:0x870c [BYTES seg3:0x9ca]
        f.repeat_request = 1;  // DGROUP:0x9608 [BYTES seg3:0x9d0]
    }
    void guard(const char* what, const char* address) override {  // ADR 0016 sites, once each
        if (guarded_.insert(address).second) app::log_todo(what, address);
    }
    void todo(int code) override {
        if (logged_.insert(code).second)
            app::log_todo("message code " + std::to_string(code) + " of seg3:0x1351", "seg3:0x1351");
    }

private:
    static world::World& w() { return world::current(); }
    static std::string hex(int v) {
        char b[16];
        std::snprintf(b, sizeof b, "%x", v);
        return b;
    }
    std::set<int> logged_;
    std::set<std::string> guarded_;
};

}  // namespace

std::unique_ptr<MessageHost> make_message_host() { return std::make_unique<AppMessageHost>(); }

void post_message_now(int recipient, int pool, int rec, int code) {
    HudScreen& screen = hud_screen();
    const std::string before = screen.message.text;
    dispatch_message(screen.message, *screen.message_host, recipient, pool, rec, code);
    // The log's trace of seg3:0x6ec for the player, with the pilot's name masked [DESIGN: a
    // diagnostic of the port] (M5 s4 integrate).
    if (recipient != world::current().player) return;
    std::string t = screen.message.text == before ? std::string("(no new text)") : screen.message.text;
    const std::string p = screen.message_host->pilot();
    if (!p.empty())
        for (std::size_t k = t.find(p); k != std::string::npos; k = t.find(p, k + 7)) t.replace(k, p.size(), "<pilot>");
    app::log("message seg3:0x6ec(" + std::to_string(recipient) + ", " + std::to_string(pool) + ", " +
             std::to_string(rec) + ", 0x" + [code] {
                 char b[8];
                 std::snprintf(b, sizeof b, "%x", code & 0xffff);
                 return std::string(b);
             }() + "): " + screen.message.sender + " / " + t);
}

}  // namespace is::hud
#endif
