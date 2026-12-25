#include "install/install.h"

#include <algorithm>
#include <cstring>
#include <ctime>
#include <fstream>
#include <set>
#include <system_error>

#include "assets/game_files.h"
#include "assets/known_files.h"
#include "base/arith16.h"
#include "base/ascii.h"
#include "formats/bytes.h"
#include "formats/ne.h"
#include "formats/sha256.h"
#include "formats/szdd.h"
#include "formats/zip.h"
#include "settings/ini_location.h"
#include "settings/settings.h"
#include "shell/edition.h"

namespace is::install {

namespace {

constexpr const char* kGame = "Inner Space";  // the INI section

std::vector<std::uint8_t> read_file(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) throw std::runtime_error("cannot read " + fmt::path_utf8(p));
    return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(f)),
                                     std::istreambuf_iterator<char>());
}

void write_file(const fs::path& p, const std::vector<std::uint8_t>& data) {
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    if (!f) throw std::runtime_error("cannot create " + fmt::path_utf8(p));
    f.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    if (!f) throw std::runtime_error("cannot write " + fmt::path_utf8(p));
}

bool all_zero(const std::vector<std::uint8_t>& b) {
    return std::all_of(b.begin(), b.end(), [](std::uint8_t c) { return c == 0; });
}

// The first n bytes of resource type/id of an NE file; empty when missing.
std::vector<std::uint8_t> ne_record(const fs::path& path, std::uint16_t type, std::uint16_t id,
                                    std::size_t n) {
    try {
        const fmt::NeModule m = fmt::NeModule::load(path);
        const fmt::NeResource* r = m.find(type, id);
        if (!r) return {};
        const std::size_t len = std::min(n, m.size(*r));
        return std::vector<std::uint8_t>(m.data(*r), m.data(*r) + len);
    } catch (const std::exception&) {
        return {};
    }
}

// INSTALL.EXE seg2:0x22d2(dir): 1 when the directory exists, 2 when it was created, 0 on
// failure [BYTES INSTALL.EXE seg2:0x22d2] (its exact helpers are [OPEN] in install.md).
int ensure_dir(const fs::path& dir) {
    std::error_code ec;
    if (fs::is_directory(dir, ec)) return 1;
    if (fs::create_directory(dir, ec) && !ec) return 2;
    return 0;
}

// A directory holding an installed game: INSPACE.EXE in it, any case (ADR 0002 decision 3).
bool holds_game(const fs::path& dir) {
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) return false;
    const auto want = assets::name_key(fs::path("INSPACE.EXE"));
    for (const auto& e : fs::directory_iterator(dir, ec))
        if (assets::name_key(e.path().filename()) == want) return true;
    return false;
}

bool same_dir(const fs::path& a, const fs::path& b) {
    if (a.empty() || b.empty()) return false;
    std::error_code ec;
    const bool eq = fs::equivalent(a, b, ec);
    return eq && !ec;
}

// The directory under `root` holding INSTALL.INI (any case): `root` itself, else the one
// subdirectory that holds it (a zip made of the set's folder). Empty when there is none or
// more than one.
std::optional<fs::path> ini_dir_under(const fs::path& root) {
    const auto want = assets::name_key(fs::path("INSTALL.INI"));
    const auto has_ini = [&](const fs::path& d) {
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(d, ec))
            if (e.is_regular_file() && assets::name_key(e.path().filename()) == want) return true;
        return false;
    };
    if (has_ini(root)) return root;
    std::optional<fs::path> found;
    std::error_code ec;
    for (const auto& e : fs::recursive_directory_iterator(root, ec)) {
        if (!e.is_directory() || !has_ini(e.path())) continue;
        if (found) return std::nullopt;
        found = e.path();
    }
    return found;
}

}  // namespace

