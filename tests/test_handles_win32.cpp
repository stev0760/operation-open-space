// The Win32 owners and guards of src/platform/handles_win32.h on the real API (Wine in CTest):
// after an owner's scope its object is gone, a guard puts the DC's previous object back before
// the object's owner deletes it, a memory DC with its bitmap lets go of all three, a moved-from
// owner releases nothing, and the window and paint DCs go back to their window. Win32 only.
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>  // CommandLineToArgvW

#include <string>
#include <type_traits>
#include <utility>

#include "doctest.h"
#include "platform/handles_win32.h"

namespace pf = is::platform;

namespace {

static_assert(!std::is_convertible_v<pf::UniqueBrush, HGDIOBJ>, "DeleteObject(owner) does not compile");
static_assert(!std::is_convertible_v<pf::UniqueDc, HDC>);
static_assert(!std::is_convertible_v<pf::WindowDc, HDC>);
static_assert(!std::is_convertible_v<pf::BitmapDc, HDC>);
static_assert(!std::is_convertible_v<pf::UniqueKernelHandle, HANDLE>);
static_assert(!std::is_copy_constructible_v<pf::UniquePen> && std::is_nothrow_move_constructible_v<pf::UniquePen>);
static_assert(!std::is_copy_constructible_v<pf::BitmapDc> && std::is_nothrow_move_constructible_v<pf::BitmapDc>);
static_assert(!std::is_copy_constructible_v<pf::SelectGuard> && std::is_nothrow_move_constructible_v<pf::SelectGuard>);
static_assert(!std::is_move_constructible_v<pf::PaintDc> && !std::is_move_constructible_v<pf::SaveDcGuard>);
static_assert(std::is_nothrow_move_constructible_v<pf::WindowDc>);

// A plain hidden window of a class with no class or own DC, so GetDC and BeginPaint hand out
// cache DCs, which a second ReleaseDC reports as already released (0). Window classes and
// windows are not this step's handles; the fixture destroys its own.
class TestWindow {
public:
    TestWindow() {
        WNDCLASSW wc{};
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = kClass;
        RegisterClassW(&wc);  // the result is not read: an earlier test case may have registered it
        hwnd_ = CreateWindowExW(0, kClass, L"handles", WS_POPUP, 0, 0, 64, 48, nullptr, nullptr,
                                GetModuleHandleW(nullptr), nullptr);
    }
    ~TestWindow() {
        if (hwnd_) DestroyWindow(hwnd_);
    }
    TestWindow(const TestWindow&) = delete;
    TestWindow& operator=(const TestWindow&) = delete;
    HWND get() const { return hwnd_; }

private:
    static constexpr const wchar_t* kClass = L"IsHandlesTest";
    HWND hwnd_ = nullptr;
};

}  // namespace

TEST_CASE("handles win32: each GDI owner deletes its object at the end of its scope") {
    HBRUSH brush = nullptr;
    HPEN pen = nullptr;
    HFONT font = nullptr;
    HBITMAP bitmap = nullptr;
    HRGN region = nullptr;
    HDC dc = nullptr;
    {
        const pf::UniqueBrush b(CreateSolidBrush(RGB(1, 2, 3)));
        const pf::UniquePen p(CreatePen(PS_SOLID, 1, RGB(4, 5, 6)));
        const pf::UniqueFont f(CreateFontW(14, 0, 0, 0, 0, 0, 0, 0, ANSI_CHARSET, 0, 0, PROOF_QUALITY,
                                           VARIABLE_PITCH | FF_SWISS, L"Arial"));
        const pf::UniqueBitmap m(CreateBitmap(8, 8, 1, 1, nullptr));
        const pf::UniqueRegion r(CreateRectRgn(0, 0, 4, 4));
        const pf::UniqueDc d(CreateCompatibleDC(nullptr));
        REQUIRE(b);
        REQUIRE(p);
        REQUIRE(f);
        REQUIRE(m);
        REQUIRE(r);
        REQUIRE(d);
        brush = b.get();
        pen = p.get();
        font = f.get();
        bitmap = m.get();
        region = r.get();
        dc = d.get();
        CHECK(GetObjectType(brush) == OBJ_BRUSH);
        CHECK(GetObjectType(pen) == OBJ_PEN);
        CHECK(GetObjectType(font) == OBJ_FONT);
        CHECK(GetObjectType(bitmap) == OBJ_BITMAP);
        CHECK(GetObjectType(region) == OBJ_REGION);
        CHECK(GetObjectType(dc) == OBJ_MEMDC);
    }
    CHECK(GetObjectType(brush) == 0);
    CHECK(GetObjectType(pen) == 0);
    CHECK(GetObjectType(font) == 0);
    CHECK(GetObjectType(bitmap) == 0);
    CHECK(GetObjectType(region) == 0);
    CHECK(GetObjectType(dc) == 0);
}

