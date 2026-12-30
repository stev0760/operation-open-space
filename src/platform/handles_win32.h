// The Win32 handles' owners and the DC guards (platform/unique_handle.h's template with Win32
// traits). Header-only, Windows only: a host build sees an empty header. Every type says what it
// owns and when it lets go; tests/test_handles_win32.cpp shows each in use [DESIGN].
//
// Rules of use:
// - A handle the code acquires goes into its owner in the statement that acquires it. A handle
//   in a signature, a handle lent with get(), a stock object (GetStockObject) and a handle that
//   Windows owns are borrowed: they stay raw handles and never go into an owner.
// - The order of release is the reverse of the order of declaration. A guard that selects an
//   object into a DC is declared after the object's owner and after the DC's owner, so that it
//   puts the DC's previous object back before either is released. Class members follow the
//   same rule; say so beside them where the order carries the correctness.
// - The close functions' BOOL results are not read: a release that fails leaves an owner
//   nothing it could do.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include <objbase.h>  // CoTaskMemFree, which WIN32_LEAN_AND_MEAN leaves out of windows.h

#include <utility>

#include "platform/unique_handle.h"

namespace is::platform {

// ---- GDI objects: DeleteObject

// A pen, brush, font, bitmap or region this code created. Never a stock object, and never
// an object still selected into a DC: a SelectGuard declared after the owner puts it out first.
template <class Handle>
struct GdiObjectTraits {
    using handle_type = Handle;
    static handle_type invalid() noexcept { return nullptr; }
    static void close(handle_type h) noexcept { DeleteObject(h); }
};

using UniqueBrush = UniqueHandle<GdiObjectTraits<HBRUSH>>;
using UniquePen = UniqueHandle<GdiObjectTraits<HPEN>>;
using UniqueFont = UniqueHandle<GdiObjectTraits<HFONT>>;
using UniqueBitmap = UniqueHandle<GdiObjectTraits<HBITMAP>>;
// A region: SelectClipRgn copies it, so the region may go at once; no guard selects a region.
using UniqueRegion = UniqueHandle<GdiObjectTraits<HRGN>>;

// A brush or pen that is either created here (owned) or another's: a stock object, a pool's
// long-lived brush, the pen a DC held before (borrowed). For pools that mix the two, and for
// functions that hand a caller a brush or pen it may or may not own.
using MaybeOwnedBrush = MaybeOwned<GdiObjectTraits<HBRUSH>>;
using MaybeOwnedPen = MaybeOwned<GdiObjectTraits<HPEN>>;

// ---- device contexts

// A DC this code created, with CreateCompatibleDC or CreateDCW: DeleteDC. A DC from GetDC or
// GetDCEx is a WindowDc, one from BeginPaint a PaintDc.
struct CreatedDcTraits {
    using handle_type = HDC;
    static handle_type invalid() noexcept { return nullptr; }
    static void close(handle_type h) noexcept { DeleteDC(h); }
};
using UniqueDc = UniqueHandle<CreatedDcTraits>;

// A window's DC and its window, for WindowDc.
struct WindowDcHandle {
    HWND window = nullptr;
    HDC dc = nullptr;
    friend bool operator==(const WindowDcHandle& a, const WindowDcHandle& b) noexcept {
        return a.window == b.window && a.dc == b.dc;
    }
};
struct WindowDcTraits {
    using handle_type = WindowDcHandle;
    static handle_type invalid() noexcept { return {}; }
    // GetDC(nullptr) is the screen's DC, released to the null window: the DC decides.
    static bool is_valid(const handle_type& h) noexcept { return h.dc != nullptr; }
    static void close(const handle_type& h) noexcept { ReleaseDC(h.window, h.dc); }
};

// A DC of a window from GetDC (or one GetDCEx gave), released to the window it came from
// (ReleaseDC) when the owner ends. Move-only.
class WindowDc {
public:
    WindowDc() noexcept = default;
    // GetDC(window).
    explicit WindowDc(HWND window) noexcept : dc_(WindowDcHandle{window, GetDC(window)}) {}
    // Adopts `dc`, which GetDC or GetDCEx gave for `window`.
    WindowDc(HWND window, HDC dc) noexcept : dc_(WindowDcHandle{window, dc}) {}

