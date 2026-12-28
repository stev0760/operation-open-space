#include "desk/scene.h"

#include "base/arith16.h"
#include "formats/bytes.h"

#include <algorithm>
#include <cstdlib>

namespace is::desk {

namespace {

using i32 = std::int32_t;

// ---- the original's arithmetic
//
// base/arith16.h holds it. ISPACE.DLL's own routines: the long multiply seg3:0xfe is mul32, the
// signed long divide seg3:0x130 is div32_or_zero (the original traps on a zero divisor; the port
// returns 0 there [DESIGN], no scene reaches it), the long `sar` seg3:0x2b0 is sar32, seg2:0x802
// is abs16 and seg2:0x824 is abs32.

// ISPACE.DLL seg6:0x7f52(q, x) (`retf 8`; q is the first push, x the last): three passes of
// { x < 2 (signed) -> x = 2; x += (q - x * x) / (2x) } [BYTES ISPACE.DLL seg6:0x7f5f-0x7fc5]. It
// returns AX only; every caller takes the low word. The cylinder and the disc share it.
i32 isqrt3(i32 q, i32 x) {
    for (int k = 0; k < 3; ++k) {
        if (x < 2) x = 2;
        x += div32_or_zero(q - mul32(x, x), mul32(x, 2));
    }
    return x;
}

// The record word at +5 + 2·code that the solver reads for codes 1-4 (and a line's end-point
// codes above 5): +7 SX, +9 SY, +0xb SZ, +0xd the X position code, and on through +0x17 from the
// solved fields; past +0x19 the raw bytes, which the solver never changes [BYTES ISPACE.DLL
// seg8:0xa93 seg8:0xc41 seg8:0xd64].
int field_word(const Record& r, int offset) {
    switch (offset) {
    case 0x01: return r.pos[0];
    case 0x03: return r.pos[1];
    case 0x05: return r.pos[2];
    case 0x07: return r.size[0];
    case 0x09: return r.size[1];
    case 0x0b: return r.size[2];
    case 0x0d: return r.pos_code[0];
    case 0x0f: return r.pos_code[1];
    case 0x11: return r.pos_code[2];
    case 0x13: return r.size_code[0];
    case 0x15: return r.size_code[1];
    case 0x17: return r.size_code[2];
    case 0x19: return r.string_id;
    default:
        if (offset >= 0 && offset + 1 < static_cast<int>(r.raw.size()))
            return fmt::le_i16(r.raw.data() + static_cast<std::size_t>(offset));
        return 0;  // past the record: 0 (ADR 0016 decision 2) [DESIGN]; no scene uses such a code
    }
}

}  // namespace

namespace {
int typed_channel(const Rgb& c, int ch) { return ch == 0 ? c.r : ch == 1 ? c.g
                                                                         : c.b; }
int raw_word(const Header& h, int o) {
    return o >= 0 && o + 1 < static_cast<int>(h.raw.size()) ? fmt::le_i16(h.raw.data() + static_cast<std::size_t>(o)) : 0;
}
}  // namespace

// Words +6i + 2ch, +0x2c + 6i + 2ch and +0x26 + 2i [BYTES ISPACE.DLL seg8:0x1465-0x1475
// seg8:0x14d0-0x14db seg8:0x1537-0x1548].
int colour_word(const Header& h, int i, int ch) {
    if (h.has_raw) return raw_word(h, 6 * i + 2 * ch);
    return i >= 0 && i < 6 && ch >= 0 && ch < 3 ? typed_channel(h.colour[static_cast<std::size_t>(i)], ch) : 0;
}
int dark_word(const Header& h, int i, int ch) {
    if (h.has_raw) return raw_word(h, 0x2c + 6 * i + 2 * ch);
    return i >= 0 && i < 6 && ch >= 0 && ch < 3 ? typed_channel(h.dark[static_cast<std::size_t>(i)], ch) : 0;
}
int divisor_word(const Header& h, int i) {
    if (h.has_raw) return raw_word(h, 0x26 + 2 * i);
    if (i >= 0 && i < 3) return h.divisor[static_cast<std::size_t>(i)];
    return i >= 3 && i < 6 ? typed_channel(h.dark[0], i - 3) : 0;
}

Scene decode(const fmt::Scene6600& raw) {
    Scene s;
    const std::uint8_t* h = raw.header.data();
    Header& hd = s.header;
    hd.raw = raw.header;
    hd.has_raw = true;
    for (int i = 0; i < 6; ++i) {
        hd.colour[i] = {lo8(fmt::le_i16(h + 6 * i)), lo8(fmt::le_i16(h + 6 * i + 2)), lo8(fmt::le_i16(h + 6 * i + 4))};
        hd.dark[i] = {lo8(fmt::le_i16(h + 0x2c + 6 * i)), lo8(fmt::le_i16(h + 0x2e + 6 * i)),
                      lo8(fmt::le_i16(h + 0x30 + 6 * i))};
    }
    for (int i = 0; i < 3; ++i) hd.divisor[i] = fmt::le_i16(h + 0x26 + 2 * i);
    hd.count = fmt::le_i16(h + 0x24);
    hd.mode_x = h[0x50];
    hd.mode_y = h[0x51];
    hd.vanish_x = static_cast<i32>(fmt::le32(h + 0x5c));
    hd.vanish_y = static_cast<i32>(fmt::le32(h + 0x60));
    hd.view_distance = static_cast<i32>(fmt::le32(h + 0x64));
    hd.front_y = static_cast<i32>(fmt::le32(h + 0x68));
    for (const auto& b : raw.records) {
        const std::uint8_t* p = b.data();
        Record r;
        r.raw = b;
        r.resolved = p[0] != 0;
        for (int k = 0; k < 3; ++k) {
            r.pos[k] = fmt::le_i16(p + 1 + 2 * k);
            r.size[k] = fmt::le_i16(p + 7 + 2 * k);
            r.pos_code[k] = fmt::le_i16(p + 0xd + 2 * k);
            r.size_code[k] = fmt::le_i16(p + 0x13 + 2 * k);
        }
        r.string_id = fmt::le_i16(p + 0x19);
        r.parent = p[0x1b];
        r.parent2 = p[0x1c];
        r.colour = static_cast<std::int8_t>(p[0x1d]);
        r.type = p[0x1e];
        r.slot = static_cast<std::int8_t>(p[0x1f]);
        r.brightness = p[0x20];
        r.type_detail = static_cast<std::int8_t>(p[0x21]);
        r.pin_pairs = static_cast<std::int8_t>(p[0x22]);
        r.text_size = static_cast<std::int8_t>(p[0x23]);
        r.text_on_front = static_cast<std::int8_t>(p[0x24]);
        r.text_plate = static_cast<std::int8_t>(p[0x25]);
        s.records.push_back(r);
    }
    return s;
}

// [BYTES ISPACE.DLL seg8:0x2920-0x296b]
std::int32_t Projection::scale(std::int32_t y) const {
    // The original multiplies by the dword DGROUP:0xd3c = sext(view_w) [BYTES ISPACE.DLL seg8:0x23e-0x245].
    const i32 q = div32_or_zero(mul32(y, view_w), 1000);
    return div32_or_zero(mul32(view_distance, view_w), q + view_distance);
}
// [BYTES ISPACE.DLL seg8:0x2971-0x2994]
int Projection::yb(std::int32_t s) const { return lo16(lo16(div32_or_zero(mul32(s, row_slope), 2000)) + vanish_y); }
// [BYTES ISPACE.DLL seg8:0x2a3a-0x2a6f]: (front_y - Yb) is a word, its 16 x 16 `imul` by 1000 kept
// whole; (W - view_w)/2 a word halved toward zero.
int Projection::centre(int y) const {
    return lo16(lo16(div32_or_zero(lo16(front_y - y) * 1000, centre_slope)) + half16(W - view_w));
}

// seg8:0x0 [BYTES ISPACE.DLL seg8:0xf-0x24 seg8:0xd0-0x162 seg8:0x162-0x188 seg8:0x18c-0x1af
// seg8:0x1f3-0x211 seg8:0x254-0x2a9]. D38, c6a and d2a (seg8:0x1b2-0x237) have no reader in seg8.
Projection projection(const Header& h, int W, int H, int cx, int cy, int prev_vanish_x, int prev_vanish_y) {
    Projection p;
    p.W = W;
    p.H = H;
    p.cx = cx;
    p.cy = cy;
    p.view_w = div16_or_zero(lo16(H * 4), 3);  // `shl ax, 2` on the word
    auto mode = [&](int m, std::int32_t v, int prev) -> int {
        if (m == 6) return lo16(div32_or_zero(mul32(v, lo16(W)), 1000));
        if (m == 7) return lo16(div32_or_zero(mul32(v, lo16(H)), 1000));
        if (m == 8) return lo16(v);
        return prev;  // another mode stores nothing [BYTES ISPACE.DLL seg8:0x10e seg8:0x159]
    };
    p.vanish_x = mode(h.mode_x, h.vanish_x, prev_vanish_x);
    p.vanish_y = mode(h.mode_y, h.vanish_y, prev_vanish_y);
    p.view_distance = div32_or_zero(mul32(h.view_distance, p.view_w), 1000);
    p.front_y = lo16(div32_or_zero(mul32(h.front_y, lo16(H)), 1000));
    p.row_slope = div32_or_zero(lo16(p.front_y - p.vanish_y) * 2000, p.view_w);
    i32 lc = lo16(half16(p.view_w - W) + p.vanish_x);
    if (lc == 0) lc = 1;
    p.centre_slope = div32_or_zero(lo16(p.front_y - p.vanish_y) * 1000, lc);
    if (p.centre_slope == 0) p.centre_slope = 1;
    return p;
}

// seg8:0x1641 [BYTES ISPACE.DLL seg8:0x1641-0x16a2 seg8:0x1791-0x17b9].
bool condition_holds(const Header& h, int v, const Conditions& c) {
    const int at = 0x48 - v;
    if (at < 0 || at >= static_cast<int>(h.raw.size())) return false;
    switch (h.raw[static_cast<std::size_t>(at)]) {
    case 1: return (c.coprocessor & 0xff) == 1;
    case 2: return c.cpu_class > 3;
    case 3: return c.async_wave;
    case 4: return c.cpu_class < 4;
    case 5: return c.stereo;
    default: return false;
    }
}

std::string cpu_text(int cpu_class) { return std::to_string(lo16(100 * cpu_class + 86)); }

namespace {
std::string clip(std::string s, std::size_t n) {
    if (s.size() > n) s.resize(n);
    const std::size_t z = s.find('\0');
    if (z != std::string::npos) s.resize(z);
    return s;
}
// The cut loop: for i while lstrlen > i, a NUL at the cut ends the string and the loop.
template <typename F>
std::string cut(std::string s, F at) {
    for (std::size_t i = 0; i < s.size(); ++i)
        if (at(i, s[i])) {
            s.resize(i);
            break;
        }
    return s;
}
}  // namespace

std::string cut_video_text(std::string s) {
    return cut(clip(std::move(s), 0x59), [](std::size_t i, char c) { return (i > 16 && c == ' ') || c == '('; });
}
std::string cut_sound_text(std::string s) {
    s = clip(std::move(s), 0x59);
    if (s.size() >= 4 && s.compare(0, 4, "Crea") == 0) s = "Sound Blaster";  // ISPACE.DLL DGROUP:0xac
    return cut(s, [](std::size_t i, char c) { return (i > 16 && c == ' ') || c == '('; });
}
std::string cut_net_key(std::string s) {
    return cut(clip(std::move(s), 0x27), [](std::size_t, char c) { return c == ','; });
}
std::string cut_net_text(std::string s) {
    s = clip(std::move(s), 0x59);
    if (!s.empty() && s[0] == '"') s.erase(0, 1);
    return cut(s, [](std::size_t i, char c) { return (i > 16 && c == ' ') || c == '(' || c == ',' || c == '"'; });
}

// seg8:0x5c86 [BYTES ISPACE.DLL seg8:0x5c95-0x5fa5]: GetSystemDirectory and GetWindowsDirectory
// into buffers of 0x6e, each INI path the Windows directory plus ISPACE.DLL DGROUP:0x45
// "\system.ini", 0x87 "\control.ini" and 0xba "\protocol.ini", NETWORK.INF the system
// directory plus DGROUP:0xdf "\network.inf".
Conditions devices_from(const DeviceSource& src) {
    Conditions c;
    auto read = [&](const char* section, const std::string& key, const char* def, int size, const std::string& file) {
        return src.profile ? src.profile(section, key, def, size, file) : std::string(def);
    };
    const std::string system_ini = src.windows_dir + "\\system.ini";
    // [Boot.description] display.drv, default "Video Card", into DGROUP:0x1b34 (0x5a bytes)
    // [BYTES ISPACE.DLL seg8:0x5cae-0x5cd5] [BYTES ISPACE.DLL DGROUP:0x51 DGROUP:0x5c DGROUP:0x68].
    c.video = cut_video_text(read("Boot.description", "display.drv", "Video Card", 0x5a, system_ini));
    // [drivers] Wave, default "" (0x28 bytes), then CONTROL.INI [drivers.desc] under that value,
    // default "Sound Card", into DGROUP:0x1b8e [BYTES ISPACE.DLL seg8:0x5d16-0x5d6b]
    // [BYTES ISPACE.DLL DGROUP:0x79 DGROUP:0x7a DGROUP:0x7f DGROUP:0x87 DGROUP:0x94 DGROUP:0x9f].
    const std::string wave = clip(read("drivers", "Wave", "", 0x28, system_ini), 0x27);
    c.sound = cut_sound_text(read("drivers.desc", wave, "Sound Card", 0x5a, src.windows_dir + "\\control.ini"));
    // DGROUP:0x22aa = 1, 0x22ab = 0; no device clears 0x22aa; device 0's WAVECAPS_SYNC (0x10)
    // clears it and more than one channel sets 0x22ab [BYTES ISPACE.DLL seg8:0x5dd5-0x5e11].
    c.async_wave = true;
    c.stereo = false;
    if (src.wave_devs == 0) {
        c.async_wave = false;
    } else {
        if ((src.wave_support & 0x10u) != 0) c.async_wave = false;
        if (src.wave_channels > 1) c.stereo = true;
    }
    // DGROUP:0x22a9 = 1; PROTOCOL.INI [network.setup] netcard, default "" (0x28 bytes), cut at
    // ','; NETWORK.INF [netcard] under it, default "", into DGROUP:0x1be8; either empty clears
    // DGROUP:0x22a9 [BYTES ISPACE.DLL seg8:0x5e16-0x5eb2] [BYTES ISPACE.DLL DGROUP:0xba DGROUP:0xc8
    // DGROUP:0xc9 DGROUP:0xd1 DGROUP:0xdf DGROUP:0xec DGROUP:0xed].
    c.net_found = true;
    const std::string key = clip(read("network.setup", "netcard", "", 0x28, src.windows_dir + "\\protocol.ini"), 0x27);
    if (key.empty()) c.net_found = false;
    const std::string net = clip(read("netcard", cut_net_key(key), "", 0x5a, src.system_dir + "\\network.inf"), 0x59);
    if (net.empty()) c.net_found = false;
    c.net = cut_net_text(net);
    // DGROUP:0x22a8 = 0xff; WF_CPU286 (2) -> 2; else WF_CPU386 (4) -> 3, with WF_80x87 (0x400)
    // DGROUP:0x22a8 = 1; else WF_CPU486 (8) -> 4 and DGROUP:0x22a8 = 0; else 0. DGROUP:0x1c70 is
    // the class, DGROUP:0xd1c its itoa(100*class + 86) (cpu_text) [BYTES ISPACE.DLL seg8:0x5f47-0x5fa5].
    c.coprocessor = 0xff;
    const std::uint32_t f = src.win_flags;
    if (f & 0x2u) {
        c.cpu_class = 2;
    } else if (f & 0x4u) {
        c.cpu_class = 3;
        if (f & 0x400u) c.coprocessor = 1;
    } else if (f & 0x8u) {
        c.cpu_class = 4;
        c.coprocessor = 0;
    } else {
        c.cpu_class = 0;
    }
    return c;
}

// seg8:0xa36's resolve passes [BYTES ISPACE.DLL seg8:0xa57 seg8:0xa60 seg8:0xa76 seg8:0xa93
// seg8:0xb00 seg8:0xb5d seg8:0xc41 seg8:0xc5d seg8:0xd64 seg8:0xdaa seg8:0xe00 seg8:0xe40
// seg8:0xfd9 seg8:0x1036 seg8:0x120a seg8:0x12ef seg8:0x13d0 seg8:0x13dc].
int solve(Scene& s, const Projection& p) {
    auto& R = s.records;
    const int n = static_cast<int>(R.size());
    int max_slot = -1;
    if (n == 0) return max_slot;
    for (bool changed = true; changed;) {
        changed = false;
        for (int i = 1; i < n; ++i) {
            Record& r = R[static_cast<std::size_t>(i)];
            if (r.resolved || r.parent >= n || !R[static_cast<std::size_t>(r.parent)].resolved) continue;
            const int t = r.type;
            if (t < 1 || t > 5) continue;
            if (t == 2 && (r.parent2 >= n || !R[static_cast<std::size_t>(r.parent2)].resolved)) continue;
            const Record& pa = R[static_cast<std::size_t>(r.parent)];
            for (int k = 0; k < 3; ++k) {
                // phase 1: the position
                int c = r.pos_code[k];
                bool has = true;
                i32 ref = 0;
                if (c == 0) ref = pa.size[k];
                else if (c == 5) ref = R[0].size[0];
                else if (c >= 1 && c < 5) ref = field_word(pa, 5 + 2 * c);
                else has = false;
                if (has && ref != -1) {
                    r.pos[k] = lo16(div32_or_zero(mul32(r.pos[k], ref), 1000) + pa.pos[k]);
                    if (k == 0) r.pos[0] = lo16(r.pos[0] - div32_or_zero(pa.size[0], 2));
                    if (k == 2) r.pos[2] = lo16(r.pos[2] + pa.size[2]);
                }
                c = r.size_code[k];
                if (t != 2) {
                    has = true;
                    if (c == 0) ref = pa.size[0];
                    else if (k != 0 && c == 4) ref = r.size[0];
                    else if (c == 5) ref = R[0].size[0];
                    else if (c >= 1 && c < 6) ref = field_word(pa, 5 + 2 * c);
                    else has = false;
                    if (has && ref != -1) r.size[k] = lo16(div32_or_zero(mul32(r.size[k], ref), 1000));
                } else {
                    const Record& q = R[static_cast<std::size_t>(r.parent2)];
                    if (c == 0) ref = q.size[k];
                    else if (c == 5) ref = R[0].size[0];
                    else ref = field_word(q, 5 + 2 * c);
                    r.size[k] = lo16(div32_or_zero(mul32(r.size[k], ref), 1000) + q.pos[k]);
                    if (k == 0) r.size[0] = lo16(r.size[0] - div32_or_zero(q.size[0], 2));
                    if (k == 2) r.size[2] = lo16(r.size[2] + q.size[2]);
                }
            }
            // phase 2: screen-unit codes
            const i32 sc = p.scale(r.pos[1]);
            const int yb = p.yb(sc);
            const i32 half = half16(p.W - p.view_w);
            const i32 off = div32_or_zero(lo16(p.front_y - yb) * 1000, p.centre_slope);
            auto per_mille = [&](i32 v, int c) -> i32 {
                switch (c) {
                case 6: return div32_or_zero(v * p.W, 1000);
                case 7: return div32_or_zero(v * p.H, 1000);
                case 8: return v;
                case 9: return div32_or_zero(v * p.cx, 1000);
                case 10: return div32_or_zero(v * p.cy, 1000);
                default: return std::max<i32>(div32_or_zero(v * p.H, 1000), c);
                }
            };
            if (r.pos_code[0] >= 6 && sc != 0) {
                const i32 x = per_mille(r.pos[0], r.pos_code[0]);
                r.pos[0] = lo16(div32_or_zero((x - off - half) * 1000, sc));
            }
            if (r.pos_code[2] >= 6 && sc != 0) {
                const i32 y = per_mille(r.pos[2], r.pos_code[2]);
                r.pos[2] = lo16(div32_or_zero((yb - y) * 1000, sc));
            }
            for (int k : {0, 2}) {
                const int c = r.size_code[k];
                if (c < 6 || sc == 0) continue;
                const i32 v = r.size[k];
                i32 m = 0;
                switch (c) {
                case 6: m = v * p.W; break;
                case 7: m = v * p.H; break;
                case 8: m = v * 1000; break;
                case 9: m = v * p.cx; break;
                case 10: m = v * p.cy; break;
                default: m = std::max<i32>(v * p.H, static_cast<i32>(c) * 1000); break;
                }
                r.size[k] = lo16(div32_or_zero(m, sc));
            }
            r.resolved = true;
            max_slot = std::max(max_slot, r.slot);
            changed = true;
        }
    }
    return max_slot;
}

// ---- colours

int peak_of(const Header& h, int i) {
    // DGROUP:0x1c42 is written for i < +0x24 only; above, its BSS start 0 (ADR 0016 decision 1)
    // [DESIGN]; no record of the five scenes names such a colour.
    if (i < 0 || i >= h.count) return 0;
    int k = 0, best = -1;
    for (int c = 0; c < 3; ++c) {
        const int v = colour_word(h, i, c);
        if (v > best) best = v, k = c;  // `cmp; jle skip` [BYTES ISPACE.DLL seg8:0x1501-0x1504]
    }
    return k;
}

int level_of(const Header& h, const Record& r) {
    const int bright = static_cast<std::int8_t>(static_cast<std::uint8_t>(r.brightness));  // CBW
    return div16_or_zero(mul16(colour_word(h, r.colour, peak_of(h, r.colour)), bright), 50);
}

std::uint32_t shade_colour(const Header& h, int col, int peak, int level) {
    if (level > 0xff) level = 0xff;  // `cmp ax, 0xff; jle` [BYTES ISPACE.DLL seg8:0x2802-0x2807]
    std::uint8_t ch[3] = {};
    const i32 div = colour_word(h, col, peak);
    for (int j = 0; j < 3; ++j)
        ch[j] = j == peak ? lo8(level) : lo8(div32_or_zero(mul32(colour_word(h, col, j), level), div));
    return 0x02000000u | (static_cast<std::uint32_t>(ch[2]) << 16) | (static_cast<std::uint32_t>(ch[1]) << 8) | ch[0];
}

Rgb shade_rgb(const Rgb& colour, int level) {
    Header h;
    h.count = 1;
    h.has_raw = true;
    const int words[3] = {colour.r, colour.g, colour.b};
    for (int j = 0; j < 3; ++j) {
        h.raw[static_cast<std::size_t>(2 * j)] = static_cast<std::uint8_t>(words[j]);
        h.raw[static_cast<std::size_t>(2 * j + 1)] = 0;
    }
    const std::uint32_t c = shade_colour(h, 0, peak_of(h, 0), level);
    return {lo8(static_cast<i32>(c)), lo8(static_cast<i32>(c >> 8)), lo8(static_cast<i32>(c >> 16))};
}

std::vector<std::vector<Rgb>> shade_ramps(const Header& h) {
    std::vector<std::vector<Rgb>> out;
    for (int i = 0; i < std::min(h.count, 6); ++i) {
        const int k = peak_of(h, i);
        const int n = div16_or_zero(colour_word(h, i, k) - dark_word(h, i, k), divisor_word(h, i));
        std::vector<Rgb> ramp;
        for (int j = 0; j < n; ++j) {
            auto mix = [&](int c) {
                return lo8(div16_or_zero(mul16(colour_word(h, i, c) - dark_word(h, i, c), j), n) + dark_word(h, i, c));
            };
            ramp.push_back({mix(0), mix(1), mix(2)});
        }
        out.push_back(std::move(ramp));
    }
    return out;
}

// ---- ordinal 34

std::vector<Op> frame_ops(const Op& f) {
    std::vector<Op> v;
    auto op = [&](Op::Kind k) -> Op& {
        v.push_back(Op{});
        v.back().kind = k;
        v.back().record = f.record;
        return v.back();
    };
    const int x = f.x, y = f.y, w = f.w, h = f.h;
    int light = 0xff, dark = 0;  // modes 1 and 2
    if (f.mode == 0) light = -1, dark = 0xc0;
    if (f.mode == 3) light = 0x80, dark = 0xff;
    op(Op::kStock).stock = f.mode == 0 ? 4 : 1;  // BLACK_BRUSH, LTGRAY_BRUSH [BYTES ISPACE.DLL seg8:0x5bb-0x611]
    Op& pb = op(Op::kPatBlt);
    pb.x = x, pb.y = y, pb.w = w, pb.h = h, pb.rop = kPatCopy;
    auto pen = [&](int g, std::uint16_t site) {
        Op& p = op(Op::kPen);
        p.width = 1;
        p.colour = static_cast<std::uint32_t>(g) * 0x010101u;
        p.site = site;
    };
    auto pt = [&](Op::Kind k, int px, int py) {
        Op& p = op(k);
        p.x = px, p.y = py;
    };
    pen(dark, 0x65c);  // [BYTES ISPACE.DLL seg8:0x643-0x6a3]
    pt(Op::kMoveTo, x + w, y);
    pt(Op::kLineTo, x + w, y + h);
    pt(Op::kLineTo, x, y + h);
    if (light != -1) {  // [BYTES ISPACE.DLL seg8:0x6a8-0x702]
        pen(light, 0x6c7);
        pt(Op::kMoveTo, x + w, y);
        pt(Op::kLineTo, x, y);
        pt(Op::kLineTo, x, y + h);
    }
    if (f.mode == 2) {  // [BYTES ISPACE.DLL seg8:0x707-0x758]
        pen(0x80, 0x71f);
        pt(Op::kMoveTo, x, y + h);
        pt(Op::kLineTo, x + w, y + h);
    }
    return v;
}

// ---- the strip filler ISPACE.DLL seg8:0x1fe6

void strip_fill(std::vector<Op>& out, const Header& h, const Projection& p, const std::array<Point, 4>& P,
                int col, int peak, int level, int A, int B, bool rows, int record) {
    auto brush = [&](int yi, std::uint16_t site) {
        // sar16(lo16((L2*(Yi - vanish_y)^2)/(front_y - vanish_y)^2), 1), the squares and the product the low
        // 32 bits [BYTES ISPACE.DLL seg8:0x2109-0x214b seg8:0x26a9-0x26e4].
        const i32 L2 = lo16(2 * level);
        const i32 dy = lo16(yi - p.vanish_y), dc = lo16(p.front_y - p.vanish_y);
        const int lv = sar16(lo16(div32_or_zero(mul32(L2, mul32(dy, dy)), mul32(dc, dc))), 1);
        Op o;
        o.kind = Op::kBrush;
        o.colour = shade_colour(h, col, peak, lv);
        o.record = record;
        o.site = site;
        out.push_back(o);
    };
    auto blt = [&](int x, int y, int w, int hh) {
        Op o;
        o.kind = Op::kPatBlt;
        o.x = lo16(x), o.y = lo16(y), o.w = lo16(w), o.h = lo16(hh), o.rop = kPatCopy;
        o.record = record;
        out.push_back(o);
    };
    const int dxa = lo16(P[2].x - P[3].x);        // [bp-0x20] [BYTES ISPACE.DLL seg8:0x1ffa-0x2005]
    int e = lo16(P[3].y - P[0].y);                // [bp-0x1e] [BYTES ISPACE.DLL seg8:0x2008-0x2017]
    if (e == 0) e = -1;
    const int dir = e < 0 ? -1 : 1;               // [bp-0x12] [BYTES ISPACE.DLL seg8:0x2028-0x2035]
    if (rows) {
        // seg8:0x2043-0x250b [BYTES ISPACE.DLL seg8:0x2043-0x209d seg8:0x20a8-0x2370 seg8:0x236f-0x250a]
        const i32 dx0 = lo16(P[0].x - P[3].x), dx1 = lo16(P[1].x - P[2].x);
        const int E = abs16(e);
        int t = 5;
        if (E < 45) t = 4;
        if (E < 35) t = 3;
        if (E < 20) t = 2;
        int pxl = 0, pxr = 0, py = 0;
        for (i32 a = 0; a <= lo16(E + t); a += t) {
            const i32 c = std::min<i32>(a, E);
            const int yi = dir == 1 ? lo16(A - div32_or_zero(mul32(lo16(A - B), c), e))
                                    : lo16(div32_or_zero(mul32(lo16(A - B), c), e) + A);
            brush(yi, 0x2159);
            int xl = 0, y = 0, w = 0;
            if (dir == 1) {
                xl = lo16(div32_or_zero(mul32(c, dx0), e) + P[3].x);
                y = lo16(P[0].y - lo16(c) + e);
                w = lo16(div32_or_zero(mul32(c, dx1 - dx0), e) + dxa + 1);
            } else {
                xl = lo16(P[3].x - div32_or_zero(mul32(c, dx0), e));
                y = lo16(P[0].y + lo16(c) + e);
                w = lo16(div32_or_zero(mul32(c, dx0 - dx1), e) + dxa + 1);
            }
            blt(xl, y, w, t);
            const int xr = lo16(xl + w);
            if (c > 0) {
                for (int k = 1; k < t; ++k) {
                    if (dir == 1) {
                        if (pxl > xl) blt(pxl, py - k + t - 1, div16_or_zero(mul16(xl - pxl, k), t), 1);
                        else if (pxl < xl) blt(xl, y + k, div16_or_zero(mul16(pxl - xl, k), t), 1);
                        if (pxr > xr) blt(xr, y + k, div16_or_zero(mul16(pxr - xr, k), t), 1);
                        else if (pxr < xr) blt(pxr, py - k + t - 1, div16_or_zero(mul16(xr - pxr, k), t), 1);
                    } else {
                        if (pxl > xl) blt(pxl, y - t + k, div16_or_zero(mul16(xl - pxl, k), t), 1);
                        else if (pxl < xl) blt(xl, y + k - 1, div16_or_zero(mul16(pxl - xl, t - k), t), 1);
                        if (pxr > xr) blt(xr, y + k - 1, div16_or_zero(mul16(pxr - xr, t - k), t), 1);
                        else if (pxr < xr) blt(pxr, y - t + k, div16_or_zero(mul16(xr - pxr, k), t), 1);
                    }
                }
            }
            pxl = xl, pxr = xr, py = y;
        }
        return;
    }
    // seg8:0x250d-0x27e3 [BYTES ISPACE.DLL seg8:0x2515-0x2559 seg8:0x264b-0x27e3 seg8:0x255f-0x2617]
    const i32 dy0 = lo16(P[1].y - P[0].y), dy3 = lo16(P[2].y - P[3].y);
    int t = 5;
    if (dxa < 45) t = 4;
    if (dxa < 35) t = 3;
    if (dxa < 20) t = 2;
    int ptop = 0, pbot = 0;
    for (i32 a = 0; a <= lo16(dxa + t); a += t) {
        const i32 c = std::min<i32>(a, dxa);
        const int yi = lo16(A - div32_or_zero(mul32(lo16(A - B), c), dxa));
        brush(yi, 0x26fc);
        const int x = lo16(P[3].x + lo16(c));
        const int top = lo16(div32_or_zero(mul32(c, dy0), dxa) + P[0].y);
        const int hh = lo16(div32_or_zero(mul32(c, dy3 - dy0), dxa) + e + 1);
        blt(x, top, t, hh);
        const int bot = lo16(top + hh);
        if (a > 0) {
            for (int k = 1; k < t; ++k) {
                if (ptop > top) blt(x - t + k, ptop, 1, div16_or_zero(mul16(top - ptop, k), t));
                else if (ptop < top) blt(x + k - 1, top, 1, div16_or_zero(mul16(ptop - top, t - k), t));
                if (pbot > bot) blt(x + k - 1, bot, 1, div16_or_zero(mul16(pbot - bot, t - k), t));
                else if (pbot < bot) blt(x - t + k, pbot, 1, div16_or_zero(mul16(bot - pbot, k), t));
            }
        }
        ptop = top, pbot = bot;
    }
}

namespace {

// One projected face of a box at depth Y (s6-scene.md 1.1, 1.4) [BYTES ISPACE.DLL
// seg8:0x2920-0x2a8a seg8:0x2ab8-0x2c27].
struct Face {
    i32 s = 0;               // [bp-0xe]
    int yb = 0;              // [bp-0x1a] front, [bp-0x1c] back
    i32 xp = 0, zp = 0, szp = 0, sxp = 0;   // X', Z', SZ', SX' (dwords)
    int top = 0, centre = 0, left = 0, right = 0;
};
Face face_at(const Projection& p, i32 X, i32 Y, i32 SX, i32 Z, i32 SZ) {
    Face f;
    f.s = p.scale(Y);
    f.yb = p.yb(f.s);
    f.xp = div32_or_zero(mul32(X, f.s), 1000);
    f.zp = div32_or_zero(mul32(Z, f.s), 1000);
    f.szp = div32_or_zero(mul32(SZ, f.s), 1000);
    f.sxp = div32_or_zero(mul32(SX, f.s), 1000);
    f.top = lo16(f.yb - lo16(f.szp) - lo16(f.zp));
    f.centre = lo16(p.centre(f.yb) + lo16(f.xp));
    const int h = lo16(div32_or_zero(f.sxp, 2));
    f.left = lo16(f.centre - h);   // [bp-0x32] / [bp-0x3e]
    f.right = lo16(f.centre + h);  // [bp-0x36] / [bp-0x3a]
    return f;
}

struct Drawer {
    const Scene& s;
    const Projection& p;
    const Inputs& in;
    Render& out;
    int index = 0;
    Rect slot_rect;  // ISPACE.DLL DGROUP:0xd30-0xd36, the box's SetRect

