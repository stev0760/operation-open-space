// The launch pictures' drawing on GDI: the shadow, the pad ship, the visit's ship and the strip.
// launch_ship.h has the records, the tables, the pad's image and the flame. Win32 only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include "gfx/gfx.h"
#include "gfx/launch_ship.h"
#include "platform/handles_win32.h"

namespace is::gfx {

// DGROUP:0x5eaa, the checkerboard pattern brush: CreateBitmap(8, 8, 1, 1) of the rows at
// DGROUP:0x6b6 (0xaa, 0x55 four times, each byte then 0x00; world/rock_images.h kCheckerRows) and
// CreatePatternBrush (shell.md "Pattern brushes") [BYTES DGROUP:0x6b6 seg10:0xe4 seg10:0x10a],
// owned by the caller. On an index image the brush's 0 bits take the DC's text colour (index 0)
// and its 1 bits the background (index 255) [REF Win32 SDK CreatePatternBrush].
platform::UniqueBrush make_checker_brush();
// The shadow: SelectObject(dst, DGROUP:0x5eaa) and, at DGROUP:0x90ee <= 8, StretchBlt(dst, x, y, w,
// h, mask, sx, sy, sw, sh, 0x00A803A9) (seg10:0x9962) or BitBlt when sw < 0, then the brush
// deselected. ROP 0xA8 is D AND (P OR S): outside the ship (mask 1, white) D stays, inside it D AND
// the checker [REF Win16 SDK ternary raster operations]. DGROUP:0x5ea8 below 8 bpp is not the
// port's [DESIGN ADR 0007 decision 4].
void shadow_blit(HDC dst, int x, int y, int w, int h, HDC mask, int sx, int sy, int sw = -1, int sh = -1);

// seg15:0x2a08's branch A and its common part [BYTES seg15:0x2a86-0x2bf9 seg15:0x2c88-0x302c]
// (verified claims 17-30): DGROUP:0x92b0 = seg10:0x73a6(id, BOD +0x23, -2, -2, 2, 0, 1, a, b)
// (smooth_render.h smooth_for, smooth_render_win32.h smooth_image); s = trunc(bmHeight / k), w8 = half(s - band);
// DGROUP:0x92b2 = CreateCompatibleBitmap(lo16(k s), lo16(k s)); the flame; then BitBlt(Q, 0, 0, k s,
// k s, B, 0, 0, SRCCOPY); with the thrust on (BOD +0x20 bit 0 clear): fx = half(s - 9), behind ->
// PatBlt(Q, BLACKNESS), seg10:0x9962(Q, fx k, fy k, 9k, 9k, FM, 0, sy, 18, 18, SRCAND) and of F
// SRCPAINT (sy = 0x12 only when k = 4 and the row is set), behind -> the body over it through its
// mask; the wing cuts when DGROUP:0x92e4 != 0 and Pull-off Wings: a missing left wing blacks columns
// 0 ... k w8 - 1, a missing right one k (s - w8) ... of both DGROUP:0x92b2 and DGROUP:0x92b0. The
// early return (state != 0 without a wing repair or a new body) is the caller's. `ok()` false when
// ordinal 12 returns nothing (a scheme byte 0xff, an unknown palette).
LaunchShip build_pad_ship(Gfx& g, const LaunchShipArt& art, const LaunchTodo& todo);

// seg15:0x20ca in states 6 and 8 (state 9's vertical flips belong to the Inner Demon's return, M6)
// [BYTES seg15:0x20d9-0x28a7] (verified claims 32-37): DGROUP:0x92b0 from the design's copies;
// DGROUP:0x92b2 and DGROUP:0x92b4 two k sz colour squares; thrust over the ship (DGROUP:0x971a +
// d = 0): the body into DGROUP:0x92b2, w8 = half(sz) - trunc8(band / 2) and the cuts for ability
// 3 by ship bytes +0xac / +0xad, the copy into DGROUP:0x92b4, then the flame at fx = half(sz) - 4,
// fy into DGROUP:0x92b2 only; thrust behind: the flame first over a black square, then the body
// through its mask, the copy into DGROUP:0x92b4 and the cuts on both. DGROUP:0x92b0 keeps both
// wings. seg15:0x28b2 for a dead ship is unread [OPEN] and logged.
LaunchShip build_visit_ship(Gfx& g, const VisitShipArt& v, const LaunchTodo& todo);

// seg15:0x4c76's strip rebuild on a first upward call (states 0 and 6) [BYTES seg15:0x4de1-0x4f67]
// (verified claims 56-57): PatBlt(strip, 0, 0, pw, s4 + 0x3e, BLACKNESS), so rows s4 + 0x3e ...
// s4 + 0x42 keep what they hold; BitBlt(strip, 0, s4 + 0x3e - pc - 0x34, pw, pc + 0x34, pad, 0, 0,
// SRCCOPY); a fresh mask of the body image DGROUP:0x92b0 (seg10:0x6ec6); SetStretchBltMode(3); the
// shadow (shadow_blit) to (half(pw) - half(s4), 9, s4, s4) from (0, 0, bmH, bmH) of the mask; then
// seg10:0x9962 of the mask (SRCAND) and of the body (SRCPAINT) from (0, 0, bmH, bmH) to (half(pw) -
// half(s4), 5, s4, s4): the body's top-left bmH square without the flame. A null pad or body skips
// its part [DESIGN].
void strip_rebuild(Gfx& g, Surface& strip, int pw, int pc, int s4, const Surface* pad, const Surface* body);

// seg15:0x2a08's branch B past its early return, in state 6 with a wing repair bought (DGROUP:0x953f
// != 0, DGROUP:0x9563 = 0) [BYTES seg15:0x2bff-0x2c88 seg15:0x2ca3-0x2cbe seg15:0x2cbe-0x2d81
// seg15:0x2d8f-0x2e9b] (review H2): s = trunc(bmHeight(body)/k); the square DGROUP:0x92b2 is
// overwritten in place by BitBlt(Q, 0, 0, k s, k s, body, 0, 0, SRCCOPY), so the uncut body
// DGROUP:0x92b0 (seg15:0x20ca keeps both wings in it) replaces the landing's cut square; with ship
// byte +0xe4 != 0 the flame pair at fx = half(s - 9), fy = sext BOD +0x19 of the roster's SHP, sy
// = 0x12 only when k = 4 and design word +0x44 != 0, from seg15:0x20ca's flame DGROUP:0x3cc8 (row
// design word +0x44 != 0), with design word +0x48 (behind) the PatBlt before and the body through
// its mask after. The cuts at seg15:0x2edf do not run: phase 25 has set both roster wing bytes to 1
// [BYTES seg16:0x154a-0x15e0]; a wing still 0 would read the unwritten w8, which the port logs and
// skips (ADR 0016 decision 1). Returns s.
int rebuild_pad_ship(Gfx& g, const Surface& body, Surface& square, const VisitShipArt& v, const LaunchTodo& todo);

}  // namespace is::gfx
#endif
