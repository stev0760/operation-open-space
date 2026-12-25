// The presenter on GDI (present.h has the lookup fill). Win32 only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include <cstdint>
#include <vector>

#include "gfx/palette.h"
#include "gfx/present.h"
#include "platform/handles_win32.h"

namespace is::gfx {

class Surface;

class Presenter {
public:
    Presenter() = default;
    Presenter(const Presenter&) = delete;
    Presenter& operator=(const Presenter&) = delete;
    ~Presenter() = default;

    // Converts `surface` with `pal` and draws it to `dst` at (0, 0) scaled by `factor`; the
    // client area right and below the scaled image (client size not a multiple of the factor)
    // is filled black [DESIGN]. Skips the conversion when neither the surface's indices nor the
    // palette changed since the last call, and then also the blit unless `force` (a WM_PAINT)
    // [DESIGN]. Returns true when it drew.
    bool present(HDC dst, int client_w, int client_h, int factor, const Surface& surface,
                 const DeviceColours& pal, std::uint32_t pal_generation, bool force);
    // The 32-bit pixels of the last conversion (top-down, width() per row), for tests.
    const std::uint32_t* pixels() const { return bits_; }
    int width() const { return w_; }
    int height() const { return h_; }
    void invalidate() { valid_ = false; }

private:
    void ensure(int w, int h);
    platform::BitmapDc image_;     // the 32-bit DIB section in its memory DC
    std::uint32_t* bits_ = nullptr;  // image_'s bits while it holds a bitmap, else null
    int w_ = 0, h_ = 0;
    bool valid_ = false;
    std::uint32_t generation_ = 0;
    std::vector<std::uint8_t> last_;  // the indices of the last conversion
};

}  // namespace is::gfx
#endif