    HDC get() const noexcept { return dc_.get().dc; }
    HWND window() const noexcept { return dc_.get().window; }
    explicit operator bool() const noexcept { return static_cast<bool>(dc_); }
    // Releases the DC now.
    void reset() noexcept { dc_.reset(); }

private:
    UniqueHandle<WindowDcTraits> dc_;
};

// BeginPaint in the constructor, EndPaint in the destructor, with the PAINTSTRUCT between.
// EndPaint follows every BeginPaint, also when BeginPaint gave no DC: EndPaint is
// required for each call of BeginPaint [REF Win32 SDK EndPaint]. A paint is one scope: where code after the paint must run before the scope ends, put the
// paint in a block of its own. Neither copied nor moved.
class PaintDc {
public:
    explicit PaintDc(HWND window) noexcept : window_(window), dc_(BeginPaint(window_, &paint_)) {}
    ~PaintDc() {
        if (window_) EndPaint(window_, &paint_);
    }
    PaintDc(const PaintDc&) = delete;
    PaintDc& operator=(const PaintDc&) = delete;

    HDC get() const noexcept { return dc_; }
    const PAINTSTRUCT& paint() const noexcept { return paint_; }
    explicit operator bool() const noexcept { return dc_ != nullptr; }

private:
    HWND window_ = nullptr;
    PAINTSTRUCT paint_{};  // declared before dc_: BeginPaint fills it while dc_ is initialised
    HDC dc_ = nullptr;
};

// ---- selections

// Selects an object into a DC in its constructor and puts the DC's previous object back in its
// destructor (or at restore()). Declared after the object's owner and after the DC's owner, so
// the object is out of the DC before it is deleted. A null DC or object selects nothing; when
// SelectObject fails (it returns null) nothing is selected and nothing is put back. Not for a
// region: SelectObject gives a region's complexity, not a previous object (use SelectClipRgn).
// Where the original leaves an object selected on purpose, no guard is used. Move-only (a
// class member, as in BitmapDc); a moved-from guard puts nothing back.
class SelectGuard {
public:
    SelectGuard() noexcept = default;
    SelectGuard(HDC dc, HGDIOBJ object) noexcept {
        if (!dc || !object) return;
        const HGDIOBJ previous = SelectObject(dc, object);
        if (!previous || previous == HGDI_ERROR) return;
        dc_ = dc;
        previous_ = previous;
    }
    SelectGuard(SelectGuard&& other) noexcept
        : dc_(std::exchange(other.dc_, nullptr)), previous_(std::exchange(other.previous_, nullptr)) {}
    SelectGuard& operator=(SelectGuard&& other) noexcept {
        if (this != &other) {
            restore();
            dc_ = std::exchange(other.dc_, nullptr);
            previous_ = std::exchange(other.previous_, nullptr);
        }
        return *this;
    }
    SelectGuard(const SelectGuard&) = delete;
    SelectGuard& operator=(const SelectGuard&) = delete;
    ~SelectGuard() { restore(); }

    // Puts the previous object back now, where the original's order of restores must stay
    // within one scope; the destructor then does nothing.
    void restore() noexcept {
        if (!dc_) return;
        SelectObject(dc_, previous_);  // the object selected by the constructor comes out
        dc_ = nullptr;
        previous_ = nullptr;
    }
    // The object the DC held before.
    HGDIOBJ previous() const noexcept { return previous_; }
    // Whether a selection is still to be undone.
    explicit operator bool() const noexcept { return dc_ != nullptr; }

private:
    HDC dc_ = nullptr;
    HGDIOBJ previous_ = nullptr;
};

// SaveDC in the constructor and RestoreDC to that level in the destructor, so everything the
// scope selects and sets on the DC comes back. A null DC or a failed SaveDC restores nothing.
// Neither copied nor moved. For a save that spans two calls (a begin and an end), keep the
// level as the code does now; this guard is for one scope.
class SaveDcGuard {
public:
    explicit SaveDcGuard(HDC dc) noexcept : dc_(dc), level_(dc ? SaveDC(dc) : 0) {}
    ~SaveDcGuard() {
        if (level_ != 0) RestoreDC(dc_, level_);
    }
    SaveDcGuard(const SaveDcGuard&) = delete;
    SaveDcGuard& operator=(const SaveDcGuard&) = delete;

