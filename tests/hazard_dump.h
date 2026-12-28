// Test helper: the readers of the bulk files of oracle/digests/hazards-0002 and hazards-0004 under
// work/oracle/<digest>/<run>/ (gitignored): the decoded table `table-<tag>.txt` that the
// oracle's decdump.py writes after each snapshot, and the 64 KB DGROUP snapshots `ish-<tag>.bin`.
// Portable and header-only; every read checks its bounds, a missing file gives nullopt and a
// missing section an empty one, so a test skips or fails a CHECK instead of crashing.
//
// Use (the place tests read the place table and the members the same way):
//   namespace hd = is::test::hazard_dump;
//   const std::filesystem::path dir = hd::run_dir("b01");        // empty without the bulk
//   const std::optional<hd::Table> t = hd::read_table(dir / "table-B0.txt");
//   t->word(0x9344)            // a word of the counts block DGROUP:0x9316 ... 0x9344
//   t->places[p].first, .end, .radius, .icon, .type, .cx, .cy, .rate  (DGROUP:0x4f2c + 0x10·p)
//   t->entries[k].tab_word(0x2e), .kind, .cls, .angle, .place, .x, .y, .fixed ... (pool-8 k)
//   t->picks[i]                // DGROUP:0x4ed4 + 2i, i < 12
//   t->class_row_byte(c, off)  // DGROUP:0x4d90 + 0x14·c + off
//   t->dir                     // the 0x297 bytes of the directory record DGROUP:0x94a2
//   const std::optional<hd::Dump> n = hd::read_dump(dir / "ish-N.bin");
//   n->word(0x91f8), n->dword(0x5078), n->byte(0x1822 + c), n->cstr(0x38c8)
#pragma once

#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace is::test::hazard_dump {

// work/oracle/<digest>/<run> (hazards-0002 unless named), found from IS_ASSETS_DIR (work/assets)
// as the other oracle tests find work/oracle; empty when the variable or the directory is missing.
inline std::filesystem::path run_dir(const std::string& run, const std::string& digest = "hazards-0002") {
    const char* env = std::getenv("IS_ASSETS_DIR");
    if (env == nullptr || *env == '\0') return {};
    std::filesystem::path p = std::filesystem::path(env).parent_path() / "oracle" / digest / run;
    std::error_code ec;
    if (!std::filesystem::is_directory(p, ec)) return {};
    return p;
}

// A 64 KB DGROUP snapshot `ish-<tag>.bin`; reads past the end give 0.
struct Dump {
    std::vector<std::uint8_t> b;
    std::uint8_t byte(int off) const {
        return off >= 0 && static_cast<std::size_t>(off) < b.size() ? b[static_cast<std::size_t>(off)] : 0;
    }
    std::uint16_t uword(int off) const {
        return static_cast<std::uint16_t>(byte(off) | (byte(off + 1) << 8));
    }
    std::int16_t word(int off) const {
        const std::uint16_t u = uword(off);
        return static_cast<std::int16_t>(u < 0x8000u ? static_cast<int>(u) : static_cast<int>(u) - 0x10000);
    }
    std::uint32_t dword(int off) const {
        return uword(off) | (static_cast<std::uint32_t>(uword(off + 2)) << 16);
    }
    // The NUL-terminated string at off, at most max bytes.
    std::string cstr(int off, int max = 80) const {
        std::string s;
        for (int i = 0; i < max; ++i) {
            const std::uint8_t c = byte(off + i);
            if (c == 0) break;
            s.push_back(static_cast<char>(c));
        }
        return s;
    }
};

inline std::optional<Dump> read_dump(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return std::nullopt;
    Dump d;
    d.b.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return d;
}

// The values DGROUP:0x144c took in `ish-chg.txt`, the 5 ms log of the run, in order (its `chg`
// lines).
inline std::vector<std::uint32_t> read_rand_changes(const std::filesystem::path& path) {
    std::vector<std::uint32_t> out;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        const std::size_t at = line.find(" chg 144c=");
        if (at == std::string::npos) continue;
        out.push_back(static_cast<std::uint32_t>(std::strtoul(line.substr(at + 10, 8).c_str(), nullptr, 16)));
    }
    return out;
}

// A place entry DGROUP:0x4f2c + 0x10·p as the table prints it.
struct Place {
    std::int16_t first = 0, end = 0, radius = 0, icon = 0, type = 0, cx = 0, cy = 0, rate = 0;
};

// One pool-8 line: the 0x34-byte side-table entry as 26 words, then the object's fields.
struct Entry {
    int k = -1;
    std::array<std::int16_t, 26> tab{};
    int kind = 0, cls = 0, angle = 0, place = 0;
    int x = 0, y = 0, vx = 0, vy = 0, state = 0, on_screen = 0, damage = 0, extent = 0, frame = 0, fixed = 0;
    std::int16_t tab_word(int off) const {
        return off >= 0 && off < 0x34 ? tab[static_cast<std::size_t>(off / 2)] : std::int16_t{0};
    }
};

