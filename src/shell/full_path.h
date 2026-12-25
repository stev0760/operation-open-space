// The full path of a command-line option. Portable declaration; full_path_win32.cpp has both
// builds' definitions.
#pragma once

#include <filesystem>

namespace is::shell {

// An option's path in the form the INI keeps (ADR 0004 decision 4 writes it as `Path`,
// `SndPath` and the rest): a full DOS path with its drive. A relative or drive-less argument
// is completed by GetFullPathNameW; under Wine a Unix path (`/home/...`) goes through
// kernel32's `wine_get_dos_file_name`, which maps it to its drive (`Z:\home\...`), where
// GetFullPathNameW would put it on the current drive and the sound and music files would not
// open [DESIGN] [REF Wine dlls/kernel32/path.c wine_get_dos_file_name]. Host builds keep the
// argument as given.
std::filesystem::path full_path(const std::filesystem::path& p);

}  // namespace is::shell
