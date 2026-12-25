// owner: M4 stage 3, track VISIT.
// The Ambulance Options and Sell dialogs (ambulance_options.h). INSPACE.EXE addresses; the
// verdicts are work/analysis/m4/s3-visit-verify.md's, the Ghidra C and listings those of
// work/analysis/m4/s3-visit-packs/.
#include "dialogs/ambulance_options.h"

#include <algorithm>
#include <cctype>

#include "base/text.h"
#include "briefing/briefing.h"
#include "briefing/lang_format.h"
#include "world/design_words.h"
#include "world/pilot.h"
#include "world/world.h"

namespace is::dialogs {

using world::ShipRecord;
using world::add16;
using world::idiv16;
using world::mul16;
using world::sub16;

namespace {

// t[i], or NUL past the end: the procedures read their 80-byte stack buffers by index
// [DESIGN ADR 0016 decision 2: the bytes past the NUL of the original's buffer are unknown; NUL
// stands for them].
char at(const std::string& t, int i) {
    if (i >= 0 && static_cast<std::size_t>(i) < t.size()) return t[static_cast<std::size_t>(i)];
    if (i < 0 || static_cast<std::size_t>(i) > t.size()) {  // past the NUL, which t[size] is
        static base::LogOnce once;
        world::guard_todo(once, "a shop text read past its NUL reads NUL", "seg16:0x4104");
    }
    return '\0';
}
std::string L(const ShopEnv& e, int id) { return e.lang ? e.lang(id) : std::string(); }
// seg10:0xa332(buf, id, 1, args...) with the shop's strings.
std::string fmt1(const ShopEnv& e, int id, std::vector<briefing::FArg> args) {
    std::string out;
    briefing::lang_format_into(out, id, 1, args, [&e](int i) { return L(e, i); });
    return out;
}
void add_entry(ShopList& l, int price, int flag, const std::string& name) {
    const std::string t = shop_entry_text(price, flag, name);
    if (!t.empty()) l.add(t);  // seg16:0x5762 adds nothing for price <= 0
}
// The weapon in slot j, the signed byte +0xb8 + j (j may pass slot 9: the bytes after it,
// +0xc2 ..., as the original reads them) [BYTES seg16:0x4f59].
int weapon_at(const ShipRecord& s, int j) { return world::ship_sb(s, world::pw::kWeapon0 + j); }
std::int16_t row3(ShopEnv& e, const ShipRecord& s) { return e.h.design_word(s.design_index, world::desw::kSpecial); }

// The weapon test of Add>> and Remove [BYTES seg16:0x4553-0x45f6 seg16:0x4a14-0x4ab1]: the first
// w whose name (string 186 + w) the text ends with; then the first j in 2 ... 7 with text[j - 1]
// = '-'; the entry is a new weapon when text[j + 1 ...] does not start with string 1186
// "RELOAD ". -1: no weapon name; 0: a RELOAD entry or no '-'; 1: a new weapon.
int weapon_kind(const ShopEnv& e, const std::string& t) {
    for (int w = 1; w <= world::kShopWeapons; ++w) {
        if (!ends_with(t, L(e, 186 + w))) continue;
        for (int j = 2; j <= 7; ++j) {
            if (at(t, j - 1) != '-') continue;  // acStack_109[j] is t[j - 1]
            const std::string rl = L(e, 1186);
            for (std::size_t m = 0; m < rl.size(); ++m)
                if (at(t, j + 1 + static_cast<int>(m)) != rl[m]) return 1;
            return 0;
        }
        return 0;
    }
    return -1;
}

}  // namespace

// ---- the text rules -----------------------------------------------------------------------------
int shop_price(const std::string& t) {
    int a = 0;  // [BYTES seg16:0x6-0x2f]
    if (at(t, 0) == ' ' || at(t, 0) == 'a') {
        a = 1;
        if (at(t, 1) == ' ' || at(t, 1) == 'a') a = 2;
    }
    if (at(t, a + 1) == '.')  // [BYTES seg16:0x35-0x5d]
        return (at(t, a + 2) - '0') * 10 + (at(t, a) - '0') * 100;
    return (at(t, a + 3) - '0') * 10 + (at(t, a + 1) - '0') * 100 + (at(t, a) - '0') * 1000;  // [BYTES seg16:0x60-0x9b]
}

std::string shop_entry_text(int price, int flag, const std::string& name) {
    if (price <= 0) return {};
    std::string s;  // DGROUP:0x115b ""
    if (flag != -1) {
        if (flag != 0) s += " ";  // DGROUP:0x115c
        if (flag == 2) s += " ";  // DGROUP:0x115e
    }
    if (price > 999) s += "a";  // DGROUP:0x1160
    s += briefing::hundredths_text(static_cast<std::int16_t>(price), 1);  // seg6:0x1010(price, 100, 1)
    s += " - ";  // DGROUP:0x1162
    s += name;
    return s;
}

bool shop_grey(const std::string& t, std::int32_t credit) {
    const std::int32_t p = static_cast<std::int16_t>(shop_price(t));  // `(int)uVar3 >> 0xf`
    return p > credit && at(t, 0) != ' ';
}

std::string shop_display_text(std::string t) {
    if (at(t, 1) == ' ' || at(t, 0) == 'a' || at(t, 1) == 'a') {
        t.erase(0, 1);
        if (at(t, 0) == 'a') t[0] = ' ';
    }
    return t;
}

// ---- ModelList ---------------------------------------------------------------------------------
bool ModelList::text(int i, std::string& buf) const {
    if (i < 0 || i >= count()) return false;
    buf = items[static_cast<std::size_t>(i)];
    return true;
}
std::vector<int> ModelList::selected() const {
    std::vector<int> r;
    for (std::size_t i = 0; i < sel.size(); ++i)
        if (sel[i]) r.push_back(static_cast<int>(i));
    return r;
}
int ModelList::add(const std::string& t) {
    const auto up = [](const std::string& s) {
        std::string u = s;
        for (char& ch : u) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        return u;
    };
    const std::string k = up(t);
    std::size_t i = 0;
    while (i < items.size() && up(items[i]) <= k) ++i;
    items.insert(items.begin() + static_cast<std::ptrdiff_t>(i), t);
    sel.insert(sel.begin() + static_cast<std::ptrdiff_t>(i), false);
    return static_cast<int>(i);
}
void ModelList::remove(int i) {
    if (i < 0 || i >= count()) return;
    items.erase(items.begin() + i);
    sel.erase(sel.begin() + i);
}
void ModelList::set_sel(int i, bool on) {
    if (i == -1) {
        std::fill(sel.begin(), sel.end(), on);
        return;
    }
    if (i < 0 || i >= count()) return;
    sel[static_cast<std::size_t>(i)] = on;
}

// ---- seg16:0x4bd8 ------------------------------------------------------------------------------
void shop_fill(ShopEnv& e, ShopList& options) {
    world::World& w = e.w;
    ShipRecord& S = w.ship(w.player);  // the PLAYER, DGROUP:0x9646 [BYTES seg16:0x4bd8]
    world::Shop& s = e.s;
    options.redraw(false);  // WM_SETREDRAW(FALSE)
    options.reset();        // LB_RESETCONTENT
    const std::int16_t tank = e.h.design_word(S.design_index, world::desw::kTank);  // DGROUP:0x96f0
    const std::int16_t r3 = row3(e, S);                               // DGROUP:0x96fa
    std::int16_t price = 0;  // local_86: the wing entry reads it stale (see below)
    const bool edition_ok = e.plus != 0 || e.edition != 3;
    if (s.alive == 0 && edition_ok) {
        add_entry(options, 600, 2, L(e, 865));  // NEW SHIP BODY, flag 2 [BYTES seg16:0x4c1e-0x4d11]
        price = 600;
    } else {
        if (e.player_game && edition_ok) add_entry(options, 600, 0, L(e, 865));
        price = 0;
        for (int k = 0; k < 3; ++k) price = add16(price, sub16(100, world::system_word(S, k)));  // no lamp-row test
        if (e.player_game || price > 100) {
            int flag = e.player_game ? 1 : 2;
            if (s.credit < -350) flag = 0;  // `< -0x15e`
            add_entry(options, price, flag, L(e, 2516));  // BASIC REPAIRS
        }
    }
    // REFUEL: seg10:0xa332(buf, 1176, 1, 0) = "REFUEL" at (tank - fuel)/7 (verified claim 58)
    // [BYTES seg16:0x4d17-0x4d7c].
    if (e.player_game || S.fuel < idiv16(tank, 4)) {  // `(t + (t >> 15 & 3)) >> 2`
        price = idiv16(sub16(tank, S.fuel), 7);
        add_entry(options, price, e.player_game ? 1 : 2, fmt1(e, 1176, {0}));
    }
    // The wing repair [BYTES seg16:0x4d82-0x4f19]: price = 100 - system 3 only with a wing lamp
    // row (else the last price stays, the BASIC or REFUEL one), plus 100 - system 3 again for a
    // shield (+0xe9) or a cloak (+0xe7) ship; kind 5, 4 or lamp row 3; -1 lists nothing.
    if (!(s.credit < -349 || s.alive == 0 || !e.player_game)) {
        const bool missing = !(S.has_pull_off_wings == 0 || (S.wing0 != 0 && S.wing1 != 0));
        if (r3 != -1) price = sub16(100, world::system_word(S, 3));
        int kind;
        if (S.has_shield != 0) {
            kind = 5;
            price = add16(price, sub16(100, world::system_word(S, 3)));
        } else if (S.has_cloak != 0) {
            kind = 4;
            price = add16(price, sub16(100, world::system_word(S, 3)));
        } else {
            kind = r3;
        }
        if (!((!e.player_game && price < 0x33 && !missing) || kind == -1)) {
            std::string t;  // DGROUP:0x1151 ""
            if (r3 != -1) {
                t += L(e, 1152);                      // "WING"
                if (kind == 5 || kind == 4) t += "\\";  // DGROUP:0x1152
            }
            if (kind == 5) t += L(e, 1155);  // "SHIELD"
            else if (kind == 4) t += L(e, 1156);  // "CLOAK"
            t += L(e, 1153);  // " REPAIR"
            add_entry(options, price, 1, t);
        }
    }
    if (S.guns != 2) add_entry(options, 250, 0, fmt1(e, 1185, {0}));  // "DOUBLE GUNS" [BYTES seg16:0x4f1f-0x4f53]
    // UNIFY FORCES: slots 1 ... +0xcb inclusive holding weapon 24 or 25, exactly two
    // (verified claim 59) [BYTES seg16:0x4f59-0x4fba].
    int n = 0;
    for (int j = 1; j <= static_cast<std::int8_t>(S.slots); ++j)
        if (weapon_at(S, j) == 0x19 || weapon_at(S, j) == 0x18) ++n;
    if (n == 2) add_entry(options, 250, 0, L(e, 1970));
    // POWERUP k: roster byte +0x32 + k below 5, and k < 5 or a wing lamp row; (b + 4)·100, less
    // 200 for k >= 2 [BYTES seg16:0x4fbc-0x5050].
    for (int k = 0; k < world::kPowerups; ++k) {
        const std::int8_t b = static_cast<std::int8_t>(e.h.roster_byte(S.roster_index, world::rosw::kPowerup + k));
        if (b < 5 && (k < 5 || r3 != -1)) {
            std::int16_t p = mul16(add16(b, 4), 100);
            if (k > 1) p = add16(p, -200);
            add_entry(options, p, 0, L(e, 1969) + L(e, 1973 + k));
        }
    }
    // The weapons [BYTES seg16:0x5052-0x5169]: Plus or W(w)+0x36 = -1; an owned weapon (slots
    // 0 ... +0xcb - 1) with ammo (W(w)+0x0a != 0) is "RELOAD " + name at (20 - count)·10, one
    // without ammo is skipped; an owned entry is listed only with +0x0a = 2 or a player game.
    for (int wpn = 1; wpn <= world::kShopWeapons; ++wpn) {
        if (!(e.plus != 0 || e.W.word(wpn, world::ww::kStandardWeapon) == -1)) continue;
        bool owned = false, ammo = false;
        int j = 0;
        for (; j < static_cast<std::int8_t>(S.slots); ++j) {
            if (weapon_at(S, j) == wpn) {
                owned = true;
                ammo = e.W.word(wpn, world::ww::kKind) != 0;
                break;
            }
        }
        std::int16_t p;
        if (owned) {
            p = mul16(sub16(static_cast<std::int8_t>(S.weapon_count[static_cast<std::size_t>(j < 10 ? j : 0)]), 20), -10);
            if (!ammo) continue;
        } else {
            p = e.W.word(wpn, world::ww::kPrice);
        }
        std::string t;  // DGROUP:0x1154 ""
        if (owned) t += L(e, 1186);  // "RELOAD "
        t += L(e, 186 + wpn);
        if (!owned || S.guns == 2 || e.player_game) add_entry(options, p, 0, t);
    }
    options.redraw(true);
    (void)options.count();     // LB_GETCOUNT, the result unused (verified claim 57)
    options.set_sel(0, true);  // LB_SETSEL(TRUE, 0)
}

// ---- seg16:0x44fa ------------------------------------------------------------------------------
void shop_add(ShopEnv& e, bool options_dialog, ShopList& options, ShopList& todo) {
    world::Shop& s = e.s;
    std::vector<int> sel = options.selected();
    const int n = e.player_game ? static_cast<int>(sel.size()) : 0;  // the demo moves nothing (verified claim 60)
    todo.redraw(false);
    options.redraw(false);
    std::string t;
    for (int i = 0; i < n; ++i) {
        options.text(sel[static_cast<std::size_t>(i)], t);
        const std::int16_t price = static_cast<std::int16_t>(shop_price(t));
        if (s.alive != 0 && ends_with(t, "BODY")) {  // DGROUP:0x113c [BYTES seg16:0x47f3-0x481b]
            if (e.body_chooser) e.body_chooser();     // before the refusals (verified claim 66)
        }
        const int kind = weapon_kind(e, t);
        const bool newweapon = kind == 1;
        if (newweapon) s.weapons = add16(s.weapons, options_dialog ? 1 : -1);  // [BYTES seg16:0x45c9-0x45dd]
        // The POWERUP test [BYTES seg16:0x4589-0x4698]: the first character of t equal to
        // "POWERUP "'s 'P' within 12; the verify loop runs only while its index < 4 and compares
        // string byte [i] (i = this selection's index) with t[i + m]. Ported literally: it also
        // catches "6.0 - PROTECTIVE PELLETS" and "5.5 - SPUD MISSILES" [BYTES seg16:0x4589].
        const std::string pw = L(e, 1969);
        bool found = false;
        int m = 0;
        for (; m < 12; ++m) {
            if (at(t, m) == at(pw, 0)) {
                found = true;
                break;
            }
            if (at(t, m) == '\0') break;
        }
        if (found)
            for (; m < 4; ++m)
                if (at(t, i + m) != at(pw, i)) found = false;
        bool ok = true;
        if (options_dialog && s.weapons > 10 && newweapon) {  // [BYTES seg16:0x46a2-0x46ee]
            if (e.player_game && e.message_box) e.message_box(L(e, 2023) + L(e, 2024), 0x30);
            s.weapons = sub16(s.weapons, 1);
            ok = false;
        }
        if (options_dialog && e.edition == 0 && (newweapon || found) && e.player_game) {
            if (e.refuse) e.refuse(2320, 2321);  // the Limited edition [BYTES seg16:0x4700-0x472a]
            ok = false;  // DGROUP:0x958e is not taken back (verified claim 65)
        }
        if (!options_dialog) ok = true;  // [BYTES seg16:0x4730-0x4738]
        if (!ok || (s.credit < price && at(t, 0) != ' ')) {
            options.set_sel(sel[static_cast<std::size_t>(i)], false);  // stays in the list
        } else {
            if (options_dialog) {  // [BYTES seg16:0x4758-0x477a] (verified claim 61)
                s.credit -= price;
                s.cost = add16(s.cost, price);
            } else {
                s.credit += price;
                s.sold_total = add16(s.sold_total, price);
            }
            todo.add(t);
        }
    }
    sel = options.selected();  // the deletion pass, from the last [BYTES seg16:0x4833-0x489e]
    for (int i = 0; i < static_cast<int>(sel.size()); ++i)
        options.remove(sel[sel.size() - 1 - static_cast<std::size_t>(i)]);
    todo.redraw(true);
    options.redraw(true);
    if (!e.player_game && e.post_command) e.post_command(kIdOk);
}

// ---- seg16:0x4900 ------------------------------------------------------------------------------
void shop_remove(ShopEnv& e, bool options_dialog, ShopList& options, ShopList& todo) {
    world::Shop& s = e.s;
    std::vector<int> sel = todo.selected();
    todo.redraw(false);
    options.redraw(false);
    std::string t;
    for (int idx : sel) {
        todo.text(idx, t);
        if (at(t, 0) == ' ' && at(t, 1) == ' ') {  // a flag-2 entry stays (verified claim 67)
            todo.set_sel(idx, false);
            continue;
        }
        options.add(t);
        if (ends_with(t, "BODY") && e.write_main_ship)  // DGROUP:0x1141 (verified claim 68)
            e.write_main_ship(e.h.design_name(e.w.ship(e.served).design_index));
        const std::int16_t price = static_cast<std::int16_t>(shop_price(t));
        if (options_dialog) {
            s.cost = sub16(s.cost, price);
            s.credit += price;
        } else {
            s.sold_total = sub16(s.sold_total, price);
            s.credit -= price;
        }
        if (weapon_kind(e, t) == 1) s.weapons = add16(s.weapons, options_dialog ? -1 : 1);
    }
    sel = todo.selected();
    for (int i = 0; i < static_cast<int>(sel.size()); ++i)
        todo.remove(sel[sel.size() - 1 - static_cast<std::size_t>(i)]);
    todo.redraw(true);
    options.redraw(true);
}

// ---- seg16:0x43f2 ------------------------------------------------------------------------------
bool shop_add_enabled(const ShopEnv& e, const ShopList& options) {
    std::string t;
    bool on = false;
    for (int i : options.selected()) {
        options.text(i, t);
        const std::int32_t p = static_cast<std::int16_t>(shop_price(t));
        if (p <= e.s.credit || at(t, 0) == ' ') on = true;
    }
    return on;
}
bool shop_remove_enabled(const ShopList& todo) { return !todo.selected().empty(); }

// ---- seg16:0x5b24 ------------------------------------------------------------------------------
void shop_ok(ShopEnv& e, const ShopList& todo) {
    world::Shop& s = e.s;
    if (!e.player_game && e.busy_wait) e.busy_wait(1500);  // [BYTES seg16:0x5b2f-0x5b62]
    s.wing = s.refuel = s.basic = s.unify = s.double_guns = s.new_body = 0;
    s.bought.fill(0);
    s.powerup.fill(0);
    const std::string refuel = fmt1(e, 1176, {0}), dguns = fmt1(e, 1185, {0});
    std::string t;
    for (int i = 0; i < todo.count(); ++i) {
        todo.text(i, t);
        if (ends_with(t, L(e, 2516))) s.basic = 1;
        else if (ends_with(t, refuel)) s.refuel = 1;
        else if (ends_with(t, L(e, 1153))) s.wing = 1;
        else if (ends_with(t, dguns)) s.double_guns = 1;
        else if (ends_with(t, L(e, 1970))) s.unify = 1;
        else if (ends_with(t, L(e, 2308))) s.new_body = 1;
        else {
            for (int k = 0; k < world::kPowerups; ++k) {  // one purchase per line (verified claim 70)
                if (ends_with(t, L(e, 1969) + L(e, 1973 + k))) {
                    s.powerup[static_cast<std::size_t>(k)] = 1;
                    break;
                }
            }
            for (int w = 1; w <= world::kShopWeapons; ++w) {
                if (ends_with(t, L(e, 186 + w))) {
                    s.bought[static_cast<std::size_t>(w)] = 1;
                    break;
                }
            }
        }
    }
}

// ---- seg16:0x541c's list -----------------------------------------------------------------------
void sell_fill(ShopEnv& e, ShopList& options) {
    ShipRecord& S = e.w.ship(e.w.player);
    options.redraw(false);
    options.reset();
    for (int wpn = 1; wpn <= world::kShopWeapons; ++wpn) {
        if (e.s.sold[static_cast<std::size_t>(wpn)] != 0) continue;
        for (int j = 0; j < 10; ++j) {  // all ten slots, not +0xcb (verified claim 72)
            if (weapon_at(S, j) != wpn) continue;
            const bool ammo = e.W.word(wpn, world::ww::kKind) != 0;
            std::int16_t p = e.W.word(wpn, world::ww::kPrice);
            if (p != 0) {
                if (ammo) p = idiv16(mul16(static_cast<std::int8_t>(S.weapon_count[static_cast<std::size_t>(j)]), p), 20);
                if (p < 250) p = 250;  // [BYTES seg16:0x5730]
                add_entry(options, p, 1, L(e, 186 + wpn));
            }
            break;
        }
    }
    options.redraw(true);
    options.set_sel(0, true);
}

// ---- seg16:0x5db0 ------------------------------------------------------------------------------
void sell_ok(ShopEnv& e, const ShopList& sell_todo, ShopList& options) {
    std::string t, buf;
    for (int i = 0; i < sell_todo.count(); ++i) {
        sell_todo.text(i, t);
        int w = 1;
        for (; w <= world::kShopWeapons; ++w)
            if (ends_with(t, L(e, 186 + w))) break;
        if (w > world::kShopWeapons) continue;
        e.s.sold[static_cast<std::size_t>(w)] = 1;
        const std::string name = L(e, 186 + w);
        const int n = options.count();  // read once, before the deletions
        for (int k = 0; k < n; ++k) {
            options.text(k, buf);  // LB_ERR leaves the last text in the buffer
            if (ends_with(buf, name)) options.remove(k);
        }
    }
}

// ---- seg16:0x5820 ------------------------------------------------------------------------------
std::string shop_remaining_text(const ShopEnv& e) {
    return briefing::hundredths_text(e.s.credit, 2) + " " + L(e, 12515);  // DGROUP:0x1166
}
std::string shop_total_text(const ShopEnv& e, bool options_dialog) {
    const std::int16_t v = options_dialog ? e.s.cost : e.s.sold_total;
    return briefing::hundredths_text(v, 2) + " " + L(e, 12515);  // DGROUP:0x1168
}
std::string shop_credit_text(const ShopEnv& e, std::int32_t credit) {
    return briefing::hundredths_text(credit, 2) + " " + L(e, 12515);  // DGROUP:0x1155 / 0x1157
}
ShopPlacement shop_placement(int w, int h, int cx, int cy) {
    int y = idiv16(static_cast<std::int16_t>(cy), 2) - idiv16(static_cast<std::int16_t>(h), 2) - 0x96;
    if (y < 0x32) y = 0x32;
    return {idiv16(static_cast<std::int16_t>(cx), 2) - idiv16(static_cast<std::int16_t>(w), 2), y};
}

}  // namespace is::dialogs
