// The big-endian fields of the music files (Standard MIDI Files, WOPL3 banks) at p, for a caller
// that has checked the bounds. Portable.
#pragma once

#include <cstdint>

namespace is::audio::music {

inline std::uint16_t be16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>((p[0] << 8) | p[1]);
}
inline std::uint32_t be32(const std::uint8_t* p) {
    return (static_cast<std::uint32_t>(be16(p)) << 16) | be16(p + 2);
}

}  // namespace is::audio::music