TEST_CASE("handles win32: a moved-from owner deletes nothing; the new owner deletes once") {
    pf::UniqueBrush outer;
    HBRUSH h = nullptr;
    {
        pf::UniqueBrush inner(CreateSolidBrush(RGB(7, 8, 9)));
        h = inner.get();
        outer = std::move(inner);
        CHECK_FALSE(inner);  // the moved-from state is the test
    }
    CHECK(GetObjectType(h) == OBJ_BRUSH);  // the moved-from owner's scope ended: still there
    CHECK(outer.get() == h);
    outer.reset();
    CHECK(GetObjectType(h) == 0);
}

TEST_CASE("handles win32: a selection guard puts the previous object back before its owner deletes it") {
    const pf::UniqueDc dc(CreateCompatibleDC(nullptr));
    REQUIRE(dc);
    const HGDIOBJ brush0 = GetCurrentObject(dc.get(), OBJ_BRUSH);
    const HGDIOBJ pen0 = GetCurrentObject(dc.get(), OBJ_PEN);
    HBRUSH brush = nullptr;
    {
        const pf::UniqueBrush b(CreateSolidBrush(RGB(10, 20, 30)));
        const pf::SelectGuard selected(dc.get(), b.get());  // after the owner: undone first
        brush = b.get();
        CHECK(selected);
        CHECK(selected.previous() == brush0);
        CHECK(GetCurrentObject(dc.get(), OBJ_BRUSH) == brush);
    }
    CHECK(GetCurrentObject(dc.get(), OBJ_BRUSH) == brush0);
    // Deleted, not merely marked: an object deleted while still selected stays until it is
    // put out of the DC (DeleteObject fails on Windows, Wine defers it), and the DC lives on.
    CHECK(GetObjectType(brush) == 0);
    {
        const pf::UniquePen p(CreatePen(PS_SOLID, 1, RGB(1, 1, 1)));
        pf::SelectGuard selected(dc.get(), p.get());
        CHECK(GetCurrentObject(dc.get(), OBJ_PEN) == p.get());
        selected.restore();  // early, as an order of restores within one scope needs
        CHECK_FALSE(selected);
        CHECK(GetCurrentObject(dc.get(), OBJ_PEN) == pen0);
    }
    CHECK(GetCurrentObject(dc.get(), OBJ_PEN) == pen0);
}

TEST_CASE("handles win32: a selection guard with no object or no DC selects and restores nothing") {
    const pf::UniqueDc dc(CreateCompatibleDC(nullptr));
    REQUIRE(dc);
    const HGDIOBJ brush0 = GetCurrentObject(dc.get(), OBJ_BRUSH);
    {
        const pf::SelectGuard none(dc.get(), nullptr);
        CHECK_FALSE(none);
        const pf::SelectGuard no_dc(nullptr, GetStockObject(BLACK_BRUSH));
        CHECK_FALSE(no_dc);
    }
    CHECK(GetCurrentObject(dc.get(), OBJ_BRUSH) == brush0);
    // A stock object is borrowed: the guard selects it and puts the old brush back.
    {
        const pf::SelectGuard stock(dc.get(), GetStockObject(BLACK_BRUSH));
        CHECK(GetCurrentObject(dc.get(), OBJ_BRUSH) == GetStockObject(BLACK_BRUSH));
    }
    CHECK(GetCurrentObject(dc.get(), OBJ_BRUSH) == brush0);
    CHECK(GetObjectType(GetStockObject(BLACK_BRUSH)) == OBJ_BRUSH);
}

