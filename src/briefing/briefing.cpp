// The briefing's box, bars and labels seg9:0x8934 and class Briefing's entry seg9:0x5cca, frame
// seg17:0x0, advance seg17:0x3b2, phase table, page loader seg17:0x30b0 with the pages' resource
// ids, and phase 1 seg17:0x600 (briefing.h). The other parts: briefing_texts.cpp,
// briefing_hazards.cpp, briefing_typers.cpp, briefing_slides.cpp and briefing_ship.cpp.
#include "briefing/briefing.h"

#include "intro/texts.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace is::briefing {

namespace {

// The two hazard phases, DGROUP:0x93aa = 8 (the class DGROUP:0x4ed4) and 9 (DGROUP:0x4ed6).
constexpr int kFirstHazardPhase = 8;

std::string cut_at_nul(const std::vector<std::uint8_t>& bytes, std::size_t max) {
    std::string s;
    for (std::size_t i = 0; i < bytes.size() && i < max; ++i) {
        if (bytes[i] == 0) break;
        s.push_back(static_cast<char>(bytes[i]));
    }
    return s;
}

}  // namespace

// ---- geometry

Box box_for(int W, int H) {
    // seg9:0x8943-0x8a25: bw and bh, then the corners with truncating halvings.
    const int bw = W < 640 ? W + 20 : std::min(W - 20, 620);
    const int bh = H < 440 ? H + 20 : std::min(H - 20, 460);
    Box b;
    b.L = W / 2 - bw / 2;
    b.R = b.L + bw;
    b.T = H / 2 - bh / 2;
    b.bottom = b.T + bh;
    b.Y = b.bottom - 180;  // with the unclamped T
    if (H > 400 && b.T < 15) b.T = 15;
    b.cL = b.L < 0 ? 0 : b.L;
    b.cR = W < b.R ? W : b.R;
    // seg9:0x8b85-0x8bb0: the page and the clip region.
    b.pl = b.L + 6;
    b.pr = b.R - 6;
    b.pt = b.T + 11;
    b.pb = b.Y + 9;
    return b;
}

std::vector<Bevel> box_bevels(const Box& b) {
    return {
        {2, b.L, b.T - 15, b.R, b.Y + 180},    // the frame
        {-1, b.cL, b.T - 15, b.cR, b.T + 10},  // the title bar
        {-1, b.cL, b.Y + 20, b.cR, b.Y + 40},  // the status bar
    };
}

std::vector<Label> box_labels(Strings& s, const Box& b, int wave, const std::string& directory,
                              int count) {
    // seg9:0x8a95-0x8b82; the formatter writes into a 120-byte buffer (bp - 0x7c).
    std::vector<Label> v;
    v.push_back({b.cL + 5, b.T - 13, 22, 10, kTaLeft, intro::replace_first_d(s.lang(2537), wave)});
    v.push_back({b.cR - 7, b.T - 6, 14, 0, kTaRight, s.lang(2268)});
    v.push_back({b.cL + 5, b.Y + 22, 15, 8, kTaLeft, directory.substr(0, 119)});
    if (count != 0) {
        std::string f = s.lang(2316);  // "%#"
        const auto a = f.find("%#");
        if (a != std::string::npos) f = f.substr(0, a) + count_text(s, count, 2515) + f.substr(a + 2);
        v.push_back({b.cR - 5, b.Y + 22, 15, 8, kTaRight, f});
    }
    return v;
}

// ---- drawing helpers