    const Header& hd() const { return s.header; }
    void brush(std::uint32_t colour, std::uint16_t site) {
        Op o;
        o.kind = Op::kBrush;
        o.colour = colour;
        o.record = index;
        o.site = site;
        out.ops.push_back(o);
    }
    void blt(int x, int y, int w, int h, std::uint32_t rop = kPatCopy) {
        Op o;
        o.kind = Op::kPatBlt;
        o.x = lo16(x), o.y = lo16(y), o.w = lo16(w), o.h = lo16(h), o.rop = rop;
        o.record = index;
        out.ops.push_back(o);
    }
    void frame(int x, int y, int w, int h, int mode) {
        Op o;
        o.kind = Op::kFrame;
        o.x = lo16(x), o.y = lo16(y), o.w = lo16(w), o.h = lo16(h), o.mode = mode;
        o.record = index;
        out.ops.push_back(o);
    }
    // The shade of a depth with the pins' and cross's colour index 0, channel 0.
    std::uint32_t c0(int level) const { return shade_colour(hd(), 0, 0, level); }

    // ISPACE.DLL seg8:0x5978 (s6-scene.md 1.9) [BYTES ISPACE.DLL seg8:0x5986-0x5b30].
    void text(int x, int y, int size, const std::string& str, int mode, int yb, int r, int g, int b) {
        Op o;
        o.kind = Op::kText;
        o.record = index;
        const int v[3] = {r, g, b};
        int c[3] = {};
        for (int k = 0; k < 3; ++k) {
            c[k] = lo16(div32_or_zero(mul32(lo16(v[k] << 4), lo16(yb - p.vanish_y)), lo16(p.front_y - p.vanish_y)));
            if (c[k] != 0) {
                c[k] = lo16(c[k] + 400);
                if (c[k] > 0xff0) c[k] = 0xff0;
            }
            if (in.depth < 8) c[k] = 0xff0;
        }
        o.colour = 0x02000000u | (static_cast<std::uint32_t>(lo8(sar16(c[2], 4))) << 16) |
                   (static_cast<std::uint32_t>(lo8(sar16(c[1], 4))) << 8) | lo8(sar16(c[0], 4));
        if (mode == 1) o.font_h = div16_or_zero(size, 6);
        else if (mode == 2 || mode == 3) o.font_h = half16(size);
        // Other modes leave the locals unwritten: 0 (ADR 0016 decision 1) [DESIGN]; every call
        // passes 1, 2 or 3.
        if (mode >= 1 && mode <= 3) o.font_w = div16_or_zero(size, 3);
        o.weight = mode == 3 ? 700 : 0;
        if (mode == 1 || mode == 3) {
            o.align = 6;  // TA_CENTER | TA_TOP, with y moved up [BYTES ISPACE.DLL seg8:0x5a53-0x5a67]
            y = lo16(y + div16_or_zero(size, -12));
        } else if (mode == 2) {
            o.align = 0;
        }
        o.x = lo16(x);
        o.y = lo16(y);
        o.text = str;
        o.site = 0x5b30;
        out.ops.push_back(o);
    }

