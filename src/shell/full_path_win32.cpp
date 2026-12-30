// full_path and names_match (full_path.h): Win32, and the host's twins after them.
#include "shell/full_path.h"

#ifdef _WIN32
#include <windows.h>

#include <string>

#include "formats/bytes.h"
#include "platform/handles_win32.h"

namespace is::shell {

std::filesystem::path full_path(const std::filesystem::path& p) {
    const std::wstring w = p.wstring();
    if (w.empty()) return p;
    if (w[0] == L'/') {
        using Fn = LPWSTR(CDECL*)(LPCSTR);
        if (HMODULE k = GetModuleHandleW(L"kernel32.dll"))
            if (FARPROC raw = GetProcAddress(k, "wine_get_dos_file_name")) {
                // Through void*: GCC warns of a direct cast between function types that differ
                // (-Wcast-function-type), which is what GetProcAddress asks for.
                // NOLINTNEXTLINE(bugprone-casting-through-void)
                const Fn fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(raw));
                const std::string u8 = fmt::path_utf8(p);
                const platform::UniqueHeapMemory<LPWSTR> dos(fn(u8.c_str()));
                if (dos) return std::filesystem::path(dos.get());
            }
        // No drive maps the path (a prefix without `Z:`): keep it as given, which Wine's
        // file functions accept, rather than put it on the current drive.
        return p;
    }
    wchar_t buf[MAX_PATH * 4] = {};
    const DWORD n = GetFullPathNameW(w.c_str(), MAX_PATH * 4, buf, nullptr);
    if (n == 0 || n >= MAX_PATH * 4) return p;
    return std::filesystem::path(buf);
}

bool names_match(const std::filesystem::path& a, const std::filesystem::path& b) {
    const std::wstring x = a.wstring(), y = b.wstring();
    return CompareStringOrdinal(x.c_str(), -1, y.c_str(), -1, TRUE) == CSTR_EQUAL;
}

}  // namespace is::shell

#else  // the host

namespace is::shell {

std::filesystem::path full_path(const std::filesystem::path& p) { return p; }

bool names_match(const std::filesystem::path& a, const std::filesystem::path& b) { return a.native() == b.native(); }

}  // namespace is::shell
#endif
