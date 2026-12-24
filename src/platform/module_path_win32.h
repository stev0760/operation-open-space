// Where the running program lies. Win32 only.
#pragma once

#include <windows.h>

#include <filesystem>
#include <string>

namespace is::platform {

// The directory of the program's own file, whatever its length; empty when Windows gives none.
inline std::filesystem::path exe_dir() {
    std::wstring buf(MAX_PATH, L'\0');
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
        if (n == 0) return {};
        if (n < buf.size()) {
            buf.resize(n);
            return std::filesystem::path(buf).parent_path();
        }
        buf.resize(buf.size() * 2);
    }
}

}  // namespace is::platform