    // The box ISPACE.DLL seg8:0x28de (s6-scene.md 1.4) [BYTES ISPACE.DLL seg8:0x28de-0x386b].
    void box(i32 X, i32 Y, i32 SY, i32 SX, i32 Z, i32 SZ, int type_detail, int pin_pairs, int col, int peak, int L,
             const std::string& str, int text_on_front, int text_plate, int text_size) {
        if (L < 0) L = lo16(-mul16(L, 10));               // [BYTES ISPACE.DLL seg8:0x28ee-0x28fa]
        const bool bevel = type_detail == 1;                       // [BYTES ISPACE.DLL seg8:0x28fd-0x290f]
        if (bevel) type_detail = 0;
        const i32 L2 = lo16(2 * L);                        // [BYTES ISPACE.DLL seg8:0x2914-0x291a]
        const Face F = face_at(p, X, Y, SX, Z, SZ);
        slot_rect = {F.left, F.top, lo16(F.left + lo16(F.sxp)), lo16(F.top + lo16(F.szp))};  // seg8:0x2aaa
        if (col == -1) return;                             // [BYTES ISPACE.DLL seg8:0x2aaf-0x2ab5]
        const Face Bk = face_at(p, X, Y + SY, SX, Z, SZ);
        std::array<Point, 4> P = {Point{Bk.left, Bk.top}, Point{Bk.right, Bk.top}, Point{F.right, F.top},
                                  Point{F.left, F.top}};
        if (F.top > p.vanish_y) {                               // the top face [BYTES ISPACE.DLL seg8:0x2c2a-0x2c53]
            strip_fill(out.ops, hd(), p, P, col, peak, L, F.yb, Bk.yb, true, index);
            if (text_size != 0 && text_on_front == 0 && text_size != 1000) {     // [BYTES ISPACE.DLL seg8:0x2c56-0x2cd4]
                const int size = div16_or_zero(mul16(lo16(Bk.right - F.left - Bk.left + F.right), text_size), 200);
                text(half16(F.right + F.left), half16(Bk.top + F.top), size, str, 1, half16(Bk.yb + F.yb), 300, 300, 300);
            }
        } else if (lo16(lo16(F.szp) + F.top) < p.vanish_y) {   // the bottom face [BYTES ISPACE.DLL seg8:0x2cd9-0x2d2c]
            P[0].y = P[1].y = lo16(Bk.top + lo16(Bk.szp));
            P[2].y = P[3].y = lo16(F.top + lo16(F.szp));
            strip_fill(out.ops, hd(), p, P, col, peak, L, F.yb, Bk.yb, true, index);
        }
        const int fb = lo16(F.top + lo16(F.szp)), bb = lo16(Bk.top + lo16(Bk.szp));
        if (Bk.right > F.right) {                          // the right face [BYTES ISPACE.DLL seg8:0x2d2f-0x2d89]
            const std::array<Point, 4> Q = {Point{F.right, F.top}, Point{Bk.right, Bk.top}, Point{Bk.right, bb},
                                            Point{F.right, fb}};
            strip_fill(out.ops, hd(), p, Q, col, peak, div16_or_zero(mul16(L, 3), 4), F.yb, Bk.yb, false, index);
            if (pin_pairs != 0) pins(X, Y, SY, SX, Z, SZ, pin_pairs, true);
        } else if (F.left > Bk.left) {                     // the left face [BYTES ISPACE.DLL seg8:0x306a-0x30c4]
            const std::array<Point, 4> Q = {Point{Bk.left, Bk.top}, Point{F.left, F.top}, Point{F.left, fb},
                                            Point{Bk.left, bb}};
            strip_fill(out.ops, hd(), p, Q, col, peak, div16_or_zero(mul16(L, 5), 4), Bk.yb, F.yb, false, index);
            if (pin_pairs != 0) pins(X, Y, SY, SX, Z, SZ, pin_pairs, false);
        }
        // The front face: s and SX' again [BYTES ISPACE.DLL seg8:0x33b3-0x3420], the shade
        // [BYTES ISPACE.DLL seg8:0x3423-0x3461], the 2-px shift [BYTES ISPACE.DLL seg8:0x3464-0x34c2].
        const i32 sf = p.scale(Y);
        i32 sx2 = div32_or_zero(mul32(SX, sf), 1000);
        const int shade = sar16(
            lo16(div32_or_zero(mul32(div32_or_zero(mul32(L2, 12), 13), lo16(F.yb - p.vanish_y)), lo16(p.front_y - p.vanish_y))), 1);
        int left = F.left;
        if (left > Bk.left) {
            left = lo16(left + 2);
            sx2 -= 2;
        }
        const int top = F.top, szlo = lo16(F.szp);
        if (type_detail >= 100) {                                  // [BYTES ISPACE.DLL seg8:0x34c5-0x3542]
            Op o;
            o.kind = Op::kPattern;
            o.pattern = type_detail == 100 ? Pattern::kMetal : type_detail == 120 ? Pattern::kGraphic76
                                                                                  : Pattern::kNone;
            o.record = index;
            o.site = 0x3508;
            out.ops.push_back(o);
            type_detail = 0;
            blt(left, top, lo16(sx2), szlo + 1);
        } else {                                           // [BYTES ISPACE.DLL seg8:0x3544-0x358e]
            brush(shade_colour(hd(), col, peak, shade), 0x355c);
            blt(left, top, lo16(sx2), szlo + 1);
        }
        slot_rect = {left, top, lo16(left + lo16(sx2)), lo16(top + szlo)};  // [BYTES ISPACE.DLL seg8:0x3593-0x35af]
        if (bevel) {                                       // [BYTES ISPACE.DLL seg8:0x35b4-0x35ea]
            const int e8 = lo16(sar32(sx2, 3)), q4 = lo16(lo16(sx2) - lo16(sar32(sx2, 2)));
            blt(left + e8, top + e8, q4, q4, kBlackness);
        }
        if (text_size != 0 && text_on_front != 0) {                        // [BYTES ISPACE.DLL seg8:0x35ef-0x35fe]
            const int size = div16_or_zero(mul16(lo16(sx2), text_size), 100);
            if (text_plate == 0) {                                // the label [BYTES ISPACE.DLL seg8:0x3604-0x364a]
                text(left + div16_or_zero(sx2, 20), top + div16_or_zero(szlo, 17), size, str, 2, F.yb, 300, 260, 100);
            } else if (!str.empty() && str[0] == 'H') {    // the plate [BYTES ISPACE.DLL seg8:0x364d-0x373c]
                const int c = lo16(half16(sx2) + left);
                const int y0 = lo16(div16_or_zero(szlo, 3) + top);
                const int up = div16_or_zero(mul16(size, 2), -3);
                const int w13 = div16_or_zero(mul16(size, 13), 3), h5 = half16(mul16(size, 5));
                frame(c - mul16(size, 2), y0 + up, w13, h5 + 5, 2);
                frame(mul16(3 - size, 2) + c, up + y0 + 6, w13 - 12, h5 - 7, 3);
                text(c, y0, size, "HIGH", 3, F.yb, 192, 0, 0);       // ISPACE.DLL DGROUP:0x38
                text(c, y0 + size, size, "VOLTAGE", 3, F.yb, 192, 0, 0);  // DGROUP:0x3d
            }
        }
        if (type_detail != 0) {                                    // the vents [BYTES ISPACE.DLL seg8:0x3742-0x3868]
            const int ymid = lo16(lo16(sar32(F.szp, 1)) + top);
            const int w = lo16(div32_or_zero(sx2, lo16(mul16(type_detail, 5))));
            int x = lo16(w + left);
            const int hv = lo16(sar32(F.szp, 2));
            for (int i = 0; i < type_detail; ++i) {
                brush(c0(div16_or_zero(mul16(shade, 7), 4)), 0x379f);
                blt(x - w, ymid, w, hv + 1);
                brush(shade_colour(hd(), col, peak, lo16(2 * shade)), 0x3805);
                blt(x - w, ymid + hv + 1, w, hv + 1);
                x = lo16(x + div32_or_zero(sx2 - w, lo16(type_detail - 1)));
            }
        }
    }

