// The Navigation window (see nav_win32.h).
#ifdef _WIN32
#include "nav/nav_win32.h"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <string>
#include <vector>

#include "assets/asset_store.h"
#include "base/guard.h"
#include "base/make_zeroed.h"
#include "gfx/surface.h"
#include "nav/files.h"
#include "nav/nav_rules.h"
#include "platform/handles_win32.h"
#include "platform/text_win32.h"
#include "settings/settings.h"
#include "nav/fs_win32.h"

namespace is::nav {

namespace {

class HostStrings : public Strings {
public:
    explicit HostStrings(const Host& host) : host_(host) {}
    std::string lang(int id) override { return host_.lang ? host_.lang(id) : std::string(); }

private:
    const Host& host_;
};

// The window's parts that live from WM_CREATE to the close. The three bitmaps are owned here
// and deleted by free_gdi() at seg6:0x2ebc's step [BYTES seg6:0x2fa0 seg6:0x2fbf]; they are
// selected into a memory DC only within one draw, never left selected.
struct Live {
    std::shared_ptr<Fs> fs;
    std::unique_ptr<Walker> walker;
    std::unique_ptr<Tree> tree;
    std::unique_ptr<IconReader> icons;
    Game game;
    platform::UniqueBitmap fldr;     // DGROUP:0x6aec, IGRAPHIC.DLL BITMAP FLDR
    platform::UniqueBitmap files;    // DGROUP:0x6aee, IGRAPHIC.DLL BITMAP FILES
    platform::UniqueBitmap preview;  // DGROUP:0x94ba, 32 x 32
    std::uint32_t* preview_bits = nullptr;  // the bits of `preview`: valid while it lives
};

constexpr const wchar_t* kClass = L"IS_NAV";

void place(HWND parent, int id, const Box& b) {
    if (HWND c = GetDlgItem(parent, id)) MoveWindow(c, b.x, b.y, b.w, b.h, TRUE);
}

// ---- GDI

COLORREF colour(std::uint32_t c) { return static_cast<COLORREF>(c); }

void run(HDC dc, const std::vector<Op>& ops) {
    for (const Op& o : ops) {
        switch (o.kind) {
        case Op::Kind::kLine: {
            const platform::UniquePen pen(CreatePen(PS_SOLID, 1, colour(o.colour)));
            const platform::SelectGuard pen_selected(dc, pen.get());  // out of dc before the pen goes
            MoveToEx(dc, o.x0, o.y0, nullptr);
            LineTo(dc, o.x1, o.y1);
            break;
        }
        case Op::Kind::kRect: {
            // The pen, then the stock brush, selected; put back brush first, then pen, then the
            // pen deleted: the guards' order of declaration.
            const platform::UniquePen pen(CreatePen(PS_SOLID, 1, colour(o.colour)));
            const platform::SelectGuard pen_selected(dc, pen.get());
            const platform::SelectGuard brush_selected(dc, GetStockObject(o.filled ? LTGRAY_BRUSH : NULL_BRUSH));
            Rectangle(dc, o.x0, o.y0, o.x1, o.y1);
            break;
        }
        case Op::Kind::kPixel:
            SetPixel(dc, o.x0, o.y0, colour(o.colour));
            break;
        case Op::Kind::kFill:
            if ((o.colour & 0xFFFFFFu) == 0) {
                PatBlt(dc, o.x0, o.y0, o.x1, o.y1, BLACKNESS);
            } else {
                const platform::UniqueBrush b(CreateSolidBrush(colour(o.colour)));
                const platform::SelectGuard selected(dc, b.get());  // out of dc before the brush goes
                PatBlt(dc, o.x0, o.y0, o.x1, o.y1, PATCOPY);
            }
            break;
        case Op::Kind::kText: {
            const platform::UniqueFont f(
                CreateFontA(o.height, o.width, 0, 0, o.weight, 0, 0, 0, 0, 0, 0, 2, 0x22, o.face.c_str()));
            // Put back after the DC's attributes below, then the font deleted, at the case's end.
            const platform::SelectGuard selected(dc, f.get());
            const UINT align = SetTextAlign(dc, o.align);
            const COLORREF tc = SetTextColor(dc, colour(o.colour));
            const COLORREF bk = SetBkColor(dc, colour(o.bk));
            const int mode = SetBkMode(dc, o.opaque ? OPAQUE : TRANSPARENT);
            const std::wstring w = platform::widen(o.text);
            TextOutW(dc, o.x0, o.y0, w.c_str(), static_cast<int>(w.size()));
            SetBkMode(dc, mode);
            SetBkColor(dc, bk);
            SetTextColor(dc, tc);
            SetTextAlign(dc, align);
            break;
        }
        }
    }
}

// A colour bitmap of a DIB with its own colours [DESIGN: LoadBitmap made a device bitmap; the
// window draws on a true-colour desktop].
platform::UniqueBitmap colour_bitmap(const fmt::Dib& d) {
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = d.width;
    bi.bmiHeader.biHeight = -d.height;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    platform::UniqueBitmap h(CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0));
    if (!h || !bits) return h;
    const std::vector<std::uint32_t> px = fmt::to_bgra(d);
    std::copy(px.begin(), px.end(), static_cast<std::uint32_t*>(bits));
    return h;
}

std::string item_text(HWND list, int index) {
    const LRESULT n = SendMessageW(list, LB_GETTEXTLEN, static_cast<WPARAM>(index), 0);
    if (n <= 0 || n > 4096) return {};
    std::wstring w(static_cast<std::size_t>(n) + 1, L'\0');
    const LRESULT got = SendMessageW(list, LB_GETTEXT, static_cast<WPARAM>(index), reinterpret_cast<LPARAM>(w.data()));
    w.resize(got > 0 ? static_cast<std::size_t>(got) : 0);
    return platform::narrow(w);
}

// WM_SETREDRAW FALSE for the life of the guard; TRUE and a repaint when it ends, also when the
// selection throws [DESIGN].
class RedrawOff {
public:
    explicit RedrawOff(HWND h) : h_(h) {
        if (h_) SendMessageW(h_, WM_SETREDRAW, FALSE, 0);
    }
    ~RedrawOff() {
        if (h_) {
            SendMessageW(h_, WM_SETREDRAW, TRUE, 0);
            InvalidateRect(h_, nullptr, TRUE);
        }
    }
    RedrawOff(const RedrawOff&) = delete;
    RedrawOff& operator=(const RedrawOff&) = delete;

private:
    HWND h_ = nullptr;
};

// The shift uses the depth digit, the third-to-last character of the row text (nav.md "Drawing
// the tree", "Focus") [BYTES seg6:0x4e5e seg6:0x4f0a]. For itemID -1 the
// original reads a stack buffer LB_GETTEXT(-1) never fills; the port applies no shift
// [OPEN nav.md focus rectangle for itemID -1].
RECT focus_rect(const DRAWITEMSTRUCT* d) {
    RECT r = d->rcItem;
    if (d->CtlID == static_cast<UINT>(kDirListId) && d->itemID != static_cast<UINT>(-1))
        r.left += focus_indent(item_text(d->hwndItem, static_cast<int>(d->itemID)), static_cast<int>(d->itemID));
    return r;
}

}  // namespace