    int level() const noexcept { return level_; }
    explicit operator bool() const noexcept { return level_ != 0; }

private:
    HDC dc_ = nullptr;
    int level_ = 0;
};

// ---- a memory DC with its bitmap

// A bitmap selected into a memory DC for the life of this object (gfx::Surface, gfx::Presenter,
// the dialogs' images). It ends in the one right order, whatever the order the two were made
// in: the DC's own bitmap goes back in, the DC is deleted, then the bitmap. Either part may be
// missing (a failed create): what is there is still released, and nothing is selected unless
// both are there. Move-only.
class BitmapDc {
public:
    BitmapDc() noexcept = default;
    // Takes both and selects the bitmap into the DC. Make the two in their own statements, in
    // the order the original makes them, then hand them over.
    BitmapDc(UniqueDc dc, UniqueBitmap bitmap) noexcept
        : bitmap_(std::move(bitmap)), dc_(std::move(dc)) {
        if (dc_ && bitmap_) selection_ = SelectGuard(dc_.get(), bitmap_.get());
    }
    BitmapDc(BitmapDc&& other) noexcept
        : bitmap_(std::move(other.bitmap_)),
          dc_(std::move(other.dc_)),
          selection_(std::move(other.selection_)) {}
    BitmapDc& operator=(BitmapDc&& other) noexcept {
        if (this != &other) {
            reset();  // this object's three in their order, before it takes the other's
            bitmap_ = std::move(other.bitmap_);
            dc_ = std::move(other.dc_);
            selection_ = std::move(other.selection_);
        }
        return *this;
    }
    BitmapDc(const BitmapDc&) = delete;
    BitmapDc& operator=(const BitmapDc&) = delete;
    ~BitmapDc() { reset(); }

    HDC dc() const noexcept { return dc_.get(); }
    HBITMAP bitmap() const noexcept { return bitmap_.get(); }
    // Whether both the DC and the bitmap are there.
    explicit operator bool() const noexcept { return dc_ && bitmap_; }
    // The DC's own bitmap back, DeleteDC, DeleteObject(bitmap), in this order.
    void reset() noexcept {
        selection_.restore();
        dc_.reset();
        bitmap_.reset();
    }

private:
    // Declared in the order of making, so the members' own order of destruction is the right
    // one too (reset() writes it out): the selection is undone first, then the DC, then the
    // bitmap goes.
    UniqueBitmap bitmap_;
    UniqueDc dc_;
    SelectGuard selection_;
};

// ---- kernel objects, searches, memory

// A file, event or mutex: CloseHandle. CreateFileW fails with INVALID_HANDLE_VALUE and
// CreateEventW or CreateMutexW with null: neither is a handle, neither is closed, and the
// owner tests false for both (unique_handle.h, "A second invalid value").
struct KernelHandleTraits {
    using handle_type = HANDLE;
    static handle_type invalid() noexcept { return nullptr; }
    static bool is_valid(handle_type h) noexcept { return h != nullptr && h != INVALID_HANDLE_VALUE; }
    static void close(handle_type h) noexcept { CloseHandle(h); }
};
using UniqueKernelHandle = UniqueHandle<KernelHandleTraits>;
// A file that is either opened here (owned) or the process's own, a standard handle (borrowed).
using MaybeOwnedKernelHandle = MaybeOwned<KernelHandleTraits>;

// A FindFirstFileW search: FindClose. FindFirstFileW fails with INVALID_HANDLE_VALUE, which an
// empty owner holds too; null is not a search either.
struct FindHandleTraits {
    using handle_type = HANDLE;
    static handle_type invalid() noexcept { return INVALID_HANDLE_VALUE; }
    static bool is_valid(handle_type h) noexcept { return h != nullptr && h != INVALID_HANDLE_VALUE; }
    static void close(handle_type h) noexcept { FindClose(h); }
};
using UniqueFindHandle = UniqueHandle<FindHandleTraits>;

// Memory a Windows call allocated with LocalAlloc for the caller (CommandLineToArgvW's array):
// LocalFree. `Pointer` is the call's result type (LPWSTR* for CommandLineToArgvW).
template <class Pointer>
struct LocalMemoryTraits {
    using handle_type = Pointer;
    static handle_type invalid() noexcept { return nullptr; }
    static void close(handle_type p) noexcept { LocalFree(static_cast<HLOCAL>(p)); }
};
template <class Pointer>
using UniqueLocalMemory = UniqueHandle<LocalMemoryTraits<Pointer>>;

// Memory a shell or COM call allocated for the caller (SHGetKnownFolderPath's path):
// CoTaskMemFree. `Pointer` is the call's result type.
template <class Pointer>
struct CoTaskMemoryTraits {
    using handle_type = Pointer;
    static handle_type invalid() noexcept { return nullptr; }
    static void close(handle_type p) noexcept { CoTaskMemFree(p); }
};
template <class Pointer>
using UniqueCoTaskMemory = UniqueHandle<CoTaskMemoryTraits<Pointer>>;

// Memory a call allocated on the process heap for the caller (Wine's wine_get_dos_file_name):
// HeapFree. `Pointer` is the call's result type.
template <class Pointer>
struct HeapMemoryTraits {
    using handle_type = Pointer;
    static handle_type invalid() noexcept { return nullptr; }
    static void close(handle_type p) noexcept { HeapFree(GetProcessHeap(), 0, p); }
};
template <class Pointer>
using UniqueHeapMemory = UniqueHandle<HeapMemoryTraits<Pointer>>;

// Global memory from GlobalAlloc: GlobalFree, unless it is given away (SetClipboardData: the
// clipboard owns it from then on, so the owner release()s it).
struct GlobalMemoryTraits {
    using handle_type = HGLOBAL;
    static handle_type invalid() noexcept { return nullptr; }
    static void close(handle_type h) noexcept { GlobalFree(h); }
};
using UniqueGlobalMemory = UniqueHandle<GlobalMemoryTraits>;

// GlobalLock in the constructor, GlobalUnlock in the destructor; data() is null when the lock
// failed (nothing to unlock then). Declared after the memory's owner. Neither copied nor moved.
class GlobalLockGuard {
public:
    explicit GlobalLockGuard(HGLOBAL memory) noexcept
        : memory_(memory), data_(memory ? GlobalLock(memory) : nullptr) {}
    ~GlobalLockGuard() {
        if (data_) GlobalUnlock(memory_);
    }
    GlobalLockGuard(const GlobalLockGuard&) = delete;
    GlobalLockGuard& operator=(const GlobalLockGuard&) = delete;