std::optional<fs::path> unpack_zip(const fs::path& zip, const fs::path& work_root, std::string* why) {
    const auto fail = [&](const std::string& m) -> std::optional<fs::path> {
        if (why) *why = m;
        return std::nullopt;
    };
    fmt::ZipArchive z;
    try {
        z = fmt::ZipArchive::load(zip);  // read whole before the target is emptied
    } catch (const std::exception& x) {
        return fail("Cannot read the zip install set " + fmt::path_utf8(zip) + ": " + x.what());
    }
    // Every name is checked, and the total size bounded, before anything is removed or written
    // [DESIGN]: a refused set leaves the working root as it was.
    struct Item {
        const fmt::ZipEntry* e;
        fs::path rel;
    };
    std::vector<Item> items;
    std::set<std::u16string> seen;  // names folded: Win32 has one file for "A" and "a"
    std::uint64_t total = 0;
    for (const fmt::ZipEntry& e : z.entries()) {
        const fs::path rel = fmt::zip_entry_path(e.name, e.utf8);
        if (rel.empty()) {
            if (e.is_dir()) continue;  // a directory entry such as "./" creates nothing
            return fail("The zip install set " + fmt::path_utf8(zip) + " names an unsafe path: " + e.name);
        }
        if (!e.is_dir() && !seen.insert(fmt::fold_name(rel.generic_u16string())).second)
            return fail("The zip install set " + fmt::path_utf8(zip) + " names one file twice: " + e.name);
        total += e.usize;
        if (total > fmt::kZipMaxBytes)
            return fail("The zip install set " + fmt::path_utf8(zip) + " unpacks to more than " +
                        std::to_string(fmt::kZipMaxBytes >> 20) + " MB");
        items.push_back(Item{&e, rel});
    }
    // The set's own folder under the working root: the zip's stem, or SET when the stem could
    // name the root itself or another place ("..zip" has the stem ".") [DESIGN].
    fs::path stem = zip.stem();
    {
        const fs::path checked = fmt::zip_entry_path(fmt::path_utf8(stem), true);
        if (stem.empty() || checked.empty() || checked != stem) stem = fs::path("SET");
    }
    const fs::path to = work_root / stem;
    std::error_code ec;
    fs::remove_all(to, ec);
    fs::create_directories(to, ec);
    if (ec) return fail("Cannot create " + fmt::path_utf8(to) + ": " + ec.message());
    const fs::path root = fs::weakly_canonical(to, ec);
    // A target must stay under the set's folder, component by component, once joined [DESIGN].
    const auto inside = [&root](const fs::path& target) {
        std::error_code e2;
        const fs::path t = fs::weakly_canonical(target, e2);
        if (e2) return false;
        auto a = root.begin(), b = t.begin();
        for (; a != root.end(); ++a, ++b)
            if (b == t.end() || *a != *b) return false;
        return true;
    };
    try {
        for (const Item& it : items) {
            const fs::path target = to / it.rel;
            if (!inside(target))
                return fail("The zip install set " + fmt::path_utf8(zip) + " names an unsafe path: " + it.e->name);
            if (it.e->is_dir()) {
                fs::create_directories(target, ec);
                if (ec) return fail("Cannot create " + fmt::path_utf8(target) + ": " + ec.message());
                continue;
            }
            fs::create_directories(target.parent_path(), ec);
            if (ec) return fail("Cannot create " + fmt::path_utf8(target.parent_path()) + ": " + ec.message());
            write_file(target, z.extract(*it.e));
        }
    } catch (const std::exception& x) {
        return fail("Cannot unpack the zip install set " + fmt::path_utf8(zip) + ": " + x.what());
    }
    const std::optional<fs::path> dir = ini_dir_under(to);
    if (!dir) return fail("The zip install set " + fmt::path_utf8(zip) + " holds no INSTALL.INI");
    return dir;
}

const fs::path* SourceSet::find(const std::string& name) const {
    const auto it = files.find(assets::name_key(assets::path_from_cp1252(name)));
    return it == files.end() ? nullptr : &it->second;
}

OpenResult open_source(const fs::path& given_in, const fs::path& work_root, const Log& log) {
    OpenResult out;
    SourceSet s;
    s.given = given_in;
    std::error_code ec;
    fs::path src = given_in;
    bool zipped = false;
    if (fs::is_regular_file(src, ec)) {
        std::string ext = fmt::fold_name(fmt::path_utf8(src.extension()));
        if (ext == ".ZIP") {
            // ADR 0008 decision 1: a zip is unpacked into a directory of its own first, the
            // working copy a directory set is copied to, and the step goes on from there.
            std::string why;
            const std::optional<fs::path> dir = unpack_zip(src, work_root, &why);
            if (!dir) {
                out.message = why;
                return out;
            }
            if (log) log("install: set " + fmt::path_utf8(src) + " unpacked to " + fmt::path_utf8(*dir));
            src = *dir;
            zipped = true;
        } else {
            src = src.parent_path();  // INSTALL.INI itself
        }
    }
    if (!fs::is_directory(src, ec)) {
        out.message = "No install set at " + fmt::path_utf8(given_in);
        return out;
    }
    // INSTALL.EXE seg2:0x3b38: the source directory is the installer's own directory. The port
    // copies the set into a working directory of its own first, so the write test and
    // SECURE.DAT never touch the user's files [DESIGN].
    fs::path work = work_root / (src.filename().empty() ? fs::path("SET") : src.filename());
    if (zipped) {
        s.dir = src;  // the unpacked copy is the port's own already
    } else if (fs::exists(work, ec) && fs::equivalent(work, src, ec)) {
        s.dir = src;
    } else {
        fs::remove_all(work, ec);
        fs::create_directories(work, ec);
        if (ec) {
            out.message = "Cannot create " + fmt::path_utf8(work) + ": " + ec.message();
            return out;
        }
        for (const auto& e : fs::directory_iterator(src, ec)) {
            if (!e.is_regular_file()) continue;
            fs::copy_file(e.path(), work / e.path().filename(), fs::copy_options::overwrite_existing,
                          ec);
            if (ec) {
                out.message = "Cannot copy " + fmt::path_utf8(e.path()) + ": " + ec.message();
                return out;
            }
        }
        s.dir = work;
        if (log) log("install: set " + fmt::path_utf8(src) + " copied to " + fmt::path_utf8(work));
    }
    for (const auto& e : fs::directory_iterator(s.dir, ec))
        if (e.is_regular_file()) s.files[assets::name_key(e.path().filename())] = e.path();

    // Validation, version: [Vers] V [BYTES INSTALL.EXE seg2:0x4a92 seg2:0x3d28].
    const fs::path* ini = s.find("INSTALL.INI");
    s.ini = ini ? load_install_ini(*ini) : InstallIni{};
    s.label = version_label(s.ini.v);
    if (s.ini.version == 0) {
        if (log) log("install: INSTALL.INI [Vers] V is missing or 0; the installer exits");
        return out;  // no message, as the original
    }
    // Write test: LZOpenFile(source + "SECURE.DAT", OF_CREATE) [BYTES INSTALL.EXE seg2:0x38cc].
    {
        std::ofstream f(s.dir / "SECURE.DAT", std::ios::binary | std::ios::trunc);
        if (!f) {
            out.message = kMsgWriteProtected;
            return out;
        }
    }
    s.files[assets::name_key(fs::path("SECURE.DAT"))] = s.dir / "SECURE.DAT";
    // ISPACE.DLL: OF_EXIST, then LoadLibrary [BYTES INSTALL.EXE seg2:0x3e79 seg2:0x3e9d]. The
    // port loads no Win16 DLL; an NE header that does not parse stands for "faulty" [DESIGN].
    const fs::path* dll = s.find("ISPACE.DLL");
    if (!dll) {
        out.message = kMsgNoDll;
        return out;
    }
    try {
        (void)fmt::NeModule::load(*dll);
    } catch (const std::exception&) {
        out.message = kMsgDllFaulty;
        return out;
    }
    // Install set: ordinal 24 command 1 reads the source INSTALL.EXE's #5500 120 (0x78 bytes)
    // and #5500 110 (0x10 bytes) [BYTES ISPACE.DLL seg10:0x5416 seg10:0x546c seg10:0x558a].
    const fs::path* exe = s.find("INSTALL.EXE");
    if (exe) {
        s.rec120 = ne_record(*exe, 5500, 120, 0x78);
        s.rec110 = ne_record(*exe, 5500, 110, 0x10);
    }
    s.new_install = all_zero(s.rec120) && all_zero(s.rec110);
    // The rule: the installer the set ships, by SHA-256 (ADR 0002 decision 4, ADR 0008).
    s.rule = Rule::kTrial;
    s.rule_why = "no INSTALL.EXE: trial";
    if (exe) {
        try {
            const std::vector<std::uint8_t> b = read_file(*exe);
            const std::string h = fmt::sha256_hex(b.data(), b.size());
            const assets::KnownFile* k = assets::find_known(fs::path("INSTALL.EXE"), b.size(), h);
            if (k && k->package == assets::Package::kGame) {
                s.rule = Rule::kRegister;
                s.rule_why = std::string("INSTALL.EXE of ") + assets::package_label(k->package) +
                             ": registers";
            } else {
                s.rule_why = "INSTALL.EXE not recognised (" + h.substr(0, 16) + "...): trial";
            }
        } catch (const std::exception& x) {
            s.rule_why = std::string("INSTALL.EXE unreadable: ") + x.what() + ": trial";
        }
    } else if (s.find("SETUP.EXE")) {
        // v1.29.07 SETUP.EXE with Limited != 0 takes ordinal 10 command 9 [BYTES
        // v1.29.07/SETUP.EXE seg2:0x3fda]; its hash is not in the table (not in original/).
        s.rule_why = "SETUP.EXE (free installer): trial";
    }
    if (log) log("install: " + s.label + ", " + s.rule_why);
    out.set = std::move(s);
    return out;
}

