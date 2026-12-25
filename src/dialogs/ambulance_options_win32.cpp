// owner: M4 stage 3, track VISIT.
// The Ambulance Options and Sell dialogs on their controls (ambulance_options_win32.h). The rules
// are ambulance_options.cpp. Win32 only: the host build compiles this file empty.
#ifdef _WIN32
#include "dialogs/ambulance_options_win32.h"

#include <memory>

#include "gfx/win16_edit_win32.h"
#include "platform/handles_win32.h"
#include "platform/text_win32.h"
#include "world/world.h"

namespace is::dialogs {

namespace {

// ShopList on a listbox control (LB_ messages; cp1252 through platform/text_win32.h, ADR 0003).
class ListControl final : public ShopList {
public:
    explicit ListControl(HWND h) : h_(h) {}
    int count() const override { return static_cast<int>(SendMessageW(h_, LB_GETCOUNT, 0, 0)); }
    bool text(int i, std::string& buf) const override {
        const LRESULT n = SendMessageW(h_, LB_GETTEXTLEN, static_cast<WPARAM>(i), 0);
        if (n == LB_ERR) return false;
        std::wstring w(static_cast<std::size_t>(n) + 1, L'\0');
        if (SendMessageW(h_, LB_GETTEXT, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(w.data())) == LB_ERR)
            return false;
        w.resize(static_cast<std::size_t>(n));
        buf = platform::narrow(w);
        return true;
    }
    std::vector<int> selected() const override {
        // LB_GETSELCOUNT, then LB_GETSELITEMS into the procedures' 100-word buffer
        // [BYTES seg16:0x4515-0x452f].
        LRESULT n = SendMessageW(h_, LB_GETSELCOUNT, 0, 0);
        if (n <= 0) return {};
        if (n > 100) n = 100;
        std::vector<int> v(static_cast<std::size_t>(n));
        const LRESULT got = SendMessageW(h_, LB_GETSELITEMS, static_cast<WPARAM>(n), reinterpret_cast<LPARAM>(v.data()));
        if (got < 0) return {};
        v.resize(static_cast<std::size_t>(got));
        return v;
    }
    int add(const std::string& t) override {
        const std::wstring w = platform::widen(t);
        return static_cast<int>(SendMessageW(h_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(w.c_str())));
    }
    void remove(int i) override { SendMessageW(h_, LB_DELETESTRING, static_cast<WPARAM>(i), 0); }
    void set_sel(int i, bool on) override { SendMessageW(h_, LB_SETSEL, on ? TRUE : FALSE, static_cast<LPARAM>(i)); }
    void reset() override { SendMessageW(h_, LB_RESETCONTENT, 0, 0); }
    void redraw(bool on) override { SendMessageW(h_, WM_SETREDRAW, on ? TRUE : FALSE, 0); }

private:
    HWND h_;
};

// The controls WM_SETFONT(DGROUP:0x90fe, TRUE) reaches; not the buttons [BYTES seg16:0x5240-0x52f0].
constexpr int kFontIds[] = {0x65, 0x66, 0x67, 0x68, 0x6b, 0x6c, 0x6d, 0x6e, 0x70, 0x71};

// The two procedures' common part: placement, fonts, the owner-draw and the lists.
class ShopDialog : public Dialog {
public:
    ShopDialog(AmbulanceEnv& a, std::uint16_t id, bool options) : Dialog(a.env, id), a_(a), options_(options) {}

protected:
    ShopEnv& e() { return *a_.shop; }
    ListControl list(int id) { return ListControl(GetDlgItem(hwnd_, id)); }
    void place_and_font() {
        const int w = start_rect_.right - start_rect_.left, h = start_rect_.bottom - start_rect_.top;
        const ShopPlacement p = shop_placement(w, h, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
        MoveWindow(hwnd_, p.x, p.y, w, h, TRUE);
        if (a_.font)
            for (int id : kFontIds) SendDlgItemMessageW(hwnd_, id, WM_SETFONT, reinterpret_cast<WPARAM>(a_.font), TRUE);
    }
    void totals() {  // seg16:0x5820(h)
        set_text(options_ ? kIdRemaining : kIdCredit, shop_remaining_text(e()));
        set_text(kIdTotal, shop_total_text(e(), options_));
    }
    void enable() {  // seg16:0x43f2(h)
        ListControl o = list(kIdOptions), t = list(kIdToDo);
        EnableWindow(GetDlgItem(hwnd_, kIdAdd), shop_add_enabled(e(), o) ? TRUE : FALSE);
        EnableWindow(GetDlgItem(hwnd_, kIdRemove), shop_remove_enabled(t) ? TRUE : FALSE);
    }
    void add_pressed() {
        ListControl o = list(kIdOptions), t = list(kIdToDo);
        shop_add(e(), options_, o, t);
        totals();
        enable();
    }
    void remove_pressed() {
        ListControl o = list(kIdOptions), t = list(kIdToDo);
        shop_remove(e(), options_, o, t);
        totals();
        enable();
    }
    // The list notifications: seg16:0x43f2, and a double click (LBN_DBLCLK, 2) posts WM_COMMAND
    // 0x69 (list 0x65) or 0x6a (list 0x66) (verified claim 53) [BYTES seg16:0x4240-0x426d].
    void list_command(int id, int code) {
        enable();
        if (code == LBN_DBLCLK) PostMessageW(hwnd_, WM_COMMAND, id == kIdOptions ? kIdAdd : kIdRemove, 0);
    }

    // seg16:0x590c: the owner-draw of one entry [BYTES seg16:0x590c-0x5a89].
    void draw_entry(const DRAWITEMSTRUCT& d) {
        const bool selected = (d.itemState & ODS_SELECTED) != 0;
        // Deleted at the end, after the font is out of the item's DC (borrowed, as the font).
        const platform::UniqueBrush br(CreateSolidBrush(GetSysColor(selected ? COLOR_HIGHLIGHT : COLOR_WINDOW)));
        SetTextColor(d.hDC, GetSysColor(selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
        SetBkMode(d.hDC, TRANSPARENT);
        std::string t;
        ListControl(d.hwndItem).text(static_cast<int>(d.itemID), t);
        RECT r = d.rcItem;
        FillRect(d.hDC, &r, br.get());
        const platform::SelectGuard font_selected(d.hDC, a_.font);  // DGROUP:0x90fe, put back first
        if (d.CtlID == kIdOptions && shop_grey(t, e().s.credit)) SetTextColor(d.hDC, GetSysColor(COLOR_GRAYTEXT));
        const std::wstring w = platform::widen(shop_display_text(t));
        TextOutW(d.hDC, r.left + 2, r.top, w.c_str(), static_cast<int>(w.size()));
    }
    // seg16:0x4104's WM_DRAWITEM: itemID -1 or ODA_FOCUS: seg16:0x5a8a; ODA_DRAWENTIRE:
    // seg16:0x5ada; ODA_SELECT: seg16:0x590c [BYTES seg16:0x4111-0x4170 seg16:0x5a8a seg16:0x5ada].
    void draw_item(const DRAWITEMSTRUCT& d) {
        const auto entire = [&] {  // seg16:0x5ada
            draw_entry(d);
            if (d.itemState & ODS_FOCUS) DrawFocusRect(d.hDC, &d.rcItem);
        };
        if (d.itemID == static_cast<UINT>(-1) || d.itemAction == ODA_FOCUS) {
            if (d.itemID == static_cast<UINT>(-1) || (d.itemState & ODS_FOCUS)) DrawFocusRect(d.hDC, &d.rcItem);
            else entire();
        } else if (d.itemAction == ODA_DRAWENTIRE) {
            entire();
        } else if (d.itemAction == ODA_SELECT) {
            draw_entry(d);
        }
    }
    bool message(UINT msg, WPARAM, LPARAM l, INT_PTR& result) override {
        if (msg == WM_DRAWITEM) {
            draw_item(*reinterpret_cast<const DRAWITEMSTRUCT*>(l));
            result = TRUE;  // [BYTES seg16:0x4279]
            return true;
        }
        if (msg == WM_MEASUREITEM) {
            // itemHeight = tmHeight + tmExternalLeading of DGROUP:0x90fe on GetDC(DGROUP:0x16)
            // [BYTES seg16:0x4172-0x41b8]; returns 0.
            auto* m = reinterpret_cast<MEASUREITEMSTRUCT*>(l);
            {
                const platform::WindowDc dc(env_.owner);
                const platform::SelectGuard font_selected(dc.get(), a_.font);  // out before the release
                TEXTMETRICW tm{};
                if (GetTextMetricsW(dc.get(), &tm)) m->itemHeight = static_cast<UINT>(tm.tmHeight + tm.tmExternalLeading);
            }
            result = 0;
            return true;
        }
        return false;
    }
    INT_PTR command_result(int id) const override { return id == IDOK ? 1 : 0; }

    AmbulanceEnv& a_;
    bool options_;
};

// DIALOG 378 with procedure seg16:0x42a2 (INSPACE export 12) [BYTES seg16:0x42a2-0x43f0].
class SellDialog final : public ShopDialog {
public:
    SellDialog(AmbulanceEnv& a, HWND options_dialog) : ShopDialog(a, kDlgSell, false), parent_(options_dialog) {}

protected:
    void init() override {  // seg16:0x541c
        e().s.sell_dlg = reinterpret_cast<std::uintptr_t>(hwnd_);  // DGROUP:0x959c
        place_and_font();
        e().s.sold_total = 0;  // DGROUP:0x9e5d
        totals();              // its Remaining goes into 0x6e, overwritten next
        set_text(kIdCredit, shop_credit_text(e(), world::credit_of(e().w.ship(e().served))));
        ListControl o = list(kIdOptions);
        sell_fill(e(), o);
        enable();
        SetFocus(GetDlgItem(hwnd_, kIdOptions));
    }
    void command(int id, int code) override {
        switch (id) {
        case IDOK: {  // seg16:0x5db0
            ListControl t = list(kIdToDo);
            ListControl po(GetDlgItem(parent_, kIdOptions));
            sell_ok(e(), t, po);
            InvalidateRect(GetDlgItem(parent_, kIdOptions), nullptr, TRUE);
            UpdateWindow(GetDlgItem(parent_, kIdOptions));
            e().s.sell_dlg = 0;
            end(1);
            break;
        }
        case kIdOptions:
        case kIdToDo: list_command(id, code); break;
        case kIdAdd: add_pressed(); break;
        case kIdRemove: remove_pressed(); break;
        default: break;
        }
    }

private:
    HWND parent_;
};

// DIALOG 194 with procedure seg16:0x4104 (INSPACE export 7) [BYTES seg16:0x4104-0x429e].
class OptionsDialog final : public ShopDialog {
public:
    explicit OptionsDialog(AmbulanceEnv& a) : ShopDialog(a, kDlgAmbulance, true) {}

protected:
    void init() override {  // seg16:0x51d6
        ShopEnv& x = e();
        x.s.dlg = reinterpret_cast<std::uintptr_t>(hwnd_);  // DGROUP:0x9532 [BYTES seg16:0x51e7]
        place_and_font();
        x.s.credit = world::credit_of(x.w.ship(x.served));  // DGROUP:0x9e57
        x.s.cost = 0;                                        // DGROUP:0x9e55
        totals();
        set_text(kIdCredit, shop_credit_text(x, x.s.credit));
        ListControl o = list(kIdOptions);
        shop_fill(x, o);
        enable();
        SetFocus(GetDlgItem(hwnd_, kIdOptions));
        if (!x.player_game || x.s.alive == 0) PostMessageW(hwnd_, WM_COMMAND, kIdAdd, 0);  // (verified claim 56)
        x.post_command = [h = hwnd_](int id) { PostMessageW(h, WM_COMMAND, static_cast<WPARAM>(id), 0); };
    }
    void command(int id, int code) override {
        switch (id) {
        case IDOK: {  // seg16:0x5b24
            ListControl t = list(kIdToDo);
            shop_ok(e(), t);
            e().s.dlg = 0;  // DGROUP:0x9532 = 0 before EndDialog (verified claim 71)
            end(1);
            break;
        }
        case kIdOptions:
        case kIdToDo: list_command(id, code); break;
        case kIdAdd: add_pressed(); break;
        case kIdRemove: remove_pressed(); break;
        case kIdSell: {  // [BYTES seg16:0x41f6-0x4232] (verified claim 54)
            sound(0x13);
            AmbulanceEnv inner = a_;
            inner.env.owner = hwnd_;  // owner DGROUP:0x9532
            SellDialog sd(inner, hwnd_);
            run_through(inner.env.dialogs, sd);
            totals();
            enable();
            UpdateWindow(GetDlgItem(hwnd_, kIdOptions));
            break;
        }
        default: break;
        }
    }
};

}  // namespace

namespace {
void default_calls(AmbulanceEnv& a);
std::unique_ptr<Dialog> g_modeless;
}  // namespace

HWND open_ambulance_options(AmbulanceEnv& a) {
    if (!a.shop) return nullptr;
    default_calls(a);
    close_ambulance_options();
    auto d = std::make_unique<OptionsDialog>(a);
    HWND h = d->create_modeless();
    g_modeless = std::move(d);
    return h;
}
void close_ambulance_options() {
    if (g_modeless && g_modeless->hwnd()) DestroyWindow(g_modeless->hwnd());
    g_modeless.reset();
}

namespace {
// Sets the shop's outside calls that are still empty and need the dialog's window
// (DGROUP:0x9532). `a.shop` is not null.
void default_calls(AmbulanceEnv& a) {
    ShopEnv& x = *a.shop;
    // The door is taken by value: the calls stay in the shop, which may outlive `a`.
    const auto box = [&x, door = a.env.dialogs](const char* name, const std::string& t, unsigned flags) {
        if (door) door->box({name, reinterpret_cast<HWND>(x.s.dlg), platform::widen(t), L"Inner Space", flags});
    };
    if (!x.message_box)
        x.message_box = [box](const std::string& t, unsigned flags) {
            box("ambulance", t, flags);  // the caption is DGROUP:0x9690
        };
    if (!x.refuse)
        x.refuse = [box, &x](int s1, int s2) {  // seg16:0x68d6
            std::string t = x.lang ? x.lang(s1) : std::string();
            if (s2 != -1 && x.lang) t += x.lang(s2);
            box("ambulance-refusal", t, MB_ICONEXCLAMATION);
        };
}
}  // namespace

int run_ambulance_options(AmbulanceEnv& a) {
    if (!a.shop) return -1;
    default_calls(a);
    OptionsDialog d(a);
    const int r = run_through(a.env.dialogs, d);
    a.shop->s.dlg = 0;
    return r;
}

}  // namespace is::dialogs
#endif
