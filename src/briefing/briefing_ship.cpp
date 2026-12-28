// The briefing's ship pages, phase 11 seg17:0x20fa: the figures and texts seg17:0x33ee, the rank
// seg17:0x4068, the flight and the labels seg17:0x4354 (briefing.h). Portable.
#include "briefing/briefing.h"

#include "base/arith16.h"
#include "briefing/lang_format.h"
#include "world/pilot.h"
#include "world/relations.h"
#include "world/world.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace is::briefing {

std::string hundredths_text(long v, int digits) {
    // [BYTES seg6:0xf54-0x100f seg6:0x1010-0x10a9]: the sign, seg6:0x10ce(v / 100) with its exact
    // digit count, ".", and seg6:0x10ce(v % 100) without padding, cut to `digits` characters.
    std::string t;
    if (v < 0) {
        t = "-";
        v = -v;
    }
    t += std::to_string(v / 100) + ".";
    std::string frac = std::to_string(v % 100);
    if (digits >= 0 && static_cast<int>(frac.size()) > digits) frac.resize(static_cast<std::size_t>(digits));
    return t + frac;
}

namespace {
// seg10:0xa332 over word arguments: the %< groups with their ", " and " AND" joins, %> , %S with
// its caret cut, %? and %N, as shell.md Formatter and Other directives give them (C073-C076).
std::string format_ids(Strings& s, const std::string& f, const std::vector<int>& args) {
    const std::vector<FArg> a(args.begin(), args.end());
    return lang_format(f, a, [&s](int id) { return s.lang(id); });
}
}  // namespace

int rank_string(int rating) {
    const auto r = static_cast<std::int16_t>(rating);
    if (r > 32600) return 709;
    if (r > 25000) return 710;
    // The words DGROUP:0x96a, 0x968, ... 0x956, each x 100 in a 16-bit imul [BYTES
    // seg17:0x40bf-0x41c1 DGROUP:0x956-0x96b].
    static constexpr int kBands[11] = {143, 114, 97, 80, 70, 63, 55, 48, 40, 34, 28};
    for (int k = 0; k < 11; ++k)
        if (r > kBands[k] * 100) return 711 + k;
    return 722;
}

std::string ship_sentence(Strings& s, bool player, int rank) {
    return format_ids(s, s.lang(3023), {player ? 1 : 0, player ? 0 : 1, rank});
}

std::vector<std::string> relation_lines(Strings& s, int to_allies, int to_enemies) {
    return {format_ids(s, s.lang(2528), {246 + to_allies, to_allies > 2 ? 1 : 0, 541, 542}),
            format_ids(s, s.lang(2524), {250 + to_enemies, to_enemies > 2 ? 1 : 0, 541, 542})};
}

std::string ship_page_text(Strings& s, int wave, const std::string& directory,
                           const ShipStats& st, int rank) {
    // 3035 through seg10:0xa332 with, in order [BYTES seg17:0x341c-0x347c]: max(wave, 1), the
    // directory, the score dword, the two counts with 2515, and seg6:0xf54(credit, 100, 2) and
    // seg6:0x1010(resources, 100, 2) as strings (shell.md Phase 11, Text).
    std::string out = lang_format(s.lang(3035),
                                  {FArg(std::max(wave, 1)), FArg(directory), FArg(st.score),
                                   FArg(st.captured), FArg(2515), FArg(st.destroyed), FArg(2515),
                                   FArg(hundredths_text(st.credit, 2)),
                                   FArg(hundredths_text(st.resources, 2))},
                                  [&s](int id) { return s.lang(id); });
    // seg17:0x42ea(1) twice: " " and "  " appended, the last two bytes overwritten by CR LF
    // [BYTES seg17:0x42ea DGROUP:0xbb5 DGROUP:0xbb7], then seg17:0x4068's sentence (lstrcat).
    out += " \r\n \r\n";
    out += ship_sentence(s, true, rank);
    return out;
}