void draw_bevel(Canvas& c, int p, int l, int t, int r, int b) {
    const bool filled = p == -1;
    if (filled) p = 2;
    constexpr Colour kShade = 0x02808080, kLight = 0x02C0C0C0;
    constexpr Colour kBlackPen = 0x00000000, kWhitePen = 0x00FFFFFF;
    c.line(kShade, l, b, r, b);
    c.line(kShade, l + 1, b - 1, r - 1, b - 1);
    c.line(kShade, r - 1, b - 1, r - 1, t);
    c.line(kShade, l + p + 2, b - p - 3, l + p + 2, t + p + 2);
    c.line(kShade, l + p + 2, t + p + 2, r - p - 2, t + p + 2);
    if (p == 4) c.line(kShade, r, b, r, t);
    if (p != 4) c.line(kBlackPen, r, b, r, t);  // GetStockObject(BLACK_PEN)
    // GetStockObject(WHITE_PEN)
    c.line(kWhitePen, l + p + 2, b - p - 2, r - p - 2, b - p - 2);
    c.line(kWhitePen, r - p - 2, b - p - 2, r - p - 2, t + p + 1);
    c.line(kWhitePen, l, b, l, t);
    c.line(kWhitePen, l, t, r, t);
    c.line(kWhitePen, l + 1, b - 1, l + 1, t + 1);
    c.line(kWhitePen, l + 1, t + 1, r - 1, t + 1);
    // `p` nested Rectangles, NULL_BRUSH or LTGRAY_BRUSH for width -1.
    for (int i = 0; i < p; ++i) c.rectangle(kLight, filled, l + i + 2, t + i + 2, r - i - 1, b - i - 1);
    c.set_pixel(r, t, kShade);
    c.set_pixel(r - 1, t + 1, kLight);
    c.set_pixel(l, b, kLight);
    c.set_pixel(l + 1, b - 1, kLight);
}

void draw_label(Canvas& c, const Label& l) {
    const bool thirteen = l.height == 13;
    const Font f{thirteen ? 14 : l.height, l.width, 600};
    if (f.height > 13 && !thirteen) c.text(f, 0x02FFFFFF, l.align, l.x + 2, l.y + 2, l.text);
    c.text(f, 0x025A5A5A, l.align, l.x, l.y, l.text);
}

// ---- the briefing

int Briefing::enter(shell::GameState& s, const Setup& setup) {
    const int id = text_resource(setup.flags, wave_);
    std::string text;
    if (id != 0) {
        text = cut_at_nul(h_.page(id), 0xffff);
    } else {
        // seg9:0x91b0 reads the wave set-up's counts (Setup::generated, from the World)
        // and names a hazard slot's pool-8 record through %D type 8 (Setup::hazards).
        text = generated_text(h_, generated_plan(setup.generated), nullptr, &setup.hazards);
        if (text.size() > 1999) text.resize(1999);  // the 2000-byte block DGROUP:0x93a8
    }
    enter_text(s, setup, std::move(text));
    return id;
}

void Briefing::enter_text(shell::GameState& s, const Setup& setup, std::string text) {
    setup_ = setup;
    text_ = std::move(text);
    icons_left_ = 0;
    for (int k = 0; k < setup_.icons; ++k)
        if (k >= static_cast<int>(setup_.gone.size()) || !setup_.gone[k]) ++icons_left_;
    ++wave_;  // seg9:0x5fbf
    draw_box(s, 1);
}

void Briefing::draw_box(shell::GameState& s, int arg) {
    box_ = box_for(setup_.W, setup_.H);
    if (setup_.quick_intro == 0 && setup_.command_line == 0) {  // seg9:0x8a29 seg9:0x8a32
        for (const Bevel& b : box_bevels(box_)) draw_bevel(c_, b.width, b.l, b.t, b.r, b.b);
        for (const Label& l : box_labels(h_, box_, wave_, setup_.directory, setup_.icons))
            draw_label(c_, l);
    }
    typer_.set_text(text_);
    typer_.set_panel(box_.L, box_.Y, box_.R, box_.bottom, box_.pr);
    s.set_briefing_phase(0);  // seg9:0x8bcb
    run(s, arg == 0, 1);      // seg9:0x8bdc
}

void Briefing::repaint(shell::GameState& s) {
    if (s.briefing_phase() != shell::kBriefingLastPhase) draw_box(s, 0);
}

void Briefing::black_page() { c_.black(box_.pl, box_.pt, box_.pr - box_.pl, box_.pb - box_.pt); }

