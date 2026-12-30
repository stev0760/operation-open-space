// The Win32 text conversions of the port: game text is cp1252 and converts at the call (ADR
// 0003). Win32 only.
#pragma once

#include <windows.h>

#include <cstddef>
#include <string>

namespace is::platform {

// cp1252 to UTF-16 by MultiByteToWideChar; a byte cp1252 leaves undefined gives the same code
// point, as fmt::cp1252_to_utf16 does (tests/test_platform_text_win32.cpp compares all 256).
inline std::wstring widen(const std::string& cp1252) {
    if (cp1252.empty()) return {};
    const int n = MultiByteToWideChar(1252, 0, cp1252.data(), static_cast<int>(cp1252.size()), nullptr, 0);
    std::wstring w(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(1252, 0, cp1252.data(), static_cast<int>(cp1252.size()), w.data(), n);
    return w;
}

// UTF-16 to cp1252 by WideCharToMultiByte: a character without a cp1252 form becomes the
// system's best fit or '?'.
inline std::string narrow(const std::wstring& w) {
    if (w.empty()) return {};
    const int n =
        WideCharToMultiByte(1252, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(1252, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

// UTF-16 to UTF-8 by WideCharToMultiByte.
inline std::string utf8_from_wide(const std::wstring& w) {
    if (w.empty()) return {};
    const int n =
        WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

// UTF-8 to UTF-16 by MultiByteToWideChar; a byte that is no UTF-8 becomes U+FFFD.
inline std::wstring wide_from_utf8(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

// The class name of a window (GetClassName, at most 63 characters); empty when it has none.
inline std::string window_class_name(HWND h) {
    wchar_t buf[64] = L"";
    GetClassNameW(h, buf, 64);
    return narrow(buf);
}

}  // namespace is::platform
