// Win32Fs: the Navigation walk's filesystem through FindFirstFileW (ADR 0012). Win32 only.
#ifdef _WIN32
#include <windows.h>

#include "nav/fs.h"
#include "nav/fs_win32.h"
#include "platform/handles_win32.h"
#include "platform/text_win32.h"

namespace is::nav {

namespace {

constexpr UINT kCodePage = 1252;  // the port's strings are cp1252, as the original's

// cp1252; `lossy` when a character has no cp1252 form (it becomes '_').
std::string narrow_lossy(const wchar_t* w, bool* lossy) {
    const int len = static_cast<int>(wcslen(w));
    if (len == 0) return {};
    BOOL used = FALSE;
    const int n = WideCharToMultiByte(kCodePage, 0, w, len, nullptr, 0, "_", &used);
    std::string s(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(kCodePage, 0, w, len, s.data(), n, "_", &used);
    if (lossy) *lossy = used != FALSE;
    return s;
}

// No "insert a disk" or "drive not ready" boxes while the walk touches a drive.
class QuietErrors {
public:
    QuietErrors() { SetThreadErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX, &old_); }
    ~QuietErrors() { SetThreadErrorMode(old_, nullptr); }
    QuietErrors(const QuietErrors&) = delete;
    QuietErrors& operator=(const QuietErrors&) = delete;

private:
    DWORD old_ = 0;
};

class Win32Search : public Search {
public:
    Win32Search(Win32Fs& fs, const std::string& pattern, unsigned attr)
        : fs_(fs), attr_(attr), dir_(pattern_dir(pattern)), mask_(pattern.substr(pattern_dir(pattern).size())), at_mapped_root_(fs.is_mapped_root(dir_)) {
        native_dir_ = fs.native(dir_);
        if (!native_dir_.empty() && native_dir_.back() != L'\\' && native_dir_.back() != L':')
            native_dir_ += L'\\';
        QuietErrors quiet;
        h_.reset(FindFirstFileW((native_dir_ + platform::widen(mask_)).c_str(), &d_));
        pending_ = static_cast<bool>(h_);
    }
    ~Win32Search() override = default;  // h_ closes the search
    Win32Search(const Win32Search&) = delete;
    Win32Search& operator=(const Win32Search&) = delete;

