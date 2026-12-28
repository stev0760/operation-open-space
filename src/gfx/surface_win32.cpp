// The bitmap behind a Surface (surface.h): a DIB section or a monochrome bitmap in its memory DC
// on Win32, nothing on the host, where the surface holds a plain buffer.
#include "gfx/surface.h"

#ifdef _WIN32
#include <windows.h>

#include <cstring>
#include <memory>
#include <stdexcept>
#include <utility>

#include "platform/handles_win32.h"

namespace is::gfx {

void BitmapDcRelease::operator()(platform::BitmapDc* image) const noexcept {
    std::default_delete<platform::BitmapDc>{}(image);
}

IndexBitmap create_index_bitmap(int w, int h, int stride) {
    struct {
        BITMAPINFOHEADER h{};
        RGBQUAD c[256] = {};
    } bi{};
    bi.h.biSize = sizeof(BITMAPINFOHEADER);
    bi.h.biWidth = w;
    bi.h.biHeight = -h;  // top-down
    bi.h.biPlanes = 1;
    bi.h.biBitCount = 8;
    bi.h.biCompression = BI_RGB;
    bi.h.biClrUsed = 256;
    const DeviceColours& colours = index_table();
    for (int i = 0; i < 256; ++i) bi.c[i] = RGBQUAD{colours[i].b, colours[i].g, colours[i].r, 0};
    void* bits = nullptr;
    platform::UniqueBitmap bitmap(CreateDIBSection(
        nullptr, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS, &bits, nullptr, 0));
    if (!bitmap || !bits) throw std::runtime_error("CreateDIBSection failed");
    std::memset(bits, 0, static_cast<std::size_t>(stride) * h);
    platform::UniqueDc dc(CreateCompatibleDC(nullptr));
    if (!dc) throw std::runtime_error("CreateCompatibleDC failed");
    IndexBitmap out;
    out.image = BitmapDcPtr(std::make_unique<platform::BitmapDc>(std::move(dc), std::move(bitmap)).release());
    out.bits = static_cast<std::uint8_t*>(bits);
    SetTextColor(out.image->dc(), 0x10FF0000);  // DIBINDEX(0)
    SetBkColor(out.image->dc(), 0x10FF00FF);    // DIBINDEX(255)
    return out;
}

BitmapDcPtr create_mono_bitmap(int w, int h, const std::uint8_t* rows) {
    platform::UniqueBitmap bitmap(CreateBitmap(w, h, 1, 1, rows));
    if (!bitmap) throw std::runtime_error("CreateBitmap failed");
    platform::UniqueDc dc(CreateCompatibleDC(nullptr));
    if (!dc) throw std::runtime_error("CreateCompatibleDC failed");
    return BitmapDcPtr(std::make_unique<platform::BitmapDc>(std::move(dc), std::move(bitmap)).release());
}

void Surface::flush() const { GdiFlush(); }

}  // namespace is::gfx

#else  // the host

namespace is::gfx {

void BitmapDcRelease::operator()(platform::BitmapDc*) const noexcept {}
IndexBitmap create_index_bitmap(int, int, int) { return {}; }
BitmapDcPtr create_mono_bitmap(int, int, const std::uint8_t*) { return {}; }
void Surface::flush() const {}

}  // namespace is::gfx
#endif
