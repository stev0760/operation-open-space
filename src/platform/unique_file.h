// The owner of a C stream (std::fopen, _wfopen): std::fclose. Portable [DESIGN].
#pragma once

#include <cstdio>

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

}  // namespace is::platform