void Briefing::run(shell::GameState& s, int a, int b) {
    now_ = s.now();
    // Step 1 [BYTES seg17:0x14 seg17:0x1b seg17:0x29].
    if ((setup_.quick_intro != 0 || setup_.command_line != 0) &&
        s.briefing_phase() != shell::kBriefingLastPhase) {
        s.set_briefing_phase(shell::kBriefingLastPhase);
        return;
    }
    // Step 2 (DGROUP:0x946c, the ship index of phase 11, is not kept).
    bool space = false;
    if (s.briefing_skip() == -3) {  // only the help window sets -3 and -2
        black_page();
        h_.sound(0x6e);
        h_.todo("briefing ship page redraw seg17:0x20fa(1, 0, 1)", "seg17:0x20fa");
    }
    if (s.briefing_skip() == -2) advance(s);
    if (s.briefing_skip() == -1) {
        if (s.briefing_phase() == 11) {  // seg17:0x93-0x10b
            black_page();
            h_.sound(0x6e);
            // seg17:0x20fa(1, 1, 0): the next ship; past the last ship DGROUP:0x9316 it arms
            // DGROUP:0x18c2 = now + 100 and returns 1 [BYTES seg17:0x2283-0x22a4].
            const int r = ship(1, 1);
            if (s.briefing_skip() == -1) s.set_briefing_skip(0);
            if (r != 0) {
                s.set_briefing_phase(shell::kBriefingLastPhase);
                advance(s);
            }
        } else {
            space = true;
            b = 1;
            next_advance_ = now_ - 10;
        }
    }
    // Step 3.
    if (b != 0) {
        int r = 0;
        if (space) {
            r = typer_.step(now_, 0, 0);
        } else {
            typer_.step(now_, 1, a);
            r = a;
            if (s.briefing_phase() != 0) next_advance_ = now_ - 10;
        }
        if (r == 0) {
            if (a != 0 || space) {
                typer_.step(now_, 1, 1);
                typer_.step(now_, 0, 1);
                next_advance_ = now_ - 10;
            } else {
                s.set_briefing_phase(0);
            }
        }
    }
    // Step 4.
    const int done = typer_.step(now_, 0, 0);
    // Step 5.
    const int phase = s.briefing_phase();
    if (phase != 0) c_.clip(true, box_.pl, box_.pt, box_.pr, box_.pb);
    // Step 6.
    int adv = 0;
    if (phase == 0) {
        if (done != 0 && next_advance_ == 0) next_advance_ = now_ + 500;
    } else if (phase == shell::kBriefingLastPhase) {
        // seg17:0x332-0x343: DGROUP:0x5ac = now once, and seg17:0x6036.
        if (s.deadlines().briefing_end == 0) {
            s.deadlines().briefing_end = now_;
            // seg17:0x6036 only deletes the briefing's GDI objects and windows and sets
            // DGROUP:0x946c = -1 (shell.md "Clean-up"); the port's clip region and fonts are
            // released with the frame and the canvas, so nothing is left to do [BYTES
            // seg17:0x6036].
        }
        c_.clip(false, 0, 0, 0, 0);
        return;
    } else if (phase < shell::kBriefingLastPhase) {
        adv = routine(s, phase, 0);
    }
    // Step 7.
    if (next_advance_ != 0 && next_advance_ < now_) {
        next_advance_ = 0;
        adv = 1;
    }
    if (adv != 0) {
        s.set_briefing_phase(s.briefing_phase() + 1);
        advance(s);
    }
    // The original's frame DC is released after each pass; the port's surface DC lives on, so
    // the clip region goes with the frame [DESIGN].
    c_.clip(false, 0, 0, 0, 0);
}

void Briefing::advance(shell::GameState& s) {
    // seg17:0x3b2 [BYTES seg17:0x3bf seg17:0x3c7 seg17:0x3cd seg17:0x3d4 seg17:0x3db].
    h_.sound(0x6e);
    s.set_briefing_skip(0);
    if (s.briefing_phase() > 17 && world::player_flies(h_.play_mode())) s.set_briefing_phase(1);
    black_page();
    const int p = s.briefing_phase();
    if (p >= 1 && p <= 17) routine(s, p, 1);
}

int Briefing::held(int init, const char* what, const char* address) {
    // A phase whose drawing is open: the port logs it at its init and advances at the next
    // frame [DESIGN].
    if (init) {
        h_.todo(what, address);
        return 0;
    }
    return 1;
}

void Briefing::icon_label(int k, int x, int y) {
    // seg17:0xc2e(k, x, y): one line, CreateFont(12, 0, ...) "Arial" in 0x0200FF80,
    // TA_CENTER, at (x + 32, y + 68) [BYTES seg17:0xc3b-0xccc].
    if (k < 0 || k >= static_cast<int>(setup_.names.size())) return;
    std::string name = setup_.names[k];
    if (name.size() > 35) name.resize(35);  // the 35-byte record
    c_.text(Font{12, 0, 0}, 0x0200FF80, kTaCenter, x + 32, y + 68, name);
}