// One `objNN` line: record k's x, y, state and fixed.
struct ObjLine {
    int k = -1, x = 0, y = 0, state = 0, fixed = 0;
};

struct Table {
    std::map<std::string, std::string> ini;   // the header's INI dictionary
    std::map<int, int> header;                 // line 2: DGROUP address -> value
    std::uint32_t rand_state = 0;              // DGROUP:0x144c
    std::array<std::int16_t, 24> counts{};     // DGROUP:0x9316 ... 0x9344
    std::array<std::int16_t, 21> in_use{}, alloc{};  // DGROUP:0x9406 + 2p, DGROUP:0x92ec + 2p
    std::array<std::int16_t, 12> picks{};      // DGROUP:0x4ed4 ... 0x4eeb
    std::array<std::array<std::uint16_t, 10>, 16> class_rows{};  // DGROUP:0x4d90 + 0x14·c, words
    std::array<Place, 10> places{};
    std::vector<Entry> entries;
    std::vector<ObjLine> obj12, obj0;
    std::vector<std::uint8_t> dir;             // 0x297 bytes
    int dir_index = -1;

    // A word of the counts block DGROUP:0x9316 ... 0x9344; 0 outside it.
    std::int16_t word(int addr) const {
        const int i = (addr - 0x9316) / 2;
        if ((addr & 1) != 0 || i < 0 || i >= static_cast<int>(counts.size())) return 0;
        return counts[static_cast<std::size_t>(i)];
    }
    std::uint8_t class_row_byte(int c, int off) const {
        if (c < 0 || c >= 16 || off < 0 || off >= 0x14) return 0;
        const std::uint16_t w = class_rows[static_cast<std::size_t>(c)][static_cast<std::size_t>(off / 2)];
        return static_cast<std::uint8_t>((off & 1) != 0 ? w >> 8 : w & 0xffu);
    }
    int ini_int(const std::string& key, int fallback) const {
        const auto it = ini.find(key);
        return it == ini.end() ? fallback : std::atoi(it->second.c_str());
    }
};

namespace detail {

inline std::int16_t hex_word(const std::string& s) {
    const unsigned long v = std::strtoul(s.c_str(), nullptr, 16) & 0xffffu;
    return static_cast<std::int16_t>(v < 0x8000u ? static_cast<long>(v) : static_cast<long>(v) - 0x10000L);
}

// The hex words after the first ':' of a line (or of `from` onwards), up to `n`.
inline std::vector<std::int16_t> words_after(const std::string& line, std::size_t from, std::size_t n) {
    std::vector<std::int16_t> out;
    const std::size_t colon = line.find(':', from);
    if (colon == std::string::npos) return out;
    std::istringstream in(line.substr(colon + 1));
    std::string tok;
    while (out.size() < n && in >> tok) out.push_back(hex_word(tok));
    return out;
}

// `name value` pairs of a line, e.g. "x 5904 y 1992 ...".
inline std::map<std::string, int> pairs(const std::string& s) {
    std::map<std::string, int> m;
    std::istringstream in(s);
    std::string name;
    std::string value;
    while (in >> name >> value) m[name] = std::atoi(value.c_str());
    return m;
}

inline bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }

inline std::string trim_left(const std::string& s) {
    const std::size_t i = s.find_first_not_of(' ');
    return i == std::string::npos ? std::string() : s.substr(i);
}

inline void read_ini(const std::string& line, std::map<std::string, std::string>& ini) {
    // # run tag  INI {'Complex': '2', 'Detail': '3', ...}
    std::size_t i = line.find('{');
    while (i != std::string::npos) {
        const std::size_t k0 = line.find('\'', i);
        if (k0 == std::string::npos) break;
        const std::size_t k1 = line.find('\'', k0 + 1);
        const std::size_t v0 = k1 == std::string::npos ? k1 : line.find('\'', k1 + 1);
        const std::size_t v1 = v0 == std::string::npos ? v0 : line.find('\'', v0 + 1);
        if (v1 == std::string::npos) break;
        ini[line.substr(k0 + 1, k1 - k0 - 1)] = line.substr(v0 + 1, v1 - v0 - 1);
        i = v1 + 1;
    }
}

inline void read_header(const std::string& line, std::map<int, int>& header) {
    std::istringstream in(line);
    std::string tok;
    while (in >> tok) {
        const std::size_t eq = tok.find('=');
        if (!starts(tok, "0x") || eq == std::string::npos) continue;
        header[static_cast<int>(std::strtol(tok.substr(2, eq - 2).c_str(), nullptr, 16))] =
            std::atoi(tok.substr(eq + 1).c_str());
    }
}

}  // namespace detail