    // The pins of a side face (s6-scene.md 1.4) [BYTES ISPACE.DLL seg8:0x2d9d-0x3064 (right)
    // seg8:0x30d8-0x33b0 (left)] (verified, work/analysis/m4/s7-owed-verify.md S6-5).
    void pins(i32 X, i32 Y, i32 SY, i32 SX, i32 Z, i32 SZ, int n, bool right) {
        for (int i = 0; i < n; ++i) {
            const i32 yi = div32_or_zero(mul32(i, SY), n) + Y;
            const i32 s = p.scale(yi);
            const int yb = p.yb(s);
            const i32 xp = div32_or_zero(mul32(X, s), 1000), zp = div32_or_zero(mul32(Z, s), 1000),
                      h2 = div32_or_zero(mul32(SZ, s), 2000);
            i32 w32 = div32_or_zero(mul32(s, lo16(div32_or_zero(div32_or_zero(SY, n), 6))), 1500);
            const int w = w32 < 1 ? 1 : lo16(w32);
            const int centre = lo16(p.centre(yb) + lo16(xp));
            const i32 sxp = div32_or_zero(mul32(SX, s), 1000);
            const int mid = lo16(yb - lo16(zp) - lo16(h2));
            const int h = lo16(sar32(h2, 1));
            int v = 0;
            int edge = 0;
            if (right) {
                edge = lo16(lo16(div32_or_zero(sxp, 2)) + centre);
                v = sar16(lo16(div32_or_zero(lo16(yb - p.vanish_y) * 1800, lo16(p.front_y - p.vanish_y))) + 0x280, 4);
            } else {
                edge = lo16(centre - lo16(div32_or_zero(sxp, 2)));
                v = sar16(lo16(div32_or_zero(mul32(lo16(yb - p.vanish_y), 1 << 11), lo16(p.front_y - p.vanish_y))) + 0x300, 4);
            }
            brush(c0(div16_or_zero(lo16(v << 2), 5)), right ? 0x2fc5 : 0x3308);
            blt(right ? edge : edge - w, mid, w, h);
            brush(c0(v), right ? 0x301c : 0x3363);
            blt(right ? lo16(sar16(w, 2) + edge) : lo16(edge - sar16(w, 2) - w), mid + h, w, h);
        }
    }

