// Navigation's directory-record fields in the record bytes (dir_bytes.h). Portable.
#include "nav/dir_bytes.h"

#include "formats/bytes.h"

namespace is::nav {

DirRecord dir_from_bytes(const std::uint8_t* b) {
    DirRecord r;
    int n = 0;
    while (n < kDirPathBytes - 1 && b[kDirPath + n] != 0) ++n;
    r.path.assign(reinterpret_cast<const char*>(b + kDirPath), static_cast<std::size_t>(n));
    r.destroyed = fmt::le_i16(b + kDirDestroyed);
    r.captured = fmt::le_i16(b + kDirCaptured);
    r.state = b[kDirState];
    return r;
}

void dir_path_to_bytes(const std::string& path, std::uint8_t* b) {
    for (int i = 0; i < kDirPathBytes; ++i) b[kDirPath + i] = 0;
    const std::size_t n = path.size() < 109 ? path.size() : 109;
    for (std::size_t i = 0; i < n; ++i) b[kDirPath + static_cast<int>(i)] = static_cast<std::uint8_t>(path[i]);
}

void dir_to_bytes(const DirRecord& r, std::uint8_t* b) {
    dir_path_to_bytes(r.path, b);
    fmt::put_le16(b + kDirDestroyed, r.destroyed);
    fmt::put_le16(b + kDirCaptured, r.captured);
    b[kDirState] = r.state;
}

}  // namespace is::nav
