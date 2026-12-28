// The directory of the ship set the wave and the HUD read.
#pragma once

#include <exception>
#include <filesystem>
#include <string>
#include <system_error>

#include "app/app.h"

namespace is::app {

// INI ShipPath as ADR 0004 decision 4 resolves it: the key's directory when it holds
// MASTER.SHP, else the asset directory's SHIPS\, else the asset directory. A key that cannot be
// read counts as empty [DESIGN].
inline std::filesystem::path wave_ship_dir() {
    std::error_code ec;
    std::string s;
    try {
        if (g.ini) s = g.ini->get_string(settings::kGameSection, "ShipPath", "", 0x6d);
    } catch (const std::exception&) {
        // Ignored: `s` stays empty, and a key that cannot be read counts as empty (above).
    }
    if (!s.empty()) {
        const std::filesystem::path p(widen(s));
        if (std::filesystem::exists(p / L"MASTER.SHP", ec)) return p;
    }
    if (std::filesystem::exists(g.asset_dir / L"SHIPS" / L"MASTER.SHP", ec)) return g.asset_dir / L"SHIPS";
    return g.asset_dir;
}

}  // namespace is::app
