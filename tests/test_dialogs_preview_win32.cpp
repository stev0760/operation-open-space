// The LevClass frame as GDI draws it (src/dialogs/dialogs_win32.cpp paint_frame) against the computed
// picture of src/dialogs/preview.h, pixel for pixel on a 32 bpp DIB section. Win32 only.
#ifdef _WIN32
#include <windows.h>

#include <utility>

#include "dialogs/dialogs_win32.h"
#include "dialogs/preview.h"
#include "doctest.h"
#include "platform/handles_win32.h"

TEST_CASE("dialogs preview win32: GDI's LevClass frame equals lev_frame") {
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = 96;
    bi.bmiHeader.biHeight = -96;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    is::platform::UniqueDc dc(CreateCompatibleDC(nullptr));
    is::platform::UniqueBitmap bm(CreateDIBSection(dc.get(), &bi, DIB_RGB_COLORS, &bits, nullptr, 0));
    REQUIRE(bm);
    const is::platform::BitmapDc image(std::move(dc), std::move(bm));  // the section selected
    PatBlt(image.dc(), 0, 0, 96, 96, BLACKNESS);
    RECT r{0, 0, 96, 96};
    is::dialogs::paint_frame(image.dc(), r);
    GdiFlush();
    const is::dialogs::Image want = is::dialogs::lev_frame(96, 96);
    const auto* px = static_cast<const std::uint32_t*>(bits);
    int differ = 0;
    for (int i = 0; i < 96 * 96; ++i) differ += (px[i] & 0xFFFFFF) != want.px[static_cast<std::size_t>(i)];
    CHECK(differ == 0);
}
#endif