bool ship_page_stats(world::World& w, int i, ShipStats& st, const std::function<std::string(int)>& lang,
                     const std::function<int(int)>& design_flags44) {
    if (i < 0 || i >= world::kShipCount || w.pools.records(w.roles.ships) <= i) return false;
    world::ShipRecord& s = w.ship(i);
    const world::ObjectRecord& o = w.ship_object(i);
    st.index = i;
    st.is_player = i == w.player;
    st.score = static_cast<long>(w.score);       // dword DGROUP:0x1e58
    st.captured = s.captured;                    // +0xd2
    st.destroyed = s.destroyed;                  // +0xd0
    st.credit = s.credit.get_signed();  // +0xdc
    st.resources = s.resources;                  // +0xce
    // seg17:0x4068: ship word +0x26 = 100 around seg13:0x33d6(ship) and restored [BYTES
    // seg17:0x407b-0x4096]; the records do not change during the briefing, so the port rates the
    // ship here [DESIGN, as player_stats].
    const std::int16_t saved = s.engine_health;
    s.engine_health = 100;
    st.rating = world::rate_ship(w, i);
    s.engine_health = saved;
    st.to_allies = s.allies;                   // DGROUP:0x70ed
    st.to_enemies = s.enemies;  // DGROUP:0x70ee
    st.sheet = s.sprite_slot;                  // ship word +0x50
    // size: roster byte +0x7a, or object +0x22 for +0xd6 = -1; cell and gap: object +0x22 / +0x24
    // [BYTES seg17:0x22b9-0x22e3 seg17:0x24ca-0x24e2].
    const world::RosterRecord* r = world::roster_of(w, i);
    st.size = r != nullptr ? static_cast<std::int8_t>(r->size) : o.size;
    st.cell = o.size;
    st.gap = o.gap;
    st.team = world::ship_team(w, i);
    st.player_team = world::ship_team(w, w.player);
    st.roster = s.roster_index >= 0;
    // The met byte is read only for +0xd6 >= 0 (below); a roster record the port lacks reads 0
    // [DESIGN ADR 0016 decision 2].
    st.met = r != nullptr ? static_cast<std::int8_t>(r->met) : 0;
    if (r == nullptr && st.roster) {
        static base::LogOnce once;
        world::guard_todo(once, "the briefing's roster record +0xd6 outside the roster: met reads 0", "seg17:0x349e");
    }
    st.team_view = world::team_word(w, st.team, st.player_team);
    st.view = world::relation(w, w.player, i);
    // seg3:0x1542(0, 14, i, buf, 3): v = a vowel first, g = 0 when design +0x44 has bit 0x20,
    // else 2; the article 2740 + v + g (2740 ... 2743 are all "THIS ") [BYTES seg3:0x15b7-0x15c6
    // seg3:0x1970-0x199f seg3:0x1a04-0x1a17]. The same rule as src/hud/activity.cpp object_name,
    // which the briefing cannot call (isbriefing does not link ishud) [DESIGN].
    const int n = s.design_index;
    const std::string name = n >= 0 && n < world::kShipCount ? w.design_names[static_cast<std::size_t>(n)] : std::string();
    const char c0 = name.empty() ? '\0' : name[0];
    const int v = (c0 == 'A' || c0 == 'E' || c0 == 'I' || c0 == 'O' || c0 == 'U' || c0 == 'a' || c0 == 'e' || c0 == 'i' ||
                   c0 == 'o' || c0 == 'u')
                      ? 1
                      : 0;
    const int g = ((design_flags44 ? design_flags44(n) : 0) & 0x20) != 0 ? 0 : 2;
    std::string article = lang ? lang(0xab4 + v + g) : std::string();
    if (article.size() > 0x27) article.resize(0x27);  // LoadString into the 40-byte [bp-0x34]
    st.this_name = article + name;
    return true;
}

namespace {
// The relation word of seg17:0x3560-0x3655: < -80 790 "DOESN'T LIKE", < 80 791 "IS NEUTRAL TO",
// else 792 "LIKES" (signed `jge`).
int relation_word(int v) {
    const auto x = static_cast<std::int16_t>(v);
    return x < -80 ? 0x316 : x < 80 ? 0x317
                                    : 0x318;
}
}  // namespace