// ---- dialog 300

Components initial_components(const SourceSet& set) {
    Components c;
    if (!set.new_install) c.caption = kCaptionReinstall;  // DGROUP:0x7b6 = 1
    // [BYTES INSTALL.EXE seg2:0x955 seg2:0x993 seg2:0x9c1 seg2:0x9ef seg2:0xa1b]
    if (!set.find("FACTORY.EX_")) {
        c.checked[1] = false;
        c.factory_hidden = true;
    }
    const auto off = [&](const char* name, std::size_t i) {
        if (!set.find(name)) {
            c.checked[i] = false;
            c.enabled[i] = false;
        }
    };
    off("INSPACE.SC1", 5);
    off("MAIN.MI1", 4);
    off("SND_FX.DLL", 2);
    off("ENG_FX.DLL", 3);
    return c;
}

int required_kb(const std::array<bool, 6>& checked) {
    // seg2:0xb54: 46 + 771 (119), 37 (124), 336 (135), 316 (125), 239 (306), 21 (304).
    int kb = kBaseKb;
    for (std::size_t i = 0; i < checked.size(); ++i)
        if (checked[i]) kb += kSizesKb[i];
    return kb;
}

std::string complete_dir(std::string t) {
    if (t.size() == 1) t += ':';
    if (t.empty() || (t.back() != '\\' && t.back() != '/')) t += '\\';
    return t;
}

fs::path dir_path(const std::string& cp1252) {
    std::string s = cp1252;
    for (char& c : s)  // changes nothing on Windows, whose separator it is
        if (c == '\\') c = static_cast<char>(fs::path::preferred_separator);
    return assets::path_from_cp1252(s);
}

std::string ini_dir(const fs::path& dir) {
    std::string s;
    for (char16_t c : dir.u16string()) {
        // cp1252 for the Latin-1 range; anything else as '?' (ADR 0003 leaves no other choice
        // for a Win16 INI value).
        s.push_back(c < 0x100 ? static_cast<char>(c) : '?');
    }
    for (char& c : s)
        if (c == '/') c = '\\';
    if (s.empty() || s.back() != '\\') s.push_back('\\');
    return s;
}

bool dir_valid(const fs::path& dir) {
    // seg2:0x38ee: chdir, else mkdir and chdir; then rmdir (an empty directory goes) and the
    // compare with _getdcwd [BYTES INSTALL.EXE seg2:0x3952 seg2:0x3961 seg2:0x3995 seg2:0x39ad
    // seg2:0x39be].
    std::error_code ec;
    fs::path p = dir;
    if (!p.has_filename()) p = p.parent_path();
    if (p.empty() || !p.is_absolute()) return false;
    const bool existed = fs::is_directory(p, ec);
    if (!existed) {
        if (!fs::create_directory(p, ec) || ec) return false;
    }
    const fs::path abs = fs::absolute(p, ec);
    const bool same = !ec && fs::equivalent(abs, p, ec) && !ec;
    if (!existed) fs::remove(p, ec);  // rmdir: only the empty directory just made
    return same;
}

