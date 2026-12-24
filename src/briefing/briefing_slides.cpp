// The briefing's picture phases: the slide-in seg17:0x1b3e with its constants per kind, the race
// seg17:0x13ca and the defenders seg17:0x193c (briefing.h). Portable.
#include "briefing/briefing.h"

#include "base/text.h"
#include "world/effects.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace is::briefing {

int slide_in_frames(int kind) {
    switch (kind) {
    case 3: return 0x96;
    case 7: return 0xbe;
    case 8: return 0x70;
    case 9: return 0x66;
    default: return 0;
    }
}

SlideKind slide_kind(int kind) {
    // The cells and gutters are the pool records' words +0x22 and +0x24, which the wave set-up
    // fills (M3). Kind 7's 40 and 6 are the logo strip's (start-0001); the others are the
    // port's stand-ins for the placeholder [OPEN: seg17:0x1c2e seg17:0x1c54].
    switch (kind) {
    case 3: return {kSlotRocks, 0x96, 0x12, 0x2c, 40, 6};
    case 7: return {kSlotStrip, 0xbe, 0x0a, 0x28, 40, 6};
    // Kind 8: 0x70 frames and 0x10 cells (a/2 runs through the 16 headings); the slot, the base
    // and the cell and gutter are the record DGROUP:0x946e's (hazard_slide_kind) [BYTES
    // seg17:0x1be9-0x1c10]. An empty slot is the cache's DC 0, which draws nothing.
    case 8: {
        SlideKind k{-1, 0x70, 0x10, 0, 0, 0};
        k.stand_in = false;
        return k;
    }
    // Kind 9, the viruses' page: slot 0x16 (DGROUP:0x3a14, IGRAPHIC #340's nine cells at 5 + 42k,
    // seg10:0x58ce) and pool-9 record 0's cell 38 and gutter 4 at Size 1 (virus_cell,
    // virus_gutter), so each frame stretches a 38 x 38 window at 4 + 42·(a/2) with the cell's black
    // column and row at its top-left [BYTES seg17:0x1bd3-0x1be7 seg17:0x1c1e-0x1c58
    // seg17:0x1ca3-0x1cde] (M5 stage 5, track PICTURES).
    case 9: return {kSlotViruses, 0x66, 0x09, 0x26, 38, 4};
    default: return {};
    }
}

int defender_cell(int size_level) { return (14 << size_level) >> 1; }   // [BYTES seg10:0xd31-0xd3e]
int defender_gutter(int size_level) { return (2 << size_level) >> 1; }  // [BYTES seg10:0xd41-0xd4e]
int virus_cell(int size_level) { return (38 << size_level) >> 1; }      // [BYTES seg10:0x11ec-0x11ff]
int virus_gutter(int size_level) { return (4 << size_level) >> 1; }     // [BYTES seg10:0x1211-0x121c]

Colour defenders_page_brush(int t) {
    // t < 25 ? t : 49 - t, `cdq; idiv 5`, the word DGROUP:0x5780 + 2n [BYTES seg17:0x1a48-0x1a69]
    const int m = t < 0x19 ? t : 0x31 - t;
    const int n = m / 5;
    if (n < 0 || n > 4) return world::kEffectBrushColours[10];
    return world::kEffectBrushColours[static_cast<std::size_t>(10 + n)];
}

void Briefing::slide_draw(const SlideKind& k, int x, int y, int sz, int sx, int sy, int sw) {
    if (c_.has_slot(k.slot)) {
        c_.slot_blit(k.slot, x, y, sz, sz, sx, sy, sw, sw);
    } else if (!k.stand_in && c_.ship_sheets_linked()) {
        // An empty slot of the program's image table: the StretchBlt from DC 0 draws nothing
        // [BYTES seg17:0x1cc5-0x1cde seg10:0x18d4-0x1908].
    } else {
        // The slot's picture comes with the wave set-up (M3): the destination's outline
        // [OPEN: seg17:0x1cde].
        c_.black(x, y, sz, sz);
        if (sz > 1) c_.rectangle(kPlaceholder, false, x, y, x + sz, y + sz);
    }
}