// What the program keeps of the window: one object for the NavWindow's whole life, which nothing
// resets. `live` is the open window's: build() replaces its walk at each WM_CREATE and close() frees
// its bitmaps; the walk itself stays until the next opening. What is marked "kept" outlives a close.
// Its constructor stays defaulted (base/make_zeroed.h). The window holds its address (GWLP_USERDATA)
// and `strings` refers to `host`, so it is not copied.
struct NavWindow::State {
    State() = default;
    State(const State&) = delete;
    State& operator=(const State&) = delete;

    Host host;
    Parts parts;
    HostStrings strings{host};
    Records own_records;           // the list when Host::records is null, as in the program; kept
    Live live;
    Selected selection;            // the last seg6:0x5524 result; kept, the wave set-up reads it
    HWND window = nullptr;         // DGROUP:0xd1e
    int open_arg = 0;              // DGROUP:0xd20: Enter is accepted only when set
    int drive = 0;                 // DGROUP:0x94ac at open; DGROUP:0xd18 = 'C' + it
    int selected_row = 0;          // DGROUP:0x94b4, the directory selection
    int accepted_row = 0;          // DGROUP:0xd1c, the accepted selection; kept
    std::string dir;               // DGROUP:0x6990; kept
    std::string status;            // DGROUP:0x6a24
    bool demo_named = false;       // DGROUP:0x94be; kept
    RECT rect{kDefaultLeft, kDefaultTop, kDefaultLeft + kDefaultRight, kDefaultTop + kDefaultBottom};  // DGROUP:0x6af0
    Accepted last_accepted;        // DGROUP:0x94a2 and DGROUP:0x94b0 of the last Enter; kept

    std::string lang(int id) { return strings.lang(id); }
    void todo(const std::string& what, const char* address) {
        if (host.todo) host.todo(what, address);
    }
    void log(const std::string& s) {
        if (host.log) host.log(s);
    }
    void log_caught(const std::string& what) {
        log(what);
        if (host.caught) host.caught(what);
    }
    Records& recs() { return host.records ? *host.records : own_records; }
    int ini_int(const char* key, int def) {
        return host.ini ? host.ini->get_int(settings::kGameSection, key, def) : def;
    }
    HWND child(HWND parent, const wchar_t* cls, const std::string& text, DWORD style, const Box& b, int id);
    HWND dir_list() { return window ? GetDlgItem(window, kDirListId) : nullptr; }
    HWND file_list() { return window ? GetDlgItem(window, kFileListId) : nullptr; }

    // GDI: the images of the rows and of the preview, the status band.
    platform::UniqueBitmap load_bitmap(const char* name);
    void free_gdi();
    void ensure_preview();
    void preview_cell(const fmt::IconCell& c);
    void render_preview(const Preview& p);
    void draw_status(HDC dc, bool paint);
    void draw_status_now();

    // The lists.
    void replay();
    int cursel();
    void select_dir(int sel);
    void select_current();
    void fill_tree();

    // The window's messages.
    void build(HWND h);
    void draw_tree_row(const DRAWITEMSTRUCT* d);
    void draw_row(const DRAWITEMSTRUCT* d);
    void draw_entire(const DRAWITEMSTRUCT* d);
    void draw_item(const DRAWITEMSTRUCT* d);
    LRESULT handle(HWND h, UINT msg, WPARAM w, LPARAM l);
    static LRESULT CALLBACK nav_proc(HWND h, UINT msg, WPARAM w, LPARAM l);

    // The window's life.
    void open(int arg, int drive_offset);
    void close();
    int enter();
    int accept(const std::string& label);

    // What the parts and the demo pilot use of the rows.
    int state_of(const std::string& path);
    void select_row(int index);
    void expand_or_collapse();
};

// The children of seg6:0x23d4 that the window builds itself. Enter, Help and the lists get no
// WM_SETFONT: seg6:0x23d4 sends DGROUP:0x90fe only to the box controls (shell.md item 11); the
// owner-draw routines select it into the item DC. The call after each child, seg2:0x1a7a, is the
// Ctl3dSubclassCtl wrapper, which does nothing without CTL3D, as in the port [BYTES seg2:0x1a84].
HWND NavWindow::State::child(HWND parent, const wchar_t* cls, const std::string& text,
                             DWORD style, const Box& b, int id) {
    return CreateWindowExW(0, cls, platform::widen(text).c_str(), style, b.x, b.y, b.w, b.h, parent,
                           reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), host.instance, nullptr);
}

