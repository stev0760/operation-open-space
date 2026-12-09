// seg13:0x59e8, see target_shown.h. M5 stage 5, track PICTURES.
#include "world/target_shown.h"

#include <utility>

namespace is::world {

bool target_shown(const TargetShownWords& s, int pool, int rec) {
    const auto p = static_cast<std::int16_t>(pool);
    const auto r = static_cast<std::int16_t>(rec);
    // cmp [bp+6], 0; jne; cmp DGROUP:0x9458, 0; je -> return 1 [BYTES seg13:0x59f5-0x5a05]
    if (p == 0 && s.icon_column) return true;
    // cmp [bp+6], DGROUP:0x9324; jne; cmp DGROUP:0x95fe, 0; jne -> return 1 [BYTES seg13:0x5a07-0x5a14]
    if (p == static_cast<std::int16_t>(s.ship_pool) && s.smart_window) return true;
    // for k = 0 .. 2 [BYTES seg13:0x5a16-0x5a61]
    for (int k = 0; k < 3; ++k) {
        const bool open = (k == 0 && s.info_mode == 2) || (k == 1 && s.info_mode == 3) ||
                          (k == 2 && s.watch_window);
        if (!open) continue;
        // imul bx, k, 0x1e; cmp [bx + 0x6e54], pool; cmp [bx + 0x6e52], rec [BYTES seg13:0x5a42-0x5a56]
        if (s.mark_pool[k] == p && s.mark_rec[k] == r) return true;
    }
    return false;  // xor ax, ax [BYTES seg13:0x5a61]
}

namespace {
TargetShownSource g_source;
}  // namespace

void set_target_shown_source(TargetShownSource f) { g_source = std::move(f); }

bool target_shown(int pool, int rec) { return g_source ? target_shown(g_source(), pool, rec) : false; }

}  // namespace is::world
