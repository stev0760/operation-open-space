// The state of the wave set-up's hooks (hooks.cpp) beside the World: the walk's filesystem and icon
// reader, the strip, the flags of the entries and the slots the drawing side and the briefing fill.
// Win32 only.
#pragma once

#ifdef _WIN32
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "formats/icon_source.h"
#include "gfx/gfx.h"
#include "nav/fs.h"
#include "nav/fs_win32.h"
#include "world/entry_effect.h"
#include "world/hazard_images.h"
#include "world/setup.h"
#include "world/world.h"

namespace is::world {

// The port's ExtractIcon for the files of the chosen directory: the file read through the
// walk's own Win32Fs (whose 8.3 names map back to the long names) and decoded by IconSource,
// never loaded or run [DESIGN ADR 0012 decision 5].
class Win32IconReader final : public IconReader {
public:
    explicit Win32IconReader(nav::Win32Fs& fs) : fs_(fs) {}
    void clear() { cache_.clear(); }
    int count(const std::string& path) override { return source(path).count(); }
    std::optional<fmt::IconCell> cell(const std::string& path, int index) override {
        return source(path).cell(index);
    }

private:
    const fmt::IconSource& source(const std::string& path) {
        auto it = cache_.find(path);
        if (it == cache_.end())
            it = cache_.emplace(path, fmt::IconSource::load(std::filesystem::path(fs_.native(path)))).first;
        return it->second;
    }
    nav::Win32Fs& fs_;
    std::map<std::string, fmt::IconSource> cache_;
};

// WorldModule::setup. No constructor written by hand (module_win32.h).
struct SetupState {
    // install_world_hooks makes these three; the last two refer to the first.
    std::unique_ptr<nav::Win32Fs> fs;
    std::unique_ptr<nav::Walker> walker;
    std::unique_ptr<Win32IconReader> icons;
    std::vector<std::string> paths;  // without an Enter: the records' paths, by DGROUP:0x94a2 [DESIGN]
    int enter_serial = 0;            // the NavWindow::last_accepted() Enter the World holds (M3 s2 fixer)
    std::int16_t raw_side = 0;  // the player's raw cell side at the set-up (seg14:0xba9's source)
    gfx::ImagePtr strip;        // icon_strip() (hooks.h), DGROUP:0x3a02
    bool loaded = false;   // seg10:0x0 ran its load: the next briefing entry comes from seg2:0x1b96
    bool briefed = false;  // seg9:0x5cca ran: the next state-1 entry is seg9:0x60bc
    // The placement's seg14:0x0(-1) ran on the drawing side's RosterHost (M5 s3 integrate): every
    // ship's design, sheet, flame strip and tail are made inside it, so the briefing entry's player-only
    // sheet and tail are skipped.
    bool roster_placed = false;

    // The slots behind the functions of hooks.h that fill them.
    std::function<void(World&)> on_wave_start;
    std::function<void(World&)> on_placement;
    std::function<void(World&)> on_load_graphics;
    std::function<std::optional<std::int16_t>(World&, const HazardImageRequest&)> on_hazard_image;
    std::function<void(int)> on_hazard_weapon;
    std::function<void(World&)> on_hazard_evict;
    std::function<void(World&, int)> roster_build;
    std::function<EntryContext()> entry_context;
    std::function<void(World&)> on_debriefing;
};

}  // namespace is::world
#endif
