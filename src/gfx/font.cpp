#include "gfx/font.h"

#include <cstring>

namespace is::gfx {

std::uint8_t font_cell(char ch) {
    const int c = static_cast<signed char>(ch);  // the sign-extended byte
    if (c >= '0' && c <= '9') return static_cast<std::uint8_t>(c - 0x0d);  // 35-44
    if (c >= 'a' && c <= 'z') return static_cast<std::uint8_t>(c - 0x61);  // case folded
    if (c >= 'A' && c <= 'Z') return static_cast<std::uint8_t>(c - 0x41);
    switch (c) {
    case ' ':
    case '_': return kCellBlank;
    case '!': return 30;
    case '%': return 45;
    case '(': return 27;
    case ')': return 28;
    case ',': return 32;
    case '-': return 34;
    case '.': return 33;
    case '/': return 26;  // the backslash glyph
    case ':': return 29;
    case '?': return 31;
    case '\\': return 26;
    default: return kCellSkip;
    }
}

int font_start_x(int align, int x, int len, int cell_w) {
    const int span = len * cell_w;
    switch (align) {
    case 0: return x;
    case 2: return x - span;
    case 6: return x - span / 2;  // signed, truncating
    default: return x;
    }
}

bool font_cell_size(int font, FontCell* out) {
    switch (font) {
    case 0: *out = {18, 20}; return true;
    case 1: *out = {12, 18}; return true;
    case 2: *out = {9, 10}; return true;
    default: return false;
    }
}

std::vector<GlyphPlace> font_layout(const std::string& text, int align, int x, int cell_w) {
    std::vector<GlyphPlace> out;
    int cx = font_start_x(align, x, static_cast<int>(std::strlen(text.c_str())), cell_w);
    for (char c : text) {
        if (c == '\0') break;  // lstrlen ends the text
        const std::uint8_t cell = font_cell(c);
        if (cell == kCellSkip) continue;
        out.push_back({cx, cell});
        cx += cell_w;
    }
    return out;
}

int bar_fill_width(int w, int value) {
    return static_cast<int>(static_cast<long>(value) * w / 100);
}

}  // namespace is::gfx
