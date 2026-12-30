#ifdef _WIN32
#include "platform/crash_boxes_win32.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

namespace is::platform {

void end_without_crash_boxes() {
    SetErrorMode(GetErrorMode() | SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
}

std::string program_callers() {
    std::array<void*, 62> callers{};  // as many as every Windows gives
    const USHORT count = CaptureStackBackTrace(1, static_cast<DWORD>(callers.size()), callers.data(), nullptr);
    std::string text;
    for (std::size_t i = 0; i < std::min<std::size_t>(count, callers.size()); ++i) {
        HMODULE module = nullptr;
        const BOOL known = GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                              static_cast<LPCWSTR>(callers[i]), &module);
        if (!known || module != GetModuleHandleW(nullptr)) continue;
        std::array<char, 2 * sizeof(void*)> digits{};
        const std::to_chars_result end = std::to_chars(digits.data(), digits.data() + digits.size(),
                                                       reinterpret_cast<std::uintptr_t>(callers[i]), 16);
        text += " 0x";
        text.append(digits.data(), end.ptr);
    }
    return text;
}

}  // namespace is::platform
#endif