int Briefing::routine(shell::GameState& s, int p, int init) {
    // The 19-entry table seg17:0x355 (init 0) and the 17-entry table seg17:0x5d1 (init 1)
    // with DGROUP:0x9460 = 0. A failed condition returns 1 from the frame table (the phase
    // passes in the same frame) and nothing from the init table [BYTES seg17:0x1d5-0x379
    // seg17:0x3b2 seg17:0x5d1]. In state 3 the wave is at least 1, so phases 3 and 4 always
    // skip [BYTES seg9:0x5fbf].
    const WaveFlags& f = setup_.flags;
    const int skip = init ? 0 : 1;
    cur_phase_ = p;
    gs_ = &s;
    switch (p) {
    case 1: return phase1(s, init);
    case 2:
        if (f.race == 0) return skip;
        return race(init);
    case 3:
        if (wave_ != 0) return skip;
        return held(init, "briefing phase 3", "seg17:0xd22");
    case 4:
        if (wave_ != 0 || f.rocks_allocated == 0) return skip;
        return slide_in(init, 3);
    case 5:
        if (!(f.race == 0 && wave_ == 1)) return skip;
        return slide_in(init, 7);
    case 6:
        if (f.viruses_allocated == 0) return skip;
        return slide_in(init, 9);
    case 7:
        if (wave_ != 1 || f.defenders_allocated == 0) return skip;
        return defenders(init);
    case 8:  // the gun class DGROUP:0x4ed4 [BYTES seg17:0x279 seg17:0x4b9]
        if (f.guns_1 == 0) return skip;
        return hazards(0, init);
    case 9:  // the gun class DGROUP:0x4ed6 [BYTES seg17:0x280 seg17:0x4fa]
        if (f.guns_2 == 0) return skip;
        return hazards(1, init);
    case 11: return ship(init);
    default:  // 10 and 12-17: the help window's pages only
        return skip;
    }
}

int page_resource(int kind, int meal, int ship_page) {
    switch (kind) {
        // clang-format off
    case 2: case 8: case 9: case 11: case 12: case 16: case 402: return 0;  // [BYTES seg17:0x313a]
    // clang-format on
    default: break;
    }
    if (kind == 3) {
        switch (meal) {
        case 0: return 301;
        case 1: return 181;
        case 2: return 182;
        case 3: return 180;
        case 4: return 183;
        default: return 3;  // the id stays the kind
        }
    }
    if (kind < 110) {
        switch (kind) {
        case 15: return 320 + ship_page;
        case 17: return 137;
        case 4: return 302;
        case 5: return 303;
        case 7: return 305;
        case 6: return 304;
        default: return kind + 299;
        }
    }
    return kind;
}

bool page_wraps(int p) {
    return p == 2 || p == 3 || (p >= 8 && p <= 13) || (p >= 15 && p <= 17);
}

std::string Briefing::generated_page(int kind) const {
    if (kind == kFirstHazardPhase || kind == kFirstHazardPhase + 1)
        return hazard_page(kind - kFirstHazardPhase);  // seg17:0x7614(0) / (1) [BYTES seg17:0x3122-0x3169]
    if (kind == kCoursePageKind)
        return course_page_text(h_, setup_.race, setup_.hazards, {setup_.flags.guns_1, setup_.flags.guns_2});
    h_.todo("generated briefing page kind " + std::to_string(kind), "seg17:0x30b0");
    return {};
}

void Briefing::load_page(int phase, int kind, Tick hold) {
    // seg17:0x30b0(kind, hold): DGROUP:0x9214 (the meal) and DGROUP:0x9468 are not kept by
    // the port yet: 0.
    const int id = page_resource(kind, 0, 0);
    // The zero-filled 2000-byte block DGROUP:0x6078.
    std::string text = id == 0 ? generated_page(kind) : cut_at_nul(h_.page(id), 2000);
    pages_.set_page(std::move(text), page_wraps(phase), hold);
    pages_.set_origin(pages_ox_, pages_oy_, box_.pr);
    pages_.step(now_, 1, 0, phase);
}