TEST_CASE("handles win32: a moved selection guard restores once, from its new place") {
    const pf::UniqueDc dc(CreateCompatibleDC(nullptr));
    REQUIRE(dc);
    const HGDIOBJ brush0 = GetCurrentObject(dc.get(), OBJ_BRUSH);
    pf::SelectGuard outer;
    {
        pf::SelectGuard inner(dc.get(), GetStockObject(GRAY_BRUSH));
        outer = std::move(inner);
    }
    CHECK(GetCurrentObject(dc.get(), OBJ_BRUSH) == GetStockObject(GRAY_BRUSH));
    outer.restore();
    CHECK(GetCurrentObject(dc.get(), OBJ_BRUSH) == brush0);
}

TEST_CASE("handles win32: a memory DC with its bitmap keeps it selected and releases all three") {
    HDC dc = nullptr;
    HBITMAP bitmap = nullptr;
    {
        pf::UniqueBitmap b(CreateBitmap(16, 8, 1, 1, nullptr));
        pf::UniqueDc d(CreateCompatibleDC(nullptr));
        REQUIRE(b);
        REQUIRE(d);
        bitmap = b.get();
        dc = d.get();
        const HGDIOBJ own_bitmap = GetCurrentObject(dc, OBJ_BITMAP);
        pf::BitmapDc image(std::move(d), std::move(b));
        CHECK(image);
        CHECK(image.dc() == dc);
        CHECK(image.bitmap() == bitmap);
        CHECK(GetCurrentObject(dc, OBJ_BITMAP) == bitmap);
        CHECK(own_bitmap != bitmap);
        // A move hands all three over; the moved-from object releases nothing.
        pf::BitmapDc moved;
        {
            pf::BitmapDc inner(std::move(image));
            CHECK_FALSE(image);  // the moved-from state is the test
            moved = std::move(inner);
        }
        CHECK(GetObjectType(dc) == OBJ_MEMDC);
        CHECK(GetObjectType(bitmap) == OBJ_BITMAP);
        CHECK(GetCurrentObject(dc, OBJ_BITMAP) == bitmap);
        CHECK(moved.dc() == dc);
    }
    CHECK(GetObjectType(dc) == 0);
    CHECK(GetObjectType(bitmap) == 0);
}

TEST_CASE("handles win32: a memory DC with its bitmap made of a missing part releases what it has") {
    HBITMAP bitmap = nullptr;
    {
        pf::UniqueBitmap b(CreateBitmap(8, 8, 1, 1, nullptr));
        bitmap = b.get();
        const pf::BitmapDc image(pf::UniqueDc{}, std::move(b));
        CHECK_FALSE(image);
        CHECK(image.bitmap() == bitmap);
        CHECK(image.dc() == nullptr);
    }
    CHECK(GetObjectType(bitmap) == 0);
}

TEST_CASE("handles win32: reassigning a memory DC with its bitmap releases the old three first") {
    pf::UniqueDc first_dc(CreateCompatibleDC(nullptr));
    pf::UniqueBitmap first_bitmap(CreateBitmap(8, 8, 1, 1, nullptr));
    pf::BitmapDc image(std::move(first_dc), std::move(first_bitmap));
    const HDC old_dc = image.dc();
    const HBITMAP old_bitmap = image.bitmap();
    pf::UniqueBitmap b(CreateBitmap(4, 4, 1, 1, nullptr));
    pf::UniqueDc d(CreateCompatibleDC(nullptr));
    image = pf::BitmapDc(std::move(d), std::move(b));
    CHECK(GetObjectType(old_dc) == 0);
    CHECK(GetObjectType(old_bitmap) == 0);
    CHECK(GetCurrentObject(image.dc(), OBJ_BITMAP) == image.bitmap());
    image.reset();
    CHECK_FALSE(image);
}

TEST_CASE("handles win32: SaveDcGuard restores the DC's state at the end of its scope") {
    const pf::UniqueDc dc(CreateCompatibleDC(nullptr));
    REQUIRE(dc);
    SetTextColor(dc.get(), RGB(1, 2, 3));
    const HGDIOBJ brush0 = GetCurrentObject(dc.get(), OBJ_BRUSH);
    {
        const pf::SaveDcGuard saved(dc.get());
        CHECK(saved);
        SetTextColor(dc.get(), RGB(200, 100, 50));
        SelectObject(dc.get(), GetStockObject(BLACK_BRUSH));  // a stock object: nothing to delete
    }
    CHECK(GetTextColor(dc.get()) == RGB(1, 2, 3));
    CHECK(GetCurrentObject(dc.get(), OBJ_BRUSH) == brush0);
    const pf::SaveDcGuard none(nullptr);
    CHECK_FALSE(none);
}