    bool next(FindEntry& out) override {
        if (!h_) return false;
        for (;;) {
            if (pending_) {
                pending_ = false;
            } else {
                QuietErrors quiet;
                if (!FindNextFileW(h_.get(), &d_)) return false;
            }
            if (convert(out)) return true;
        }
    }

private:
    bool convert(FindEntry& out) {
        // The root of a drive has no entries for itself and its parent; a mapped directory has them.
        if (at_mapped_root_ && (wcscmp(d_.cFileName, L".") == 0 || wcscmp(d_.cFileName, L"..") == 0)) return false;
        bool lossy = false;
        std::string name;
        if (d_.cAlternateFileName[0] != L'\0') {
            name = upper(narrow_lossy(d_.cAlternateFileName, nullptr));  // the volume's 8.3 alias
        } else {
            const std::string full = narrow_lossy(d_.cFileName, &lossy);
            name = short_name(full);  // [DESIGN ADR 0012 decision 4]
            if (lossy || name != upper(full)) {
                // a unique BASE~N name [DESIGN ADR 0012 decision 4] [OPEN]
                name = fs_.alias(dir_, native_dir_, d_.cFileName);
                fs_.remember(upper(dir_ + name), native_dir_ + d_.cFileName);
            }
        }
        // the DOS attribute byte: read-only, hidden, system, directory, archive
        const unsigned attr = d_.dwFileAttributes & (kAttrReadOnly | kAttrHidden | kAttrSystem |
                                                     kAttrDirectory | kAttrArchive);
        if (!dos_attr_match(attr, attr_) || !dos_name_match(name, mask_)) return false;
        out.name = name;
        out.attr = attr;
        out.reparse = (d_.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
        return true;
    }

    Win32Fs& fs_;
    unsigned attr_ = 0;
    std::string dir_, mask_;
    bool at_mapped_root_ = false;
    std::wstring native_dir_;
    platform::UniqueFindHandle h_;  // the search, closed with the object
    WIN32_FIND_DATAW d_{};
    bool pending_ = false;
};

}  // namespace

Win32Fs::Win32Fs() = default;
Win32Fs::~Win32Fs() = default;

void Win32Fs::remember(const std::string& dos_path, const std::wstring& native_path) {
    long_names_[upper(dos_path)] = native_path;
}

void Win32Fs::map_drive(char letter, const std::wstring& directory) {
    const std::string drive = upper(std::string(1, letter) + ":");
    mapped_.insert(drive[0]);
    remember(drive, directory);  // native() finds it as it finds a cut name
}

bool Win32Fs::is_mapped_root(const std::string& dos_dir) const {
    const std::string up = upper(dos_dir);
    return up.size() == 3 && up[1] == ':' && up[2] == '\\' && mapped_.count(up[0]) != 0;
}

std::wstring Win32Fs::native(const std::string& dos_path) const {
    // Longest remembered prefix that ends at a component boundary.
    const std::string up = upper(dos_path);
    std::size_t best = 0;
    std::wstring base;
    for (std::size_t i = 1; i <= up.size(); ++i) {
        if (i != up.size() && up[i] != '\\') continue;
        const auto it = long_names_.find(up.substr(0, i));
        if (it != long_names_.end()) {
            best = i;
            base = it->second;
        }
    }
    if (best == 0) return platform::widen(dos_path);
    return base + platform::widen(dos_path.substr(best));
}

std::string Win32Fs::alias(const std::string& dos_dir, const std::wstring& native_dir, const wchar_t* long_name) {
    const std::string key = upper(dos_dir);
    auto it = dirs_.find(key);
    if (it == dirs_.end()) {
        it = dirs_.emplace(key, ShortNames{}).first;
        ShortNames& t = it->second;
        std::vector<std::pair<std::string, std::string>> cut;  // (key, cut) in FindFirstFile order
        WIN32_FIND_DATAW d{};
        QuietErrors quiet;
        {
            const platform::UniqueFindHandle h(FindFirstFileW((native_dir + L"*").c_str(), &d));
            if (h) {
                int n = 0;
                do {
                    if (d.cAlternateFileName[0] != L'\0') {
                        t.reserve(narrow_lossy(d.cAlternateFileName, nullptr));
                        continue;
                    }
                    bool lossy = false;
                    const std::string full = narrow_lossy(d.cFileName, &lossy);
                    const std::string s = short_name(full);
                    if (!lossy && s == upper(full)) t.reserve(s);
                    else cut.emplace_back(platform::utf8_from_wide(d.cFileName), s);
                } while (++n < kMaxEntries && FindNextFileW(h.get(), &d));
            }
        }  // the search closed before the cut names are assigned
        for (const auto& c : cut) t.assign(c.first, c.second);
    }
    bool lossy = false;
    return it->second.assign(platform::utf8_from_wide(long_name), short_name(narrow_lossy(long_name, &lossy)));
}

std::unique_ptr<Search> Win32Fs::find(const std::string& pattern, unsigned attr) {
    return std::make_unique<Win32Search>(*this, pattern, attr);
}

bool Win32Fs::volume_label(char letter, std::string& label) {
    if (is_mapped_root(std::string(1, letter) + ":\\")) return false;
    const wchar_t root[] = {static_cast<wchar_t>(letter), L':', L'\\', 0};
    wchar_t name[MAX_PATH + 1] = {};
    QuietErrors quiet;
    if (!GetVolumeInformationW(root, name, MAX_PATH + 1, nullptr, nullptr, nullptr, nullptr, 0))
        return false;
    label = narrow_lossy(name, nullptr);
    return !label.empty();
}

std::vector<Drive> Win32Fs::drives() {
    std::vector<Drive> v;
    for (const char letter : mapped_) v.push_back({letter, DriveType::kFixed});
    if (!v.empty()) return v;
    const DWORD mask = GetLogicalDrives();
    for (char c = 'C'; c <= 'Z'; ++c) {
        if (!(mask & (1u << (c - 'A')))) continue;
        const wchar_t root[] = {static_cast<wchar_t>(c), L':', L'\\', 0};
        DriveType t = DriveType::kUnknown;
        switch (GetDriveTypeW(root)) {
        case DRIVE_NO_ROOT_DIR: t = DriveType::kNoRoot; break;
        case DRIVE_REMOVABLE: t = DriveType::kRemovable; break;
        case DRIVE_FIXED: t = DriveType::kFixed; break;
        case DRIVE_REMOTE: t = DriveType::kRemote; break;
        case DRIVE_CDROM: t = DriveType::kCdrom; break;
        case DRIVE_RAMDISK: t = DriveType::kRamDisk; break;
        default: t = DriveType::kUnknown; break;
        }
        v.push_back({c, t});
    }
    return v;
}

}  // namespace is::nav
#endif