int Briefing::phase1(shell::GameState& s, int init) {
    // seg17:0x600 [BYTES seg17:0x600-0xb71].
    const int b = setup_.size_level;
    const int o = (6 << b) >> 1;
    const int sz = (32 << b) >> 1;
    const int slot = this->slot();
    const int total = setup_.icons;  // DGROUP:0x91fe
    auto gone = [&](int k) {
        return k >= 0 && k < static_cast<int>(setup_.gone.size()) && setup_.gone[k];
    };
    const int L = box_.pl, R = box_.pr, T = box_.pt, Yb = box_.pb;
    if (init) {
        if (icons_left_ == 0) {
            phase1_end_ = now_ - 1;  // seg17:0x63f: the next frame ends the phase
            return 1;
        }
        phase1_end_ = 0;
        icon_size_ = 0;
        icon_index_ = 0;
        icon_place_ = 0;
        if (gone(0)) {
            do {
                ++icon_index_;
                if (!gone(icon_index_)) break;
            } while (icon_index_ < total);
        }
    }
    if (phase1_end_ != 0) return phase1_end_ < now_ ? 1 : 0;
    const int sub = s.briefing_skip();  // DGROUP:0x9462 is phase 1's sub-step
    if (sub == 0) {
        // Grow: one icon at a time, 4 to 64 px, centred at the page middle + 52.
        // (The "NO ICONS LEFT" branch for DGROUP:0x91fc = 0 runs only with the help window.)
        const int size = icon_size_ + 4;
        const int x = ((-L - (slot * icons_left_ - R)) / 2 - size / 2) + icon_place_ * slot + L + 32;
        const int y = ((T - Yb) / 2 - size / 2) + Yb + 52;
        c_.icon(x, y, size, size, (sz + o) * icon_index_ + o, o, sz, sz);
        icon_size_ += 3;
        if (icon_size_ == 12) h_.sound_at(0x13, x, y, 4);  // seg10:0x754a(0x13, x, y, 4) (M7)
        if (icon_size_ > 60) {
            icon_label(icon_index_, x, y);  // on the frame that draws size 64 [BYTES seg17:0x880]
            do {
                ++icon_index_;
                if (total <= icon_index_) break;
            } while (gone(icon_index_));
            ++icon_place_;
            icon_size_ = 0;
        }
        if (total <= icon_index_) {
            icon_size_ = 0;
            s.set_briefing_skip(sub + 1);
            pages_ox_ = (R - L) / 2 + L - 265;
            pages_oy_ = y - 106;
            load_page(s.briefing_phase(), s.briefing_phase(), wave_ == 0 ? 5000 : 3000);
        }
    } else if (sub == 1) {
        const int r = pages_.step(now_, 0, 0, s.briefing_phase());
        if (r == 1) {
            // seg9:0x6624 with the wave incremented (M3).
        } else if (r == 2) {
            icon_index_ = 0;
            s.set_briefing_skip(sub + 1);
            prev_icon_size_ = 60;
            icon_size_ = 60;
            h_.sound(0x13);  // seg10:0x754a [OPEN: its arguments]; played as seg10:0x744c (M7)
        }
    } else if (sub == 2) {
        // Shrink: by 4 px per frame, x from the previous size, y from the current one.
        const int base = (-L - (slot * total - R)) / 2;
        c_.icon((base - (prev_icon_size_ + 4) / 2) + icon_index_ * slot + L + 32,
                ((T - Yb) / 2 - (icon_size_ + 4) / 2) + Yb + 52, prev_icon_size_ + 4, prev_icon_size_ + 4,
                (sz + o) * icon_index_ + o - 2, o - 2, sz + 4, sz + 4);
        const int next = icon_size_ - 4;
        prev_icon_size_ = icon_size_;
        icon_size_ = next;
        if (next == 48) {
            h_.sound(0x6e);
            h_.sound(icon_index_ == 0 ? 0x15 : 0x13);
        }
        if (icon_size_ < 1) {
            c_.black(icon_index_ * slot + base + L - 6, (T - Yb) / 2 + Yb + 20, 76, slot);
            icon_size_ = 60;
            prev_icon_size_ = 60;
            ++icon_index_;
            if (total <= icon_index_) phase1_end_ = now_ + 1000;
        }
    }
    return 0;
}

}  // namespace is::briefing
