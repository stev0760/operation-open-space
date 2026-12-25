// The wave set-up's programs and icons: seg9:0xb2a, seg9:0x0 and the routines they call
// (setup.h, docs/re/world.md "Wave set-up"). Portable.
#include "base/arith16.h"
#include "nav/dir_offsets.h"
#include "nav/fs.h"
#include "world/setup_internal.h"

#include <optional>
#include <string>

namespace is::world {

// ---------------------------------------------------------------- programs and icons

namespace {

// seg9:0xac4(n, inc): bit n of the record's bitmap +0x1e2; inc first increments DGROUP:0x9200.
bool captured(World& w, int16_t n, bool inc) {
    if (inc) w.icon_number = add16(w.icon_number, 1);
    const DirView d = directory_view(w);
    const int16_t byte = idiv16(n, 8);  // sar with the sign fix: n / 8
    if (byte < 0 || nav::kDirIconsTaken + byte >= static_cast<int>(kDirRecordSize)) return false;
    return (d.b[static_cast<std::size_t>(nav::kDirIconsTaken + byte)] & (1u << (imod16(n, 8) & 7))) != 0;
}

// seg9:0x94c: the first pool-0 record with state != 0, or -1 [BYTES seg9:0x94c seg9:0x979
// seg9:0x99a seg9:0x9a0].
int free_slot(World& w) {
    for (int s = 0; s < w.pools.in_use(kPoolIcons); ++s)
        if (pool_object(w, kPoolIcons, s).state != 0) return s;
    directory_view(w).at(nav::kDirState) = 1;
    w.icon_tries = add16(w.icon_tries, 1);
    return -1;
}

// seg9:0x9b0(s) [BYTES seg9:0x9d1-0xab7].
void activate(World& w, SetupHost& h, int s, const std::string& name) {
    if (captured(w, w.icon_number, true)) return;
    if (w.icon_tries < w.icon_limit) {
        IconRecord& ir = w.icons[static_cast<std::size_t>(s)];
        ir.effect_countdown = 0;
        ir.flame_frame = 0;
        ir.killer_rec = 0xff;
        ir.killer_pool = 0xff;
        ir.shattered = 0;
        DirView d = directory_view(w);
        if (d.w(nav::kDirIconDamage + 2 * s) < 0) d.set_w(nav::kDirIconDamage + 2 * s, 0);
        ObjectRecord& r = pool_object(w, kPoolIcons, s);
        r.damage = d.w(nav::kDirIconDamage + 2 * s);
        ir.number = sub16(w.icon_number, 1);
        ir.name = name;
        r.state = 0;
        place_icon(w, h.rng, s);  // seg10:0x736
        r.vx = static_cast<int16_t>(mod16_or_zero(h.rng.rand(), 60) - 30);
        r.vy = static_cast<int16_t>(mod16_or_zero(h.rng.rand(), 60) - 30);
        w.icons_placed = add16(w.icons_placed, 1);
    } else {
        directory_view(w).at(nav::kDirState) = 1;
    }
    w.icon_tries = add16(w.icon_tries, 1);
}

// seg9:0x278(type, slot) [BYTES seg9:0x278 seg9:0x2f1 seg9:0x2fa seg9:0x307 seg9:0x33c].
void placeholder(World& w, SetupHost& h, int type, int slot, const std::string& name) {
    const int flag = (0x105 < type && static_cast<unsigned>(type - 0x106) < 2) ? 0 : 0x20;
    if (slot == -1) {
        slot = free_slot(w);
        if (slot == -1) return;
    }
    StripCell& c = w.strip[static_cast<std::size_t>(slot)];
    c.kind = StripCell::Kind::kPlaceholder;
    c.flag = flag;
    c.name = name;  // seg9:0x352 cuts the extension when it draws
    activate(w, h, slot, name);
}

// seg9:0x156(path) [BYTES seg9:0x156 seg9:0x176 seg9:0x178 seg9:0x1a5 seg9:0x1d2 seg9:0x1fc
// seg9:0x24f seg9:0x251].
void icons_of_file(World& w, SetupHost& h, const std::string& path, const std::string& name) {
    const int n = h.icons.count(path);
    h.walker.icon_call("seg9:0x156", path, -1, n);
    if (n == 0) {
        const bool any = h.icons.cell(path, 0).has_value();
        h.walker.icon_call("seg9:0x156", path, 0, any ? 2 : 0);
        placeholder(w, h, any ? 0x107 : 0, -1, name);
        return;
    }
    for (int k = 0;; ++k) {
        if (9 < w.icon_tries) return;
        if (n <= k) break;
        if (captured(w, w.icon_number, false)) {
            w.icon_number = add16(w.icon_number, 1);
            continue;
        }
        const int slot = free_slot(w);
        if (slot == -1) return;
        const std::optional<fmt::IconCell> cell = h.icons.cell(path, k);
        h.walker.icon_call("seg9:0x156", path, k, cell ? 2 : 0);
        StripCell& c = w.strip[static_cast<std::size_t>(slot)];
        if (cell) {  // PatBlt BLACKNESS, DrawIcon, DestroyIcon
            c.kind = StripCell::Kind::kIcon;
            c.cell = *cell;
        }
        if (blank_cell(c))
            placeholder(w, h, 0, slot, name);
        else
            activate(w, h, slot, name);
    }
}

}  // namespace

bool blank_cell(const StripCell& c) {
    switch (c.kind) {
    case StripCell::Kind::kBlack: return true;
    case StripCell::Kind::kIcon: return fmt::is_uniform(c.cell, c.cell.at(0, 0));  // GetPixel(0, 0)
    case StripCell::Kind::kPlaceholder: return false;  // the frame and the name are not black
    }
    return false;
}

void fill_icons(World& w, SetupHost& h) {
    // seg9:0xb2a [BYTES seg9:0xb2a seg9:0xbf5 seg9:0xbf7]
    DirView d = directory_view(w);
    for (int s = 0; s < w.pools.in_use(kPoolIcons); ++s) {
        if (s < kIconRecords) w.icons[static_cast<std::size_t>(s)].number = -1;
        ObjectRecord& r = pool_object(w, kPoolIcons, s);
        if (w.added != 0) {
            r.damage = -1;
            d.set_w(nav::kDirIconDamage + 2 * s, r.damage);
        }
        r.state = 1;
    }
    for (int s = 0; s < w.pools.in_use(1); ++s) pool_object(w, 1, s).state = 1;
    if (w.added != 0) {
        d.at(nav::kDir1d1) = 0;
        d.set_w(nav::kDirCaptured, 0);
        d.set_w(nav::kDirDestroyed, d.w(nav::kDirCaptured));
    }
    // seg9:0x0(8) [BYTES seg9:0x0 seg9:0x2a seg9:0x46 seg9:0x58 seg9:0x8e seg9:0xb8 seg9:0x100]
    w.icon_limit = 8;
    w.icons_placed = 0;
    w.icon_number = 0;
    w.icon_tries = 0;
    d.at(nav::kDirState) = 2;
    const std::string dir = w.handover.directory;
    for (const char* mask : {"*.exe", "*.dll"}) {  // DGROUP:0x71c, DGROUP:0x722
        nav::Walker::Find f = h.walker.find("seg9:0x0", dir + mask, nav::kAttrReadOnly);
        nav::FindEntry e;
        bool ok = f.next(e);
        while (ok && w.icon_tries < 10) {
            icons_of_file(w, h, dir + e.name, e.name);
            ok = f.next(e);
        }
    }
    if (w.icons_placed != 0 && d.b[nav::kDirState] != 1) d.at(nav::kDirState) = 0;
    w.icons_a = w.icon_tries < w.icon_limit ? w.icon_tries : w.icon_limit;
    w.icons_b = w.icons_a;
    w.icons_c = w.icons_a;
    w.icon_limit = 8;
    log_setup(h, "world: icons seg9:0x0 " + std::to_string(w.icons_a) + " of " +
                     std::to_string(w.icon_tries) + " candidates, " + std::to_string(w.icons_placed) +
                     " placed, icon number " + std::to_string(w.icon_number));
}

}  // namespace is::world