// ---- the copy

std::optional<std::pair<fs::path, bool>> source_for(const SourceSet& set, const std::string& key) {
    // [BYTES INSTALL.EXE seg2:0x36f4 seg2:0x371f seg2:0x3747 seg2:0x378a]
    std::optional<std::pair<fs::path, bool>> r;
    bool lz = false;
    if (const fs::path* p = set.find(probe_name(key, '1'))) {
        r = std::make_pair(*p, true);
        lz = true;
    }
    if (const fs::path* p = set.find(probe_name(key, '_'))) r = std::make_pair(*p, lz);
    if (!r) {
        if (const fs::path* p = set.find(key)) r = std::make_pair(*p, false);
    }
    return r;
}

std::vector<std::uint8_t> read_source(const fs::path& path, bool lz) {
    std::vector<std::uint8_t> b = read_file(path);
    if (lz && fmt::is_szdd(b.data(), b.size())) {
        fmt::SzddFile f = fmt::szdd_expand(b.data(), b.size());
        return std::move(f.data);
    }
    return b;
}

// ---- dialogs 1922 and 1774

void write_difficulty(settings::IniFile& ini, int d, int sp) {
    const int complex = d == 142 ? 0 : d == 143 ? 1 : d == 144 ? 2 : d == 145 ? 3 : 4;
    ini.set_int(kGame, "Complex", complex);
    if (d == 142 || d == 143) ini.set(kGame, "Braking", "0");
    const int rate = sp == 137 ? 20 : sp == 138 ? 36 : sp == 139 ? 54 : 72;
    ini.set_int(kGame, "FrameRateSet", rate);
}

void write_full(settings::IniFile& ini, bool full) { ini.set_int(kGame, "Full", full ? 1 : 0); }

// ---- dialog 135 and the speed test

std::string cut_text(const std::string& s, std::size_t nmax) {
    std::string r = s.substr(0, s.find('\0'));
    if (nmax > 0 && r.size() > nmax - 1) r.resize(nmax - 1);
    return r;
}

std::string name_org(const std::string& name, const std::string& org) {
    return name + " - " + org;
}

std::string the_player(const std::string& name) {
    std::string r = name;
    for (std::size_t i = 0; i < 20 && i < r.size(); ++i)
        if (r[i] == ' ') {
            r.resize(i);
            break;
        }
    return r;
}

std::uint32_t speed_polls(const std::function<std::uint32_t()>& tick) {
    std::uint32_t n = 0;
    const std::uint32_t t0 = tick();
    const std::uint32_t end = t0 + 1000u;  // add/adc: 32-bit
    do {
        ++n;
    } while (tick() < end);
    return n;
}

int detail_from_polls(std::uint32_t n) {
    if (n > 0x55730u) return 3;
    if (n > 0x2bf20u) return 2;
    if (n > 0x11170u) return 1;
    return 0;
}

// ---- registration

namespace {
shell::Rng* g_scramble_rng = nullptr;
unsigned scramble_draw(int) { return static_cast<unsigned>(g_scramble_rng->rand()); }
}  // namespace

std::vector<std::uint8_t> name_record(const std::string& text, shell::Rng& rng, std::uint16_t seed) {
    // ISPACE.DLL seg10:0x4dba: srand(GetCurrentTime()) in both modes [BYTES ISPACE.DLL
    // seg10:0x4dc9].
    std::vector<std::uint8_t> b(50, 0);
    for (std::size_t i = 0; i < text.size() && i < 50; ++i)
        b[i] = static_cast<std::uint8_t>(text[i]);
    rng.srand(seed);
    g_scramble_rng = &rng;
    b = shell::scramble_name(std::move(b), scramble_draw);
    g_scramble_rng = nullptr;
    return b;
}

std::vector<std::uint8_t> install_record(shell::Rng& rng, int drive) {
    std::vector<std::uint8_t> r(10, 0);  // GlobalAlloc(0x42, 10): zeroed
    const std::int16_t d = static_cast<std::int16_t>(rng.rand() % 7651 + 5432);  // seg10:0x4bcb
    const std::int32_t dd = d;  // cdq
    const auto u = static_cast<std::uint32_t>(dd);
    r[0] = static_cast<std::uint8_t>(u);
    r[1] = static_cast<std::uint8_t>(u >> 8);
    r[2] = static_cast<std::uint8_t>(u >> 16);
    r[3] = static_cast<std::uint8_t>(u >> 24);
    const auto w = static_cast<std::uint16_t>(drive);
    r[4] = static_cast<std::uint8_t>(w);
    r[5] = static_cast<std::uint8_t>(w >> 8);
    return r;
}

int record_x(const std::vector<std::uint8_t>& rec) {
    const unsigned lo = rec.size() >= 2 ? static_cast<unsigned>(rec[0] | (rec[1] << 8)) : 0u;
    return static_cast<int>(static_cast<std::uint16_t>(lo % 653u + 654u));
}

