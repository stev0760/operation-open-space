// The presenter (present_win32.h): Win32, and the host's twins of present.h's functions after it.
#include "gfx/present.h"

#ifdef _WIN32
#include "gfx/present_win32.h"

#include <cstring>
#include <memory>
#include <stdexcept>
#include <utility>

#include "gfx/surface.h"

namespace is::gfx {

void PresenterRelease::operator()(Presenter* p) const noexcept { std::default_delete<Presenter>{}(p); }
PresenterPtr make_presenter() { return PresenterPtr(std::make_unique<Presenter>().release()); }
void invalidate_presenter(Presenter* p) {
    if (p) p->invalidate();
}

void Presenter::ensure(int w, int h) {
    if (w == w_ && h == h_ && image_.bitmap()) return;
    // The old bitmap and DC go before the new ones are made; nothing points into them after.
    image_.reset();
    bits_ = nullptr;
    w_ = h_ = 0;
    valid_ = false;
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    platform::UniqueBitmap bitmap(CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0));
    if (!bitmap || !bits) throw std::runtime_error("CreateDIBSection (presenter) failed");
    // A failed CreateCompatibleDC leaves the bitmap unselected: the blits then draw nothing.
    platform::UniqueDc dc(CreateCompatibleDC(nullptr));
    image_ = platform::BitmapDc(std::move(dc), std::move(bitmap));
    bits_ = static_cast<std::uint32_t*>(bits);
    w_ = w;
    h_ = h;
}

bool Presenter::present(HDC dst, int client_w, int client_h, int factor, const Surface& surface,
                        const DeviceColours& pal, std::uint32_t pal_generation, bool force) {
    if (surface.empty() || factor < 1) return false;
    const int w = surface.width(), h = surface.height();
    ensure(w, h);
    surface.flush();
    const std::size_t n = static_cast<std::size_t>(surface.stride()) * h;
    const bool same = valid_ && generation_ == pal_generation && last_.size() == n &&
                      std::memcmp(last_.data(), surface.pixels(), n) == 0;
    if (!same) {
        fill_bgra(surface.pixels(), surface.stride(), w, h, pal, bits_, w);
        GdiFlush();
        last_.assign(surface.pixels(), surface.pixels() + n);
        generation_ = pal_generation;
        valid_ = true;
    } else if (!force) {
        return false;
    }
    SetStretchBltMode(dst, COLORONCOLOR);
    if (factor == 1)
        BitBlt(dst, 0, 0, w, h, image_.dc(), 0, 0, SRCCOPY);
    else
        StretchBlt(dst, 0, 0, w * factor, h * factor, image_.dc(), 0, 0, w, h, SRCCOPY);
    if (client_w > w * factor) PatBlt(dst, w * factor, 0, client_w - w * factor, client_h, BLACKNESS);
    if (client_h > h * factor) PatBlt(dst, 0, h * factor, w * factor, client_h - h * factor, BLACKNESS);
    return true;
}

}  // namespace is::gfx

#else  // the host

namespace is::gfx {

void PresenterRelease::operator()(Presenter*) const noexcept {}
PresenterPtr make_presenter() { return {}; }
void invalidate_presenter(Presenter*) {}

}  // namespace is::gfx
#endif