// ---- the images, the preview and the status band

// seg10:0x6d38 (ISPACE ordinal 3), LoadBitmap from IGRAPHIC.DLL [BYTES seg6:0x2401 seg6:0x2404]:
// a black-and-white DIB becomes a monochrome bitmap, as LoadBitmap made it, so its blits take
// the DC's text and background colours [REF Win16 SDK LoadBitmap].
platform::UniqueBitmap NavWindow::State::load_bitmap(const char* name) {
    const assets::AssetStore* store = host.store ? host.store() : nullptr;
    if (!store) return {};
    try {
        const fmt::Dib d = store->bitmap(name);
        if (gfx::is_black_and_white(d)) {
            const std::vector<std::uint8_t> bits = gfx::dib_mono_bits(d);
            return platform::UniqueBitmap(CreateBitmap(d.width, d.height, 1, 1, bits.data()));
        }
        return colour_bitmap(d);
    } catch (const std::exception& x) {
        log_caught(std::string("navigation: IGRAPHIC.DLL BITMAP ") + name + ": " + x.what());
        return {};
    }
}

void NavWindow::State::free_gdi() {
    // seg6:0x2ebc deletes DGROUP:0x6aec[0 ... 1] and DGROUP:0x94ba [BYTES seg6:0x2fa0 seg6:0x2fbf],
    // in this order. The owners would go at the program's end; the reset keeps them to this step.
    live.fldr.reset();
    live.files.reset();
    live.preview.reset();
    live.preview_bits = nullptr;
}

void NavWindow::State::ensure_preview() {
    if (live.preview) return;
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = fmt::kIconCell;
    bi.bmiHeader.biHeight = -fmt::kIconCell;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    live.preview = platform::UniqueBitmap(CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0));
    live.preview_bits = static_cast<std::uint32_t*>(bits);
    if (live.preview_bits)
        std::fill(live.preview_bits, live.preview_bits + fmt::kIconCell * fmt::kIconCell, 0xFF000000u);
}

void NavWindow::State::preview_cell(const fmt::IconCell& c) {
    GdiFlush();
    std::copy(c.bgra.begin(), c.bgra.end(), live.preview_bits);
}

// DGROUP:0x94ba after seg6:0x4368's calls (nav.md "Preview").
void NavWindow::State::render_preview(const Preview& p) {
    ensure_preview();
    if (!live.preview_bits) return;
    fmt::IconCell black;
    black.bgra.fill(0xFF000000u);
    preview_cell(black);  // PatBlt BLACKNESS [BYTES seg6:0x44cb]
    switch (p.kind) {
    case Preview::Kind::kBlack:
        break;
    case Preview::Kind::kIcon:  // DrawIcon(ExtractIcon(path, 0)) [BYTES seg6:0x44ec]
        if (live.icons)
            if (auto c = live.icons->cell(p.path)) preview_cell(*c);
        break;
    case Preview::Kind::kBuiltin: {  // LoadIcon(ISPACE.DLL, id) [BYTES seg6:0x448c seg6:0x4498]
        const assets::AssetStore* store = host.store ? host.store() : nullptr;
        if (!store) break;
        try {
            if (auto c = group_cell(store->group_icon(assets::kGameDll, static_cast<std::uint16_t>(p.icon_id))))
                preview_cell(*c);
        } catch (const std::exception& x) {
            log_caught("navigation: ISPACE.DLL GROUP_ICON " + std::to_string(p.icon_id) + ": " + x.what());
        }
        break;
    }
    case Preview::Kind::kPlaceholder: {  // seg9:0x352(dc, 0, 0, 32, 0, name) [BYTES seg6:0x455c]
        {
            const platform::UniqueDc mem(CreateCompatibleDC(nullptr));
            // live's bitmap, put back out of mem before mem is deleted (the bitmap stays)
            const platform::SelectGuard selected(mem.get(), live.preview.get());
            run(mem.get(), placeholder(0, 0, fmt::kIconCell, 0, p.name, drive));
        }
        GdiFlush();  // after the DC is gone
        break;
    }
    }
}

// seg6:0x5b4c(dc, paint): the status band, on WM_PAINT the preview frame, and the preview
// stretched 2x [BYTES seg6:0x5b4c].
void NavWindow::State::draw_status(HDC dc, bool paint) {
    RECT c{};
    GetClientRect(window, &c);
    run(dc, status_band(c.right, c.bottom, status));
    if (paint) run(dc, preview_frame(c.right));
    ensure_preview();
    if (!live.preview) return;
    const platform::UniqueDc mem(CreateCompatibleDC(dc));
    // live's bitmap, put back out of mem before mem is deleted (the bitmap stays)
    const platform::SelectGuard selected(mem.get(), live.preview.get());
    const Rect r = preview_rect(c.right);
    const int mode = SetStretchBltMode(dc, COLORONCOLOR);
    StretchBlt(dc, r.x, r.y, r.w, r.h, mem.get(), 0, 0, fmt::kIconCell, fmt::kIconCell, SRCCOPY);
    SetStretchBltMode(dc, mode);
}

void NavWindow::State::draw_status_now() {  // seg6:0x5b4c(0, 0): GetDC of the window
    if (!window) return;
    if (const platform::WindowDc dc(window); dc) draw_status(dc.get(), false);
}

// ---- the lists