TEST_CASE("handles win32: a window DC goes back to its window at the end of its scope") {
    const TestWindow window;
    REQUIRE(window.get());
    HDC dc = nullptr;
    {
        const pf::WindowDc d(window.get());
        REQUIRE(d);
        dc = d.get();
        CHECK(d.window() == window.get());
    }
    // A cache DC that its owner gave back is not released again.
    CHECK(ReleaseDC(window.get(), dc) == 0);
    // GetDCEx's DC, adopted.
    {
        const pf::WindowDc d(window.get(), GetDCEx(window.get(), nullptr, DCX_CACHE | DCX_CLIPCHILDREN));
        REQUIRE(d);
        dc = d.get();
    }
    CHECK(ReleaseDC(window.get(), dc) == 0);
    // A move hands the DC over; the moved-from owner gives nothing back.
    pf::WindowDc outer;
    {
        pf::WindowDc inner(window.get());
        dc = inner.get();
        outer = std::move(inner);
        CHECK_FALSE(inner);  // the moved-from state is the test
    }
    CHECK(outer.get() == dc);
    outer.reset();
    CHECK(ReleaseDC(window.get(), dc) == 0);
    const pf::WindowDc none;
    CHECK_FALSE(none);
}

TEST_CASE("handles win32: a paint DC is BeginPaint and EndPaint around its scope") {
    const TestWindow window;
    REQUIRE(window.get());
    InvalidateRect(window.get(), nullptr, FALSE);
    HDC dc = nullptr;
    {
        const pf::PaintDc paint(window.get());
        dc = paint.get();
        CHECK(paint);
        CHECK(paint.paint().hdc == dc);
    }
    CHECK(dc != nullptr);
    CHECK(GetUpdateRect(window.get(), nullptr, FALSE) == FALSE);  // BeginPaint validated it
    CHECK(ReleaseDC(window.get(), dc) == 0);                      // EndPaint gave the DC back
}

