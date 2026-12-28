// The visit seg16:0xcfe and its parts (visit.h). INSPACE.EXE addresses; the verdicts are
// work/analysis/m4/s3-visit-verify.md's, the Ghidra C and listings those of
// work/analysis/m4/s3-visit-packs/seg16_0xcfe.md and its siblings.
#include "world/visit.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "base/text.h"
#include "briefing/briefing.h"
#include "briefing/lang_format.h"
#include "gfx/pad.h"
#include "world/ambulance.h"
#include "world/design_words.h"
#include "world/record_checks.h"
#include "world/world.h"

namespace is::world {

using briefing::FArg;

VisitLayout visit_layout(int W, int client_h, int play_h) {
    VisitLayout l;
    const int H = client_h;  // DGROUP:0x10 [BYTES seg16:0x1fbc seg16:0x1ff5]
    l.W = W;
    l.H = H;
    // seg15:0x482e's pad from the play height DGROUP:0x90ec and the client height (gfx/pad.h
    // pad_geometry: k = trunc(lo16(4·play_h)/3) - 1100, width k/36 + 164, the column k/30 + 80,
    // the vanishing point's y DGROUP:0x3ca2; the desk's values, src/desk/desk.cpp step 2) [BYTES
    // seg15:0x483d-0x4975].
    const gfx::PadGeometry pg = gfx::pad_geometry(play_h, client_h);
    l.pad_w = pg.pw;
    l.pad_c = pg.pc;
    l.vy = pg.vy;
    // seg16:0x1f78 (verified claim 47) [BYTES seg16:0x1f78-0x2142].
    l.panel_w = std::min<int>(260, idiv16(lo16(W - l.pad_w), 2) - 20);
    l.panel_h = 200;
    l.ry = std::min<int>(idiv16(lo16(2 * H), 5), H - 370) - (W > 700 ? 10 : 0);
    l.panel_bg_h = std::max<int>(idiv16(lo16(H), 2), 370);
    l.rx = std::min<int>(idiv16(lo16(W), 13) + idiv16(lo16(W), 2) + 90, W - l.panel_w);
    l.lx = std::max<int>(0, idiv16(lo16(W), 2) - idiv16(lo16(W), 13) - l.panel_w - 90);
    // seg16:0x27ea (verified claim 48): one dword write 0x000a000c [BYTES seg16:0x27f8-0x2815].
    l.mon_dx = 12;
    l.mon_dy = 10;
    l.mon_w = l.panel_w - 30;
    l.mon_h = l.panel_h - 36;
    return l;
}

VisitLayout visit_layout(int W, int H) { return visit_layout(W, H, H); }

std::int16_t visit_strip_shift(const World& w) {
    // mov cl, byte [0x959e]; imul si, [0x9646], 0x70; les bx, [0x1e30]; mov ax, es:[bx+si+0x22];
    // shl ax, 3; sar ax, cl [BYTES seg16:0xe54 seg16:0x2059-0x206f seg16:0x2615-0x262b]
    // The far pointer DGROUP:0x1e30 is pool 14's (DGROUP:0x1df8 + 4·14), read as such, not
    // through DGROUP:0x9324 (pitfalls.md "The ship pool is DGROUP:0x9324").
    constexpr int kPool14 = 14;
    const int cl = static_cast<std::uint8_t>(ambulance_state(w).pickup_size) & 0x1f;
    if (w.player < 0 || w.pools.records(kPool14) <= w.player) return 0;  // [DESIGN] storage bound
    return sar16(shl16(w.pools.rec(kPool14, w.player).size, 3), cl);
}

bool visit_pace_gate(const VisitState& v) { return v.left_on != 0 && v.left_mode == 1; }
bool visit_pace_slow(const VisitState& v) { return v.phase == 1 && v.descent == 0; }

namespace {

ShipRecord& served(VisitCtx& c) { return c.w.ship(c.w.served_ship); }
ShipRecord& player(VisitCtx& c) { return c.w.ship(c.w.player); }
std::int16_t dword(VisitCtx& c, int design, int off) { return c.ph.design_word(design, off); }
std::int16_t tank_of(VisitCtx& c, const ShipRecord& s) { return dword(c, s.design_index, desw::kTank); }
std::int16_t row_of(VisitCtx& c, const ShipRecord& s, int k) { return dword(c, s.design_index, desw::kLampRow + 2 * k); }

// seg10:0xa332(DGROUP:0x6db8, id, 1, args...).
void fmt(VisitCtx& c, int id, const std::vector<FArg>& args) {
    c.v.text.clear();
    briefing::lang_format_into(c.v.text, id, 1, args, [&c](int i) { return c.h.lang(i); });
}
// The %D arguments (pool 14, the served ship, type 1) with the name seg3:0x1542 gives.
std::vector<FArg> served_d(VisitCtx& c) {
    return {FArg(c.h.ship_name(c.w.served_ship)), FArg(static_cast<int>(c.w.served_ship)), FArg(1)};
}
// seg9:0x95f4(id): LoadString(DGROUP:0x9212, id, DGROUP:0x6db8, 0x5a) [BYTES seg9:0x95f4].
void load(VisitCtx& c, int id) {
    c.v.text = c.h.lang(id);
    if (c.v.text.size() > 0x59) c.v.text.resize(0x59);
}
// seg11:0x3fd4(text, 1): a ... z to upper case, but for the character after a '(', which keeps
// its case [BYTES seg16:0x101c-0x1022 seg11:0x40d4-0x40da].
void upper(std::string& t) { t = case_rule(std::move(t), 1); }
void bar_k(VisitCtx& c, int k, int v) {
    const VisitLayout& l = c.v.lay;
    c.scr.bar(l.bar_x(), l.bar_y(k), l.bar_w(), 10, v);
}

// seg16:0x64fa's tail: DGROUP:0x958a = ([bp-0x76] != 0) on every
// call (verified claim 75, CORRECTED: but the early return of seg16:0x6507-0x651a, DGROUP:0x13dc
// = 0 with DGROUP:0x9530 = 2, which the port's surface never meets [DESIGN]). [bp-0x76] starts
// at 0 and only seg16:0x6818 sets it, outside state 1 when DGROUP:0x9530 = 6, which only
// seg8:0x4671 and seg18:0x414a write, each beside the Inner Demon's seg18 code [OPEN M6], so the
// port's visit clears the flag [BYTES seg16:0x654c seg16:0x6804-0x6818 seg16:0x6897-0x68a5
// seg8:0x4671 seg18:0x414a].
void left_monitor_tail(VisitState& v) { v.clicked = 0; }

// seg16:0x2144 (VisitScreen::redraw) and its tail seg16:0x27d6-0x27de: seg16:0x64fa while
// DGROUP:0x952c != 0 (verified claim 73) [BYTES seg16:0x27d6 seg16:0x27db seg16:0x27de].
void redraw(VisitCtx& c) {
    VisitState& v = c.v;
    c.scr.redraw(v.lay, v.phase, v.saved_phase, v.left_on != 0);
    if (v.left_on != 0) left_monitor_tail(v);
}

}  // namespace

// seg16:0x1f78's state, called by seg15:0x374c(1) in state 6 (verified claim 70) [BYTES
// seg15:0x3859 seg16:0x2052 seg16:0x2056]: seg16:0x27ea stores
// DGROUP:0x952c = seg16:0x619e() when DGROUP:0x93a6 = 0 (verified claim 71) [BYTES
// seg16:0x2e26-0x2e31]; seg16:0x619e runs seg16:0x64c8 (DGROUP:0x9530 = 3), sets DGROUP:0x958a =
// 1 and returns 1 (verified claim 72) [BYTES seg16:0x630a seg16:0x630d seg16:0x6310]; the layout
// is phase 0's visit_layout and the drawing VisitScreen::descent_start's; seg16:0x2144's tail
// then clears DGROUP:0x958a (claim 73). Ctrl therefore counts at phase 0's frame and the
// sub-step 0 frames (seg16:0xd44) [BYTES seg16:0xd44-0xd5e].
void visit_panels(VisitCtx& c) {
    VisitState& v = c.v;
    if (v.demon == 0) {
        v.w959a = 0;      // [BYTES seg16:0x6303]
        v.left_mode = 3;  // seg16:0x64c8 [BYTES seg16:0x64d6]
        v.clicked = 1;    // [BYTES seg16:0x630d seg16:0x6310]
        v.left_on = 1;    // [BYTES seg16:0x2e31]
    }
    if (v.left_on != 0) left_monitor_tail(v);
}

namespace {

// seg15:0x374c(first) in state 6, the descent's step (core.md "The descent", steps 1-5,
// C050-C054; sound.md Catalogue "The descent", C052) [BYTES seg15:0x374c-0x3bf9].
// The drawing between the sound and the step is VisitScreen::descent_frame's. Every word is
// 16-bit signed, as the original's (ADR 0013 decision 7). The state-8 store DGROUP:0x92d8 = -1
// at the return [BYTES seg15:0x3bdf seg15:0x3be6] is the desk launch's, not the visit's.
int descent_step(VisitCtx& c, bool first) {
    VisitState& v = c.v;
    const bool slow = c.h.calibrate() < 0x514;  // Calibrate DGROUP:0x8ffc < 1300 [BYTES seg15:0x394f seg15:0x3b97]
    std::int16_t end = lo16(v.end_y), start = lo16(v.start_y), pos = lo16(v.pos10);
    if (first) {
        // 1. The end y = pad top DGROUP:0x3cb2 - s4 + pad height DGROUP:0x3c9a - 10, the start
        // y = end - 300 [BYTES seg15:0x385e seg15:0x386d seg15:0x3870].
        const std::int16_t pad_top = sub16(sub16(lo16(v.lay.H), lo16(v.lay.pad_c)), 0x34);
        end = sub16(add16(sub16(pad_top, lo16(v.s4)), lo16(v.lay.pad_c)), 10);
        start = sub16(end, 0x12c);
        // 2. The fast flag DGROUP:0x928 before the position store [BYTES seg15:0x3876 seg15:0x38d2].
        if (v.fast != 0) start = add16(end, 1);
        pos = mul16(start, 10);  // [BYTES seg15:0x38d7]
        v.flag = 0;              // DGROUP:0x17fc [BYTES seg15:0x38e1]
        v.flag_prev = 0;         // DGROUP:0x17f8 [BYTES seg15:0x38e4]
        v.speed = 150;           // DGROUP:0x17f6 [BYTES seg15:0x38f8]
    } else if (v.fast != 0) {    // 2. [BYTES seg15:0x3900 seg15:0x3907 seg15:0x390b seg15:0x3911]
        start = add16(end, 1);
        pos = mul16(start, 10);
    }
    // 3. The flag DGROUP:0x17fc [BYTES seg15:0x3914-0x3949].
    if (mul16(sub16(end, 10), 10) < pos)
        v.flag = 1;
    else if (mul16(sub16(end, 60), 10) < pos)
        v.flag = 0;
    else if (mul16(add16(start, 60), 10) < pos)
        v.flag = 1;
    // 4. The speed, so the first call's 150 never survives [BYTES seg15:0x394f-0x3982] (C050).
    std::int16_t sp = sub16(lo16(v.speed), slow ? 3 : 5);
    if (sp < 0x32) sp = 0x32;
    if (sp > 0x78) sp = 0x78;
    if (v.fast != 0) sp = 0;
    v.speed = sp;
    // The IGNITE sound on each change of the flag to 0 [BYTES seg15:0x3988-0x39a3] (C052).
    if (v.flag == 0 && v.flag != v.flag_prev) c.h.sound(0x20);
    v.flag_prev = v.flag;
    v.end_y = end;
    v.start_y = start;
    v.pos10 = pos;
    // The frame: the ship at y = DGROUP:0x17fa / 10, its source row DGROUP:0x3ce8 + 2·flag
    // [BYTES seg15:0x39d2 seg15:0x39d8 seg15:0x3b2b-0x3b31].
    c.scr.descent_frame(v.lay, idiv16(pos, 10), v.s4, v.flag);
    // 5. The step 2·speed / d, d = 5 (flag 0) or 3 (flag set), 6 and 4 at Calibrate >= 1300; the
    // return without a clamp [BYTES seg15:0x3b97-0x3bf1] (C053, C054).
    const std::int16_t d = v.flag == 0 ? static_cast<std::int16_t>(slow ? 5 : 6) : static_cast<std::int16_t>(slow ? 3 : 4);
    pos = add16(pos, idiv16(add16(sp, sp), d));
    v.pos10 = pos;
    return mul16(end, 10) < pos ? 1 : 0;
}

// seg15:0x3590, the descent of phase 1 [BYTES seg15:0x3590-0x374a] [OPEN: seg15:0x3caa,
// seg15:0x1eac and the palette ramps are summarised].
void descent(VisitCtx& c) {
    VisitState& v = c.v;
    switch (v.descent) {
    case 0:
        // seg15:0x3caa(0) returns 1 at once while DGROUP:0x928 is set (verified claim 14) [BYTES
        // seg15:0x35a6 seg15:0x3cb9-0x3cc3].
        if (v.fast == 0 && c.scr.incoming(0) == 0) return;
        // dword DGROUP:0x17f2 = 0 and DGROUP:0x92a2 = 1 [BYTES seg15:0x35c1-0x35c9]; seg15:0x1328(1),
        // seg15:0x1eac, the black screen (DGROUP:0x93a6 = 0), the fades (DGROUP:0x928 = 0) and ramps,
        // seg15:0x482e (the pad) and seg15:0x374c(1), whose return is dropped [BYTES seg15:0x36b9
        // seg15:0x36bc]; its seg16:0x1f78 opens the left monitor's record (visit_panels) [BYTES
        // seg15:0x3859].
        v.descent_due = 0;
        v.descent = 1;
        // seg16:0x2144's 120 calls of seg7:0x158e at the descent's first redraw, which flush every
        // entry effect still pending (their rand() draws, blits and sound 0x65), with DGROUP:0x93a6
        // = 0 [BYTES seg16:0x2764-0x2775]. The port makes them before the descent's
        // set-up: nothing between draws rand(), and their window blits are covered there by the
        // black screen (DGROUP:0x93a6 = 0 [BYTES seg15:0x35d8-0x35f3]) as the back buffer's whole
        // blit covers them in the original [DESIGN]. The demon's seg7:0x13b2 calls there
        // (seg16:0x2724-0x2762) are M6's.
        if (v.demon == 0)
            for (int i = 0; i < 120; ++i) c.h.entry_step();
        c.scr.descent_start(v.lay, v.demon == 0, v.fast == 0);
        visit_panels(c);
        descent_step(c, true);
        return;
    case 1:
        // seg15:0x374c(0) per frame while dword DGROUP:0x17f2 = 0; on its non-zero return sound 9
        // and DGROUP:0x17f2 = DGROUP:0x1e50 + 1000 (verified claim 16) [BYTES seg15:0x36c3-0x36ef];
        // then DGROUP:0x92a2 = 2 on the frame that sees DGROUP:0x17f2 < DGROUP:0x1e50, unsigned
        // (verified claim 17) [BYTES seg15:0x36f5-0x370a]. Ctrl does not count meanwhile
        // (DGROUP:0x92a2 = 1) [BYTES seg16:0xd57].
        if (v.descent_due == 0) {
            if (descent_step(c, false) != 0) {
                c.h.sound(9);
                v.descent_due = c.h.now() + 1000;
            }
        } else if (deadline_passed(v.descent_due, c.h.now())) {  // `ja` waits [BYTES seg16:0x11c6 seg16:0x1460]
            v.descent = 2;
        }
        return;
    default:
        // Sub-step 2 in state 6: DGROUP:0x914a += 1, so phase 2's handler first runs two frames
        // after the one that set DGROUP:0x92a2 = 2 (verified claim 18, CORRECTED) [BYTES
        // seg15:0x3710-0x3717]. core-0007 and core-0008 hear phase 2's 0x14 46-51 ms after
        // DGROUP:0x92a2 = 2, three to four 72 Hz frames, where the port's two give 27 ms [OPEN: a
        // relay trace counting seg7:0x2206's calls between the two in a paced visit settles
        // whether the oracle ran extra frames or slower ones].
        ++v.phase;
        return;
    }
}

// Phase 0's seg15:0x302e [BYTES seg15:0x302e-0x358d] (s3-visit.md 2.1, s6-scene.md section 2).
void landing(VisitCtx& c) {
    VisitState& v = c.v;
    c.h.sound(0x6e);  // seg10:0x744c(0x6e) [BYTES seg15:0x3071]
    std::string slow;
    const int cal = c.h.calibrate();
    if (v.demon == 0 && (cal < 850 || (cal < 1600 && c.h.depth() < 8)))
        slow = (v.lay.W > 700 ? c.h.lang(2137) : std::string()) + c.h.lang(2138);
    // The scene unless DGROUP:0x928 (verified claims 55-56). The jet's words DGROUP:0x92d6 =
    // trunc(22·H/100), DGROUP:0x92d8 = H - 10 and, with the scene, DGROUP:0x92de = out +6 and
    // DGROUP:0x92d6 = out +0xa - 0x28 are the screen's, which alone reads them (hud/visit_win32.h
    // VisitGdi end_y / start_y / clip_bottom) [BYTES seg15:0x314b-0x318f seg15:0x3192-0x3199
    // seg15:0x3248-0x325a seg15:0x34f9].
    (void)c.scr.landing_scene(v.lay, slow, v.demon == 0, v.fast == 0);
    v.descent = 0;  // [BYTES seg15:0x354b]
    // seg15:0x3caa(1) with its sound 0x1c [BYTES seg15:0x3cc6-0x3d5a]; it
    // returns 1 at once, before its sound 0x1c and its set-up, while the fast flag DGROUP:0x928 is
    // set (Ctrl at this frame, or DGROUP:0x8f70 > 1) (s6-pacing.md section 10, verified claims
    // 14-15) [BYTES seg15:0x3551-0x3554 seg15:0x3cb9-0x3cc3 seg15:0x3cf9].
    if (v.fast == 0) {
        c.h.sound(0x1c);
        c.scr.incoming(1);
    }
}

// The repair step of phases 24 and 29 for system k: below 100 and with a lamp row, old = sys;
// sys += 1, then += 1 again when old < 101 (else 100), so an odd value ends at 101 (ADR 0014
// decision 6) [BYTES seg16:0x14f0-0x1543 seg16:0x1630-0x1672].
bool repair_step(VisitCtx& c, int k) {
    ShipRecord& S = served(c);
    std::int16_t& sys = system_word(S, k);
    if (!(sys < 100 && row_of(c, S, k) != -1)) return false;
    const std::int16_t old = sys;
    sys = add16(sys, 1);
    if (old < 0x65)
        sys = add16(sys, 1);
    else
        sys = 100;
    bar_k(c, k, sys);
    return true;
}

}  // namespace

// ---- seg16:0x2e3c(init, blank) ---------------------------------------------------------------------
void visit_type(VisitCtx& c, int init, int blank) {
    VisitState& v = c.v;
    const VisitLayout& l = v.lay;
    const int L = l.L(), T = l.T();
    const int h = l.W < 700 ? 12 : l.W < 860 ? 13
                                             : 14;  // [BYTES seg16:0x2e4b-0x2e69] (verified claim 11)
    if (init != 0) {
        // [BYTES seg16:0x2e79-0x2ecb] (verified claim 9). The CRT flash seg15:0x84b0(x, y) plays
        // seg10:0x754a(0x14, x, y, 4) before it draws, outside state 0's step 7 (shell.md "CRT
        // flash"; the oracle plays 0x14 1.02 s after sound 9 in every visit, amb.md D5) [BYTES
        // seg15:0x84b0 seg15:0x84d5] [ORACLE core-0003].
        const int fx = idiv16(lo16(l.mon_w), 2) + L + 3, fy = idiv16(lo16(l.mon_h), 2) + T + 3;
        c.h.sound_at(0x14, fx, fy, 4);
        c.scr.flash(fx, fy);
        v.index = 0;
        v.lines = 0;
        v.pen_x = L + 8;
        v.pen_y = T + 7;
        v.type_due = c.h.now() + 500;
        return;
    }
    if (v.type_due > c.h.now()) return;  // `ja` exits while the deadline is later (verified claim 10)
    v.type_due = c.h.now() + 40;
    c.scr.monitor_begin(h);
    const int right = L + l.mon_w + 3;  // DGROUP:0x6e18 + 0x6e14 + 0x3d48 + 3
    const int bottom = T + l.mon_h;     // DGROUP:0x6e1a + 0x6e16 + 0x3d4a
    const auto scroll = [&] {
        c.scr.scroll_up(L + 6, T + 7, L + l.mon_w + 3, T + l.mon_h + 3, 12);  // 12 x 1 px
        v.cur_y -= 12;
    };
    for (int n = 4; n > 0; --n) {  // [bp-0x16] = 4 [BYTES seg16:0x31a5]
        const std::size_t ix = static_cast<std::size_t>(v.index);
        const char ch = ix < v.text.size() ? v.text[ix] : '\0';
        bool wrap = false;
        if (ch == ' ') {
            // The word after the space up to its terminator (' ', NUL or CR), measured with the
            // buffer's first byte, which the original never writes; the port takes a space for
            // it [DESIGN ADR 0016 decision 1: the natural width, "the space before the word"].
            // The count includes the terminator: margin 22 for a word of at most 4 letters, else
            // 9 (verified claim 16) [BYTES seg16:0x31b5-0x3257 seg16:0x2f82-0x2f93].
            std::string word;
            std::size_t j = ix + 1;
            for (; j < v.text.size(); ++j) {
                const char d = v.text[j];
                if (d == ' ' || d == '\r') break;
                word += d;
            }
            const int count = static_cast<int>(word.size()) + 1;
            const int ext = c.scr.text_extent(" " + word);
            const int margin = count <= 5 ? 22 : 9;
            if (right - margin < v.pen_x + ext) wrap = true;
        }
        if (ch == '\0' || wrap) {
            // A new line ends the call [BYTES seg16:0x2f98-0x304a] (verified claims 13-14).
            v.pen_x = L + 8;
            if (ch == '\0') {
                ++v.phase;  // [BYTES seg16:0x2fbf]
                v.index = 0;
            }
            ++v.lines;
            if (bottom - 13 <= v.pen_y)
                scroll();
            else
                v.pen_y += 12;
            c.scr.monitor_end();
            return;
        }
        if (v.lines != 0 || v.index != 0) c.scr.black(v.cur_x + 2, v.cur_y, 6, 10);  // [BYTES seg16:0x305d]
        if (v.index == 0 && blank != 0) {  // the blank line first (verified claim 15)
            ++v.lines;
            if (v.lines >= 9)
                scroll();
            else
                v.pen_y += 12;
        }
        c.scr.glyph(v.pen_x, v.pen_y, ch);  // TextOut [BYTES seg16:0x310f]
        v.pen_x += c.scr.text_extent(std::string(1, ch));
        c.scr.block(v.pen_x + 2, v.pen_y, 6, 10, 0x0000FF80);  // the cursor [BYTES seg16:0x313d-0x316b]
        v.cur_x = v.pen_x;
        v.cur_y = v.pen_y;
        ++v.index;
        c.h.sound_at(0x2b, 0, 0, 0);  // a click per character (verified claim 12) [BYTES seg16:0x318f]
    }
    c.scr.monitor_end();
}

// ---- seg15:0x4c76(first, down) in state 6 ----------------------------------------------------------
void visit_pad(VisitCtx& c, int first, int down) {
    VisitState& v = c.v;
    if (first != 0) {
        if (down == 0 && c.s.new_body != 0) {
            // DeleteObject of DGROUP:0x92b0 ... 0x92b4, seg15:0x2a08 (the ship of INI MainShip,
            // the new body) and a 2000 ms busy-wait (verified claim 33) [BYTES seg15:0x4c8b-0x4ce7].
            c.scr.rebuild_ship();
            c.h.busy_wait(2000);
        }
    }
    // s4 from the body image DGROUP:0x92b0 on every call, not phase 0's roster s4
    // [BYTES seg15:0x4cec-0x4d1c seg15:0x4dab-0x4db1].
    const int s4 = c.scr.pad_s4(v.s4);
    v.pad_max = add16(lo16(s4), 0x3e);  // [bp-0x26] [BYTES seg15:0x4dab-0x4db1]
    if (first != 0) {
        c.h.sound(5);  // [BYTES seg15:0x4dbd]
        if (down != 0) v.pad_off = 0;  // [BYTES seg15:0x4dd1]
    }
    // The blit at the current offset, then the update, on first calls too
    // (s6-pad-verify.md claim 60) [BYTES seg15:0x51ed-0x520d seg15:0x5212-0x5238].
    c.scr.pad_move(v.lay, first, down, v.pad_off, s4);
    // (verified claim 32) [BYTES seg15:0x5238-0x52d8]
    if (down != 0) {
        if (v.pad_off >= v.pad_max)
            ++v.phase;
        else
            v.pad_off = std::min(v.pad_max, v.pad_off + 2);
    } else {
        if (v.pad_off > 5)
            v.pad_off = std::max(5, v.pad_off - 2);
        else
            ++v.phase;  // in state 6 (state 0 is the desk's)
    }
}

// ---- seg16:0x638a ------------------------------------------------------------------------------------
void visit_click(VisitCtx& c, int x, int y, int esc) {
    VisitState& v = c.v;
    // Nothing unless a player game with the left monitor's record (verified claim 50).
    if (!c.player_game || v.left_on == 0) return;
    v.clicked = 1;  // DGROUP:0x958a on every call past the guard [BYTES seg16:0x638a-0x64c6]
    const VisitLayout& l = v.lay;
    // DGROUP:0x6e08, the left monitor's rectangle (lx + 15, T + 3, + mon_w, + mon_h).
    const int ml = l.lx + 15, mt = l.ry + l.mon_dy + 3;
    bool hit = false;
    if (esc != 0)
        hit = v.left_mode != 1;  // the hit flag without a PtInRect test [BYTES seg16:0x63c1]
    else
        hit = x >= ml && x < ml + l.mon_w && y >= mt && y < mt + l.mon_h;
    if (!hit) {
        if (v.left_mode == 1) {  // outside the full-screen subgame: back to the visit
            v.left_mode = 4;
            v.phase = v.saved_phase;
            c.h.todo("the Inner Demon subgame's end (M6)", "seg18:0xc5c");
        }
        return;
    }
    if (c.h.limited()) {
        c.h.limited_edition_box();  // seg16:0x68d6(DGROUP:0x9532, 2322, -1) [BYTES seg16:0x640c-0x6423]
        return;
    }
    if (v.left_mode == 3 || v.left_mode == 4) {
        v.saved_phase = v.phase;
        v.phase = -1;
        v.left_mode = 1;
        c.h.demon_click();  // the subgame full-screen (M6)
    }
}

// ---- seg16:0x872 ------------------------------------------------------------------------------
namespace {
// The visit's routing of ambulance.h ambulance_repairs_done, the one port of seg16:0x872:
// seg16:0x3784 through the visit's PurchaseHost, seg3:0x6ec through its
// VisitHost [DESIGN].
class VisitAmbulanceHost final : public AmbulanceHost {
public:
    explicit VisitAmbulanceHost(VisitCtx& c) : c_(c) {}
    void purchases(int ship, int mode) override {
        PurchaseCtx p{c_.w, c_.s, c_.W, c_.ph, c_.player_game, c_.restored, c_.plus};
        apply_purchases(p, ship, mode);
    }
    void message(int recipient, int pool, int rec, int code) override {
        (void)pool, (void)rec;  // (7, 0) [BYTES seg16:0x889-0x893]
        c_.h.message(recipient, code);
    }
    void todo(const std::string& what, const char* address) override { c_.h.todo(what, address); }

private:
    VisitCtx& c_;
};
}  // namespace

void visit_purchases(VisitCtx& c) {
    VisitAmbulanceHost h(c);
    AmbulanceCtx a{c.w, ambulance_state(c.w), c.h.now(), h};
    // seg16:0x3784(DGROUP:0x952e, 0), seg3:0x6ec(..., 0x54) [BYTES seg16:0x87e-0x893]; the
    // purchases' end writes the dword DGROUP:0x9e5b = 1 (DGROUP:0x9e5d = 0) into the Shop, the
    // one store the ambulance's words refer to (ambulance.h) [BYTES seg16:0x3b07].
    ambulance_repairs_done(a);
}

// ---- phase 64's free spot ------------------------------------------------------------------------
void visit_free_spot(VisitCtx& c, std::int16_t& x, std::int16_t& y) {
    World& w = c.w;
    for (;;) {
        // SetRect(x - 800, y - 1200, x + 2240, y + 1200), 16-bit [BYTES seg16:0x1c56-0x1c7c].
        const Rect16 r = rect16(x - 800, y - 0x4b0, x + 0x8c0, y + 0x4b0);
        bool good = true;
        for (int p = 0; p <= w.roles.ships && good; ++p) {
            if (p == 7) continue;
            for (int k = 0; k < w.pools.in_use(p) && k < w.pools.records(p); ++k) {
                if (p == w.roles.ships && k == w.served_ship) continue;
                const ObjectRecord& o = w.pools.rec(p, k);
                // The bounds tests sit inside the record loop (s3-visit.md 1.8) [BYTES
                // seg16:0x1c84-0x1cf7].
                if (pt_in_rect(r, o.x, o.y) || x < 0x410 || y < 0x2d0 ||
                    x > (kWorldCells - 0x82) * 8 || y > (kWorldCells - 0x5a) * 8) {
                    good = false;
                    break;
                }
            }
        }
        if (good) return;
        x = add16(x, lo16((c.h.rand() % 0x96 + 100) * 8));  // [BYTES seg16:0x1d0a]
        y = add16(y, lo16((c.h.rand() % 0x96 + 100) * 8));  // [BYTES seg16:0x1d1e]
        if (x > kWorldCells * 8) x = 0;  // DGROUP:0x5a0 · 8 [BYTES seg16:0x1d2a-0x1d44]
        if (y > kWorldCells * 8) y = 0;
    }
}

// ---- the phases of seg16:0xcfe ------------------------------------------------------------------
namespace {

// The steps of visit() below. A step that returns bool returns whether the phase ends with
// seg16:0x17f5's phase++; one that serves several phases switches on DGROUP:0x914a again. `S` is the
// served ship's record and `now` the pass's tick, both read at visit()'s entry.

// Phase 0: the visit's words, the layout and the landing scene [BYTES seg16:0xd77-0xdb6] (verified
// claims 4-5).
void begin_landing(VisitCtx& c) {
    VisitState& v = c.v;
    c.h.enter_calls();  // seg10:0xa856, seg11:0x2f0 (and the scene's own calls)
    if (v.demon != 0)
        v.w959a = 1;
    else
        v.w9662 = 0;
    v.left_on = v.demon != 0 ? 1 : 0;
    {
        // s4 of the player's roster record (bytes +0x7a, +0x7b) [BYTES seg16:0xdc1-0xdea].
        const ShipRecord& P = player(c);
        const int a = static_cast<std::int8_t>(c.ph.roster_byte(P.roster_index, rosw::kSize));
        const int b = static_cast<std::int8_t>(c.ph.roster_byte(P.roster_index, rosw::kGap));
        v.s4 = mul16(add16(lo16(a), idiv16(lo16(b - 6), 2)), 4);
    }
    {
        // The width DGROUP:0x90ea, the client height DGROUP:0x10 and the play height
        // DGROUP:0x90ec [BYTES seg16:0x1fbc seg16:0x1ff5 seg15:0x483d].
        const int ch = c.h.client_height();
        v.lay = visit_layout(c.w.W, ch > 0 ? ch : c.w.H, c.w.H);
    }
    landing(c);  // seg15:0x302e
    if (c.w.served_ship == c.w.player) {
        c.w.scores_due = 0;  // [BYTES seg16:0xdae]
        c.w.wave_end_due = 0;  // [BYTES seg16:0xdb2]
    }
    // DGROUP:0x952c keeps phase 0's value until seg15:0x374c(1)'s seg16:0x1f78 opens the left
    // monitor's record (descent, visit_panels), so Ctrl counts at this frame and at the
    // sub-step 0 frames (s6-pacing.md plan item 4) [BYTES seg16:0xd83-0xd90 seg15:0x3859
    // seg16:0x2e31].
}

// Phases 2, 4 and 6: the ship is on the pad; the texts for its landing, its shape and what it needs.
bool report_condition(VisitCtx& c, ShipRecord& S) {
    VisitState& v = c.v;
    Shop& s = c.s;
    bool advance = true;
    switch (v.phase) {
    case 2: {  // [BYTES seg16:0xdc1-0xf55] (verified claims 7-8)
        const int x = idiv16(lo16(v.lay.W), 2) - idiv16(lo16(v.s4), 2);
        const int sh = visit_strip_shift(c.w);  // DGROUP:0x959e, the pickup's Size [BYTES seg16:0xe54]
        c.scr.ship_on_pad(v.lay, x, v.end_y + 2, v.s4, sh);
        v.strip_saved = true;
        fmt(c, 1184, served_d(c));  // "%D HAS LANDED.."
        visit_type(c, 1, 0);
        break;
    }
    case 4: {  // the shape line [BYTES seg16:0xf5b-0x104e] (verified claims 17-18)
        int mean = 0;  // [bp-0xa]: never set on the DGROUP:0x93a6 path [OPEN: uninitialised]
        if (v.demon == 0) {
            const int n = row_of(c, S, 3) == -1 ? 3 : 4;
            std::int16_t sum = 0;
            for (int k = 0; k < n; ++k) sum = add16(sum, system_word(S, k));
            mean = idiv16(sum, static_cast<std::int16_t>(n));
            if (s.alive == 0) {
                fmt(c, 2021, {FArg(c.h.pilot())});  // "YOU'RE DEAD, %s"
            } else {
                const int id = mean >= 0x47 ? 311 : mean >= 0x2e ? 312
                                                : mean >= 0x1c   ? 313
                                                                 : 314;
                fmt(c, 1183, {FArg(id), FArg(c.h.pilot())});  // "YOU'RE IN %S SHAPE, %s"
            }
        } else {
            fmt(c, 2020, {FArg(c.h.pilot())});  // "WELL DONE, %s"
        }
        upper(v.text);
        v.text += (mean > 0x1b && s.alive != 0) ? ". " : "!";  // DGROUP:0x9ee, DGROUP:0x1124
        break;
    }
    case 6: {  // "%S REQUIRED" [BYTES seg16:0x1051-0x1112] (verified claim 19)
        if (v.demon != 0) {
            v.tick_due = 0;
            v.phase = 60;  // [BYTES seg16:0x1ac7] (verified claim 20)
            advance = false;
            break;
        }
        std::int16_t sum = 0;
        for (int k = 0; k < 3; ++k) sum = add16(sum, system_word(S, k));
        const std::int16_t m3 = idiv16(sum, 3);
        const std::int16_t tank = tank_of(c, S);
        int id = 0;
        if (S.fuel < idiv16(tank, 5)) {
            id = 1177;  // REFUELING
        } else if (m3 < 50) {
            id = 2516;  // BASIC REPAIRS
        } else if (row_of(c, S, 3) == -1 || system_word(S, 3) > 0x31) {
            if (idiv16(tank, 2) <= S.fuel) {
                v.phase = 8;
                advance = false;
                break;
            }
            id = 1177;
        } else {
            id = 2517;  // WING REPAIR
        }
        fmt(c, 1157, {FArg(id)});
        v.text += ". ";  // DGROUP:0x9ee
        break;
    }
    default: advance = false; break;
    }
    return advance;
}

// Phases 8, 10, 11 and 13: the ship's resources go to its credit.
bool transfer_resources(VisitCtx& c, ShipRecord& S, std::uint32_t now) {
    VisitState& v = c.v;
    Shop& s = c.s;
    bool advance = true;
    switch (v.phase) {
    case 8:  // [BYTES seg16:0x1115-0x116d] (verified claim 21)
        ++v.phase;
        if (S.resources < 1)
            fmt(c, 2527, served_d(c));  // "%D HAS NO RESOURCES..."
        else
            fmt(c, 1173, {FArg(briefing::hundredths_text(S.resources, 2))});  // seg6:0x1010(res, 100, 2)
        advance = false;
        break;
    case 10:  // [BYTES seg16:0x1170-0x11bb] (verified claims 22-23)
        c.h.sound(0x6e);
        {  // the lift words and DGROUP:0x111e (ambulance.h AmbulanceState) [BYTES seg16:0x1178]
            AmbulanceState& a = ambulance_state(c.w);
            a.lift_step = -1;  // DGROUP:0x9e41
            a.spin = 50;       // DGROUP:0x9e43
            a.frame = 5;       // DGROUP:0x9e45
            a.lift = 15;       // DGROUP:0x9e47
            a.busy = 0;        // DGROUP:0x111e
        }
        v.transfer_due = now + 0x9c4;  // 2500 ms
        s.weapons = static_cast<std::int8_t>(S.slots);  // DGROUP:0x958e
        if (S.resources < 1) {
            v.phase = 13;
            advance = false;
        }
        break;
    case 11:  // [BYTES seg16:0x11be-0x11e9] (verified claim 24)
        if (deadline_passed(v.transfer_due, now)) {
            ++v.phase;
            v.transfer_due = now + 1000;
            load(c, 1174);  // "TRANSFER COMPLETE. "
        }
        advance = false;
        break;
    case 13:  // credit += resources [BYTES seg16:0x11ec-0x122f]
        set_credit(S, credit_of(S) + S.resources);
        S.resources = 0;
        fmt(c, 1158, {FArg(briefing::hundredths_text(credit_of(S), 2))});  // seg6:0xf54(credit, 100, 2)
        break;
    default: advance = false; break;
    }
    return advance;
}

// Phase 15: the dialog or the body chooser [BYTES seg16:0x1232-0x142d] (verified claims 25-30).
bool choose_options(VisitCtx& c, ShipRecord& S) {
    VisitState& v = c.v;
    Shop& s = c.s;
    bool advance = true;
    if (s.dlg == 0) {
        c.h.busy_wait(1300);  // only when DGROUP:0x9532 = 0 (verified claim 25, CORRECTED)
        const VisitLayout& l = v.lay;
        c.scr.save_monitor(l.L() + 7, l.T() + 7, l.mon_w - 4, l.mon_h - 4);
        v.monitor_saved = true;
        if (c.player_game) c.h.sound(0x13);
        const ShipRecord& P = player(c);
        v.wings_refit = (P.has_pull_off_wings == 0 || (P.wing0 != 0 && P.wing1 != 0)) ? 0 : 1;
        if (v.left_mode == 1) v.left_mode = 4;
        if (s.alive == 0) {
            s.dlg = 1;  // blocks re-entry
            c.h.body_chooser();  // seg10:0x82a2(6); its result is never read (verified claim 28)
            s.unify = s.double_guns = s.wing = s.refuel = s.basic = 0;
            s.bought.fill(0);
            s.sold.fill(0);
            s.new_body = 1;
            s.cost = 600;
            for (int k = 0; k < 4; ++k) {
                if (row_of(c, S, k) != -1) {
                    system_word(S, k) = 100;  // [BYTES seg16:0x13d0]
                    bar_k(c, k, 100);
                }
            }
            s.dlg = 0;
        } else {
            c.h.options_dialog();  // DialogBox(0xc2) [BYTES seg16:0x1339-0x1344]
            if (!c.player_game) {
                PurchaseCtx p{c.w, c.s, c.W, c.ph, c.player_game, c.restored, c.plus};
                computer_shop(p, c.w.player, 0);  // seg16:0x3b18(player, 0)
            }
        }
        redraw(c);  // seg16:0x2144
    }
    if (s.new_body == 0) {
        v.phase = 22;
        advance = false;
    } else {
        load(c, 866);  // "LOADING NEW BODY..."
    }
    return advance;
}

// Phases 22, 24 to 27, 29 and 31: the basic repairs, then the wing repair with the pad down and up.
bool repair_ship(VisitCtx& c, std::uint32_t now) {
    VisitState& v = c.v;
    Shop& s = c.s;
    bool advance = true;
    switch (v.phase) {
    case 22:  // [BYTES seg16:0x1435-0x1459]
        if (s.basic == 0) {
            v.phase = 25;
            advance = false;
            break;
        }
        fmt(c, 1175, {FArg(2516)});  // "BASIC REPAIRS IN PROGRESS.."
        break;
    case 24: {  // basic repairs every 50 ms [BYTES seg16:0x145c-0x1547] (verified claim 34)
        if (!deadline_passed(v.tick_due, now)) {
            advance = false;
            break;
        }
        for (int k = 0; k < 3; ++k) c.ph.set_roster_byte(c.w.player_roster, rosw::kSystems + k, 100);  // DGROUP:0x931c's record
        v.tick_due = now + 0x32;
        bool done = true;
        for (int k = 0; k < 3; ++k)
            if (repair_step(c, k)) done = false;
        advance = done;
        break;
    }
    case 25: {  // the wing set-up [BYTES seg16:0x154a-0x15e0] (verified claim 35)
        if (s.wing == 0) {
            v.phase = 31;
            advance = false;
            break;
        }
        fmt(c, 1175, {FArg(2517)});  // "WING REPAIR IN PROGRESS.."
        ShipRecord& P = player(c);
        P.wing1 = 1;
        P.wing0 = 1;
        const int r = c.w.player_roster;
        c.ph.set_roster_byte(r, rosw::kWing1, 1);
        c.ph.set_roster_byte(r, rosw::kWing0, c.ph.roster_byte(r, rosw::kWing1));
        P.barrels = P.guns;
        c.ph.set_roster_byte(r, rosw::kBarrels, static_cast<std::uint8_t>(P.guns));
        if (P.barrels == 2) {
            P.barrel1_alive = 1;
            P.barrel0_alive = 1;
        }
        c.ph.set_roster_byte(r, rosw::kWings, 100);
        break;
    }
    case 26:  // [BYTES seg16:0x15e3] (verified claim 36)
        visit_type(c, 0, s.basic == 0 ? 1 : 0);
        advance = false;
        break;
    case 27:  // [BYTES seg16:0x15f0] (verified claim 31)
        if (v.wings_refit == 0) {
            v.phase += 2;
            advance = false;
            break;
        }
        visit_pad(c, 1, 1);
        break;
    case 29: {  // the wing repair every 50 ms [BYTES seg16:0x161a-0x16e2]
        if (!deadline_passed(v.tick_due, now)) {
            advance = false;
            break;
        }
        c.ph.set_roster_byte(c.w.player_roster, rosw::kWings, 100);
        v.tick_due = now + 0x32;
        if (repair_step(c, 3)) {
            advance = false;
            break;
        }
        if (v.wings_refit == 0) {
            v.phase += 2;
            advance = false;
            break;
        }
        visit_pad(c, 1, 0);
        break;
    }
    case 31:  // [BYTES seg16:0x16ea-0x170b]
        if (!s.any_repair()) {
            v.phase = 33;
            advance = false;
            break;
        }
        load(c, 1154);  // "REPAIRS COMPLETE."
        break;
    default: advance = false; break;
    }
    return advance;
}

// Phases 33, 35 and 36: the refuel.
bool refuel_ship(VisitCtx& c, ShipRecord& S, std::uint32_t now) {
    VisitState& v = c.v;
    Shop& s = c.s;
    bool advance = true;
    switch (v.phase) {
    case 33:  // [BYTES seg16:0x171c-0x1745]
        if (s.refuel == 0) {
            v.phase = 38;
            advance = false;
            break;
        }
        fmt(c, 2540, served_d(c));  // "REFUELING %D..."
        break;
    case 35: {  // the refuel every 50 ms, to the PLAYER's tank [BYTES seg16:0x1748-0x17f1]
        if (!deadline_passed(v.tick_due, now)) {
            advance = false;
            break;
        }
        v.tick_due = now + 0x32;
        const std::int16_t tank = tank_of(c, player(c));
        bool done = true;
        if (S.fuel < tank) {
            const std::int16_t f = add16(S.fuel, 0x10);
            S.fuel = f < tank ? f : tank;
            const std::int16_t ptank = tank_of(c, player(c));
            const int g = ptank != 0 ? div32(static_cast<std::int32_t>(player(c).fuel) * 100, ptank) : 0;
            bar_k(c, 4, g);  // the bar at y offset 0x7a [BYTES seg16:0x17ad]
            done = false;
        }
        advance = done;
        break;
    }
    case 36:  // "REFUEL COMPLETE." (verified claim 38) [BYTES seg16:0x17fc]
        fmt(c, 1176, {FArg(1)});
        break;
    default: advance = false; break;
    }
    return advance;
}

// Phases 38, 40, 41 and 43 to 47: the double guns, the unified forces and the powerups.
bool install_upgrades(VisitCtx& c) {
    VisitState& v = c.v;
    Shop& s = c.s;
    bool advance = true;
    switch (v.phase) {
    case 38:  // (verified claim 39, CORRECTED) [BYTES seg16:0x1806-0x1875]
        v.weapon = 1;
        v.blank_w = 1;
        if (s.double_guns == 0) {
            v.phase = 41;
            advance = false;
            break;
        }
        fmt(c, 1185, {FArg(1)});  // "INSTALLING DOUBLE GUNS"
        v.text += "...";          // DGROUP:0x111a
        v.blank_w = 0;
        break;
    case 40:  // busy 800 ms, no pump [BYTES seg16:0x1831-0x1850]
        c.h.busy_wait(800);
        break;
    case 41:  // [BYTES seg16:0x1852-0x187e]
        if (s.unify == 0) {
            v.phase = 44;
            advance = false;
            break;
        }
        load(c, 1971);  // "UNIFYING FORCES"
        v.text += "...";
        v.blank_w = 0;
        break;
    case 43:  // sound 0x22 and the pump for 800 ms (verified claim 40) [BYTES seg16:0x1881-0x18af]
        c.h.sound(0x22);
        c.h.pump_wait(800);
        break;
    case 44:  // [BYTES seg16:0x18b2]
        v.blank_p = 1;
        v.power = 0;
        break;
    case 45:  // (verified claim 41) [BYTES seg16:0x18c1-0x18eb]
        if (s.powerup[static_cast<std::size_t>(v.power)] == 0) {
            if (v.power != 5)
                ++v.power;
            else
                v.phase = 48;
            advance = false;
            break;
        }
        fmt(c, 1972, {FArg(1973 + v.power)});  // "POWERUP %S..."
        break;
    case 46:
        visit_type(c, 0, v.blank_p);
        advance = false;
        break;
    case 47:  // [BYTES seg16:0x18f5-0x1932]
        v.blank_p = 0;
        c.h.pump_wait(800);
        if (v.power < 5) {
            ++v.power;
            v.phase = 45;
            advance = false;
        }
        break;
    default: advance = false; break;
    }
    return advance;
}

// Phases 48 to 53: the sold weapons are unloaded, then the bought ones loaded.
bool exchange_weapons(VisitCtx& c) {
    VisitState& v = c.v;
    Shop& s = c.s;
    bool advance = true;
    switch (v.phase) {
    case 48:  // [BYTES seg16:0x1935-0x1953]
        if (s.sold[static_cast<std::size_t>(v.weapon)] == 0) {
            v.phase = 50;
            advance = false;
            break;
        }
        fmt(c, 1199, {FArg(186 + v.weapon)});  // "UNLOADING %S..."
        break;
    case 49:
    case 52:  // [BYTES seg16:0x19ff-0x1a12]
        visit_type(c, 0, v.blank_w);
        v.blank_w = 0;
        advance = false;
        break;
    case 50:  // [BYTES seg16:0x1956-0x1998]
        if (v.weapon > 25) {
            ++v.phase;
            v.weapon = 1;
        } else {
            if (s.sold[static_cast<std::size_t>(v.weapon)] != 0) c.h.busy_wait(800);
            ++v.weapon;
            v.phase = 48;
        }
        advance = false;
        break;
    case 51: {  // (verified claim 42) [BYTES seg16:0x199b-0x19fc]
        if (s.bought[static_cast<std::size_t>(v.weapon)] == 0) {
            v.phase = 53;
            advance = false;
            break;
        }
        bool owned = false;
        for (int j = 0; j < 10; ++j)
            if (static_cast<std::int8_t>(player(c).weapon[static_cast<std::size_t>(j)]) == v.weapon) owned = true;
        fmt(c, owned ? 1182 : 1181, {FArg(186 + v.weapon)});  // "RELOADING / LOADING %S..."
        break;
    }
    case 53:  // [BYTES seg16:0x1a15-0x1a52]
        if (v.weapon < 26) {
            if (s.bought[static_cast<std::size_t>(v.weapon)] != 0) c.h.busy_wait(800);
            ++v.weapon;
            v.phase = 51;
            advance = false;
        }
        break;
    default: advance = false; break;
    }
    return advance;
}

// Phases 54, 56, 58 and 59: the value of the sales, the cost and the charge.
bool settle_account(VisitCtx& c, ShipRecord& S) {
    VisitState& v = c.v;
    Shop& s = c.s;
    bool advance = true;
    switch (v.phase) {
    case 54:  // [BYTES seg16:0x1a55-0x1a84]
        if (s.sold_total == 0) {
            v.phase = 56;
            advance = false;
            break;
        }
        fmt(c, 1159, {FArg(briefing::hundredths_text(s.sold_total, 2))});
        break;
    case 56:  // [BYTES seg16:0x1a87-0x1ab6]
        if (s.cost == 0) {
            v.phase = 58;
            advance = false;
            break;
        }
        fmt(c, 1179, {FArg(briefing::hundredths_text(s.cost, 2))});
        break;
    case 58: {  // the charge, no floor [BYTES seg16:0x1ab9-0x1afd]
        if (s.cost == 0 && s.sold_total == 0) {
            v.tick_due = 0;
            v.phase = 60;
            advance = false;
            break;
        }
        // credit -= (int32)cost - (int32)sold_total, 32-bit [BYTES seg16:0x1a87 seg16:0x1aa0]
        const std::int32_t d = static_cast<std::int32_t>(s.cost) - static_cast<std::int32_t>(s.sold_total);
        set_credit(S, static_cast<std::int32_t>(static_cast<std::uint32_t>(credit_of(S)) - static_cast<std::uint32_t>(d)));
        s.cost = 0;
        fmt(c, 1158, {FArg(briefing::hundredths_text(credit_of(S), 2))});
        break;
    }
    case 59:  // [BYTES seg16:0x1b00-0x1b14]
        visit_type(c, 0, 0);
        v.tick_due = 0;
        advance = false;
        break;
    default: advance = false; break;
    }
    return advance;
}

// Phases 60, 61 and 63: the pause after the last text, then the launch.
bool launch_ship(VisitCtx& c, std::uint32_t now) {
    VisitState& v = c.v;
    bool advance = true;
    switch (v.phase) {
    case 60:  // two clocks: armed from GetCurrentTime, tested on DGROUP:0x1e50 (verified claim 43)
        if (v.tick_due == 0) {
            v.tick_due = c.h.current_time() + (v.demon != 0 ? 6000 : 1000);
            advance = false;
        } else if (!deadline_passed(v.tick_due, now)) {
            advance = false;
        }
        break;
    case 61:  // (verified claim 34) [BYTES seg16:0x1b55-0x1b7c]
        load(c, v.demon != 0 ? 2022 : 1180);  // "PREPARE FOR LAUNCH"
        v.text += "...";                      // DGROUP:0x111a
        // seg15:0xcb0 in state 6: 0x6e, desk step 5, 0x4b, 1550 ms of seg10:0x740c, DGROUP:0x92d8
        // = DGROUP:0x92d6 and DGROUP:0x92d6 = 10 (Desk::enter_visit) [BYTES seg16:0x1b77].
        c.h.launch_enter(v.lay, v.end_y);
        break;
    case 63:  // seg15:0x10be, steps 5-9 of the desk machine (Desk::frame in state 6); step 9
        // raises DGROUP:0x914a itself and the case adds nothing (verified claims 39-40) [BYTES
        // seg16:0x1b7f seg16:0x1b84 seg15:0x12e5-0x12ec].
        if (c.h.launch_frame()) ++v.phase;
        advance = false;
        break;
    default: advance = false; break;
    }
    return advance;
}

// Phase 64: the hand-back to the wave [BYTES seg16:0x1b87-0x1e5c] (verified claims 44-45).
void hand_back(VisitCtx& c, std::uint32_t now) {
    VisitState& v = c.v;
    c.scr.black_screen();
    c.scr.free_scene();  // seg15:0x1328(0), seg16:0x1f24
    c.h.palette_back();  // seg10:0x6dd4(0), seg10:0x6e76(8, 0)
    c.h.set_state(v.demon != 0 ? 9 : 1);
    v.left_on = 0;  // seg16:0x631c: the left monitor's record freed, DGROUP:0x9530 = 2
    v.left_mode = 2;
    v.fast = 0;
    v.monitor_saved = v.strip_saved = false;
    if (v.demon == 1) {
        // The Inner Demon's exit (M6): seg10:0xa90c, DGROUP:0x92be = 0, seg16:0x7210(1) and the
        // tail through seg16:0x11e8, without DGROUP:0x6da8, the free spot, seg16:0x872 or
        // seg11:0xafe (verified claim 55, CORRECTED) [BYTES seg16:0x1bdf-0x1bf8 seg16:0x11e8].
        c.h.todo("phase 64's Inner Demon exit (M6)", "seg16:0x1bdf");
        c.h.recreate_dcs();
        c.h.demon_end();  // DGROUP:0x92be = 0, seg16:0x7210(1)
        return;
    }
    ambulance_state(c.w).dist = 1200;  // DGROUP:0x9e4b [BYTES seg16:0x1bfb]
    ObjectRecord& so = c.w.ship_object(c.w.served_ship);
    ObjectRecord& amb = c.w.pools.rec(kPool7, 0);
    so.state = 1;   // [BYTES seg16:0x1bfb]
    amb.state = 1;  // [BYTES seg16:0x1c05]
    ambulance_state(c.w).reentry_due = now + 3000u;  // dword DGROUP:0x6da8, the re-entry deadline [BYTES seg16:0x1c0f]
    c.h.recreate_dcs();  // seg10:0xa90c
    if (v.w9662 != 0) c.h.seg18_7b2();  // with DGROUP:0x92e4 = 1 around it
    std::int16_t x = amb.x, y = amb.y;
    visit_free_spot(c, x, y);
    so.x = amb.x = x;
    so.y = amb.y = y;
    std::int16_t sx = 0, sy = 0;
    c.h.to_screen(x, y, sx, sy);  // seg8:0x29ea
    so.scr_x = amb.scr_x = sx;
    so.scr_y = amb.scr_y = sy;
    so.x = add16(so.x, 8);          // [BYTES seg16:0x1dd6]
    so.scr_x = add16(so.scr_x, 1);  // [BYTES seg16:0x1de4]
    c.h.watch_windows(2);  // seg13:0x65f2(2)
    if (c.player_game) c.h.cursor_home();
    c.h.music_back();      // DGROUP:0x73e = 0; seg10:0x7480(1 or 2, 1)
    visit_purchases(c);    // seg16:0x872
    c.h.repaint_wave();    // seg11:0xafe
}

}  // namespace

// ---- the entry and seg16:0xcfe -------------------------------------------------------------------
void visit_begin(VisitCtx& c) {
    c.v.phase = 0;  // DGROUP:0x914a = 0 [BYTES seg7:0x600]
    visit(c, 1);    // seg16:0xcfe(1) [BYTES seg7:0x608]
}

void visit(VisitCtx& c, int repaint) {
    VisitState& v = c.v;
    Shop& s = c.s;
    // [BYTES seg16:0xd0d-0xd37] (verified claim 2)
    if (repaint != 0) {
        if ((v.phase > 0 || v.phase == -1) && (v.phase >= 2 || v.descent >= 1))
            redraw(c);  // seg16:0x2144
        return;
    }
    if (s.dlg != 0) return;  // DGROUP:0x9532 (verified claim 1) [BYTES seg16:0xd3b-0xd40]
    // [BYTES seg16:0xd44-0xd6b] (verified claim 3)
    if (c.h.ctrl_held() && v.left_on == 0 && v.descent != 1) v.fast = 1;
    if (c.h.quick_intro() > 1) v.fast = 1;
    const std::uint32_t now = c.h.now();
    ShipRecord& S = served(c);
    bool advance = true;  // the cases that `break` reach seg16:0x17f5: phase++
    switch (v.phase) {
    case 0:
        begin_landing(c);
        break;
    case 1:  // seg15:0x3590 [BYTES seg16:0xdb9]
        descent(c);
        advance = false;
        break;
    case 2:
    case 4:
    case 6:
        advance = report_condition(c, S);
        break;
    case 3:
    case 7:
    case 12:
    case 14:
    case 32:
    case 37:  // [BYTES seg16:0x170e]
        visit_type(c, 0, 0);
        advance = false;
        break;
        // clang-format off
    case 5: case 9: case 16: case 23: case 34: case 39: case 42: case 55: case 57: case 62:
        // clang-format on
        visit_type(c, 0, 1);  // a blank line first [BYTES seg16:0x1430]
        advance = false;
        break;
    case 8:
    case 10:
    case 11:
    case 13:
        advance = transfer_resources(c, S, now);
        break;
    case 15:
        advance = choose_options(c, S);
        break;
    case 17: visit_pad(c, 1, 1); break;                      // [BYTES seg16:0x15f7]
    case 18:
    case 28:
        visit_pad(c, 0, 1);
        advance = false;
        break;  // [BYTES seg16:0x160e]
    case 19: break;                                          // [BYTES seg16:0x17f5]
    case 20:
        visit_pad(c, 1, 0);
        break;                      // [BYTES seg16:0x16e0]
    // clang-format off
    case 21: case 30: visit_pad(c, 0, 0); advance = false; break;  // [BYTES seg16:0x16e5]
    case 22: case 24: case 25: case 26: case 27: case 29: case 31:
    // clang-format on
        advance = repair_ship(c, now);
        break;
    case 33:
    case 35:
    case 36:
        advance = refuel_ship(c, S, now);
        break;
        // clang-format off
    case 38: case 40: case 41: case 43: case 44: case 45: case 46: case 47:
        // clang-format on
        advance = install_upgrades(c);
        break;
    case 48:
    case 49:
    case 50:
    case 51:
    case 52:
    case 53:
        advance = exchange_weapons(c);
        break;
    case 54:
    case 56:
    case 58:
    case 59:
        advance = settle_account(c, S);
        break;
    case 60:
    case 61:
    case 63:
        advance = launch_ship(c, now);
        break;
    case 64:
        hand_back(c, now);
        advance = false;
        break;
    default:
        advance = false;
        break;
    }
    if (advance) ++v.phase;  // seg16:0x17f5
    // The tail [BYTES seg16:0x1ef0]: the left monitor while clicked, paused or in the Inner Demon
    // visit; dwords DGROUP:0x5a8 and DGROUP:0x1e68 += 1 (the frame counters; the port's frame
    // count is the World's) [OPEN: DGROUP:0x5a8].
    if (v.clicked != 0 || v.phase == -1 || (v.demon != 0 && v.phase >= 2)) {
        c.w.frames += 1;
        c.scr.left_monitor(v.lay, c.h.limited());  // seg16:0x64fa [BYTES seg16:0x1f17]
        left_monitor_tail(v);
    }
}

}  // namespace is::world