// Replays the tree's edits into listbox 0x65 (LB_RESETCONTENT, LB_INSERTSTRING at the index the
// original's sorted LB_ADDSTRING or its LB_INSERTSTRING gave, LB_DELETESTRING) [DESIGN].
void NavWindow::State::replay() {
    HWND l = dir_list();
    if (!live.tree) return;
    for (const ListEdit& e : live.tree->take_edits()) {
        if (!l) continue;
        switch (e.op) {
        case ListEdit::Op::kReset: SendMessageW(l, LB_RESETCONTENT, 0, 0); break;
        case ListEdit::Op::kInsert:
            SendMessageW(l, LB_INSERTSTRING, static_cast<WPARAM>(e.index),
                         reinterpret_cast<LPARAM>(platform::widen(e.text).c_str()));
            break;
        case ListEdit::Op::kDelete: SendMessageW(l, LB_DELETESTRING, static_cast<WPARAM>(e.index), 0); break;
        }
    }
}

int NavWindow::State::cursel() {
    HWND l = dir_list();
    return l ? static_cast<int>(SendMessageW(l, LB_GETCURSEL, 0, 0)) : -1;
}

// seg6:0x5524 for DGROUP:0x6990 [BYTES seg6:0x5524].
void NavWindow::State::select_dir(int sel) {
    if (!live.walker || !live.tree) return;
    const int sub = live.tree->sub_digit(sel);
    log("navigation select " + dir);
    selection = nav::select(*live.walker, *live.icons, strings, recs(), live.game, dir, sub);
    // seg6:0x2dba(kind) [BYTES seg6:0x55df seg6:0x56e9 seg6:0x57c6 seg6:0x586a]
    if (parts.show_box) parts.show_box(window, selection.box);
    if (HWND f = file_list())  // LB_ADDSTRING into the sorted list [BYTES seg6:0x426a]
        for (const std::string& item : selection.pane.items)
            SendMessageW(f, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(platform::widen(item).c_str()));
    if (selection.completed) {  // LB_DELETESTRING, LB_INSERTSTRING [BYTES seg6:0x5a32 seg6:0x5a51]
        live.tree->set_state(sel, kStateComplete);
        replay();
    }
    if (selection.enter != EnterButton::kUnchanged)
        if (HWND e = GetDlgItem(window, kEnterId)) EnableWindow(e, selection.enter == EnterButton::kEnabled);
    status = selection.status;
    render_preview(selection.pane.preview);
    draw_status_now();
}

// seg6:0x5318: the selected path into DGROUP:0x6990 and seg6:0x5524 [BYTES seg6:0x5318].
void NavWindow::State::select_current() {
    HWND f = file_list();
    {
        RedrawOff off(f);
        if (f) SendMessageW(f, LB_RESETCONTENT, 0, 0);
        const int sel = cursel();
        // LB_GETCURSEL is the row; no selection reads row -1, which the port takes as row 0 [DESIGN].
        if (live.tree) dir = live.tree->path(sel < 0 ? 0 : sel);
        select_dir(sel < 0 ? 0 : sel);
    }
    if (HWND l = dir_list()) SetFocus(l);
}

// seg6:0x37ca: the tree and the initial selection [BYTES seg6:0x37ca].
void NavWindow::State::fill_tree() {
    HWND l = dir_list();
    {
        RedrawOff off(l);  // [BYTES seg6:0x37ca]
        live.tree->fill(drive_root(drive));
        replay();
    }
    InitialInputs in;
    in.wave = host.wave ? host.wave() : 0;
    in.command_line = host.command_line && host.command_line();
    in.demo_type = host.demo_type ? host.demo_type() : 519;
    if (in.command_line && (in.demo_type == 521 || in.demo_type == 522) && host.ini)
        in.track = host.ini->get_string(settings::kGameSection, "Track", "", 0x6d);  // [BYTES seg6:0x3c84]
    in.current = dir;
    in.demo_named = demo_named;
    const InitialSelection s = initial_selection(*live.tree, strings, recs(), live.game, in);
    replay();
    dir = s.dir;
    demo_named = s.demo_named;
    selected_row = s.index;
    if (l) SendMessageW(l, LB_SETCURSEL, static_cast<WPARAM>(s.index), 0);
    if (parts.initial) parts.initial(s);
}

// ---- WM_CREATE