RegValues ini_values(int mode, int x, const RegValues& stored, shell::Rng& rng, std::uint16_t seed) {
    rng.srand(seed);  // seg10:0x5b3f
    const int r1 = rng.rand() % 1111;
    const int r2 = rng.rand() % 8999;
    int s = lo16(r1 + r2 + 1987);  // [bp-4]
    int pdev = 0;                 // [bp-6]
    if (mode == 0x17 || mode == 0x38)
        pdev = lo16(s + x);  // seg10:0x5b95
    else if (mode == 0x54 || mode == 0x5b || mode == 0xbe)
        pdev = lo16((x ^ 0xff) + s);  // seg10:0x5c41: xor al, 0xff
    RegValues out;
    // vidsp [BYTES ISPACE.DLL seg10:0x5c81-0x5cce]
    if (stored.vidsp == 0 || mode == 0x17 || mode == 0x38 || mode == 0x75 || mode == 0x5b)
        out.vidsp = s;
    else
        s = out.vidsp = lo16(stored.vidsp);
    // PDev [BYTES ISPACE.DLL seg10:0x5cdb-0x5d35]
    if (stored.pdev == 0 || mode == 0x17 || mode == 0x38 || mode == 0x75 || mode == 0x9d ||
        mode == 0x5b) {
        if (mode == 0x9d) pdev = lo16(-stored.pdev);
        out.pdev = pdev;
    } else {
        out.pdev = pdev = lo16(stored.pdev);
    }
    // 32BitSP [BYTES ISPACE.DLL seg10:0x5d38-0x5dc3]
    const int xx = lo16(2 * s - pdev - 0x4cf);
    int v32;
    if (mode == 0x5b) {
        v32 = xx;
    } else {
        v32 = rng.rand();
        if (v32 == xx) --v32;
    }
    if (mode == 0x54 && stored.bit32sp != 0)
        out.bit32sp = stored.bit32sp;
    else
        out.bit32sp = v32;
    return out;
}

bool write_resource(const fs::path& path, std::uint16_t type, std::uint16_t id,
                    const std::vector<std::uint8_t>& bytes, std::string* why) {
    try {
        std::error_code ec;
        const auto when = fs::last_write_time(path, ec);
        const fmt::NeModule m = fmt::NeModule::load(path);
        const fmt::NeResource* r = m.find(type, id);
        if (!r || m.size(*r) < bytes.size()) {
            if (why) *why = "resource " + std::to_string(type) + " " + std::to_string(id) + " missing";
            return false;
        }
        {
            std::fstream f(path, std::ios::binary | std::ios::in | std::ios::out);
            if (!f) throw std::runtime_error("cannot open " + fmt::path_utf8(path));
            f.seekp(static_cast<std::streamoff>(r->offset));
            f.write(reinterpret_cast<const char*>(bytes.data()),
                    static_cast<std::streamsize>(bytes.size()));
            if (!f) throw std::runtime_error("cannot write " + fmt::path_utf8(path));
        }
        if (!ec) fs::last_write_time(path, when, ec);  // int 21h 5701h in the original
        return true;
    } catch (const std::exception& x) {
        if (why) *why = x.what();
        return false;
    }
}

// ---- the whole step

namespace {

struct Step {
    const SourceSet& set;
    Ui& ui;
    fs::path ini_path;
    fs::path game;
    std::string game_text;  // DGROUP:0x1100 as the INI writes it
    bool keep_ini = false;     // DGROUP:0x13ec
    bool keep_master = false;  // DGROUP:0x13ee
    int percent = 0;           // DGROUP:0x1414
    bool logged_8 = false;
    // What went wrong without ending the step, shown before dialog 100 [DESIGN].
    std::vector<std::string> problems;

    void log(const std::string& s) const {
        if (ui.log) ui.log("install: " + s);
    }
    fs::path bak() const { return ini_path.parent_path() / "INSPACE.BAK"; }

    // seg2:0x3376: INSPACE.BAK back over INSPACE.INI [BYTES INSTALL.EXE seg2:0x3376].
    void restore() {
        std::error_code ec;
        if (fs::exists(bak(), ec))
            fs::copy_file(bak(), ini_path, fs::copy_options::overwrite_existing, ec);
    }

    fs::path target_dir(int code) {
        // seg2:0x1950 [BYTES INSTALL.EXE seg2:0x1950 seg2:0x19ab seg2:0x1a18 seg2:0x1a3d].
        if (code >= 1 && code <= 7) {
            const std::size_t n = static_cast<std::size_t>(code - 1);
            if (n < set.ini.dirs.size()) return game / assets::path_from_cp1252(set.ini.dirs[n]);
            return game;
        }
        if (code == 8 || code == 9) {
            // The Windows directory (8) and After Dark's directory (9): the port needs none
            // of these files (CTL3D.DLL, WAVEMIX.DLL/INI, INSPACE.SCR, INRUN.AD) and puts them
            // in the game directory [DESIGN] (ADR 0008 decision 1).
            if (!logged_8) log("destination codes 8 and 9 go to the game directory [DESIGN]");
            logged_8 = true;
        }
        return game;
    }

