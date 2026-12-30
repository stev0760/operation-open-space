// The Navigation walk's filesystem on Win32 (fs.h Fs), in fs_win32.cpp. Win32 only.
#pragma once

#ifdef _WIN32
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "nav/fs.h"

namespace is::nav {

// The Win32 filesystem (src/nav/fs_win32.cpp): FindFirstFileW/FindNextFileW where the original
// calls find-first/find-next, with the same pattern and the DOS attribute filter applied to
// the entry's attributes; the 8.3 alias (cAlternateFileName) when the volume gives one, else
// short_name() of the long name; FILE_ATTRIBUTE_REPARSE_POINT reported in FindEntry::reparse;
// critical-error boxes off (SEM_FAILCRITICALERRORS) [DESIGN ADR 0012 decisions 1, 2 and 4].
// It never opens, loads or runs a file.
class Win32Fs : public Fs {
public:
    Win32Fs();
    ~Win32Fs() override;
    std::unique_ptr<Search> find(const std::string& pattern, unsigned attr) override;
    bool volume_label(char letter, std::string& label) override;
    std::vector<Drive> drives() override;
    // The native path of a DOS path the walk built (cp1252): a component the port cut to 8.3
    // itself maps back to the long name it came from, so files on volumes without 8.3 aliases
    // stay reachable [DESIGN ADR 0012 decision 4]. Callers that read a listed file (the icon
    // reader) pass its path through this.
    std::wstring native(const std::string& dos_path) const;
    // Records a cut name: `dos_path` (upper case) stands for `native_path`.
    void remember(const std::string& dos_path, const std::wstring& native_path);
    // The directory is the root of the drive `letter` (C ... Z) from now on, in place of a drive the
    // machine may have there: a fixed disk without a label, and the only one that drives() lists, so that
    // the list is every machine's. For the tree of a debug run [DESIGN ADR 0018 decision 5].
    void map_drive(char letter, const std::wstring& directory);
    // `dos_dir` ("T:\") is the root of such a drive.
    bool is_mapped_root(const std::string& dos_dir) const;
    // The unique 8.3 name of the long name `long_name` in the directory `dos_dir` (native
    // `native_dir`, ending in '\'): on the first cut name of a directory the port lists the
    // whole directory once (at most kMaxEntries entries, not one of the original's calls, so not
    // logged) to reserve its fitting names and number its long names in FindFirstFile order
    // [DESIGN ADR 0012 decision 4] [OPEN].
    std::string alias(const std::string& dos_dir, const std::wstring& native_dir, const wchar_t* long_name);

private:
    std::map<std::string, std::wstring> long_names_;
    std::map<std::string, ShortNames> dirs_;
    std::set<char> mapped_;  // the letters of map_drive, in upper case
};

}  // namespace is::nav
#endif