void NavWindow::State::build(HWND h) {
    // seg6:0x23d4 starts with EnableWindow(main, FALSE) [BYTES seg6:0x23f4]; seg6:0x2ebc
    // enables it again.
    if (host.main) EnableWindow(host.main, FALSE);
    if (!live.fldr) live.fldr = load_bitmap("FLDR");  // DGROUP:0xd56 [BYTES seg6:0x2401]
    if (!live.files) live.files = load_bitmap("FILES");  // DGROUP:0xd5b [BYTES seg6:0x2417]
    static base::LogOnce logged_glyphs;
    if ((!live.fldr || !live.files) && logged_glyphs.first())
        todo("Navigation glyphs: IGRAPHIC.DLL BITMAP FLDR or FILES is not available", "seg6:0x2401");
    RECT c{};
    GetClientRect(h, &c);
    child(h, L"button", load(strings, kEnterString, 0x28), kEnterStyle, enter_create_box(c.right, c.bottom), kEnterId);
    child(h, L"button", load(strings, kHelpString, 0x28), kHelpStyle, help_create_box(c.right, c.bottom), kHelpId);
    if (HWND l = child(h, L"listbox", "", kDirListStyle, dir_list_box(c.right, c.bottom), kDirListId))
        SendMessageW(l, LB_SETHORIZONTALEXTENT, kDirExtent, 0);  // Win16 0x415 [BYTES seg6:0x2507]
    if (HWND f = child(h, L"listbox", "", kFileListStyle, file_list_create_box(c.right, c.bottom), kFileListId))
        SendMessageW(f, LB_SETCOLUMNWIDTH, kFileColumn, 0);  // Win16 0x416 [BYTES seg6:0x2527]
    if (parts.create_boxes) parts.create_boxes(h, c.right, c.bottom, host.font);

    // The walk's world [DESIGN ADR 0012].
    live.fs = host.fs ? host.fs : std::shared_ptr<Fs>(std::make_shared<Win32Fs>());
    live.walker = std::make_unique<Walker>(*live.fs, host.log);
    IconReader::Load read = host.read_module;
    if (!read) {
        std::weak_ptr<Fs> weak = live.fs;
        read = [weak](const std::string& dos) {
            if (auto fs = weak.lock())
                if (auto* w = dynamic_cast<Win32Fs*>(fs.get()))
                    return fmt::IconSource::load(std::filesystem::path(w->native(dos)));
            return fmt::IconSource(std::vector<std::uint8_t>{});
        };
    }
    live.icons = std::make_unique<IconReader>(std::move(read));
    live.game.edition = host.edition ? host.edition() : 0;
    live.game.player = host.player ? host.player() != 0 : true;
    live.game.tree_key = ini_int("Tree", 0);  // DGROUP:0x94bc [BYTES seg6:0x37ef]
    live.tree = std::make_unique<Tree>(*live.walker, strings, recs(), live.game);

    fill_tree();       // seg6:0x37ca [BYTES seg6:0x23d4]
    select_current();  // seg6:0x5318 [BYTES seg6:0x2d96]
    // Sounds 0x6e and 0x4d while DGROUP:0xd20 != 0 [BYTES seg6:0x2d99 seg6:0x2da2 seg6:0x2daa].
    if (open_arg != 0 && host.sound) {
        host.sound(0x6e);
        host.sound(0x4d);
    }
}

// ---- WM_DRAWITEM