    // The cylinder ISPACE.DLL seg8:0x3874, type 3 (s6-scene.md 1.7) [BYTES ISPACE.DLL
    // seg8:0x3884-0x41f9].
    void cylinder(i32 X, i32 Y, i32 Z, i32 SX, i32 SY, i32 SZ, int col, int peak, int L, int type_detail) {
        int t = 2;                                         // the pushed [bp+0x26] [BYTES ISPACE.DLL seg8:0x18b2]
        const i32 L2 = lo16(2 * L);                        // [BYTES ISPACE.DLL seg8:0x3884-0x388d]
        const i32 sf = p.scale(Y);
        const int ybf = p.yb(sf);
        const i32 zpf = div32_or_zero(mul32(Z, sf), 1000), szpf = div32_or_zero(mul32(SZ, sf), 1000);
        const i32 sm = p.scale(div32_or_zero(SY, 2) + Y);
        const int ybm = p.yb(sm);
        const i32 xpm = div32_or_zero(mul32(X, sm), 1000), sxm = div32_or_zero(mul32(SX, sm), 1000);
        const int cm = lo16(p.centre(ybm) + lo16(xpm));
        const int hm = lo16(div32_or_zero(sxm, 2));
        const int left_m = lo16(cm - hm), right_m = lo16(cm + hm);
        const i32 zpm = div32_or_zero(mul32(Z, sm), 1000), szpm = div32_or_zero(mul32(SZ, sm), 1000);
        const int bot_m = lo16(ybm - lo16(zpm));
        const i32 R = half16(right_m - left_m);
        const int bot_f = lo16(ybf - lo16(zpf));
        const int top_m = lo16(bot_m - lo16(szpm));
        const int top_f = lo16(bot_f - lo16(szpf));
        i32 Ry[2] = {lo16(bot_f - bot_m), lo16(top_f - top_m)};
        if (Ry[1] == 0) Ry[1] = 1;                         // [BYTES ISPACE.DLL seg8:0x3b39-0x3b5d]
        if (Ry[0] == 0) Ry[0] = 1;
        auto isq = [](i32 g, i32 Q) { return isqrt3(Q, g); };  // ISPACE.DLL seg6:0x7f52
        const i32 dc = lo16(p.front_y - p.vanish_y);
        auto depth_level = [&](int yi) {
            return div32_or_zero(mul32(L2, mul32(lo16(yi - p.vanish_y), lo16(yi - p.vanish_y))), mul32(dc, dc));
        };
        // The side [BYTES ISPACE.DLL seg8:0x3b62-0x3dd3].
        for (int x = 0; static_cast<i32>(x) < sxm; x = lo16(x + t)) {
            int y[2] = {};
            for (int k = 0; k < 2; ++k) {
                const i32 h = div32_or_zero(sxm, 2);
                const i32 X0 = x;
                const i32 q1 = div32_or_zero(mul32(X0 - h, Ry[k]), R);
                const i32 q2 = div32_or_zero(mul32(h - X0, Ry[k]), R);
                const i32 Q = mul32(q1, q2) + mul32(Ry[k], Ry[k]);
                const i32 g = abs32(Ry[k]) - abs32(div32_or_zero(mul32(X0 - h, Ry[k]), mul32(R, 2)));
                y[k] = lo16(isq(g, Q));
                if (k == 0 ? bot_m > bot_f : top_m > top_f) y[k] = lo16(-y[k]);
            }
            const int yi = lo16(div32_or_zero(lo16(mul16(ybf - ybm, y[0])), Ry[0]) + ybm);
            const i32 F = div32_or_zero(mul32(mul32(R - x, x - R), 128), mul32(R, R)) + 192;
            const i32 K = lo16(depth_level(yi));
            i32 v = div32_or_zero(mul32(F, K), 128);
            if (v > 0xfff) v = 0xfff;                      // [BYTES ISPACE.DLL seg8:0x3d5d-0x3d6f]
            const int level = lo16(sar32(v, 1));
            brush(shade_colour(hd(), col, peak, level), 0x3d8a);
            blt(left_m + x, top_m + y[1], t, lo16(bot_m - top_m - y[1] + y[0]));
        }
        // The cross [BYTES ISPACE.DLL seg8:0x3dd6-0x3ee0].
        if (type_detail == 1) {
            const int lv = sar16(lo16(div32_or_zero(mul32(lo16(ybf - p.vanish_y), 1 << 12), dc)), 4);
            brush(c0(lv), 0x3e1f);
            int A = div16_or_zero(lo16(sxm), 3);
            if ((A & 1) == 0) A = lo16(A + 1);
            int B = div16_or_zero(lo16(sxm), 10);
            if ((B & 1) == 0) B = lo16(B + 1);
            const int s2 = half16(lo16(sxm)), z6 = div16_or_zero(lo16(szpf), 6);
            blt(s2 - half16(B) + left_m, z6 + top_f, B, A);
            blt(s2 - half16(A) + left_m, half16(A) + (z6 - half16(B)) + top_f, A, B);
        }
        // The top cap [BYTES ISPACE.DLL seg8:0x3ee5-0x41f9].
        t = 4;
        if (Ry[1] < 25) t = 3;
        if (Ry[1] < 12) t = 2;
        if (!(top_m > p.vanish_y)) return;
        int pl = 0, pr = 0;
        for (int j = lo16(-Ry[1]); static_cast<i32>(j) <= Ry[1]; j = lo16(j + t)) {
            const i32 pj = div32_or_zero(mul32(j, R), Ry[1]);
            const i32 Q = mul32(R, R) - mul32(pj, pj);
            const i32 p2 = div32_or_zero(mul32(j, R), mul32(Ry[1], 2));
            i32 g = abs32(R) - abs32(p2);
            if (!(div32_or_zero(mul32(R, 9), 10) >= abs32(p2))) g = 0;
            const int xj = lo16(isq(g, Q));
            const int yi = lo16(ybm - div32_or_zero(lo16(mul16(ybf - ybm, j)), Ry[0]));
            const int level = sar16(lo16(depth_level(yi)), 1);
            brush(shade_colour(hd(), col, peak, level), 0x417d);
            const int cx = half16(left_m + right_m);
            const int nl = lo16(cx - xj), ny = lo16(top_m - j), nr = lo16(nl + lo16(2 * xj));
            blt(nl, ny, lo16(2 * xj), t);
            if (static_cast<i32>(j) > -Ry[1]) {
                for (int k = 1; k < t; ++k) {
                    if (pl > nl) blt(pl, ny + k + t - 1, div16_or_zero(mul16(nl - pl, t - k), t), 1);
                    else if (pl < nl) blt(nl, ny + k, div16_or_zero(mul16(pl - nl, k), t), 1);
                    if (pr > nr) blt(nr, ny + k, div16_or_zero(mul16(pr - nr, k), t), 1);
                    else if (pr < nr) blt(pr, ny + k + t - 1, div16_or_zero(mul16(nr - pr, t - k), t), 1);
                }
            }
            pl = nl, pr = nr;
        }
    }