    void* data() const noexcept { return data_; }

private:
    HGLOBAL memory_ = nullptr;
    void* data_ = nullptr;
};

// ---- USER objects

// A menu no window holds: DestroyMenu. A menu attached to a window with SetMenu or
// CreateWindowEx is the window's while it is attached (DestroyWindow destroys it): detach it
// (SetMenu(window, nullptr)) before the owner ends, as the exit sequence does.
struct MenuTraits {
    using handle_type = HMENU;
    static handle_type invalid() noexcept { return nullptr; }
    static void close(handle_type h) noexcept { DestroyMenu(h); }
};
using UniqueMenu = UniqueHandle<MenuTraits>;

// An icon this code created (CreateIconFromResourceEx, CreateIconIndirect): DestroyIcon. Not
// for a shared icon (LoadIcon); a window class that names the icon borrows it, so the owner
// outlives every window of that class.
struct IconTraits {
    using handle_type = HICON;
    static handle_type invalid() noexcept { return nullptr; }
    static void close(handle_type h) noexcept { DestroyIcon(h); }
};
using UniqueIcon = UniqueHandle<IconTraits>;

// An accelerator table from LoadAccelerators or CreateAcceleratorTable: DestroyAcceleratorTable.
struct AcceleratorTraits {
    using handle_type = HACCEL;
    static handle_type invalid() noexcept { return nullptr; }
    static void close(handle_type h) noexcept { DestroyAcceleratorTable(h); }
};
using UniqueAccelerators = UniqueHandle<AcceleratorTraits>;

// A desktop this code created (CreateDesktopW): CloseDesktop. The system refuses to close one that a
// thread of the process still stands on: move the thread off it first (own_desktop_win32.h), or it
// ends with the process.
struct DesktopTraits {
    using handle_type = HDESK;
    static handle_type invalid() noexcept { return nullptr; }
    static void close(handle_type h) noexcept { CloseDesktop(h); }
};
using UniqueDesktop = UniqueHandle<DesktopTraits>;

// A hook this code set (SetWindowsHookExW): UnhookWindowsHookEx.
struct HookTraits {
    using handle_type = HHOOK;
    static handle_type invalid() noexcept { return nullptr; }
    static void close(handle_type h) noexcept { UnhookWindowsHookEx(h); }
};
using UniqueHook = UniqueHandle<HookTraits>;

}  // namespace is::platform

#endif  // _WIN32
