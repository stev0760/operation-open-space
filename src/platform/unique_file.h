// The owner of a C stream (std::fopen, _wfopen): std::fclose, and the one way to create a file by
// its path. No <windows.h>: any layer may include it [DESIGN].
#pragma once

#include <cstdio>
#include <filesystem>

#include "platform/unique_handle.h"

namespace is::platform {

struct FileStreamTraits {
    using handle_type = std::FILE*;
    static handle_type invalid() noexcept { return nullptr; }
    // The result is not read: the owner's end has no one to report a failed flush to. A writer
    // that needs it flushes and tests before it lets go.
    static void close(handle_type f) noexcept { static_cast<void>(std::fclose(f)); }
};
using UniqueFile = UniqueHandle<FileStreamTraits>;

// The file at `path` opened with mode "wb"; empty when it does not open.
inline UniqueFile create_file(const std::filesystem::path& path) {
#ifdef _WIN32
    return UniqueFile(_wfopen(path.wstring().c_str(), L"wb"));
#else
    return UniqueFile(std::fopen(path.string().c_str(), "wb"));
#endif
}

}  // namespace is::platform