std::string other_ship_text(Strings& s, const ShipStats& st, int rank) {
    const auto lang = [&s](int id) { return s.lang(id); };
    std::string out;
    const bool known = st.team != 7 && st.roster && static_cast<std::int8_t>(st.met) > 1;  // [BYTES seg17:0x349e-0x34c6]
    const FArg d = FArg(st.this_name);
    if (!known) {
        out = lang_format(s.lang(0x399), {d, FArg(0), FArg(0)}, lang);  // 921 with (14, s, 3) [BYTES seg17:0x3522-0x3534]
    } else {
        const int c = static_cast<std::int8_t>(st.met);  // [BYTES seg17:0x34c8-0x3518]
        out = lang_format(s.lang(0xbda),
                          {d, FArg(0), FArg(0), FArg(c < 4 ? 1 : 0), FArg(c == 2 ? 1 : 0), FArg(0x39a), FArg(0x39b),
                           FArg(c >= 4 ? 1 : 0), FArg(static_cast<std::int16_t>(c - 1))},
                          lang);
        // seg9:0x95ba(2046): LoadString into a 199-byte buffer, appended; then ". " [BYTES
        // seg17:0x353c-0x3578 seg9:0x95c8-0x95e8 DGROUP:0x9ee].
        out += s.lang(0x7fe) + ". ";
    }
    // [BYTES seg17:0x357d-0x3655]
    const int tf = st.team == st.player_team ? 0x319 : relation_word(st.team_view);
    const int yf = relation_word(st.view);
    const int same = yf == tf || (yf == 0x318 && tf == 0x319) ? 1 : 0;
    out += lang_format(s.lang(0x31a), {FArg(tf), FArg(same), FArg(0x800), FArg(0x31b), FArg(yf)}, lang);
    // seg17:0x4068(ship, buf), appended (the help window closed) [BYTES seg17:0x371d-0x3739].
    out += ship_sentence(s, false, rank);
    return out;
}

LabelLines other_ship_labels(Strings& s, const ShipStats& st) {
    const auto lang = [&s](int id) { return s.lang(id); };
    LabelLines l;
    const auto v = static_cast<std::int16_t>(st.view);
    const int id = v < -80 ? 0x245 : v < 80 ? 0x246
                                            : 0x247;  // 581 / 582 / 583
    l.colour = v < -80 ? 0x020080FF : v < 80 ? 0x02D2D2D2
                                             : 0x02FFAA00;
    l.line1 = lang_format(s.lang(0x9d9), {FArg(id)}, lang);  // 2521 "%S SHIP"
    l.line2 = lang_format(s.lang(0x9da), {FArg(0), FArg(1), FArg(st.team == st.player_team ? 1 : 0), FArg(0x20f), FArg(0x210)},
                          lang);  // 2522 with 527 "another" / 528 "your"
    return l;
}

std::string other_ship_line(Strings& s, const ShipStats& st) {
    std::string out;  // DGROUP:0xbb1 ""
    out += st.team == st.player_team ? s.lang(0x147) : st.this_name;  // seg9:0x9580(327) / seg3:0x1542(0, 14, s, buf, 3)
    out += s.lang(0x136);                                              // seg9:0x9580(310) " IS "
    return out;
}

// ---- phase 11, seg17:0x20fa

namespace {
// m = 2 when DGROUP:0x90ee < 8, else 3 [BYTES seg17:0x211d-0x212b]: 3, since the port behaves
// as a 256-colour display [DESIGN ADR 0007 decision 1].
constexpr int kShipM = 3;
}  // namespace

// DGROUP:0x9316: the last ship of the placement; without the ships' pages the player's alone.
int Briefing::last_ship() const {
    return setup_.ships.empty() ? 0 : static_cast<int>(setup_.ships.size()) - 1;
}

// The ShipStats of DGROUP:0x9464; the player's when the program gave no ships' pages.
const ShipStats& Briefing::page_ship() const {
    if (setup_.ships.empty()) return setup_.player;
    const int k = ship_ < 0 ? 0 : ship_ > last_ship() ? last_ship()
                                                      : ship_;
    return setup_.ships[static_cast<std::size_t>(k)];
}