inline std::optional<Table> read_table(const std::filesystem::path& path) {
    std::ifstream f(path);
    if (!f) return std::nullopt;
    Table t;
    // clang-format off
    enum class Part { kNone, kClasses, kPlaces, kEntries, kObj12, kObj0, kDir };
    // clang-format on
    Part part = Part::kNone;
    std::string raw;
    while (std::getline(f, raw)) {
        const std::string line = detail::trim_left(raw);
        if (detail::starts(line, "#")) {
            detail::read_ini(line, t.ini);
        } else if (detail::starts(line, "wave ")) {
            detail::read_header(line, t.header);
        } else if (detail::starts(line, "rand state")) {
            const std::size_t eq = line.find('=');
            if (eq != std::string::npos) t.rand_state = static_cast<std::uint32_t>(std::strtoul(line.substr(eq + 1).c_str(), nullptr, 16));
        } else if (detail::starts(line, "counts ")) {
            const auto w = detail::words_after(line, line.find("(words)"), t.counts.size());
            for (std::size_t i = 0; i < w.size(); ++i) t.counts[i] = w[i];
        } else if (detail::starts(line, "in-use ")) {
            const auto u = detail::words_after(line, 0, t.in_use.size());
            for (std::size_t i = 0; i < u.size(); ++i) t.in_use[i] = u[i];
            const std::size_t a = line.find("alloc ");
            if (a != std::string::npos) {
                const auto v = detail::words_after(line, a, t.alloc.size());
                for (std::size_t i = 0; i < v.size(); ++i) t.alloc[i] = v[i];
            }
        } else if (detail::starts(line, "class picks")) {
            const auto w = detail::words_after(line, line.find(".."), t.picks.size());
            for (std::size_t i = 0; i < w.size(); ++i) t.picks[i] = w[i];
        } else if (detail::starts(line, "class table")) {
            part = Part::kClasses;
        } else if (detail::starts(line, "place table")) {
            part = Part::kPlaces;
        } else if (detail::starts(line, "pool-8 entries")) {
            part = Part::kEntries;
        } else if (detail::starts(line, "obj12")) {
            part = Part::kObj12;
        } else if (detail::starts(line, "obj0")) {
            part = Part::kObj0;
        } else if (detail::starts(line, "directory record")) {
            part = Part::kDir;
            const std::size_t eq = line.find('=');
            if (eq != std::string::npos) t.dir_index = std::atoi(line.substr(eq + 1).c_str());
        } else if (part == Part::kClasses || part == Part::kPlaces) {
            const int row = std::atoi(line.c_str());
            if (part == Part::kClasses && row >= 0 && row < 16) {
                const auto w = detail::words_after(line, 0, 10);
                for (std::size_t i = 0; i < w.size(); ++i)
                    t.class_rows[static_cast<std::size_t>(row)][i] = static_cast<std::uint16_t>(w[i]);
            } else if (part == Part::kPlaces && row >= 0 && row < 10) {
                const auto w = detail::words_after(line, 0, 8);
                if (w.size() == 8) {
                    Place& p = t.places[static_cast<std::size_t>(row)];
                    p = Place{w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]};
                }
            }
        } else if (part == Part::kEntries && line.find("tab[") != std::string::npos) {
            Entry e;
            e.k = std::atoi(line.c_str());
            const std::size_t open = line.find("tab[");
            const std::size_t close = line.find(']', open);
            std::istringstream in(line.substr(open + 4, close - open - 4));
            std::string tok;
            for (std::size_t i = 0; i < e.tab.size() && in >> tok; ++i) e.tab[i] = detail::hex_word(tok);
            const std::size_t bar = line.find('|', close);
            const auto a = detail::pairs(line.substr(close + 1, bar == std::string::npos ? std::string::npos : bar - close - 1));
            const auto get = [](const std::map<std::string, int>& m, const char* k) {
                const auto it = m.find(k);
                return it == m.end() ? 0 : it->second;
            };
            e.kind = get(a, "kind"), e.cls = get(a, "class"), e.angle = get(a, "ang"), e.place = get(a, "place");
            if (bar != std::string::npos) {
                const auto o = detail::pairs(line.substr(bar + 1));
                e.x = get(o, "x"), e.y = get(o, "y"), e.vx = get(o, "vx"), e.vy = get(o, "vy");
                e.state = get(o, "st"), e.on_screen = get(o, "on"), e.damage = get(o, "dmg");
                e.extent = get(o, "ext"), e.frame = get(o, "fr"), e.fixed = get(o, "fix");
            }
            t.entries.push_back(e);
        } else if ((part == Part::kObj12 || part == Part::kObj0) && line.find(" x ") != std::string::npos) {
            ObjLine o;
            o.k = std::atoi(line.c_str());
            const auto m = detail::pairs(line.substr(line.find(" x ")));
            const auto get = [&m](const char* k) {
                const auto it = m.find(k);
                return it == m.end() ? 0 : it->second;
            };
            o.x = get("x"), o.y = get("y"), o.state = get("st"), o.fixed = get("fix");
            (part == Part::kObj12 ? t.obj12 : t.obj0).push_back(o);
        } else if (part == Part::kDir && detail::starts(line, "+")) {
            std::istringstream in(line.substr(line.find(':') + 1));
            std::string tok;
            while (in >> tok) t.dir.push_back(static_cast<std::uint8_t>(std::strtoul(tok.c_str(), nullptr, 16)));
        }
    }
    return t;
}

}  // namespace is::test::hazard_dump