    // The flat triangle ISPACE.DLL seg8:0x50ec, type 4 (work/analysis/m5/s5-hall.md 1.3): three
    // floor points (x, depth) = (pos[i], size[i]) after the layout solver, each raised by
    // h = s * k / 1000 with k = lo16(10 * sext8(+0x21)) (`mov al, 10; imul byte; cwd`), drawn as
    // two strip fills: from point 1 to the row of point 2, then on to point 3 [BYTES ISPACE.DLL
    // seg8:0x50fb-0x537b seg8:0x537e-0x541b seg8:0x541e-0x5464]; the call [BYTES ISPACE.DLL
    // seg8:0x19d4-0x1a55]. The stars of scenes 110 and 115 are five of them each. Yb1 = Yb3
    // divides by zero in the original (seg8:0x53b7); `div32_or_zero` gives 0 [DESIGN ADR 0016 decision 4]; no scene
    // has such a record.
    void triangle(const Record& r, int col, int peak, int L) {
        const i32 k = lo16(10 * r.type_detail);
        int x[3] = {}, yb[3] = {}, h[3] = {};
        for (int i = 0; i < 3; ++i) {
            const i32 s = p.scale(r.size[i]);
            yb[i] = p.yb(s);
            x[i] = lo16(p.centre(yb[i]) + lo16(div32_or_zero(mul32(r.pos[i], s), 1000)));
            h[i] = lo16(div32_or_zero(mul32(s, k), 1000));
        }
        std::array<Point, 4> P{};
        // The point of the edge 1-3 at point 2's row: a 16 x 16 `imul` kept whole over the `cwd`
        // of Yb1 - Yb3 [BYTES ISPACE.DLL seg8:0x537e-0x53c0].
        const i32 num = static_cast<i32>(lo16(x[0] - x[2])) * static_cast<i32>(lo16(yb[0] - yb[1]));
        const int xi = lo16(x[0] - lo16(div32_or_zero(num, lo16(yb[0] - yb[2]))));
        P[0].y = P[1].y = lo16(yb[1] - h[1]);
        P[0].x = xi;
        P[1].x = x[1];
        if (xi > x[1]) {  // signed `jle` [BYTES ISPACE.DLL seg8:0x53dc]
            P[1].x = xi;
            P[0].x = x[1];
        }
        P[2].x = P[3].x = x[0];
        P[2].y = P[3].y = lo16(yb[0] - h[0]);
        strip_fill(out.ops, hd(), p, P, col, peak, L, yb[0], yb[1], true, index);  // [BYTES ISPACE.DLL seg8:0x53ff-0x541b]
        // The back edge of the first half becomes the front edge of the second.
        P[3].x = P[0].x;
        P[2].x = P[1].x;
        P[3].y = P[2].y = P[0].y;
        P[0].x = P[1].x = x[2];
        P[0].y = P[1].y = lo16(yb[2] - h[2]);
        strip_fill(out.ops, hd(), p, P, col, peak, L, yb[1], yb[2], true, index);  // [BYTES ISPACE.DLL seg8:0x5448-0x5464]
    }

