// A small file read and written as one block of bytes, for what the game keeps of its own: the saved games and the
// record files. Win32 only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "platform/handles_win32.h"

namespace is::platform {

// At most `most` bytes of the file; nullopt when it does not open. A read that fails ends the block there.
inline std::optional<std::vector<std::uint8_t>> read_whole_file(const std::filesystem::path& path, std::size_t most) {
    const UniqueKernelHandle f(
        CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!f) return std::nullopt;
    std::vector<std::uint8_t> out;
    std::array<std::uint8_t, 0x4000> part{};
    for (DWORD got = 1; got != 0 && out.size() < most;) {
        const DWORD want = static_cast<DWORD>(std::min(part.size(), most - out.size()));
        if (!ReadFile(f.get(), part.data(), want, &got, nullptr)) break;
        out.insert(out.end(), part.data(), part.data() + got);
    }
    return out;
}

// The bytes in the place of the file at `target`: written to a temporary file beside it, which is then moved over it, so
// that a write that fails leaves the old file whole and nothing else behind (ADR 0014 decisions 1 and 9). Returns the
// system's error, ERROR_SUCCESS when the file is there.
inline DWORD replace_whole_file(const std::filesystem::path& target, const std::vector<std::uint8_t>& bytes) {
    const std::filesystem::path temporary = target.wstring() + L".tmp";
    UniqueKernelHandle f(
        CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!f) return GetLastError();
    DWORD put = 0;
    const DWORD size = static_cast<DWORD>(bytes.size());
    const bool whole = (size == 0 || (WriteFile(f.get(), bytes.data(), size, &put, nullptr) && put == size)) &&
                       FlushFileBuffers(f.get());
    DWORD error = whole ? ERROR_SUCCESS : GetLastError();
    f.reset();  // before the move: the file is open with no sharing
    if (whole && MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return ERROR_SUCCESS;
    if (whole) error = GetLastError();
    DeleteFileW(temporary.c_str());
    return error != ERROR_SUCCESS ? error : ERROR_WRITE_FAULT;
}

}  // namespace is::platform
#endif  // _WIN32