TEST_CASE("handles win32: kernel and search owners close, and the failure values are no handles") {
    HANDLE event = nullptr;
    {
        const pf::UniqueKernelHandle e(CreateEventW(nullptr, FALSE, FALSE, nullptr));
        REQUIRE(e);
        event = e.get();
        DWORD flags = 0;
        CHECK(GetHandleInformation(event, &flags) != 0);
    }
    DWORD flags = 0;
    CHECK(GetHandleInformation(event, &flags) == 0);
    {
        const pf::UniqueKernelHandle file(CreateFileW(L"Z:\\no\\such\\directory\\file.bin", GENERIC_READ, 0, nullptr,
                                                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
        CHECK_FALSE(file);
        CHECK(file.get() == INVALID_HANDLE_VALUE);  // held as the call gave it, never closed
        const pf::UniqueKernelHandle empty;
        CHECK_FALSE(empty);
    }
    wchar_t dir[MAX_PATH] = L"";
    REQUIRE(GetSystemDirectoryW(dir, MAX_PATH) > 0);
    HANDLE search = nullptr;
    {
        WIN32_FIND_DATAW d{};
        const pf::UniqueFindHandle f(FindFirstFileW((std::wstring(dir) + L"\\*").c_str(), &d));
        REQUIRE(f);
        search = f.get();
        CHECK(FindNextFileW(search, &d) != 0);
        const pf::UniqueFindHandle failed(FindFirstFileW(L"Z:\\no\\such\\directory\\*", &d));
        CHECK_FALSE(failed);
        const pf::UniqueFindHandle empty;
        CHECK_FALSE(empty);
        CHECK(empty.get() == INVALID_HANDLE_VALUE);
    }
    WIN32_FIND_DATAW d{};
    CHECK(FindNextFileW(search, &d) == 0);  // closed
}

TEST_CASE("handles win32: menu, icon, accelerator and local-memory owners release theirs") {
    HMENU menu = nullptr;
    {
        const pf::UniqueMenu m(CreatePopupMenu());
        REQUIRE(m);
        menu = m.get();
        CHECK(IsMenu(menu));
    }
    CHECK_FALSE(IsMenu(menu));
    HICON icon = nullptr;
    {
        const pf::UniqueBitmap mask(CreateBitmap(32, 32, 1, 1, nullptr));
        const pf::UniqueBitmap colour(CreateBitmap(32, 32, 1, 1, nullptr));
        ICONINFO ii{};
        ii.fIcon = TRUE;
        ii.hbmMask = mask.get();
        ii.hbmColor = colour.get();
        const pf::UniqueIcon i(CreateIconIndirect(&ii));  // copies the two bitmaps
        REQUIRE(i);
        icon = i.get();
        ICONINFO back{};
        CHECK(GetIconInfo(icon, &back) != 0);
        const pf::UniqueBitmap back_mask(back.hbmMask);    // GetIconInfo's copies are the caller's
        const pf::UniqueBitmap back_colour(back.hbmColor);
    }
    ICONINFO gone{};
    CHECK(GetIconInfo(icon, &gone) == 0);
    HACCEL accel = nullptr;
    {
        ACCEL a{FVIRTKEY, 'A', 1};
        const pf::UniqueAccelerators t(CreateAcceleratorTableW(&a, 1));
        REQUIRE(t);
        accel = t.get();
        CHECK(CopyAcceleratorTableW(accel, nullptr, 0) == 1);
    }
    CHECK(CopyAcceleratorTableW(accel, nullptr, 0) == 0);
    {
        int argc = 0;
        const pf::UniqueLocalMemory<LPWSTR*> argv(CommandLineToArgvW(L"one two", &argc));
        REQUIRE(argv);
        CHECK(argc == 2);
    }
}

TEST_CASE("handles win32: a COM-memory owner frees its memory, a null one frees nothing") {
    {
        const pf::UniqueCoTaskMemory<PWSTR> path(static_cast<PWSTR>(CoTaskMemAlloc(8 * sizeof(wchar_t))));
        REQUIRE(path);
        path.get()[0] = L'x';
        CHECK(path.get()[0] == L'x');
    }
    const pf::UniqueCoTaskMemory<PWSTR> empty;
    CHECK_FALSE(empty);
}

TEST_CASE("handles win32: a global-memory owner and its lock guard unlock, then free or give away") {
    pf::UniqueGlobalMemory memory(GlobalAlloc(GMEM_MOVEABLE, 16));
    REQUIRE(memory);
    {
        const pf::GlobalLockGuard lock(memory.get());
        REQUIRE(lock.data() != nullptr);
        static_cast<unsigned char*>(lock.data())[15] = 7;
        CHECK((GlobalFlags(memory.get()) & GMEM_LOCKCOUNT) == 1);
    }
    CHECK((GlobalFlags(memory.get()) & GMEM_LOCKCOUNT) == 0);
    const HGLOBAL raw = memory.release();  // given away, as to the clipboard
    CHECK_FALSE(memory);
    CHECK(GlobalSize(raw) >= 16);          // not freed by the owner that let it go
    memory.reset(raw);                     // taken back, so that it is freed at the end
    const pf::GlobalLockGuard none(nullptr);
    CHECK(none.data() == nullptr);
}

TEST_CASE("handles win32: a maybe-owned kernel handle closes what it owns and leaves a borrowed one") {
    const pf::UniqueKernelHandle other(CreateEventW(nullptr, FALSE, FALSE, nullptr));
    REQUIRE(other);
    HANDLE made = nullptr;
    {
        const pf::MaybeOwnedKernelHandle owned =
            pf::UniqueKernelHandle(CreateEventW(nullptr, FALSE, FALSE, nullptr));
        const pf::MaybeOwnedKernelHandle borrowed = pf::MaybeOwnedKernelHandle::borrowed(other.get());
        REQUIRE(owned);
        CHECK(borrowed);
        made = owned.get();
    }
    DWORD flags = 0;
    CHECK(GetHandleInformation(made, &flags) == 0);
    CHECK(GetHandleInformation(other.get(), &flags) != 0);
}

TEST_CASE("handles win32: a maybe-owned brush deletes what it owns and leaves a borrowed one") {
    HBRUSH made = nullptr;
    const HBRUSH stock = static_cast<HBRUSH>(GetStockObject(GRAY_BRUSH));
    {
        const pf::MaybeOwnedBrush owned = pf::UniqueBrush(CreateSolidBrush(RGB(9, 9, 9)));
        const pf::MaybeOwnedBrush borrowed = pf::MaybeOwnedBrush::borrowed(stock);
        made = owned.get();
        CHECK(owned.owned());
        CHECK_FALSE(borrowed.owned());
        CHECK(GetObjectType(made) == OBJ_BRUSH);
    }
    CHECK(GetObjectType(made) == 0);
    CHECK(GetObjectType(stock) == OBJ_BRUSH);
}

TEST_CASE("handles win32: a selection guard whose SelectObject fails holds nothing and puts nothing back") {
    const pf::UniqueBitmap bitmap(CreateBitmap(8, 8, 1, 1, nullptr));
    const pf::UniqueDc first(CreateCompatibleDC(nullptr));
    const pf::UniqueDc second(CreateCompatibleDC(nullptr));
    REQUIRE(bitmap);
    REQUIRE(first);
    REQUIRE(second);
    const HGDIOBJ own = GetCurrentObject(second.get(), OBJ_BITMAP);
    const pf::SelectGuard selected(first.get(), bitmap.get());
    REQUIRE(selected);
    {
        // A bitmap is selected in one DC at a time [REF Win32 SDK SelectObject].
        const pf::SelectGuard refused(second.get(), bitmap.get());
        CHECK_FALSE(refused);
        CHECK(refused.previous() == nullptr);
        CHECK(GetCurrentObject(second.get(), OBJ_BITMAP) == own);
    }
    CHECK(GetCurrentObject(second.get(), OBJ_BITMAP) == own);
    CHECK(GetCurrentObject(first.get(), OBJ_BITMAP) == bitmap.get());
}

TEST_CASE("handles win32: a selection guard assigned over a live one undoes that one first") {
    const pf::UniqueDc a(CreateCompatibleDC(nullptr));
    const pf::UniqueDc b(CreateCompatibleDC(nullptr));
    REQUIRE(a);
    REQUIRE(b);
    const HGDIOBJ a0 = GetCurrentObject(a.get(), OBJ_BRUSH), b0 = GetCurrentObject(b.get(), OBJ_BRUSH);
    pf::SelectGuard guard(a.get(), GetStockObject(GRAY_BRUSH));
    guard = pf::SelectGuard(b.get(), GetStockObject(BLACK_BRUSH));
    CHECK(GetCurrentObject(a.get(), OBJ_BRUSH) == a0);
    CHECK(GetCurrentObject(b.get(), OBJ_BRUSH) == GetStockObject(BLACK_BRUSH));
    pf::SelectGuard& self = guard;  // a self-move keeps the selection
    guard = std::move(self);
    CHECK(guard);
    CHECK(GetCurrentObject(b.get(), OBJ_BRUSH) == GetStockObject(BLACK_BRUSH));
    guard.restore();
    CHECK(GetCurrentObject(b.get(), OBJ_BRUSH) == b0);
}

TEST_CASE("handles win32: a memory DC without a bitmap is released, and a self-move changes nothing") {
    HDC dc = nullptr;
    {
        pf::UniqueDc d(CreateCompatibleDC(nullptr));
        REQUIRE(d);
        dc = d.get();
        const pf::BitmapDc image(std::move(d), pf::UniqueBitmap{});
        CHECK_FALSE(image);
        CHECK(image.dc() == dc);
        CHECK(image.bitmap() == nullptr);
    }
    CHECK(GetObjectType(dc) == 0);
    pf::UniqueDc d(CreateCompatibleDC(nullptr));
    pf::UniqueBitmap b(CreateBitmap(8, 8, 1, 1, nullptr));
    pf::BitmapDc image(std::move(d), std::move(b));
    REQUIRE(image);
    pf::BitmapDc& self = image;
    image = std::move(self);
    CHECK(image);
    CHECK(GetObjectType(image.dc()) == OBJ_MEMDC);
    CHECK(GetCurrentObject(image.dc(), OBJ_BITMAP) == image.bitmap());
}

TEST_CASE("handles win32: a process-heap owner frees what a call allocated") {
    const pf::UniqueHeapMemory<LPWSTR> path(
        static_cast<LPWSTR>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 8 * sizeof(wchar_t))));
    REQUIRE(path);
    CHECK(HeapValidate(GetProcessHeap(), 0, path.get()) != 0);
    const pf::UniqueHeapMemory<LPWSTR> empty;
    CHECK_FALSE(empty);
}
#endif  // _WIN32