    // The disc ISPACE.DLL seg8:0x4206, type 5 (work/analysis/m5/s5-hall.md 1.4): a short cylinder
    // of diameter SX lying on the floor at depth Y ... Y + SX, its rim SZ high from Z. The call
    // pushes the cylinder's list [BYTES ISPACE.DLL seg8:0x193f-0x19bf]; SY is read only for the
    // middle depth, the pushed +0x21 byte never. Columns along the far edge and then the near
    // edge (the rim), each one brush and one PatBlt, then the top cap in rows with the
    // cylinder's staircases at their ends [BYTES ISPACE.DLL seg8:0x4216-0x450c
    // seg8:0x4512-0x487a seg8:0x487d-0x4bfb seg8:0x4bfe-0x50dd]. The ring of scene 110 and the
    // pads of both scenes are discs. A step of 0 loops for ever in the original and Rs = 0
    // faults (seg8:0x4535); the port ends the loop [DESIGN ADR 0016 decision 4]; no scene reaches either.
    void disc(i32 X, i32 Y, i32 Z, i32 SX, i32 SY, i32 SZ, int col, int peak, int L) {
        const i32 L2 = lo16(2 * L);
        const i32 R = div32_or_zero(SX, 2);
        const i32 sf = p.scale(Y);
        const int ybf = p.yb(sf);
        const i32 zpf = div32_or_zero(mul32(Z, sf), 1000), szpf = div32_or_zero(mul32(SZ, sf), 1000);
        const i32 sm = p.scale(div32_or_zero(SY, 2) + Y);
        const int ybm = p.yb(sm);
        const i32 xpm = div32_or_zero(mul32(X, sm), 1000), sxm = div32_or_zero(mul32(SX, sm), 1000);
        const int cm = lo16(p.centre(ybm) + lo16(xpm));
        const int hm = lo16(div32_or_zero(sxm, 2));
        const int left_m = lo16(cm - hm), right_m = lo16(hm + cm);
        const i32 zpm = div32_or_zero(mul32(Z, sm), 1000), szpm = div32_or_zero(mul32(SZ, sm), 1000);
        const int bot_m = lo16(ybm - lo16(zpm));
        const i32 Rs = half16(lo16(right_m - left_m));
        const int bot_f = lo16(ybf - lo16(zpf));
        const int top_m = lo16(bot_m - lo16(szpm));
        const int top_f = lo16(bot_f - lo16(szpf));
        i32 Ry = lo16(top_f - top_m);
        if (Ry == 0) Ry = 1;
        const i32 Xl = X - div32_or_zero(SX, 2), Xr = div32_or_zero(SX, 2) + X, Yfar = SX + Y;
        const i32 dc = lo16(p.front_y - p.vanish_y);
        const auto depth_level = [&](int yb) {
            return lo16(div32_or_zero(mul32(L2, mul32(lo16(yb - p.vanish_y), lo16(yb - p.vanish_y))), mul32(dc, dc)));
        };
        // The edge columns: the far edge, then the near edge. A sample is the circle's point at
        // x = xw; the column from the sample before to this one is drawn where the projected x
        // moved the loop's way (`jg` at seg8:0x477a, `jl` at seg8:0x4afb), and never for the first
        // sample, whose "before" is unwritten.
        int cx = 0, ct = 0, cb = 0;
        const i32 dx = div32_or_zero(SX, Rs);
        for (int far = 1; far >= 0; --far) {
            for (i32 xw = Xl; xw < div32_or_zero(0, Rs) + Xr; xw += dx) {
                const i32 negsq = mul32(X - xw, xw - X);
                const i32 Q = mul32(R, R) + negsq;
                const i32 g = abs32(R) - div32_or_zero(mul32(abs32(xw - X), 3), 4);
                const i32 root = lo16(isqrt3(Q, g));
                const i32 depth = far ? root + R + Y : R - root + Y;
                const i32 s = p.scale(depth);
                const int pt = ct, pb = cb, px = cx;
                const int ybw = p.yb(s);
                cx = lo16(p.centre(ybw) + lo16(div32_or_zero(mul32(xw, s), 1000)));
                cb = lo16(ybw - lo16(div32_or_zero(mul32(Z, s), 1000)));
                ct = lo16(cb - lo16(div32_or_zero(mul32(SZ, lo16(s)), 1000)));  // sext(lo16(s)) here
                if (xw > Xl && (far ? px > cx : px < cx)) {
                    // F = 128 * negsq / (Xl - X)^2 + 192 (`shl` by 7 through seg3:0x1ca), capped
                    // at 0xfff after the depth level [BYTES ISPACE.DLL seg8:0x47ec-0x47fb].
                    const i32 F = div32_or_zero(mul32(negsq, 128), mul32(Xl - X, Xl - X)) + 192;
                    i32 v = div32_or_zero(mul32(F, depth_level(ybw)), 128);
                    if (v > 0xfff) v = 0xfff;
                    brush(shade_colour(hd(), col, peak, lo16(sar32(v, 1))), far ? 0x4838 : 0x4bb9);
                    blt(px, pt, lo16(cx - px), lo16(pb - pt));
                }
                if (dx <= 0) break;  // [DESIGN ADR 0016 decision 4]
            }
        }
        // The top cap, rows from the far depth to the near one [BYTES ISPACE.DLL
        // seg8:0x4bfe-0x50dd]; it starts from the last edge sample's top and x.
        if (!(top_m > p.vanish_y)) return;  // signed `jg` [BYTES ISPACE.DLL seg8:0x4c1b]
        const i32 Yc = R + Y;
        const i32 step = div32_or_zero(SX, Ry < 2 ? 2 : Ry);
        int cy = ct, cxl = cx, cxr = 0, pl = 0, pr = 0;
        for (i32 yw = Yfar; Y - step < yw; yw -= step) {
            const i32 s = p.scale(yw);
            const i32 negsq = mul32(Yc - yw, yw - Yc);
            const i32 Q = mul32(R, R) + negsq;
            const int ppy = cy, pxl = cxl, pxr = cxr;
            const i32 g = abs32(R) - div32_or_zero(mul32(abs32(yw - Yc), 3), 4);
            const i32 hw = lo16(isqrt3(Q, g));
            const int ybr = p.yb(s);
            cxl = lo16(p.centre(ybr) + lo16(div32_or_zero(mul32(X - hw, s), 1000)));
            cxr = lo16(p.centre(ybr) + lo16(div32_or_zero(mul32(hw + X, s), 1000)));
            const i32 s16 = lo16(s);
            const int a = lo16(div32_or_zero(mul32(SZ, s16), -1000));
            const int b = lo16(div32_or_zero(mul32(Z, s16), 1000));
            cy = lo16(ybr + lo16(-(b - a)));
            if (Yfar > yw) {
                const int hh = lo16(cy - ppy);
                brush(shade_colour(hd(), col, peak, sar16(depth_level(ybr), 1)), 0x506d);
                blt(pxl, ppy, lo16(pxr - pxl), hh);
                if (Yfar - step > yw) {  // the staircases at both ends, from the third row on
                    for (int kk = 1; kk < hh; ++kk) {
                        if (pl > pxl) blt(pl, ppy - hh + kk, div16_or_zero(mul16(pxl - pl, kk), hh), 1);
                        else if (pl < pxl) blt(pxl, ppy - kk + hh - 1, div16_or_zero(mul16(pl - pxl, kk), hh), 1);
                        if (pr > pxr) blt(pxr, ppy - kk + hh - 1, div16_or_zero(mul16(pr - pxr, kk), hh), 1);
                        else if (pr < pxr) blt(pr, ppy - hh + kk, div16_or_zero(mul16(pxr - pr, kk), hh), 1);
                    }
                }
                pl = pxl, pr = pxr;
            }
            if (step <= 0) break;  // [DESIGN ADR 0016 decision 4]
        }
    }