int Briefing::slide_in(int init, int kind) {
    // seg17:0x1b3e(init, kind) [BYTES seg17:0x1b3e-0x20f8]. x uses W = DGROUP:0x608c (the
    // play-area width), y the page DGROUP:0x6086 / DGROUP:0x608a.
    SlideKind k = slide_kind(kind);
    if (kind == 9) {  // pool-9 record 0's words at the wave's Size [BYTES seg17:0x1c2e seg17:0x1c54]
        k.cell = virus_cell(setup_.size_level);
        k.gutter = virus_gutter(setup_.size_level);
    }
    // Kind 8 reads the record DGROUP:0x946e's words on every call [BYTES seg17:0x1be9-0x1c58].
    if (kind == 8) k = hazard_slide_kind(setup_.hazards, hazard_rec_);
    const int W = setup_.W;
    const int T = box_.pt, Yb = box_.pb;
    if (init) {
        h_.sound(0x6e);  // seg10:0x744c(0x6e), (0x13) [BYTES seg17:0x1b84 seg17:0x1b8c]
        h_.sound(0x13);
        slide_end_ = 0;
        slide_step_ = 1;
        slide_cell_ = 1;
        slide_shift_ = 0;
    }
    if (slide_end_ != 0) return slide_end_ < now_ ? 1 : 0;  // [BYTES seg17:0x1ba4-0x1bb5]
    const int two = 2 * k.base;
    auto size_of = [&](int n) { return std::min(two, static_cast<int>(static_cast<std::int16_t>(k.base * n)) / 55); };
    if (sub() == 0) {
        // Growth [BYTES seg17:0x1c1e-0x1d4e].
        const int sz = size_of(slide_step_);
        if (sz < two) slide_shift_ = slide_step_;
        const int x = W / 2 - sz / 2 - slide_shift_ - 30;
        const int y = (T - Yb) / 2 - sz / 2 + Yb;
        slide_draw(k, x, y, sz, k.gutter + (k.gutter + k.cell) * (slide_cell_ / 2), k.gutter, k.cell);
        c_.black(x + sz, y, 2, sz);
        ++slide_step_;
        if (2 * k.cells <= ++slide_cell_) slide_cell_ = 0;
        if (k.frames < slide_step_) {
            set_sub(1);
            pages_ox_ = sz + x + 0x5a;
            pages_oy_ = y - 10;
            load_page(cur_phase_, cur_phase_, 5000);
        }
    } else if (sub() == 1) {
        // Page [BYTES seg17:0x1e2c-0x1f74]: kinds 8 and 9 keep turning.
        if (kind != 3 && kind != 7) {
            const int sz = size_of(slide_step_);
            if (sz < two) slide_shift_ = slide_step_;
            const int x = W / 2 - sz / 2 - slide_shift_ - 30;
            const int y = (T - Yb) / 2 - sz / 2 + Yb;
            slide_draw(k, x, y, sz, k.gutter + (k.gutter + k.cell) * (slide_cell_ / 2), k.gutter,
                       k.cell);
            c_.black(x + sz, y, 2, sz);
            if (2 * k.cells <= ++slide_cell_) slide_cell_ = 0;
        }
        const int r = pages_.step(now_, 0, 0, cur_phase_);
        if (r == 2) {
            h_.sound(0x15);  // seg10:0x744c(0x15)
            slide_step_ = prev_slide_step_ = 110;
            set_sub(2);
        }
        // r == 1 calls seg10:0x565a, the meal slot, which draws nothing [BYTES seg17:0x1f46].
    } else if (sub() == 2) {
        // Shrink [BYTES seg17:0x1f77-0x20da].
        const int sz = std::min(two, static_cast<int>(static_cast<std::int16_t>(k.base * prev_slide_step_)) / 55);
        if (sz < two) slide_shift_ = slide_step_;
        const int x = W / 2 - sz / 2 - slide_shift_ - 30;
        const int y = (T - Yb) / 2 - sz / 2 + Yb;
        slide_draw(k, x, y, sz, k.gutter - 2 + (k.gutter + k.cell) * (slide_cell_ / 2), k.gutter - 2,
                   k.cell + 4);
        c_.black(x - 4, y, 4, sz);
        c_.black(x - 10, y - 10, sz + 10, 10);
        prev_slide_step_ = slide_step_;
        slide_step_ -= 2;
        if (--slide_cell_ < 0) slide_cell_ = 2 * k.cells - 1;
        if (slide_step_ <= 8) {
            c_.black(x - 4, y - 4, sz + 8, sz + 8);
            slide_end_ = now_ + 1000;
        }
    }
    return 0;
}

