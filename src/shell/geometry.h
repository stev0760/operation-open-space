// The main window's geometry rules of docs/re/shell.md "Window geometry": the Show rectangle
// default and edge corrections, the play area and HUD strip, the clip rectangle with the
// Border and PlayMode insets, the wider border round a view that is smaller than the play area
// (ADR 0006 decision 6), and the HUD element rectangles. The arithmetic is the original's 16-bit
// arithmetic. Portable.
#pragma once

#include <cstdint>

namespace is::shell {

struct Rect {
    int left = 0, top = 0, right = 0, bottom = 0;
    int width() const { return right - left; }
    int height() const { return bottom - top; }
    bool operator==(const Rect& o) const {
        return left == o.left && top == o.top && right == o.right && bottom == o.bottom;
    }
};

// An (x, y, cx, cy) rectangle, as the original stores DGROUP:0x1d28 and creates children.
struct Box {
    int x = 0, y = 0, cx = 0, cy = 0;
    bool operator==(const Box& o) const {
        return x == o.x && y == o.y && cx == o.cx && cy == o.cy;
    }
};

// Window styles (shell.md "Start-up" step 15, "Mode switching").
constexpr std::uint32_t kStyleFull = 0x80000000u;      // WS_POPUP
constexpr std::uint32_t kStyleWindowed = 0x80CF0000u;  // WS_POPUP | WS_OVERLAPPEDWINDOW bits
constexpr std::uint32_t kWindowedBits = 0x00CF0000u;   // ORed in by the double click, Alt+B
constexpr std::uint32_t kFullScreenMask = 0xFF30FFFFu; // seg2:0xfc4 ANDs the style with it

// DGROUP:0xa70, the HUD strip at the bottom of the client area [BYTES DGROUP:0xa70].
constexpr int kHudHeight = 85;
// The minimum track size while DGROUP:0x22 is set [BYTES seg2:0x3f6].
constexpr int kMinTrackWidth = 600, kMinTrackHeight = 400;

// seg6:0x0 [BYTES seg6:0x75-0x100]: when ShowRight <= 0 the four values become a centred
// rectangle of 4/5 of the screen; then a rectangle past the right edge moves left by the
// excess, and one past the bottom loses twice the excess from ShowBottom (both adds go to
// DGROUP:0x1d26) while ShowTop stays.
Rect clamp_show_rect(Rect show, int screen_cx, int screen_cy);

// The play-area globals.
struct PlayArea {
    int w = 0;         // DGROUP:0x90ea, the play width
    int h = 0;         // DGROUP:0x10, the client height
    int play_h = 0;    // DGROUP:0x90ec = h - DGROUP:0xa70
    int hud_top = 0;   // DGROUP:0x8e5a = h - 85
};

// WM_SIZE seg2:0xa74 with client size (cx, cy) from lParam: unsigned minimum with the screen
// size [BYTES seg2:0xafc-0xb3d], then DGROUP:0x8e5a [BYTES seg2:0xb41-0xb51].
PlayArea play_area_from_size(std::uint16_t cx, std::uint16_t cy, int screen_cx, int screen_cy);
// seg2:0x1ac8 and seg2:0xba4: the client rectangle's right and bottom, each replaced by the
// screen size unless the screen size is greater (signed) [BYTES seg2:0x1af6-0x1b38].
PlayArea play_area_from_client(int client_right, int client_bottom, int screen_cx,
                               int screen_cy);

// WM_SIZE with Full set: true when the window rectangle is not (0, 0, screen) and the handler
// moves the window back to full screen instead of updating the size [BYTES seg2:0xab0-0xaf5].
bool needs_full_screen_move(bool full, const Rect& window, int screen_cx, int screen_cy);

// ---- the view in the play area (ADR 0006 decision 6)
// The part of the play area that shows the world is a Box in its coordinates, `view` below: the whole of
// it as long as it is no larger than the world, else the world's size in its middle (world/view.h view_span
// and view_margin, from which app::wave_view makes the box) [DESIGN ADR 0006 decision 6].
constexpr int kBorderTile = 58;  // the side of a tile of the border [BYTES seg11:0xdec-0xf7d]
// The view of a play area no larger than the world.
inline Box whole_view(const PlayArea& a) { return {0, 0, a.w, a.play_h}; }
// The columns of tiles that the border has at each side beyond the original's one, and the rows above
// beyond its one and below, where the original has the bevel alone: the fewest with which the bevel's inner
// edge lies in `view`. All 0 with the whole view.
struct BorderGrowth {
    int columns = 0, above = 0, below = 0;
    bool operator==(const BorderGrowth& o) const {
        return columns == o.columns && above == o.above && below == o.below;
    }
};
BorderGrowth border_growth(const PlayArea& a, const Box& view);

// seg2:0xca4: the play rectangle DGROUP:0x1d30, which is also the clip region DGROUP:0x12, and
// the text-line rectangle DGROUP:0x1d28. Both lie in `view`: inside the border, wider by border_growth,
// or at the view's own edges with Border off [DESIGN ADR 0006 decision 6].
struct Clip {
    Rect play;      // (L, T, W - L, DGROUP:0x90ec - m)
    Box text_line;  // DGROUP:0x1d28..0x1d2e
    Box view;       // the view that the two were made for
};
Clip clip_rect(const PlayArea& a, bool border, bool play_mode, const Box& view);
// The same with the whole play area as the view, which is the original's.
inline Clip clip_rect(const PlayArea& a, bool border, bool play_mode) {
    return clip_rect(a, border, play_mode, whole_view(a));
}
// seg2:0xba4, the relayout of the wave's screen, as the sizes and the rectangles it works out, in the
// order it uses them [BYTES seg2:0xbbc-0xc86]. The player's position and size are its object's words
// +0x00, +0x02 and +0x22, read before the routine puts the player back into the middle.
struct Relayout {
    PlayArea area;      // the sizes of the client, which the caller read
    Box player_square;  // blacked first: the player's picture and 20 pixels around it
    Clip clip;          // seg2:0xca4
    Box blackout;       // blacked last: the message line with Border on, else the whole play area
};
// `view_changed`: the screen was laid out for another view. The whole play area is then blacked with Border on
// too, so that nothing of a wider border or of a larger view stays on it [DESIGN ADR 0006 decision 6].
Relayout relayout_plan(const PlayArea& area, bool border, bool play_mode, int player_x, int player_y,
                       int player_size, const Box& view, bool view_changed);
// The same with the whole play area as the view, now and before.
inline Relayout relayout_plan(const PlayArea& area, bool border, bool play_mode, int player_x, int player_y,
                              int player_size) {
    return relayout_plan(area, border, play_mode, player_x, player_y, player_size, whole_view(area), false);
}
// The Border inset L of seg2:0xca4 and of seg11:0xafe's border tiles: 78 - (58 - W mod 58) / 2.
int border_inset(int w);

// seg11:0xafe's HUD children and fill (shell.md "HUD"). The panel origins and widths
// (DGROUP:0x93ba, DGROUP:0x5024, DGROUP:0x93c4, DGROUP:0x5026) are hud_values()' (below).
struct HudInputs {
    int panel1_x = 0;  // DGROUP:0x93ba
    int panel1_w = 0;  // DGROUP:0x5024
    int panel2_x = 0;  // DGROUP:0x93c4
    int panel2_w = 0;  // DGROUP:0x5026
};
struct HudLayout {
    Box scrollbar;  // id 200, only while DGROUP:0x94e = 0
    Box info1;      // IS_INFO id 210
    Box info2;      // IS_INFO id 220
    Box fill;       // the PATCOPY fill of the strip
};
HudLayout hud_layout(const PlayArea& a, const HudInputs& in);

// seg11:0xafe's layout table (world.md "Layout"), computed for any play width W with W/2 a
// signed halving toward zero [BYTES seg11:0xb77-0xc58]. 16-bit words, as the original's.
struct HudValues {
    int left = 0;      // DGROUP:0x93b8 L: the SCORE box's x
    int left_w = 0;    // DGROUP:0x93dc Lw: the SCORE box's width
    int target_w = 0;  // DGROUP:0x5024: the target display's frame width
    int target_x = 0;  // DGROUP:0x93ba: the target display's frame x
    int radar_x = 0;   // DGROUP:0x93be: the radar frame's x
    int fuel_x = 0;    // DGROUP:0x93bc: the fuel gauge's x
    int damage_x = 0;  // DGROUP:0x93c0: the damage panel's x (and the red button's)
    int clock_x = 0;   // DGROUP:0x93c2: the clock box's x
    int weapon_x = 0;  // DGROUP:0x93c4: the weapon display's frame x
    int weapon_w = 0;  // DGROUP:0x5026: the weapon display's frame width
    bool operator==(const HudValues& o) const {
        return left == o.left && left_w == o.left_w && target_w == o.target_w &&
               target_x == o.target_x && radar_x == o.radar_x && fuel_x == o.fuel_x &&
               damage_x == o.damage_x && clock_x == o.clock_x && weapon_x == o.weapon_x &&
               weapon_w == o.weapon_w;
    }
};
// `race` is DGROUP:0x94e != 0.
HudValues hud_values(int w, bool race);
// The panel inputs of hud_layout from the table.
inline HudInputs hud_inputs(const HudValues& v) {
    return {v.target_x, v.target_w, v.weapon_x, v.weapon_w};
}

// ---- logical pixels (ADR 0006 decisions 2 and 3)
// The game draws into a surface of the logical size, the client size divided by an integer
// factor, and every rule above runs in logical pixels: the play area, the clip rectangle and
// the HUD, with the screen size divided by the same factor. Window rectangles, the Show keys
// and the 600 x 400 minimum track size stay in physical pixels [DESIGN].
constexpr int kAutoScaleHeight = 600;  // automatic: the logical height stays at or above it
constexpr int kMaxScale = 4;           // [Port] Scale 1-4 fix the factor
// The factor for [Port] Scale `key` and a client size: 0 is automatic, the largest integer
// that keeps the logical height at or above 600, never below 1; 1-4 fix it. Either way a
// logical size below 600 x 400 lowers it, down to 1. Other keys count as 0 [DESIGN].
int scale_factor(int key, int client_w, int client_h);
// A client or screen length in logical pixels (integer division) [DESIGN].
inline int logical_length(int physical, int factor) { return factor > 1 ? physical / factor : physical; }
// The logical rectangle that covers a physical client rectangle: left and top floored, right
// and bottom rounded up, then clipped to the logical size w x h [DESIGN].
Rect logical_cover(const Rect& physical, int factor, int w, int h);

}  // namespace is::shell