// seg6:0x49c0: a row of listbox 0x65 [BYTES seg6:0x49c0].
void NavWindow::State::draw_tree_row(const DRAWITEMSTRUCT* d) {
    HDC dc = d->hDC;
    const int index = static_cast<int>(d->itemID);
    const std::string item = item_text(d->hwndItem, index);
    const int count = static_cast<int>(SendMessageW(d->hwndItem, LB_GETCOUNT, 0, 0));
    const std::string next = index + 1 < count ? item_text(d->hwndItem, index + 1) : std::string();
    const RECT& r = d->rcItem;
    const TreeRowLook look = tree_row(item, index, count, next, r.left, r.top, r.bottom);
    const bool sel = (d->itemState & ODS_SELECTED) != 0;
    const COLORREF old_text = GetTextColor(dc);
    FillRect(dc, &r, GetSysColorBrush(COLOR_WINDOW));
    if (sel) {
        RECT h = r;
        h.left = look.highlight_left;
        FillRect(dc, &h, GetSysColorBrush(COLOR_HIGHLIGHT));
    }
    // DGROUP:0x90fe, the program's font (borrowed), into the item's DC (borrowed).
    platform::SelectGuard font_selected(dc, host.font);
    for (const Segment& s : look.lines) {  // the DC's current pen [BYTES seg6:0x4ba5]
        MoveToEx(dc, s.x0, s.y0, nullptr);
        LineTo(dc, s.x1, s.y1);
    }
    if (live.fldr) {
        const platform::UniqueDc mem(CreateCompatibleDC(dc));
        const platform::SelectGuard selected(mem.get(), live.fldr.get());  // live's bitmap
        BitBlt(dc, look.glyph_left, look.glyph_top, kFolderW, kFolderH, mem.get(), kFolderMaskX, 0, SRCAND);
        BitBlt(dc, look.glyph_left, look.glyph_top, kFolderW, kFolderH, mem.get(), look.glyph_x, 0, SRCPAINT);
    }
    SetTextColor(dc, GetSysColor(sel ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    SetBkMode(dc, TRANSPARENT);
    const std::wstring w = platform::widen(look.text);
    TextOutW(dc, look.text_x, look.text_y, w.c_str(), static_cast<int>(w.size()));
    font_selected.restore();  // the font back before the text colour, as written
    SetTextColor(dc, old_text);
}

// seg6:0x47e8: a row of listbox 0x6b, or seg6:0x49c0 for listbox 0x65 [BYTES seg6:0x47e8].
void NavWindow::State::draw_row(const DRAWITEMSTRUCT* d) {
    if (d->CtlID == static_cast<UINT>(kDirListId)) {
        draw_tree_row(d);
        return;
    }
    HDC dc = d->hDC;
    const bool sel = (d->itemState & ODS_SELECTED) != 0;
    const COLORREF old_text = GetTextColor(dc);
    const RECT& r = d->rcItem;
    const FileRowLook look = file_row(item_text(d->hwndItem, static_cast<int>(d->itemID)), r.left, r.top);
    FillRect(dc, &r, GetSysColorBrush(sel ? COLOR_HIGHLIGHT : COLOR_WINDOW));
    // DGROUP:0x90fe, the program's font (borrowed), into the item's DC (borrowed).
    platform::SelectGuard font_selected(dc, host.font);
    if (live.files) {
        const platform::UniqueDc mem(CreateCompatibleDC(dc));
        const platform::SelectGuard selected(mem.get(), live.files.get());  // live's bitmap
        BitBlt(dc, look.glyph_left, look.glyph_top, kFileGlyphW, kFileGlyphH, mem.get(), kFileMaskX, 0, SRCAND);
        if (look.glyph_colour) SetTextColor(dc, colour(*look.glyph_colour));
        BitBlt(dc, look.glyph_left, look.glyph_top, kFileGlyphW, kFileGlyphH, mem.get(), 0, 0, SRCPAINT);
    }
    SetTextColor(dc, GetSysColor(sel ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    SetBkMode(dc, TRANSPARENT);
    const std::wstring w = platform::widen(look.text);
    TextOutW(dc, look.text_x, look.text_y, w.c_str(), static_cast<int>(w.size()));
    font_selected.restore();  // the font back before the text colour, as written
    SetTextColor(dc, old_text);
}

// seg6:0x4ea8: the row, then the focus rectangle [BYTES seg6:0x4ea8].
void NavWindow::State::draw_entire(const DRAWITEMSTRUCT* d) {
    draw_row(d);
    if (d->itemState & ODS_FOCUS) {
        const RECT r = focus_rect(d);
        DrawFocusRect(d->hDC, &r);
    }
}

// WM_DRAWITEM: itemID -1 and ODA_FOCUS go to seg6:0x4e04, ODA_DRAWENTIRE to seg6:0x4ea8,
// ODA_SELECT to seg6:0x47e8 [BYTES seg6:0x1f22 seg6:0x4e04].
void NavWindow::State::draw_item(const DRAWITEMSTRUCT* d) {
    if (d->itemID == static_cast<UINT>(-1) || d->itemAction == ODA_FOCUS) {
        if (d->itemID == static_cast<UINT>(-1) || (d->itemState & ODS_FOCUS)) {
            const RECT r = focus_rect(d);
            DrawFocusRect(d->hDC, &r);
        } else {
            draw_entire(d);
        }
    } else if (d->itemAction == ODA_DRAWENTIRE) {
        draw_entire(d);
    } else if (d->itemAction == ODA_SELECT) {
        draw_row(d);
    }
}

// ---- the procedure

LRESULT NavWindow::State::handle(HWND h, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
    case WM_CREATE:  // [BYTES seg6:0x1f35 seg6:0x1f82]
        window = h;
        build(h);
        return 0;
    case WM_MOVE:  // GetWindowRect into DGROUP:0x6af0
        GetWindowRect(h, &rect);
        return 0;
    case WM_SIZE: {  // [BYTES seg6:0x1f22]
        GetWindowRect(h, &rect);
        RECT c{};
        GetClientRect(h, &c);
        place(h, kEnterId, enter_box(c.right, c.bottom));
        place(h, kHelpId, help_box(c.right, c.bottom));
        place(h, kDirListId, dir_list_box(c.right, c.bottom));
        place(h, kFileListId, file_list_box(c.right, c.bottom));
        if (parts.layout_boxes) parts.layout_boxes(h, c.right, c.bottom);
        return 0;
    }
    case WM_MEASUREITEM: {
        // tmHeight + tmExternalLeading + 3 of DGROUP:0x90fe, at least 14 [BYTES seg6:0x2016
        // seg6:0x2021 seg6:0x2034].
        auto* m = reinterpret_cast<MEASUREITEMSTRUCT*>(l);
        int height = 14;
        if (const platform::WindowDc dc(host.main); dc) {
            TEXTMETRICW tm{};
            {
                // DGROUP:0x90fe (borrowed), put back before the DC is released
                const platform::SelectGuard font_selected(dc.get(), host.font);
                GetTextMetricsW(dc.get(), &tm);
            }
            height = tm.tmHeight + tm.tmExternalLeading + 3;  // the DC goes at the block's end
            if (height < 14) height = 14;
        }
        m->itemHeight = static_cast<UINT>(height);
        return TRUE;
    }
    case WM_DRAWITEM:
        draw_item(reinterpret_cast<const DRAWITEMSTRUCT*>(l));
        return TRUE;
    case WM_COMMAND: {
        const int id = LOWORD(w), code = HIWORD(w);
        if (id == kHelpId) {  // seg2:0x190a(5, 0) [BYTES seg6:0x2305]
            if (host.help) host.help();
        } else if (id == kEnterId) {  // seg6:0x301a [BYTES seg6:0x2384]
            if (enter() == 0) expand_or_collapse();
        } else if (id == kDirListId) {
            if (code == LBN_SELCHANGE) {  // DGROUP:0x94b4 = LB_GETCURSEL, seg6:0x5318
                const int sel = cursel();
                if (sel != selected_row) {
                    selected_row = sel;
                    select_current();
                }
            } else if (code == LBN_DBLCLK) {
                expand_or_collapse();
            }
        }
        return 0;
    }
    case WM_SYSCOMMAND:  // SC_CLOSE goes to the main window [BYTES seg6:0x23a5 seg6:0x23b8]
        if ((w & 0xfff0) == SC_CLOSE) {
            PostMessageW(host.main, WM_SYSCOMMAND, SC_CLOSE, 0);
            return 0;
        }
        break;
    case WM_PAINT: {  // InvalidateRect(h, NULL, TRUE), BeginPaint, seg6:0x5b4c(dc, 1) [BYTES seg6:0x22cf]
        InvalidateRect(h, nullptr, TRUE);
        const platform::PaintDc paint(h);  // EndPaint at the return
        if (paint) draw_status(paint.get(), true);
        return 0;
    }
    case WM_NCDESTROY:  // a window destroyed with its owner [DESIGN]
        if (window == h) {
            window = nullptr;
            free_gdi();
        }
        break;
    default: break;
    }
    return DefWindowProcW(h, msg, w, l);
}

LRESULT CALLBACK NavWindow::State::nav_proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    // CreateWindowExW sends this one before WM_NCCREATE, when the window has no state yet.
    if (msg == WM_GETMINMAXINFO) {
        auto* mm = reinterpret_cast<MINMAXINFO*>(l);
        mm->ptMinTrackSize = {kMinTrackW, kMinTrackH};
        return 0;
    }
    if (msg == WM_NCCREATE) {  // open() gives CreateWindowExW its State
        const auto* created = reinterpret_cast<const CREATESTRUCTW*>(l);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(created->lpCreateParams));
    }
    auto* state = reinterpret_cast<State*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (!state) return DefWindowProcW(h, msg, w, l);
    // No exception may unwind through user32's frames [DESIGN].
    try {
        return state->handle(h, msg, w, l);
    } catch (const std::exception& x) {
        state->log_caught(std::string("navigation: ") + x.what());
    } catch (...) {
        // Ignored: all the port throws is a std::exception, logged above. This only keeps anything
        // else out of user32's frames.
    }
    return DefWindowProcW(h, msg, w, l);
}

// ---- the window's life

void NavWindow::State::open(int arg, int drive_offset) {  // seg6:0x1c72
    // DGROUP:0xd24 = 1 (read by M3's paths).
    if (window && IsWindow(window)) {
        ShowWindow(window, SW_SHOW);
        return;
    }
    open_arg = arg;
    selected_row = accepted_row;  // DGROUP:0x94b4 = DGROUP:0xd1c
    drive = drive_offset;
    const int x = ini_int("NavLeft", kDefaultLeft), y = ini_int("NavTop", kDefaultTop);
    const int cw = ini_int("NavRight", kDefaultRight), ch = ini_int("NavBottom", kDefaultBottom);
    rect = {x, y, x + cw, y + ch};
    CreateWindowExW(0, kClass, platform::widen(lang(kTitleString)).c_str(), kStyle, x, y, cw, ch, host.main,
                    nullptr, host.instance, this);
    log("navigation window " + std::string(window ? "open" : "failed") + " at " + std::to_string(x) +
        "," + std::to_string(y) + " " + std::to_string(cw) + "x" + std::to_string(ch));
    // The play area goes black unless the state is 2 [BYTES seg6:0x1d45 seg6:0x1d4a seg6:0x1d51].
    if (!(host.state && host.state() == 2) && host.black_play_area) host.black_play_area();
    // seg6:0x1e68(1), the demo pilot, for PlayMode != 0 in a demo [BYTES seg6:0x1d6c seg6:0x1d82].
    if (host.play_mode && host.player && host.play_mode() != 0 && host.player() == 0) {
        if (parts.demo_pilot) parts.demo_pilot(1);
        else todo("Navigation demo pilot", "seg6:0x1e68");
    }
}

void NavWindow::State::close() {  // seg6:0x2ebc
    if (!window) return;
    // DGROUP:0x1d40 = now + 1000 [BYTES seg6:0x2ede]: no instruction reads that dword
    // (shell.md "DEMO and PLAY"), so the port does not keep it.
    if (host.ini) {
        try {
            for (const auto& kv : close_writes(rect.left, rect.top, rect.right, rect.bottom))
                host.ini->set_int(settings::kGameSection, kv.first, kv.second);
            if (host.ini_changed) host.ini_changed();
        } catch (const std::exception& x) {
            log_caught(std::string("Nav keys: ") + x.what());
        }
    }
    const bool torn = host.torn_down && host.torn_down();
    // Outside the teardown, seg10:0x7db8 (ordinal 7 command 2) purges the deferred sound slots
    // before the main window is enabled [BYTES seg6:0x2fca seg6:0x2fd1 seg6:0x2fdc].
    if (!torn && host.reset_sounds) host.reset_sounds();
    if (!torn && host.main) EnableWindow(host.main, TRUE);
    HWND h = window;
    window = nullptr;  // [BYTES seg6:0x2ff1]
    if (IsWindow(h)) DestroyWindow(h);
    free_gdi();  // [BYTES seg6:0x2fa0 seg6:0x2fbf]
    if (!torn && host.main) {
        ShowWindow(host.main, SW_SHOW);
        SetActiveWindow(host.main);
        // The window that went uncovers the main window, whose WM_PAINT gives rand() its next seed
        // (rng.md "Seeds"). A composited desktop keeps the picture and sends none, so the port asks for
        // it [DESIGN] [BYTES seg2:0x7ca-0x7dc].
        if (host.repaint_main) host.repaint_main();
        else InvalidateRect(host.main, nullptr, FALSE);
    }
}

int NavWindow::State::enter() {  // seg6:0x301a
    if (open_arg == 0) return 0;  // DGROUP:0xd20 [BYTES seg6:0x302e]
    if (host.state && host.state() == 1) return 0;  // DGROUP:0x90f4 [BYTES seg6:0x3035]
    if (parts.enter) return parts.enter();
    if (!live.walker) return 0;
    // Step 1: DGROUP:0x38c8 = DGROUP:0x6990 [BYTES seg6:0x3044]. The built-in rows are Parts'
    // (steps 2 to 6); without them the port refuses them.
    const std::string label = dir;
    if (classify(dir, strings) != RowKind::kDirectory) {
        todo("Navigation Enter on a built-in level (Demon's Gate, races, duels)", "seg6:0x3049");
        return 0;
    }
    // Step 7: seg6:0x4190(DGROUP:0x38c8) and seg6:0x3f4c(DGROUP:0x6990) < 2 [BYTES seg6:0x3666
    // seg6:0x366e seg6:0x3675 seg6:0x367e].
    if (!live.walker->has_exe(label, "seg6:0x301a via seg6:0x4190")) return 0;
    if (state_of(dir) >= kStateComplete) return 0;
    return accept(label);
}

int NavWindow::State::accept(const std::string& label) {  // seg6:0x3686
    const EnterAction a = enter_action(true, host.wave ? host.wave() : 0,
                                       host.restored ? host.restored() : 0);
    bool added = false;
    const int r = recs().enter(dir, &added);  // seg6:0x36b6
    if (r < 0) {
        // The 99th record would end past the 64 KB block [BYTES seg6:0x3775]: the port refuses
        // Enter, so the wave's +0x1d0 and counters never land on another directory's record
        // [OPEN: ADR 0012 line owed].
        log("navigation Enter: refused, no room for a directory record of " + dir + " [OPEN]");
        return 0;
    }
    log("navigation Enter: record " + std::to_string(r) + (added ? " added for " : " found for ") + dir);
    ++last_accepted.serial;
    last_accepted.record = r;
    last_accepted.added = added;
    last_accepted.dir = dir;
    accepted_row = selected_row;  // DGROUP:0xd1c = DGROUP:0x94b4
    if (host.entered) host.entered(label);
    if (a == EnterAction::kRequestWave) {
        log("navigation Enter: state request 1");
        if (host.request_state) host.request_state(1);
    } else if (host.arm_debriefing) {
        host.arm_debriefing();
    }
    close();
    return 1;
}

// ---- the rows, for the parts and the demo pilot too

int NavWindow::State::state_of(const std::string& path) { return state_digit(path, live.game, recs(), strings); }

void NavWindow::State::select_row(int index) {
    if (HWND l = dir_list()) SendMessageW(l, LB_SETCURSEL, static_cast<WPARAM>(index), 0);
    selected_row = index;
    select_current();
}

void NavWindow::State::expand_or_collapse() {
    HWND l = dir_list();
    if (!l || !live.tree) return;
    const int sel = cursel();
    if (sel < 0) return;
    const int sub = live.tree->sub_digit(sel);  // seg6:0x5260
    if (sub != kSubCollapsed && sub != kSubExpanded) return;
    RedrawOff off(l);
    if (sub == kSubCollapsed) live.tree->expand(sel, dir);  // seg6:0x4f46 on DGROUP:0x6990
    else live.tree->collapse(sel);           // seg6:0x511c
    replay();
    SendMessageW(l, LB_SETCURSEL, static_cast<WPARAM>(sel), 0);  // [BYTES seg6:0x4f46 seg6:0x511c]
}

std::vector<std::string> unset_inputs(const Host& h) {
    std::vector<std::string> v;
    if (!h.lang) v.push_back("lang");
    if (!h.edition) v.push_back("edition");
    if (!h.player) v.push_back("player");
    if (!h.store) v.push_back("store");
    if (!h.command_line) v.push_back("command_line");
    if (!h.demo_type) v.push_back("demo_type");
    if (!h.wave) v.push_back("wave");
    if (!h.restored) v.push_back("restored");
    if (!h.entered) v.push_back("entered");
    return v;
}

NavWindow::NavWindow() : state_(base::make_zeroed<State>()) {}

NavWindow::~NavWindow() {
    // A window that is still up, as after an exception that ended the program, stays up and loses
    // the state [DESIGN].
    if (state_->window) SetWindowLongPtrW(state_->window, GWLP_USERDATA, 0);
}

bool NavWindow::install(const Host& host) {
    state_->host = host;
    // An input the game leaves unset falls back to a default that is wrong for some copies
    // (edition 0 locks the built-in levels of a registered copy).
    for (const std::string& n : unset_inputs(host))
        if (host.log) host.log("IS_NAV: Host::" + n + " is not set");
    UnregisterClassW(kClass, host.instance);
    WNDCLASSW wc{};
    wc.style = 0xb;  // CS_VREDRAW | CS_HREDRAW | CS_DBLCLKS, as start-up step 12
    wc.lpfnWndProc = State::nav_proc;
    wc.hInstance = host.instance;
    wc.hIcon = host.icon;  // borrowed: the program's GAME icon (Host::icon)
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);  // a shared system cursor, never destroyed
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(LTGRAY_BRUSH));  // a stock object
    wc.lpszClassName = kClass;
    return RegisterClassW(&wc) != 0;
}