int Briefing::race(int init) {
    // seg17:0x13ca, phase 2 [BYTES seg17:0x13ca seg17:0x144b seg17:0x5008 seg17:0x14fc
    // seg17:0x14d2].
    if (init) {
        race_end_ = 0;
        return 0;
    }
    if (sub() == 0) {
        set_sub(sub() + 1);
        // seg17:0x5008: string 0x2e4 + DGROUP:0x9322 (the race, M3: 0) [OPEN].
        h_.todo("briefing race: DGROUP:0x9322 and the race picture seg10:0x8b1c", "seg17:0x13ca");
        c_.text(Font{15, 10, 0}, 0x02FFD600, kTaLeft, box_.pr - 0x118, box_.pt + 20,
                h_.lang(0x2e4));
        const int side = box_.pb - box_.pt;
        c_.rectangle(kPlaceholder, false, box_.pl, box_.pt, box_.pl + side, box_.pt + side);
        pages_ox_ = box_.pr - 0x118;
        pages_oy_ = box_.pt + 0x36;
        load_page(cur_phase_, 402, 3000);
    } else if (sub() == 1) {
        if (pages_.step(now_, 0, 0, cur_phase_) == 2) set_sub(sub() + 1);
    } else {
        if (race_end_ == 0) race_end_ = now_ + 1000;
        else if (race_end_ < now_) return 1;
    }
    return 0;
}

int Briefing::defenders(int init) {
    // seg17:0x193c, phase 7 (M5 stage 5, track PICTURES: read whole from the listing)
    // [BYTES seg17:0x193c-0x1b3c]. Every return 0 also clears DGROUP:0x9474, the help window's
    // instant-page flag [BYTES seg17:0x1958-0x195a], which the port's state 3 does not keep
    // (DGROUP:0x9460 = 0, the help window closed).
    if (init) {
        defenders_end_ = 0;  // [BYTES seg17:0x194f]
        return 0;
    }
    // seg17:0x55e2(-1): 12530 "Defenders" through seg11:0x3fd4(buf, 1), Arial 15 x 10 weight 0,
    // 0x020080FF, background 0, TRANSPARENT, TA_LEFT at (DGROUP:0x6084 + 40, DGROUP:0x6086 + 20)
    // [BYTES seg17:0x55ef-0x56ab] [BYTES ENG_LANG.DLL STRING 784] id 12530.
    auto label = [&] {
        c_.text(Font{15, 10, 0}, 0x020080FF, kTaLeft, box_.pl + 40, box_.pt + 20,
                case_rule(h_.lang(12530), 1));
    };
    // The pool-2 cell (pool-2 record 0's gutter and cell: heading 0, row 0, with the black column
    // and row of its border) stretched to 13 x 13 at (DGROUP:0x6088 / 2 - 200, DGROUP:0x5002 + 50)
    // with stretch mode 2, MERGECOPY and brush DGROUP:0x5780[n] [BYTES seg17:0x19c3-0x1a28
    // seg17:0x1a5b-0x1aca].
    auto picture = [&](int t) {
        const int g = defender_gutter(setup_.size_level), s = defender_cell(setup_.size_level);
        c_.slot_merge(kSlotDefenders, defenders_page_brush(t), 2, box_.pr / 2 - 200, pages_oy_ + 50, 13, 13, g, g,
                      s, s);
    };
    if (sub() == 0) {
        set_sub(1);                    // [BYTES seg17:0x1991]
        pages_ox_ = box_.pr - 0x140;   // DGROUP:0x5000 [BYTES seg17:0x1995-0x199b]
        pages_oy_ = box_.pt + 0x1e;    // DGROUP:0x5002 [BYTES seg17:0x199e-0x19a4]
        load_page(cur_phase_, cur_phase_, 4500);  // seg17:0x30b0(phase, 4500) [BYTES seg17:0x19a7-0x19b1]
        label();                       // [BYTES seg17:0x19b7-0x19ba]
        pulse_ = 0;                    // [BYTES seg17:0x19be-0x19c0]
        picture(0);                    // brush DGROUP:0x5780, n = 0 [BYTES seg17:0x19c7]
    } else if (sub() == 1) {
        label();                                  // [BYTES seg17:0x1a30-0x1a33]
        pulse_ = pulse_ + 1 > 49 ? 0 : pulse_ + 1;  // [BYTES seg17:0x1a37-0x1a42]
        picture(pulse_);                          // [BYTES seg17:0x1a48-0x1aca]
        if (pages_.step(now_, 0, 0, cur_phase_) == 2) set_sub(2);  // [BYTES seg17:0x1b03-0x1b1e]
    } else {
        // DGROUP:0x18b0 = now + 1000, then 1 once it is below now [BYTES seg17:0x1960-0x1976
        // seg17:0x1b25-0x1b2f].
        if (defenders_end_ == 0) defenders_end_ = now_ + 1000;
        else if (defenders_end_ < now_) return 1;
    }
    return 0;
}

}  // namespace is::briefing