// The slot 0x28 + ship word +0x50, read at each call's entry: the Space call raises the ship
// index after that read, so the next ship's first growth frame stretches the previous ship's
// slot with the new ship's cell and gutter (shell.md Phase 11, Slot; C061) [BYTES seg17:0x2109
// seg17:0x211a seg17:0x228c]: Briefing::ship latches it in slot_latch_ before the Space step
// raises DGROUP:0x9464.
int Briefing::ship_slot() const { return kSlotShipBase + page_ship().sheet; }

void Briefing::ship_setup() {
    // [BYTES seg17:0x22b9-0x23ee]
    auto& f = fl_;
    f = Flight{};
    f.motion = 1;
    f.width0 = 20;
    f.width_d = 80;
    f.scale0 = 25;
    f.scale_d = 100 * kShipM - 25;
    f.mid = (box_.pt - box_.pb) / 2 + box_.pb;
    f.cell0 = 400;
    f.px10 = (box_.pl + 40) * 10;
    f.end = (box_.pr - box_.pl) * 11 / 3 + f.px10;
    f.cx = static_cast<int>(f.px10 / 10);
    f.cy = static_cast<int>(f.mid);
    h_.sound(0x13);  // seg10:0x754a(0x13, 100, DGROUP:0x90ec/2, 4): played as seg10:0x744c until the briefing has DGROUP:0x90ec [OPEN] (M7)
    // seg11:0xb09c(1, ship) inside object +0x1a = 1 ... 0, which seg11:0xb09c never reads
    // [BYTES seg17:0x22ef-0x230c seg11:0xb09c-0xb305].
    h_.flame(1, ship_);
    if (!setup_.ship_known) h_.todo("ship page: the ship records of the placement (src/world)", "seg9:0x6624");
}

