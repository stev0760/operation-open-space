// The strings of the program's store (ENG_LANG and INSPACE.EXE) as cp1252 text, for the parts outside src/app.
#pragma once

#include <cstdint>
#include <exception>
#include <string>

#include "app/app.h"
#include "assets/asset_store.h"
#include "formats/res16.h"

namespace is::app {

// String `id` of the store; empty without a store, without the string, or after a read error,
// which is logged as "<log_prefix>string <id>: <reason>".
inline std::string store_string(int id, const char* log_prefix = "") {
    try {
        if (g.store)
            if (auto s = g.store->find_string(static_cast<std::uint16_t>(id))) return *s;
    } catch (const std::exception& x) {
        log_caught(std::string(log_prefix) + "string " + std::to_string(id) + ": " + x.what());
    }
    return {};
}
// The same with a read error left out of the log.
inline std::string store_string_unlogged(int id) {
    try {
        if (g.store) return g.store->find_string(static_cast<std::uint16_t>(id)).value_or("");
    } catch (const std::exception&) {
        // Ignored: the text is empty, as for a missing string, and to leave the error out of the
        // log is what this function is for.
    }
    return {};
}

// String `id` of INSPACE.EXE; empty as store_string's, an error logged as "INSPACE.EXE string
// <id>: <reason>".
inline std::string exe_string(int id) {
    try {
        if (g.store)
            if (auto s = fmt::load_string(g.store->module(assets::kMainProgram), static_cast<std::uint16_t>(id)))
                return *s;
    } catch (const std::exception& x) {
        log_caught("INSPACE.EXE string " + std::to_string(id) + ": " + x.what());
    }
    return {};
}

}  // namespace is::app
