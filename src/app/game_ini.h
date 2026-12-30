// INSPACE.INI as the program holds it (app.h App::ini): the [Inner Space] keys with their
// defaults, the write-back, and the team names, for the parts outside src/app.
#pragma once

#include <cstddef>
#include <exception>
#include <string>

#include "app/app.h"
#include "settings/settings.h"

namespace is::app {

// The string and the number of an [Inner Space] key; `def` without an INI. n is the original's
// buffer size, at most n - 1 characters come back (0 = no limit).
inline std::string ini_string(const char* key, const char* def, std::size_t n = 0) {
    return g.ini ? g.ini->get_string(settings::kGameSection, key, def, n) : std::string(def);
}
inline int ini_int(const char* key, int def) {
    return g.ini ? g.ini->get_int(settings::kGameSection, key, def) : def;
}

// DGROUP:0x380c: INI ThePlayer, 12 bytes; empty without an INI [BYTES seg10:0x8c].
inline std::string ini_pilot() { return ini_string("ThePlayer", "", 12); }
// GetPrivateProfileString("Inner Space", "MainShip", "EAGLE", buf, 20) [BYTES seg14:0x23a8].
inline std::string ini_main_ship() { return ini_string("MainShip", "EAGLE", 20); }

// seg13:0x218a(team, buf): INI [Teams] Team<team + 1>, 20 bytes; empty without an INI [BYTES
// seg13:0x2197-0x21fa].
inline std::string ini_team_name(int team) {
    return g.ini ? g.ini->get_string("Teams", "Team" + std::to_string(team + 1), "", 20) : std::string();
}

// Writes the file back; a failure is logged and the program goes on.
inline void save_ini() {
    try {
        if (g.ini) g.ini->save();
    } catch (const std::exception& x) {
        log_caught(std::string("INSPACE.INI: ") + x.what());
    }
}
// Sets an [Inner Space] number and writes the file back.
inline void ini_set_int(const char* key, int value) {
    if (!g.ini) return;
    g.ini->set_int(settings::kGameSection, key, value);
    save_ini();
}

}  // namespace is::app
