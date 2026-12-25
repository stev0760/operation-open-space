// The program's environment variables. No <windows.h>: any layer may include it [DESIGN].
#pragma once

#include <cstdlib>
#include <filesystem>
#include <string>

namespace is::platform {

// The variable `name` (ASCII) as a path, read as UTF-16 on Win32; empty when unset or empty.
inline std::filesystem::path env_path(const char* name) {
#ifdef _WIN32
    const std::wstring wname(name, name + std::char_traits<char>::length(name));
    const wchar_t* v = _wgetenv(wname.c_str());
#else
    const char* v = std::getenv(name);
#endif
    return v && *v ? std::filesystem::path(v) : std::filesystem::path();
}

}  // namespace is::platform