    // seg2:0x1950 + seg2:0x36c2 + seg2:0x37be for one group.
    bool copy_group(int g, std::size_t& done, std::size_t total, const fs::path* to_dir) {
        const auto& entries = set.ini.groups[static_cast<std::size_t>(g)];
        for (std::size_t i = 0; i < entries.size(); ++i) {
            const IniEntry& e = entries[i];
            CopyItem it;
            it.group = g;
            it.index = i;
            it.key = e.name;
            const fs::path dir = to_dir ? *to_dir : target_dir(e.code);
            std::string name = e.name;
            // Outside backup mode INSTALL.EXE becomes BACKUP.EXE [BYTES INSTALL.EXE seg2:0x1b25].
            if (fmt::same_name(name, "INSTALL.EXE")) name = "BACKUP.EXE";
            it.target = to_dir ? ini_path : dir / assets::path_from_cp1252(name);
            // Skips [BYTES INSTALL.EXE seg2:0x1aa9 seg2:0x1aed seg2:0x1b03 seg2:0x1b18].
            std::error_code ec;
            if (g == 0 && i <= 1 && keep_master) {
                if (fs::exists(it.target, ec))
                    it.skip = true;
                else
                    keep_master = false;
            }
            if (g == 7 && i == 0 && keep_ini) it.skip = true;
            if (!it.skip) {
                const auto src = source_for(set, e.name);
                if (!src) {
                    // OpenFile fails; what the original does then is [OPEN].
                    log("source missing for " + e.name + " [OPEN]");
                    problems.push_back("missing in the install set: " + e.name);
                } else {
                    it.source = src->first;
                    it.lz = src->second;
                    try {
                        fs::create_directories(it.target.parent_path(), ec);
                        write_file(it.target, read_source(it.source, it.lz));
                    } catch (const std::exception& x) {
                        log(x.what());
                        return false;
                    }
                }
            }
            ++done;
            // Dialog 200: control 120 the file name, 130 the percent. The percent formula is
            // [OPEN INSTALL.EXE seg2:0x15a6]; the port counts files.
            percent = total ? static_cast<int>(done * 100 / total) : 100;
            if (ui.progress) ui.progress(e.name, percent);
        }
        return true;
    }
};

// What the steps of one install hand on.
struct InstallRun {
    int kept_fx = 0, kept_voice = 0, kept_music = 0;
    // The registration values as they stand before the step. The original keeps them in
    // SYSTEM.INI and WIN.INI, which the INSPACE.INI copy below never touches, so a reinstall
    // keeps a trial's day (seg10:0x5b24 keeps non-zero stored values, formats.md "The INI
    // values"); the port's [Registration] lives in the INI that group 7 replaces, so the step
    // carries the values across [DESIGN ADR 0008 decision 1].
    settings::RegistrationSettings prior;
    // The game directory a previous run of this step installed ([Port] Installed): the only
    // existing game directory the step writes into [DESIGN ADR 0008 decision 1].
    fs::path own_previous;
    Components c;           // dialog 300's answers
    std::string name, org;  // dialog 135's
    // ISPACE.DLL's own rand() state, 1 at load (ISPACE.DLL DGROUP:0xb8c, rng.md) [DESIGN].
    shell::Rng rng;
    bool record_failed = false;
};

int ask(Ui& ui, const std::string& t, unsigned f) { return ui.message ? ui.message(t, f) : kIdNo; }

std::uint16_t tick_seed(Ui& ui) { return static_cast<std::uint16_t>(ui.tick ? ui.tick() : 0); }

// Installed before [BYTES INSTALL.EXE seg2:0x27da seg2:0x289e seg2:0x28b6 seg2:0x2904
// seg2:0x2918]: the port's INSPACE.INI stands for <Windows directory>\INSPACE.INI
// (ADR 0008 decision 1).
void check_installed_before(Step& st, InstallRun& run) {
    std::error_code ec;
    if (fs::exists(st.ini_path, ec)) {
        settings::IniFile old(st.ini_path);
        run.prior.load(old);
        run.own_previous = settings::path_from_ini(old.get_string(settings::kPortSection, kInstalledKey, "", 0x6e));
        run.kept_fx = old.get_int(kGame, "SoundFX", 0);
        run.kept_voice = old.get_int(kGame, "VoiceFX", 0);
        run.kept_music = old.get_int(kGame, "Music", 0);
        fs::copy_file(st.ini_path, st.bak(), fs::copy_options::overwrite_existing, ec);
        if (ask(st.ui, kMsgInstalledBefore, kMbYesNoQuestionDefNo) == kIdYes)
            st.keep_ini = st.keep_master = true;
    }
}

// The first phase seg2:0xf5a(1): group [7] into the INI's directory [BYTES INSTALL.EXE
// seg2:0x2935 seg2:0x1b11]. Destination 0 of the first phase is the Windows directory;
// the port's is the INI's own path [DESIGN].
bool run_first_phase(Step& st) {
    std::error_code ec;
    std::size_t done = 0;
    {
        const fs::path dir = st.ini_path.parent_path();
        fs::create_directories(dir, ec);
        if (!st.copy_group(7, done, st.set.ini.groups[7].size(), &dir)) return false;
    }
    // seg2:0x100e(1) with DGROUP:0x4e = 1: LocalPath, Path and ShipPath = the Windows directory,
    // SndPath = the source [BYTES INSTALL.EXE seg2:0x1351]. The port writes the INI's directory
    // there; the second phase overwrites all four. The SYSTEM.INI [drivers] line is not written
    // (ADR 0008 consequences) [DESIGN]. Ordinal 4 command 0 (INSTALL.EXE seg2:0x4098) is [OPEN];
    // the oracle's SoundSystem=3 comes from that ISPACE.DLL call and is not written.
    {
        settings::IniFile ini(st.ini_path);
        const std::string wd = ini_dir(st.ini_path.parent_path());
        ini.set(kGame, "LocalPath", wd);
        ini.set(kGame, "Path", wd);
        ini.set(kGame, "ShipPath", wd);
        ini.set(kGame, "SndPath", ini_dir(st.set.dir));
        ini.save();
    }
    return true;
}

// Dialog 300, until it names a directory the port may write into; false for Cancel.
bool choose_game_dir(Step& st, InstallRun& run) {
    for (;;) {
        if (!st.ui.components || !st.ui.components(run.c)) {
            // Cancel: 0x7f2 -> seg2:0x3376 and DestroyWindow [BYTES INSTALL.EXE seg2:0xe6c].
            st.restore();
            st.log("cancelled in dialog 300");
            return false;
        }
        st.game_text = complete_dir(run.c.dir);
        st.game = dir_path(st.game_text);
        // The port never writes into a game directory it did not install: a directory that
        // holds INSPACE.EXE is refused unless it is [Port] Installed, and dialog 300 opens
        // again. The original overwrites it (and asks nothing for C:\SPACE\) [DESIGN ADR 0008
        // decision 1].
        if (holds_game(st.game) && !same_dir(st.game, run.own_previous)) {
            ask(st.ui, st.game_text + kMsgForeignGameTail, kMbStop);
            st.log("refused: " + fmt::path_utf8(st.game) + " holds a game this step did not install");
            continue;
        }
        break;
    }
    return true;
}

// The game directory and the [Dirs] in it: seg2:0x1c0c [BYTES INSTALL.EXE seg2:0x1c0c seg2:0x1c75];
// false ends the install.
bool make_game_dirs(Step& st) {
    const int made = ensure_dir(st.game);
    if (made == 1 && st.game_text != kDefaultDir) {
        if (ask(st.ui, st.game_text + kMsgExistsTail, kMbYesNoQuestion) == kIdNo) {
            st.restore();
            return false;
        }
    }
    if (made == 0) {
        st.log("cannot create " + fmt::path_utf8(st.game));
        st.restore();
        return false;
    }
    // An empty first [Dirs] key ends the installer: seg2:0x1c0c returns 0 [BYTES INSTALL.EXE
    // seg2:0x1cac seg2:0x1cb1].
    if (st.set.ini.dirs.empty() || st.set.ini.dirs.front().empty()) {
        st.log("INSTALL.INI [Dirs] is empty; the installer ends");
        st.restore();
        return false;
    }
    for (const std::string& d : st.set.ini.dirs) {
        if (ensure_dir(st.game / assets::path_from_cp1252(d)) == 0) {
            st.restore();
            return false;
        }
    }
    return true;
}

// The screen saver question and its answer.
void ask_screen_saver(Step& st) {
    // DGROUP:0x50; its SYSTEM.INI [boot] SCRNSAVE.EXE write is not ported (ADR 0008
    // decision 1: the port writes no Windows file) [DESIGN].
    const int a = ask(st.ui, kMsgScreenSaver, kMbYesNoQuestion);
    st.log(std::string("screen saver answer ") + (a == kIdNo ? "No" : "Yes") +
           "; SYSTEM.INI [boot] is not written [DESIGN]");
}

// The copy, groups 0-6 by the flags [BYTES INSTALL.EXE seg2:0xdd6 seg2:0xe7d-0xef8].
bool copy_components(Step& st, const InstallRun& run) {
    std::array<bool, kGroupCount> flag{};
    flag[0] = true;
    for (std::size_t i = 0; i < 6; ++i) flag[i + 1] = run.c.checked[i];
    std::size_t total = 0;
    for (int g = 0; g < 7; ++g)
        if (flag[static_cast<std::size_t>(g)]) total += st.set.ini.groups[static_cast<std::size_t>(g)].size();
    std::size_t done = 0;
    st.percent = 0;
    for (int g = 0; g < 7; ++g)
        if (flag[static_cast<std::size_t>(g)] && !st.copy_group(g, done, total, nullptr)) return false;
    if (total == 0) st.percent = 100;
    return true;
}

// INSPACE.INI after the copy: seg2:0x100e(0) [BYTES INSTALL.EXE seg2:0x10f0-0x1302].
void write_game_paths(Step& st, const InstallRun& run, settings::IniFile& ini) {
    if (run.kept_fx) ini.set(kGame, "SoundFX", "1");
    if (run.kept_voice) ini.set(kGame, "VoiceFX", "1");
    if (run.kept_music) ini.set(kGame, "Music", "1");
    // LocalPath is the INI's directory (ADR 0004 decision 5) [DESIGN]; the original writes the
    // install directory.
    ini.set(kGame, "LocalPath", ini_dir(st.ini_path.parent_path()));
    ini.set(kGame, "Path", ini_dir(st.game));
    const auto key = [&](std::size_t n) { return n < st.set.ini.dirs.size() ? st.set.ini.dirs[n] : std::string(); };
    ini.set(kGame, "ShipPath", ini_dir(st.game) + key(0) + "\\");
    ini.set(kGame, "SndPath", ini_dir(st.game) + key(1) + "\\");
    ini.set(kGame, "Games", key(2));
    ini.set(kGame, "RacePath", ini_dir(st.game) + key(2) + "\\");
    ini.set(kGame, "Dead", key(3));
    ini.save();
}

// Dialogs 1922, 1774 and 135.
void ask_preferences(Step& st, InstallRun& run, settings::IniFile& ini) {
    int diff = 144, speed = 138;
    if (st.ui.difficulty) st.ui.difficulty(diff, speed);
    write_difficulty(ini, diff, speed);
    ini.save();
    write_full(ini, st.ui.window ? st.ui.window() : true);
    ini.save();
    if (st.ui.personalize) st.ui.personalize(run.name, run.org);
    run.name = cut_text(run.name, 0x12);
    run.org = cut_text(run.org, 0x16);
}

// Ordinal 24 command 9 (seg2:0x43a4): the name record into the new INSPACE.EXE.
void write_name(Step& st, InstallRun& run, const fs::path& exe, settings::IniFile& ini) {
    std::string why;
    if (!write_resource(exe, 5000, 143, name_record(name_org(run.name, run.org), run.rng, tick_seed(st.ui)), &why)) {
        st.log("#5000 143: " + why);
        st.problems.push_back("INSPACE.EXE #5000 143 not written: " + why);
        run.record_failed = true;
    }
    ini.set(kGame, "ThePlayer", the_player(run.name));
    ini.save();
}

// The speed test's detail level.
void write_detail(Step& st, settings::IniFile& ini) {
    const int detail = detail_from_polls(speed_polls(st.ui.tick ? st.ui.tick : [] {
        static std::uint32_t t = 0;
        return t += 1;
    }));
    ini.set_int(kGame, "Detail", detail);
    ini.save();
}

// Registration: seg2:0x130b -> seg2:0x43da [BYTES INSTALL.EXE seg2:0x43da seg2:0x4433
// seg2:0x4445]. The three values go to the port INI's [Registration] (ADR 0008 decision 1);
// the original resets the SYSTEM.INI and WIN.INI dates, which the port does not touch.
// The stored values are those from before the step (see `prior` above) [DESIGN ADR 0008].
void write_registration(Step& st, InstallRun& run, const fs::path& exe, settings::IniFile& ini, Result& res) {
    std::string why;
    const RegValues stored{run.prior.vidsp, run.prior.pdev, run.prior.bit32sp};
    int day = 0;
    if (st.ui.date) {
        int year = 0, yday = 0;
        st.ui.date(year, yday);
        day = shell::edition_day_value(year, yday);
    } else {
        const std::time_t t = std::time(nullptr);
        if (const std::tm* tm = std::localtime(&t)) day = shell::edition_day_value(tm->tm_year, tm->tm_yday);
    }
    RegValues v;
    if (st.set.rule == Rule::kRegister) {
        // Command 0: seg10:0x5612 (nothing off A: and B:), then seg10:0x4b1a(b, 0). The drive
        // word is the game directory's letter - 0x40 (LocalPath in the original) [DESIGN].
        const char letter = st.game_text.empty() ? 0 : st.game_text[0];
        const int drive = static_cast<int>(static_cast<signed char>(
                              ascii_upper(letter))) - 0x40;
        const std::vector<std::uint8_t> rec = install_record(run.rng, drive);
        if (!write_resource(exe, 5500, 110, rec, &why)) {
            st.log("#5500 110: " + why);
            st.problems.push_back("INSPACE.EXE #5500 110 not written: " + why);
            run.record_failed = true;
        }
        v = ini_values(0x17, record_x(rec), stored, run.rng, tick_seed(st.ui));
        res.registered = true;  // seg2:0x43da returns 1 -> DGROUP:0x13f6
    } else {
        // Ordinal 10 (0, 0, 0, day, 0x54, 0, 9) -> seg10:0x5b24(0x54, day) [BYTES ISPACE.DLL
        // seg9:0x14da].
        v = ini_values(0x54, day, stored, run.rng, tick_seed(st.ui));
    }
    ini.set_int(settings::kRegistrationSection, "vidsp", v.vidsp);
    ini.set_int(settings::kRegistrationSection, "32BitSP", v.bit32sp);
    ini.set_int(settings::kRegistrationSection, "PDev", v.pdev);
    // The marker of the port's own install (see the refusal after dialog 300) [DESIGN].
    ini.set(settings::kPortSection, kInstalledKey, ini_dir(st.game));
    ini.save();
    st.log(std::string("registration: ") + (res.registered ? "command 0 (registered)" : "trial start"));
}

// Dialog 100 [BYTES INSTALL.EXE seg2:0x1627 seg2:0x165f seg2:0x1673]. The original reports
// success whatever its record writes did; the port lists what went wrong first, and a
// failed record write counts as an unfinished install, so the game does not start on a
// copy whose records and values disagree [DESIGN].
void report_outcome(Step& st, const InstallRun& run, Result& res) {
    if (!st.problems.empty()) {
        std::string text = "The installation is incomplete:";
        for (const std::string& p : st.problems) text += "\n" + p;
        ask(st.ui, text, kMbExclamation);
    }
    res.completed = st.percent == 100 && !run.record_failed;
    const char* text = !res.completed ? kDoneCancelled : res.registered ? kDoneValid : kDoneDemo;
    if (st.ui.done) {
        const fs::path* readme = st.set.find("README.TXT");
        st.ui.done(text, readme ? *readme : fs::path());
    }
}

}  // namespace

