// seg13:0x59e8(pool, rec), "is this object shown in a display" (docs/re/hazards.md section 2.2,
// "seg13:0x59e8"; work/analysis/m5/s5-viruses.md claim 25). M5 stage 5, track PICTURES.
//
// The original is cdecl (`retf`, the caller's `add sp, 4`) with the pool at [bp+6] and the
// record at [bp+8], and returns 0 or 1 in AX [BYTES seg13:0x59e8-0x5a69]. Its three callers:
// - seg7:0x3a92, the icon dissolve seg7:0x3a42, pushes (0, i) for an off-screen icon
//   [BYTES seg7:0x3a8d-0x3a9c];
// - seg12:0x5510, the virus mover seg12:0x532c, pushes (9, i) for an off-screen virus
//   [BYTES seg12:0x550b-0x551a];
// - seg13:0x297, the ship mover seg13:0x0, pushes the literal 14 (not DGROUP:0x9324) and the
//   ship for an off-screen ship [BYTES seg13:0x291-0x29f].
//
// The routine reads only the words of TargetShownWords; the caller fills them from the HUD
// (hud::Info::mark(k), Host::info_mode(), icon_column_exists(), smart_exists(), watch_exists()).
// Portable, no Win32.
#pragma once

#include <cstdint>
#include <functional>

namespace is::world {

class World;

// The words seg13:0x59e8 reads.
struct TargetShownWords {
    bool icon_column = false;   // DGROUP:0x9458 != 0: the icon column window exists [BYTES seg13:0x59fb]
    bool smart_window = false;  // DGROUP:0x95fe != 0: the Smart watch window exists [BYTES seg13:0x5a0f]
    bool watch_window = false;  // DGROUP:0x95fc != 0: the window of direction mark 2 [BYTES seg13:0x5a3b]
    int info_mode = 1;          // DGROUP:0xa76: 2 shows mark 0's object, 3 mark 1's [BYTES seg13:0x5a21 seg13:0x5a2e]
    int ship_pool = 14;         // DGROUP:0x9324 [BYTES seg13:0x5a07]
    // The direction-mark table's object words DGROUP:0x6e54 + 0x1e·k (pool) and
    // DGROUP:0x6e52 + 0x1e·k (record), k = 0, 1, 2 [BYTES seg13:0x5a45-0x5a52].
    std::int16_t mark_pool[3] = {0, 0, 0};
    std::int16_t mark_rec[3] = {0, 0, 0};
};

// seg13:0x59e8(pool, rec) [BYTES seg13:0x59f5-0x5a61]:
//   pool == 0 and DGROUP:0x9458 != 0                     -> 1
//   pool == DGROUP:0x9324 and DGROUP:0x95fe != 0         -> 1
//   for k = 0, 1, 2: display k open (k = 0: DGROUP:0xa76 == 2; k = 1: DGROUP:0xa76 == 3;
//     k = 2: DGROUP:0x95fc != 0) and mark k's words == (pool, rec)  -> 1
//   otherwise 0.
// The compares are 16-bit word compares; `pool` and `rec` are taken as their low words.
bool target_shown(const TargetShownWords& s, int pool, int rec);

// The program's words, as the HUD keeps them (hud/hooks.cpp binds the source: the icon column,
// the Smart and watch windows, DGROUP:0xa76 and the three marks). The callers (the icon dissolve,
// the ship mover's body thrust, the virus mover) ask target_shown(w, pool, rec); without a source
// the answer is 0, the port's value before this stage [DESIGN].
using TargetShownSource = std::function<TargetShownWords()>;
void set_target_shown_source(World& w, TargetShownSource f);
bool target_shown(const World& w, int pool, int rec);

}  // namespace is::world