    // seg8:0x5470 and seg8:0x5632, the line of a type-2 record (s6-scene.md 1.8)
    // [BYTES ISPACE.DLL seg8:0x547f-0x5625 seg8:0x5640-0x596c].
    struct LinePt {
        int x = 0, y = 0, yb = 0;
    };
    LinePt project(i32 X, i32 Y, i32 Z) const {
        LinePt q;
        const i32 s = p.scale(Y);
        q.yb = p.yb(s);
        q.y = lo16(q.yb - lo16(div32_or_zero(mul32(Z, s), 1000)));
        q.x = lo16(p.centre(q.yb) + lo16(div32_or_zero(mul32(X, s), 1000)));
        return q;
    }
    void line(const Record& r, int col, int peak, int L) {
        const LinePt a = project(r.pos[0], r.pos[1], r.pos[2]);
        const LinePt b = project(r.size[0], r.size[1], r.size[2]);
        // The point of smaller y first, on equal y the smaller x; equal points draw nothing.
        if (a.y < b.y) segment(a.x, a.y, b.x, b.y, col, peak, L, b.yb, a.yb, 2);
        else if (a.y > b.y) segment(b.x, b.y, a.x, a.y, col, peak, L, a.yb, b.yb, 2);
        else if (b.x < a.x) segment(b.x, b.y, a.x, a.y, col, peak, L, a.yb, b.yb, 2);
        else if (b.x > a.x) segment(a.x, a.y, b.x, b.y, col, peak, L, b.yb, a.yb, 2);
    }
    void segment(int x0, int y0, int x1, int y1, int col, int peak, int L, int ybB, int ybA, int w) {
        const int dy = lo16(y1 - y0);
        if (w == 200) return;                              // [BYTES ISPACE.DLL seg8:0x5640-0x5672]
        const i32 L2 = lo16(2 * L);
        const i32 dx = lo16(x1 - x0);
        const int dir = dy < 0 ? -1 : 1;
        const i32 dc = lo16(p.front_y - p.vanish_y);
        auto lvl = [&](int yi) {
            return sar16(lo16(div32_or_zero(mul32(L2, mul32(lo16(yi - p.vanish_y), lo16(yi - p.vanish_y))), mul32(dc, dc))), 1);
        };
        if (dy == 0) {                                     // [BYTES ISPACE.DLL seg8:0x56ac-0x5730]
            brush(shade_colour(hd(), col, peak, lvl(ybA)), 0x56fc);
            blt(x0, y0, dx, w);
        }
        if (w == 100) {                                    // [BYTES ISPACE.DLL seg8:0x5735-0x578d]
            pen(2, 0, 0x574c);
            point(Op::kMoveTo, x0, y0);
            point(Op::kLineTo, lo16(dx + x0), lo16(dy + y0));
            return;
        }
        for (i32 a = 0; a < abs16(dy); a += 5) {          // [BYTES ISPACE.DLL seg8:0x5790-0x593b]
            const int yi = dir == 1 ? lo16(ybA - div32_or_zero(mul32(lo16(ybA - ybB), a), dy))
                                    : lo16(div32_or_zero(mul32(lo16(ybA - ybB), a), dy) + ybA);
            pen(w, shade_colour(hd(), col, peak, lvl(yi)), 0x5817);
            if (dir == 1) {
                if (a == 0) point(Op::kMoveTo, lo16(div32_or_zero(mul32(dx, 0), dy) + x0), y0);
                const i32 e = std::min<i32>(a + 5, dy);
                point(Op::kLineTo, lo16(div32_or_zero(mul32(dx, e), dy) + x0), lo16(lo16(e) + y0));
            } else {
                if (a == 0) point(Op::kMoveTo, lo16(x0 - div32_or_zero(mul32(dx, 0), dy)), y0);
                const i32 e = std::max<i32>(-5 - a, dy);
                point(Op::kLineTo, lo16(div32_or_zero(mul32(dx, e), dy) + x0), lo16(lo16(e) + y0));
            }
        }
    }
    void pen(int width, std::uint32_t colour, std::uint16_t site) {
        Op o;
        o.kind = Op::kPen;
        o.width = width;
        o.colour = colour;
        o.record = index;
        o.site = site;
        out.ops.push_back(o);
    }
    void point(Op::Kind k, int x, int y) {
        Op o;
        o.kind = k;
        o.x = x, o.y = y;
        o.record = index;
        out.ops.push_back(o);
    }
};

// The compatibility view (see Prim) [DESIGN].
std::vector<Prim> prims_of(const std::vector<Op>& ops) {
    std::vector<Prim> v;
    std::uint32_t brush = 0, pen = 0;
    bool solid = false;
    int pw = 0, cx = 0, cy = 0;
    auto rgb = [](std::uint32_t c) { return Rgb{lo8(static_cast<i32>(c)), lo8(static_cast<i32>(c >> 8)), lo8(static_cast<i32>(c >> 16))}; };
    for (const Op& o : ops) {
        switch (o.kind) {
        case Op::kBrush: brush = o.colour, solid = true; break;
        case Op::kPattern:
        case Op::kStock: solid = false; break;
        case Op::kPatBlt:
            if (solid && o.rop == kPatCopy && o.w > 0 && o.h > 0) {
                Prim q;
                q.kind = Prim::kFill;
                q.x = o.x, q.y = o.y, q.w = o.w, q.h = o.h, q.c = rgb(brush), q.record = o.record;
                v.push_back(q);
            }
            break;
        case Op::kPen: pen = o.colour, pw = o.width; break;
        case Op::kMoveTo: cx = o.x, cy = o.y; break;
        case Op::kLineTo: {
            Prim q;
            q.kind = Prim::kLine;
            q.x = cx, q.y = cy, q.x1 = o.x, q.y1 = o.y, q.width = pw, q.c = rgb(pen), q.record = o.record;
            v.push_back(q);
            cx = o.x, cy = o.y;
            break;
        }
        default: break;
        }
    }
    return v;
}

}  // namespace

// Ordinal 32 [BYTES ISPACE.DLL seg8:0x0-0x376 seg8:0x15ec-0x1b5c].
Render render(const fmt::Scene6600& raw, const Inputs& in) {
    Render out;
    Scene s = decode(raw);
    // The override words [BYTES ISPACE.DLL seg8:0x87-0xb3].
    if (in.ox != 0 || in.oy != 0) {
        fmt::put_le32(s.header.raw.data() + 0x5c, static_cast<std::uint32_t>(in.ox));
        fmt::put_le32(s.header.raw.data() + 0x60, static_cast<std::uint32_t>(in.oy));
        s.header.vanish_x = in.ox;
        s.header.vanish_y = in.oy;
    }
    // The Z delta: body word +0x51 (record 2's Z) when the count exceeds 2 and body byte +0x6b
    // (record 2's slot) is 0xec [BYTES ISPACE.DLL seg8:0xb3-0xcc].
    if (s.records.size() > 2 && s.records[2].raw[0x1f] == 0xec) {
        Record& r2 = s.records[2];
        r2.pos[2] = lo16(r2.pos[2] + in.z_delta);
        r2.raw[5] = lo8(r2.pos[2]);
        r2.raw[6] = lo8(r2.pos[2] >> 8);
    }
    out.proj = projection(s.header, in.W, in.H, in.cx, in.cy, in.prev_vanish_x, in.prev_vanish_y);
    out.devices = in.devices;  // seg8:0x5c86 [BYTES ISPACE.DLL seg8:0x23b]
    out.ramps = shade_ramps(s.header);
    if (!s.records.empty()) s.records[0].resolved = true;
    out.max_slot = solve(s, out.proj);
    out.slots.assign(static_cast<std::size_t>(std::max(out.max_slot + 1, 0)), Rect{});
    // PatBlt(dc, 0, 0, W, H, BLACKNESS) on the new bitmap [BYTES ISPACE.DLL seg8:0x307-0x31b].
    {
        Op o;
        o.kind = Op::kPatBlt;
        o.w = in.W, o.h = in.H, o.rop = kBlackness;
        out.ops.push_back(o);
    }
    Drawer d{s, out.proj, in, out, 0, {}};
    const Header& h = s.header;
    // The 40-byte buffer [bp-0x30], empty before its first copy (ADR 0016 decision 1) [DESIGN]; in
    // the five scenes every record that prints text copies its own first.
    std::string text;
    // The draw loop: records 1 ... n - 1 in index order [BYTES ISPACE.DLL seg8:0x1afb-0x1b42].
    for (std::size_t i = 1; i < s.records.size(); ++i) {
        const Record& r = s.records[i];
        d.index = static_cast<int>(i);
        if (r.colour < 0 && r.slot < 0) continue;
        const int col = r.colour, peak = peak_of(h, col), L = level_of(h, r);
        switch (r.type) {
        case 1: {
            // The text [BYTES ISPACE.DLL seg8:0x1b3b-0x1b59 seg8:0x1603-0x1634 seg8:0x167a-0x1699].
            if (r.string_id > 1) {
                text = in.strings ? clip(in.strings(r.string_id), 39) : std::string();
            } else if (r.string_id < -1) {
                switch (r.string_id) {
                case -13: text = cpu_text(in.devices.cpu_class); break;  // DGROUP:0xd1c
                case -12: text = in.devices.video; break;  // DGROUP:0x1b34 (lstrcpy, no limit)
                case -11: text = in.devices.sound; break;  // DGROUP:0x1b8e
                case -10: text = in.devices.net; break;    // DGROUP:0x1be8
                default: break;
                }
            }
            bool draw = true;  // [bp-0x32] [BYTES ISPACE.DLL seg8:0x1634-0x16a2]
            if (r.slot < -1) draw = condition_holds(h, r.slot, in.devices);
            if (col >= 0 && draw) {  // [BYTES ISPACE.DLL seg8:0x16a7-0x181d]
                d.box(r.pos[0], r.pos[1], r.size[1], r.size[0], r.pos[2], r.size[2], r.type_detail, r.pin_pairs, col, peak, L,
                      text, r.text_on_front, r.text_plate, r.text_size);
            } else if (draw) {       // colour < 0, slot >= -1 [BYTES ISPACE.DLL seg8:0x17bc-0x181d]
                d.box(r.pos[0], r.pos[1], r.size[1], r.size[0], r.pos[2], r.size[2], 0, 0, -1, -1, -1,
                      std::string(), r.text_on_front, r.text_plate, r.text_size);
            }
            // The slot [BYTES ISPACE.DLL seg8:0x1820-0x1892].
            if (r.slot >= 0 && static_cast<std::size_t>(r.slot) < out.slots.size())
                out.slots[static_cast<std::size_t>(r.slot)] = {d.slot_rect.l, d.slot_rect.t, d.slot_rect.r, lo16(d.slot_rect.b + 1)};
            break;
        }
        case 3:  // [BYTES ISPACE.DLL seg8:0x1895-0x192a]
            d.cylinder(r.pos[0], r.pos[1], r.pos[2], r.size[0], r.size[1], r.size[2], col, peak, L, r.type_detail);
            break;
        case 2:  // seg8:0x5470 twice [BYTES ISPACE.DLL seg8:0x1a58-0x1af8]
            d.line(r, col, peak, L);
            break;
        case 5:  // [BYTES ISPACE.DLL seg8:0x192d-0x19bf]
            d.disc(r.pos[0], r.pos[1], r.pos[2], r.size[0], r.size[1], r.size[2], col, peak, L);
            break;
        case 4:  // [BYTES ISPACE.DLL seg8:0x19c2-0x1a55]
            d.triangle(r, col, peak, L);
            break;
        default:
            // Any other type draws nothing in the bytes [BYTES ISPACE.DLL seg8:0x189d seg8:0x1935
            // seg8:0x19ca seg8:0x1a62]. Only scenes 110 and 115 (state 8) hold types 4 and 5.
            break;
        }
    }
    out.prims = prims_of(out.ops);
    return out;
}

Render render(const fmt::Scene6600& raw, int W, int H, int cx, int cy, const Conditions& c) {
    Inputs in;
    in.W = W;
    in.H = H;
    in.cx = cx;
    in.cy = cy;
    in.devices = c;
    return render(raw, in);
}

}  // namespace is::desk