int Briefing::ship(int init, int next) {
    auto& f = fl_;
    slot_latch_ = ship_slot();  // read at the entry [BYTES seg17:0x2109-0x211a]
    if (init) {
        // seg17:0x2260-0x22b9: DGROUP:0x91f8 + 1 around seg9:0x6624 (the placement, a no-op after
        // the entry's), then ship 0 at the phase start or, for Space (next != 0), the next ship
        // with DGROUP:0x9462 = 0; past DGROUP:0x9316 DGROUP:0x18c2 = now + 100 and the phase ends
        // [BYTES seg17:0x2260-0x22a4].
        if (next != 0) {
            ++ship_;
            if (ship_ > last_ship()) {
                f.end_at = now_ + 100;
                return 1;
            }
            set_sub(0);
        } else {
            ship_ = 0;
        }
        ship_setup();
    }
    // No sheet in the slot: the phase returns 1 before anything is drawn [BYTES
    // seg17:0x23f7-0x2401 seg17:0x22a4]. Without the program's sheet link the port draws its
    // stand-in outline instead (Canvas::ship_sheets_linked) [DESIGN].
    const bool sheet = c_.has_slot(slot_latch_);
    if (!sheet && c_.ship_sheets_linked()) return 1;
    if (f.end_at != 0) return f.end_at < now_ ? 1 : 0;  // [BYTES seg17:0x2405-0x241a]
    const ShipStats& ps = page_ship();
    // One flight frame at `pos` (px10 for the fly-in, DGROUP:0x18fe for the fly-out).
    auto fly = [&](long pos, bool out) {
        const long scale = f.scale0 + (f.end ? f.scale_d * pos / f.end : 0);
        const long step = (scale / 2) * f.motion;
        const long width = f.width0 + (f.end ? pos * f.width_d / f.end : 0);
        const long k = f.frames == 0 ? f.cell0 / 100
                                     : (f.cell0 + f.cell_d * f.frame / f.frames) / 100;
        f.cy = static_cast<int>(f.mid + (f.end ? f.dy * pos / f.end : 0));
        // h = lo16(size·scale%) / 100 and w = lo16(h·width%) / 100, 16-bit `imul` and `idiv`, so
        // a size above 109 wraps at m = 3 (shell.md Phase 11, Fly-in; C064); the
        // source cell (gap + (gap + cell) k, gap, cell, cell), row 0 [BYTES seg17:0x24ca-0x24e2
        // seg17:0x2503-0x2511 seg17:0x2521-0x252c seg17:0x2545-0x255d].
        const int h = lo16(lo16(ps.size) * lo16(static_cast<std::int32_t>(scale))) / 100;
        f.y = f.cy - h / 2;
        const int w = lo16(h * lo16(static_cast<std::int32_t>(width))) / 100;
        f.x = f.cx - w / 2;
        f.h = h;
        const int sx = ps.gap + (ps.gap + ps.cell) * static_cast<int>(k);
        if (sheet) {
            c_.slot_blit(slot_latch_, f.x, f.y, w, h, sx, ps.gap, ps.cell, ps.cell);
        } else if (w > 0 && h > 0) {
            c_.black(f.x, f.y, w, h);
            c_.rectangle(kPlaceholder, false, f.x, f.y, f.x + w, f.y + h);
        }
        if (!out) {
            c_.black(f.x - 20, f.y - 20, 20, h + 20);  // [BYTES seg17:0x25a0]
        } else {
            c_.black(f.x - 20, f.y - 20, w + 20, 20);
            c_.black(f.x - 20, f.y + h, w + 20, 20);
            c_.black(f.x - 20, f.y - 20, 20, h + 20);
        }
        f.px10 += step;
        f.cx = static_cast<int>(f.px10 / 10);
        ++f.frame;
        return step;
    };
    if (sub() == 0) {
        // Fly-in and the 10-frame spin [BYTES seg17:0x2450-0x26b8].
        fly(f.px10, false);
        if (f.px10 >= f.end && f.frame >= f.frames) {
            // The arrival block, at the arrival and at the end of the hold: seg11:0xb09c(0, ship)
            // [BYTES seg17:0x25e7-0x25fb].
            h_.flame(0, ship_);
            ++f.pass;
            f.width0 = 100, f.width_d = 0;
            f.scale0 = 100 * kShipM, f.scale_d = 0;
            f.mid = f.cy, f.dy = 0;
            f.cell0 = 400, f.cell_d = -400;
            f.frame = 0, f.frames = 10;
            f.motion = 0;
            if (f.pass > 1) {
                // The page: the invisible spin's set-up, then seg17:0x30b0(11, hold).
                f.out = f.end;
                f.pass = 0;
                f.scale0 = 0;
                f.cell0 = 0, f.cell_d = 400;
                set_sub(1);
                pages_ox_ = f.h + f.x + 0x27;
                pages_oy_ = (box_.pt - box_.pb) / 2 + box_.pb - 0x56;
                // The hold: 3500 ms for the player's page after wave 0, else 5000 [BYTES
                // seg17:0x26b8-0x270b]; seg17:0x33ee's text for the player or another ship.
                const bool player = ps.is_player;
                const Tick hold = (wave_ != 0 && player) ? 3500 : 5000;
                std::string text = player ? ship_page_text(h_, wave_, setup_.directory, ps, rank_string(ps.rating))
                                          : other_ship_text(h_, ps, rank_string(ps.rating));
                pages_.set_page(std::move(text), page_wraps(cur_phase_), hold);
                pages_.set_origin(pages_ox_, pages_oy_, box_.pr);
                pages_.step(now_, 1, 0, cur_phase_);
                ship_labels();
            }
        }
    } else if (sub() == 1) {
        // The page [BYTES seg17:0x27c5-0x2836].
        const int r = pages_.step(now_, 0, 0, cur_phase_);
        if (r == 2) {
            set_sub(sub() + 1);
            c_.black(pages_ox_, pages_oy_, box_.pr - pages_ox_, box_.pb - pages_oy_);
            c_.black(box_.pl, pages_oy_, pages_ox_ - 100, box_.pb - pages_oy_);
        }
    } else if (sub() == 2) {
        // The invisible spin and the fly-out [BYTES seg17:0x283e-0x2c38].
        const long step = fly(f.out, true);
        f.out += step;
        if (f.out >= f.end && f.frame >= f.frames) {
            // seg11:0xb09c(1, ship) before the fly-out's set-up [BYTES seg17:0x2a1f-0x2a3b].
            h_.flame(1, ship_);
            f.motion = 1;
            f.width0 = 100, f.width_d = -80;
            f.scale0 = 100 * kShipM, f.scale_d = 50 - 100 * kShipM;
            f.mid = f.cy, f.dy = 0;
            f.cell0 = 400, f.cell_d = 0;
            f.out = 0;
            f.end = box_.pr * 10L - f.px10 - 200;
            f.frames = f.frame = 0;
            ++f.pass;
            if (f.pass == 1) {
                h_.sound(0x15);  // seg10:0x754a(0x15, DGROUP:0x6088/2 + 250, ...): played as seg10:0x744c, the y is unread [OPEN] (M7)
            } else {
                black_page();
                if (++ship_ > last_ship()) {
                    f.end_at = now_ + 1000;
                } else {
                    // seg11:0xb09c(1, next ship) before the next ship's set-up, wrapped in
                    // object +0x1a = 1 ... 0, which it never reads [BYTES seg17:0x2b1e-0x2b4c].
                    h_.flame(1, ship_);
                    set_sub(0);
                    ship_setup();
                }
            }
        }
    }
    return 0;
}

