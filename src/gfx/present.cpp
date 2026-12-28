#include "gfx/present.h"

#include <cstddef>

namespace is::gfx {

void fill_bgra(const std::uint8_t* src, int src_stride, int w, int h, const DeviceColours& pal,
               std::uint32_t* dst, int dst_stride) {
    std::uint32_t lut[256] = {};
    for (int i = 0; i < 256; ++i) lut[i] = bgra(pal[i]);
    for (int y = 0; y < h; ++y) {
        const std::uint8_t* s = src + static_cast<std::size_t>(src_stride) * y;
        std::uint32_t* d = dst + static_cast<std::size_t>(dst_stride) * y;
        for (int x = 0; x < w; ++x) d[x] = lut[s[x]];
    }
}

}  // namespace is::gfx