Result run_install(const SourceSet& set, const fs::path& ini_path, const std::string& default_dir,
                   Ui& ui) {
    Result res;
    res.ini_path = ini_path;
    res.rule = set.rule;
    Step st{set, ui, ini_path, {}, {}, false, false, 0, false, {}};
    InstallRun run;

    // Start-up step 3 [BYTES INSTALL.EXE seg2:0x3d2e].
    ask(ui, kMsgExitPrograms, kMbExclamation);
    check_installed_before(st, run);
    if (!run_first_phase(st)) return res;
    if (!set.new_install)
        st.log("the set's INSTALL.EXE records name a previous install; the reinstall and demo "
               "questions of seg2:0x46af are [OPEN]; installing as new");

    run.c = initial_components(set);
    run.c.dir = default_dir;
    if (!choose_game_dir(st, run)) return res;
    res.game_dir = st.game;
    if (!make_game_dirs(st)) return res;
    if (run.c.checked[5]) ask_screen_saver(st);
    if (!copy_components(st, run)) return res;

    settings::IniFile ini(ini_path);
    write_game_paths(st, run, ini);
    ask_preferences(st, run, ini);
    const fs::path exe = st.game / "INSPACE.EXE";
    write_name(st, run, exe, ini);
    write_detail(st, ini);
    write_registration(st, run, exe, ini, res);
    report_outcome(st, run, res);
    return res;
}

}  // namespace is::install