void Briefing::ship_labels() {
    // seg17:0x4354 [BYTES seg17:0x4354]: Arial 15 x 10 weight 0.
    const int x = pages_ox_ - 0x14a;
    const Font f{15, 10, 0};
    const ShipStats& ps = page_ship();
    if (!ps.is_player) {
        const LabelLines l = other_ship_labels(h_, ps);
        c_.text(f, l.colour, kTaLeft, x, pages_oy_, l.line1);
        c_.text(f, l.colour, kTaLeft, x, pages_oy_ + 20, l.line2);  // [OPEN: line 2's colour is line 1's]
        // seg17:0x3ba6(0) for another ship: from DGROUP:0x5002 + 0x90, 18 px apart [BYTES
        // seg17:0x3d99-0x3e51].
        const Font lf{13, 6, 0};
        const int y0 = pages_oy_ + 0x90;
        c_.text(lf, 0x00FFFF00, kTaLeft, x, y0, other_ship_line(h_, ps));
        const std::vector<std::string> rel = relation_lines(h_, ps.to_allies, ps.to_enemies);
        c_.text(lf, 0x00FFFF00, kTaLeft, x, y0 + 18, rel[0]);
        c_.text(lf, 0x00FFFF00, kTaLeft, x, y0 + 36, rel[1]);
        return;
    }
    c_.text(f, 0x02FFD600, kTaLeft, x, pages_oy_, h_.lang(523));
    // 2522 "(%<this is you%>%<from %? team%>)" with the first group on [OPEN: the line's
    // colour is the first line's].
    std::string t = h_.lang(2522);
    const auto a = t.find("%<"), b = t.find("%>");
    if (a != std::string::npos && b != std::string::npos && b > a) {
        const std::string first = t.substr(a + 2, b - a - 2);
        const auto c = t.find("%<", b), d = t.find("%>", b + 2);
        std::string rest = c != std::string::npos && d != std::string::npos ? t.substr(d + 2) : t.substr(b + 2);
        t = t.substr(0, a) + first + rest;
    }
    c_.text(f, 0x02FFD600, kTaLeft, x, pages_oy_ + 20, t);
    // seg17:0x3ba6(0): Arial 13 x 6 in 0x00FFFF00, TA_LEFT, transparent, from DGROUP:0x5002 +
    // 0xa2, 18 px apart: 2053 "YOU HAVE BEEN" and the two relation lines. The 2051/2052 variant
    // needs wave 0 (or wave < 2 with the help window open), which state 3 never has [BYTES
    // seg17:0x3ba6-0x3c10 seg17:0x3d8b-0x3e4c seg17:0x3e52-0x4027].
    const Font lf{13, 6, 0};
    const int y0 = pages_oy_ + 0xa2;
    c_.text(lf, 0x00FFFF00, kTaLeft, x, y0, h_.lang(2053));
    const std::vector<std::string> rel =
        relation_lines(h_, ps.to_allies, ps.to_enemies);
    c_.text(lf, 0x00FFFF00, kTaLeft, x, y0 + 18, rel[0]);
    c_.text(lf, 0x00FFFF00, kTaLeft, x, y0 + 36, rel[1]);
}

}  // namespace is::briefing