void NavWindow::attach(HWND main, HFONT font) {
    state_->host.main = main;
    state_->host.font = font;
}

void NavWindow::set_parts(const Parts& parts) { state_->parts = parts; }

HWND NavWindow::window() const { return state_->window; }
void NavWindow::open(int arg, int drive_offset) { state_->open(arg, drive_offset); }
void NavWindow::close() { state_->close(); }
int NavWindow::enter() { return state_->enter(); }
int NavWindow::accept(const std::string& label) { return state_->accept(label); }

const Accepted& NavWindow::last_accepted() const { return state_->last_accepted; }

bool NavWindow::record_room() {
    return state_->recs().find(state_->dir) >= 0 ||
           static_cast<int>(state_->recs().list.size()) < Records::kMax;
}

int NavWindow::selected() const { return state_->selected_row; }
int NavWindow::row_count() const { return state_->live.tree ? state_->live.tree->count() : 0; }
std::string& NavWindow::directory() { return state_->dir; }
int NavWindow::drive_offset() const { return state_->drive; }
bool NavWindow::armed() const { return state_->open_arg != 0; }
Tree* NavWindow::tree() { return state_->window ? state_->live.tree.get() : nullptr; }
Walker* NavWindow::walker() { return state_->window ? state_->live.walker.get() : nullptr; }
Records& NavWindow::records() { return state_->recs(); }
Strings& NavWindow::strings() { return state_->strings; }
Game NavWindow::game() const { return state_->live.game; }
const Selected& NavWindow::selection() const { return state_->selection; }

int NavWindow::state_of(const std::string& path) { return state_->state_of(path); }
void NavWindow::select_row(int index) { state_->select_row(index); }
void NavWindow::expand_or_collapse() { state_->expand_or_collapse(); }

}  // namespace is::nav
#endif
