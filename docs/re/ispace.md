# ISPACE.DLL contract

ISPACE.DLL (module `ISPACE`, description "Inner Space Resource DLL") holds the game's palette manager, bitmap loading and sprite helpers, sound and music, the option and game dialogs and the joystick reader. INSPACE.EXE has no import records for it. It reaches the DLL through 23 far pointers that it fetches with `GetProcAddress` by ordinal. [BYTES ISPACE.DLL NE header] [BYTES seg10:0x67e7]

## Loading and unloading
- seg6:0x13d0 calls the loader seg10:0x6656 during start-up. The loader first opens `<Language>_LANG.DLL`, where `Language` is the INI key of that name. `LoadLibrary` at seg10:0x6714 stores the handle in DGROUP:0x9212. [BYTES seg6:0x13d0] [BYTES seg10:0x6714]
- It then opens `ISPACE.DLL` from the game directory (DGROUP:0x8f7a). `LoadLibrary` at seg10:0x67c0 stores the handle in DGROUP:0x9210. [BYTES seg10:0x6754] [BYTES seg10:0x67c0]
- Failures:
  - A missing language DLL shows "Can't find <name>. Try reinstalling, do not preserve previous settings." (DGROUP:0x783, DGROUP:0x78f). [BYTES seg10:0x66ce]
  - A language handle below 32 shows "<name> is faulty" (DGROUP:0x7c6). [BYTES seg10:0x6739]
  - A missing ISPACE.DLL shows ENG_LANG string 2117 "Can't Find " with the path, then the loader still calls `LoadLibrary`. [BYTES seg10:0x6782] [BYTES ENG_LANG.DLL STRING 133]
  - An ISPACE.DLL handle below 32, or a NULL result from any of the 23 lookups, shows the path with string 2026 " Is Faulty!". [BYTES seg10:0x6b14] [BYTES ENG_LANG.DLL STRING 127]
  - In each case seg10:0x6656 returns 0, and seg6:0x13db calls seg10:0x6b70 to free both libraries. [BYTES seg10:0x6709] [BYTES seg6:0x13db]
- After the lookups the loader calls ordinal 7 with commands 5 and 7, which make ISPACE.DLL take its own references to `<Language>_LANG.DLL` and `IGRAPHIC.DLL`. A zero result from either fails the load. [BYTES seg10:0x6b2f] [BYTES seg10:0x6b3e]
- seg10:0x6b70 unloads. With argument 0 it first calls ordinal 7 commands 6 and 8, then frees ISPACE.DLL and the language DLL. Its callers are seg2:0x77, seg6:0x13db and seg6:0x1a5a. [BYTES seg10:0x6b8e] [BYTES seg10:0x6ba1]
- The oracle sees the 23 lookups return non-NULL, and finds each result in the pointer block. [ORACLE probe-0001]
- DGROUP:0x3c60 lies inside the pointer block, but no lookup writes it. It is the first word of an array that seg10:0x5c6e–0x5dfa indexes. [BYTES seg10:0x5c86] [BYTES seg10:0x5d12]

## Calling convention
- Every export returns with `retf N` and so pops its own arguments (Pascal order). The tables list arguments in push order: the first one listed is pushed first and sits at the highest stack offset. A dword argument is pushed high word first. [BYTES ISPACE.DLL seg5:0x3592] [BYTES ISPACE.DLL seg9:0xb7] [REF Win16 SDK]
- For each of the 23 ordinals, the bytes that the INSPACE call site pushes equal the export's `retf` operand. So INSPACE.EXE and ISPACE.DLL agree on the argument bytes of every call. Equal totals do not show that each single argument has the same size on both sides. [BYTES seg10:0x6c57] [BYTES ISPACE.DLL seg5:0x402]
- Every call through the pointer block sits in INSPACE seg10, in a small cdecl wrapper. No other code reads the 23 pointer slots. [BYTES seg10:0x6c57] [BYTES seg10:0x9956]
- The wrappers supply three recurring arguments:
  - `hPal` is the game palette in DGROUP:0x920e, which ordinal 4 command 0 creates (seg10:0x6e00). [BYTES seg10:0x6e1c]
  - `hdc` is the current DC in DGROUP:0x13dc. The idle step holds it while a frame runs (see [timing.md](timing.md)). When it is 0, wrapper seg10:0x6c02 takes `GetDC` of the main window for the call. [BYTES seg10:0x6c20]
  - `lib` is a far pointer to a module name. Every INSPACE call site passes an empty string (DGROUP:0x744, DGROUP:0x7de, DGROUP:0x7e4). [BYTES seg10:0x6c4a] [BYTES DGROUP:0x7de]
- ISPACE.DLL keeps state for up to three palettes in a table of palette handles at ISPACE.DLL DGROUP:0x1cd6. The graphics exports start by looking up `hPal` there. [BYTES ISPACE.DLL seg5:0x402] [BYTES ISPACE.DLL seg10:0x42ef]

## The 23 ordinals INSPACE uses
The "retf" column is the number of argument bytes. The Wrapper column of the next table names the INSPACE function that holds the indirect call.

| Ord | Pointer | ISPACE.DLL entry | retf | Arguments (push order) → result | Function |
|---|---|---|---|---|---|
| 1 | DGROUP:0x3c28 | seg5:0x402 | 14 | hPal, id, lib, hdc, mode, arg → HBITMAP | Load graphic resource `id` and convert it to a device bitmap. It records the bitmap's height for ordinal 5 |
| 2 | DGROUP:0x3c30 | seg6:0x0 | 30 | hPal, id, lib, hdc, six words, three bytes, sel → HBITMAP | Render graphic resource `id`, for a ship body a 16-heading sheet |
| 3 | DGROUP:0x3c2c | seg5:0x612 | 4 | name (far) → HBITMAP | `LoadBitmap` from IGRAPHIC.DLL, or from ISPACE.DLL for `SD_LOGO` |
| 4 | DGROUP:0x3c50 | seg5:0x34c8 | 14 | hPal, hwnd, hdc, a, b, c, cmd → word | Palette manager, commands 0–8 |
| 5 | DGROUP:0x3c4c | seg6:0xb0 | 0 | → height | Height of the last bitmap that ordinal 1 made |
| 6 | DGROUP:0x3c40 | seg5:0x650 | 6 | hPal, hbm, hdc → HBITMAP | Monochrome mask of a bitmap |
| 7 | DGROUP:0x3c54 | seg9:0x0 | 6 | arg (dword), cmd → BOOL | Module and sound manager, commands 0–11 |
| 8 | DGROUP:0x3c58 | seg9:0x76c | 12 | p (dword), a, b, area (dword) → word | Stereo and distance volume for a sound at position `p` |
| 9 | DGROUP:0x3c5c | seg9:0xc42 | 24 | id, p (dword), q, r, s, area (dword), now (dword), name (far) → BOOL | Play sound effect `id`, or the WAV file `name` when `id` is −1 |
| 10 | DGROUP:0x3c64 | seg9:0x145e | 14 | hwnd, hdc, hPal, x4, x5, x6, cmd → int | Dialog dispatcher, commands 0–15 |
| 12 | DGROUP:0x3c34 | seg6:0xc4 | 24 | hPal, id, lib, hdc, five words, two bytes → word | Render graphic resource `id` through ISPACE.DLL seg7:0x12d8 |
| 14 | DGROUP:0x3c7c | seg5:0x50cc | 10 | hPal, mode, percent, hwnd, hdc → none | Scale or blend the palette's colours by `percent` |
| 15 | DGROUP:0x3c44 | seg5:0x11a4 | 18 | hdc, sheet DC, cut, size, D, gap, hPal, frame, flag → HBITMAP | Cut a torn wing out of row 0 of a ship sheet's 16 heading cells; with `flag`, return the torn wing's cell |
| 17 | DGROUP:0x3c38 | seg6:0x5538 | 28 | hPal, id, lib, hdc, gap, two unread words, b1, b2, heading, DC, b3, scale → HBITMAP | The quick renderer: one heading, or all 16, of body `id`; with a DC, body frames 1 and 2 into a ship sheet's column 16 |
| 18 | DGROUP:0x3c3c | seg6:0x5e76 | 12 | hPal, b1, b2, x, n, y → handle | Build the thrust-flame cells from graphic resource 280 |
| 24 | DGROUP:0x3c68 | seg10:0x48d2 | 10 | a (far), b (far), cmd → word | Registration records and CD-drive check, commands 0–21 |
| 29 | DGROUP:0x3c6c | seg2:0x3c | 48 | twelve dwords → word | Collision response: an elastic exchange along the line of centres, 0 when the parties move apart |
| 32 | DGROUP:0x3c78 | seg8:0x0 | 34 | hdc, hPal, fifteen words → word | Scene renderer over a list of 0x26-byte records |
| 33 | DGROUP:0x3c74 | seg8:0x37a | 22 | hdc, hPal, cell (dword), align, colour (dword), x, y, text (far) → none | Draw text in the game's bitmap font |
| 34 | DGROUP:0x3c70 | seg8:0x5ac | 12 | hdc, x, y, w, h, style → none | Draw a bevelled frame |
| 35 | DGROUP:0x3c80 | seg8:0x768 | 12 | hdc, x, y, w, h, value → word | Draw a bevelled bar filled in proportion to `value` |
| 36 | DGROUP:0x3c48 | seg10:0x2e1a | 24 | hdcDst, x, y, w, h, hdcSrc, xs, ys, ws, hs, rop (dword) → none | Stretch blit that mirrors on negative extents |
| 41 | DGROUP:0x3c84 | seg9:0x3e8a | 6 | joystick, info (far) → word | Read the joystick position and four buttons |

The ordinal-to-slot pairs come from the lookups at seg10:0x67e7–0x6ad3. The entry addresses come from the ISPACE.DLL entry table. The `retf` operands are at the ends of the exports. [BYTES seg10:0x67e7] [BYTES seg10:0x6ad3] [BYTES ISPACE.DLL entry table]

### Call sites in INSPACE
| Ord | Indirect call | Wrapper (fixed arguments) | Wrapper call sites |
|---|---|---|---|
| 1 | seg10:0x6c57, seg10:0x6cfa | seg10:0x6c02 (id, mode, arg); seg10:0x6c96 | 30 in seg7, seg10, seg11, seg13, seg15, seg16; seg10:0x6c96 has no callers |
| 2 | seg10:0x6f76, seg10:0x7026, seg10:0x39dc | seg10:0x6ee6 (per-slot cache); seg10:0x6fec; seg10:0x39a8 (id −1000) | 6; 4 in seg18; 4 |
| 3 | seg10:0x6d46 | seg10:0x6d38 | 18 |
| 4 | seg10:0x6d9a, seg10:0x6dc4, seg10:0x6df1, seg10:0x6e18, seg10:0x6e40, seg10:0x6e6a, seg10:0x6e90, seg10:0x6ebb | seg10:0x6d7a (cmd 6), seg10:0x6da6 (4), seg10:0x6dd4 (5), seg10:0x6e00 (0), seg10:0x6e26 (2), seg10:0x6e4c (3), seg10:0x6e76 (1), seg10:0x6ea0 (7) | 3, 5, 6, 2, 2, 8, 16, 2 |
| 5 | seg10:0x86d7 | seg10:0x86ca | 5 |
| 6 | seg10:0x6edb | seg10:0x6ec6 | 20 |
| 7 | seg10:0x6b2f, seg10:0x6b3e, seg10:0x6b8e, seg10:0x6b99, seg10:0x7400, seg10:0x7441, seg10:0x753e, seg10:0x7dac, seg10:0x7dc9, seg10:0x869d, seg10:0x86bf | loader seg10:0x6656 (5, 7); seg10:0x6b70 (6, 8); seg10:0x73e2 (0); seg10:0x740c (9); seg10:0x7480 (11); seg10:0x7d8e (1); seg10:0x7db8 (2); seg10:0x8686 (3); seg10:0x86a8 (4) | 1, 3, 2, 37, 36, 1, 2, 1, 1 |
| 8 | seg10:0x7d3f, seg10:0x7d82 | seg10:0x7b48; seg10:0x7d58 | seg7:0xcaf; 6 |
| 9 | seg10:0x785e, seg10:0x7aef, seg10:0x7b11 | seg10:0x754a; seg10:0x7944 | 114; 4 |
| 10 | seg10:0x7f4e, seg10:0x8314, seg10:0x8332, seg10:0x83e3, seg10:0x8606 | seg10:0x7f18 (cmd 0); seg10:0x82a2; seg10:0x8568 | seg2:0x14ca; 10; 3 |
| 12 | seg10:0x73d6 | seg10:0x73a6 | seg15:0x2165, seg15:0x2b8f, seg15:0x757c |
| 14 | seg10:0x9956 | seg10:0x993a | 8 in seg15 |
| 15 | seg10:0x739a | seg10:0x7370 | seg8:0x30d4, seg8:0x347d |
| 17 | seg10:0x7365 | seg10:0x7328 | seg11:0x4c32 |
| 18 | seg10:0x7051 | seg10:0x7032 | seg10:0x5c80, seg15:0x21ca, seg15:0x2be1 |
| 24 | seg10:0x88f5, seg10:0x8983, seg10:0x9482 | seg10:0x885e; seg10:0x946a (cmd 10) | 5; 2 |
| 29 | seg10:0x7e0e | seg10:0x7dd4 | seg8:0x39f6, seg8:0x57db, seg8:0x5a10, seg8:0x7422, seg18:0x2ddb |
| 32 | seg10:0x955d | seg10:0x9526 | 6 in seg15 |
| 33 | seg10:0x951b | seg10:0x94c4 (font 0, 1 or 2) | 39 |
| 34 | seg10:0x94b8 | seg10:0x949c | 11 |
| 35 | seg10:0x6d6e | seg10:0x6d52 | seg9:0x281c and 5 in seg16 |
| 36 | seg10:0x6bf6 | seg10:0x6bca | seg10:0x99f3 |
| 41 | seg10:0x6b65 | seg10:0x6b54 (joystick 0, info = far pointer in DGROUP:0x1e4c) | seg11:0x72c9 |

[BYTES seg10:0x6c57] [BYTES seg10:0x7f4e] [BYTES seg10:0x9956]

### Ordinal notes
- **1, load graphic:** ISPACE.DLL seg5:0x1b8e reads graphic resource `id` from a file or from IGRAPHIC.DLL, where it has type #4000. seg5:0x2080 turns it into a device bitmap with `CreateDIBitmap`, and the bitmap's height goes to ISPACE.DLL DGROUP:0x1c72 for ordinal 5. [BYTES ISPACE.DLL seg5:0x402] [BYTES ISPACE.DLL seg5:0x2080]
  - Ids 280 and 650 take separate paths. A `mode` or `arg` below −100 is a flag, and ISPACE.DLL removes it by adding 150. [BYTES ISPACE.DLL seg5:0x402]
  - The oracle shows `FindResource` calls for IGRAPHIC #4000 ids that return to ISPACE.DLL seg5:0x1c5e. [ORACLE newgame-0002]
  - **Resource source.** seg5:0x1b8e takes ids 220, 221 and 300 from ISPACE.DLL itself (instance ISPACE.DLL DGROUP:0x1a30) and every other id from IGRAPHIC.DLL (DGROUP:0x692), which has no 220, 221 or 300. It calls `FindResource(instance, id, 4000)`, requires the `BM` file header (0x4d42) and keeps the packed DIB after its 14 bytes. [BYTES ISPACE.DLL seg5:0x1c23 seg5:0x1c38 seg5:0x1c3d seg5:0x1c59 seg5:0x1cba] [BYTES IGRAPHIC.DLL resource table]
  - ISPACE.DLL #4000 220 is a 40×40 4-bpp DIB (colours 0–10 greys a0a0a0 … 323232, 11–14 white, 15 black); #4000 221 is 360×40 at 4 bpp, nine 40×40 cells (colours ffffff … 5a0000, 11–15 black); #4000 300 is 138×138 at 4 bpp (colours 0–9 the gold ramp ffe66e … 4c2800 with colour 0 unused, 10–14 the greys d7d7d6 b9baba 9e9e9e 737373 565552, 15 black). [BYTES ISPACE.DLL 4000 220] [BYTES ISPACE.DLL 4000 221] [BYTES ISPACE.DLL 4000 300]
  - **Arguments.** Ordinal 1 is pascal (`retf 0xe`). It stores max(BITSPIXEL, PLANES) in ISPACE.DLL DGROUP:0x1e9a and SIZEPALETTE in DGROUP:0x1e98 (32 and 16 in the probe). At depth ≥ 8 `mode` 3 becomes 0. Ids other than −2, 0x118 with a palette kind ≠ 0 and 0x28a, with `arg` ≥ −100, go to seg5:0x1b8e(hPal, id, name, d, 12, 12, 0): d = 3 for a kind-0 palette (DGROUP:0x1e92[slot] = 0) at depth ≥ 8, 2 for kind ≠ 0 and 1 below 8 bpp. At depth < 8 with `mode` 3 it adds ISPACE.DLL seg7:0x0(hPal, dib, arg) (pascal, `retf 6`), and with SIZEPALETTE ≥ 256 and `mode` ≠ 0 it adds seg5:0x75e. seg5:0x2080 then makes the device bitmap. So at 8 bpp and above the title's calls (300, 0, −1) and (300, 3, −1) are the same plain load. When seg5:0x26a2 has put the fixed 16-colour set into the DIB (ISPACE.DLL DGROUP:0x1ea8 = 1, [shell.md](shell.md#palette)), ordinal 1 also calls seg6:0x7fc8(hPal, dib) after seg5:0x1b8e. What seg7:0x0, seg5:0x75e and seg6:0x7fc8 do is [OPEN]. A `mode` of −100 or more clears ISPACE.DLL DGROUP:0x24 at seg5:0x44c. With d = 3, a = b = 12 and DGROUP:0x15c = 0, seg5:0x26a2 goes from seg5:0x2bec to seg5:0x3476 and, since d ≠ 2, to its exit seg5:0x34b1 without writing a palette entry, so a 4-bpp graphic keeps its own colour table and its DIB_RGB_COLORS bitmap takes the DIB's colours ([shell.md](shell.md#palette), Bitmaps): the fuel can #4000 270 and the EXIT picture #4000 500 among them ([ADR 0007](../decisions/0007-palette.md)). [BYTES ISPACE.DLL seg5:0x43f seg5:0x44c seg5:0x2bec-0x2bff seg5:0x3476 seg5:0x347a seg5:0x34b1] [BYTES IGRAPHIC.DLL 4000 270] [BYTES IGRAPHIC.DLL 4000 500] [BYTES ISPACE.DLL seg5:0x42d seg5:0x43a seg5:0x458 seg5:0x469 seg5:0x475 seg5:0x47a seg5:0x491 seg5:0x4c6 seg5:0x4e2 seg5:0x562 seg5:0x597 seg5:0x5a0 seg5:0x5c5 seg5:0x5d1 seg5:0x5ec seg5:0x3649 seg5:0x367b] [ORACLE probe-0001]
  - The wrapper seg10:0x6c02(id, mode, arg) passes hPal DGROUP:0x920e, id, name DGROUP:0x7de (""), hdc DGROUP:0x13dc, `mode` and `arg`. When DGROUP:0x13dc is 0 it takes GetDC(main window) with the palette selected for the call, then restores the palette, releases the DC and zeroes DGROUP:0x13dc. [BYTES seg10:0x6c14 seg10:0x6c24 seg10:0x6c42 seg10:0x6c57]
- **2, render image:**
  - Id −1000 goes to ISPACE.DLL seg5:0x17c2(hPal, hdc, gap), with gap the second of the six words ([bp+0x16]). `sel` = 0 goes to the renderer at seg6:0x11c, other values go to seg6:0x78ba. [BYTES ISPACE.DLL seg6:0x0 seg6:0xd seg6:0x1d]
  - **Logo strip (id −1000).** INSPACE passes gap g = 6 (seg10:0x39a8). seg5:0x17c2 uses cell c = 40 and makes CreateCompatibleBitmap(14c + 15g, c + 2g) = 650×52, cleared with PatBlt BLACKNESS. Cell i occupies x = 6 + 46i … + 39, y = 6 … 45. It first copies graphic 220 into every cell 0–13 with BitBlt SRCCOPY. It then composites cells of graphic 221 over the ring with the ordinal 6 mask (1 where the pixel is black): BitBlt SRCAND 0x8800C6 from the mask, then SRCPAINT 0xEE0086 from the colour cells. Strip cells 1–4 get 221 cells 0–3. Cells 9, 8, 7 and 6 get 221 cells 0, 1, 2 and 3 by StretchBlt to (46(9 − k) + 45, 45) with extents (−40, −40), turned 180°. Cell 5 gets 221 cell 4 and cells 10–13 get 221 cells 5–8; cell 0 stays the bare ring. Nothing is rotated at run time: the frames are the drawn 221 cells and their 180° copies. [BYTES ISPACE.DLL seg5:0x17f5 seg5:0x1869 seg5:0x18bb seg5:0x18ea seg5:0x1946 seg5:0x1951 seg5:0x19dd seg5:0x19fb seg5:0x1a3c seg5:0x1a60 seg5:0x1a9e seg5:0x1abc seg5:0x1aff seg5:0x1b1d] [BYTES ISPACE.DLL 4000 220] [BYTES ISPACE.DLL 4000 221]
  - The mirrored StretchBlt targets x = 46(9 − k) + 45 and y = 45 with −40 extents. Under the Windows rule that a negative extent covers x + w + 1 … x, the turned cells land exactly on columns 46(9 − k) + 6 … + 45 and rows 6 … 45; the explicit −1 in the code implies this rule. [BYTES ISPACE.DLL seg5:0x1a03 seg5:0x1a14 seg5:0x1a16 seg5:0x1a19 seg5:0x1a1e] [REF Wine gdi32 tests test_StretchBlt]
  - Wrapper seg10:0x6ee6 forces the last of the six words to 0 or 1. It keeps the result per slot in DGROUP:0x3ad0 and a memory DC per slot in DGROUP:0x39e8. [BYTES seg10:0x6f7f] [BYTES seg10:0x6f8e]
    - seg10:0x6ee6(slot, id, lib, w1 … w6, b1, b2, b3, sel) is cdecl. It pushes hPal DGROUP:0x920e, id, lib, hdc DGROUP:0x13dc, its w1 … w6, the bytes b1, b2, b3 and sel through DGROUP:0x3c30. [BYTES seg10:0x6f46 seg10:0x6f76]
    - A w2 of 100 or more loses 100 and skips the later rescale. w6 becomes 1 when it is above 1, or when Size (DGROUP:0x9156) ≥ 2, w6 ≠ −1 and sel = 0; otherwise it becomes 0. After the call it runs seg10:0x6308(slot, −1, −1, −1) only when DGROUP:0x9130 = 0, w2 was below 100 and (Size ≠ 2 or sel ≠ 0). [BYTES seg10:0x6f12 seg10:0x6f1c seg10:0x6f21 seg10:0x6f41 seg10:0x6fba seg10:0x6fc1 seg10:0x6fde]
  - **Arguments.** Ordinal 2 reads hPal [bp+0x22], id [bp+0x20], lib (far) [bp+0x1c], hdc [bp+0x1a], the words w1 … w6 at [bp+0x18] … [bp+0xe], the bytes b1 [bp+0xc], b2 [bp+0xa] and b3 [bp+8], and sel [bp+6]. For sel = 0 it pushes the 13 arguments before sel unchanged to seg6:0x11c. For sel ≠ 0 it calls seg6:0x78ba with one extra last byte, 2 when w6 ≠ 0 and 1 otherwise. [BYTES ISPACE.DLL seg6:0xd seg6:0x27 seg6:0x39 seg6:0x74 seg6:0xa2 seg6:0xab]
  - **The renderer seg6:0x11c** (sel = 0) turns a body strip into a sheet of rotated cells. Its 13 arguments sit 2 bytes lower than in ordinal 2 (hPal [bp+0x20] … b3 [bp+6]). [BYTES ISPACE.DLL seg6:0xa2 seg6:0x5533]
    - w1 only sets a local that nothing reads, and w3 and w4 are never read. w6 is the scale shift s: the sheet is drawn at cell size h << s. [BYTES ISPACE.DLL seg6:0x2e8 seg6:0x2f3 seg6:0x30c seg6:0x169]
    - It sets ISPACE.DLL DGROUP:0x188 = 1 and loads the body with seg5:0x1b8e(hPal, id, lib, 1, b1, b2, 0). The cell side h is biHeight, stored in DGROUP:0x1c72 for ordinal 5, and the frame count F is biWidth / h. A gap w2 of 99 becomes 5 for an odd h and 6 for an even h. [BYTES ISPACE.DLL seg6:0x1cf seg6:0x1ec seg6:0x25e seg6:0x266 seg6:0x2ae seg6:0x2b1 seg6:0x2c7]
    - The direction count N (DGROUP:0x1ccc) is 1 with gap 0 when w2 = −100, 4 when w5 ≠ 0 and 16 when w5 = 0. The −100 test reads w2 as passed. [BYTES ISPACE.DLL seg6:0x2f9 seg6:0x322]
    - It renders R = 2 rows when b3 = 1 and F > 1, and R = F otherwise. With R ≠ F, row 0 is frame 0 and row 1 is frame F − 1. [BYTES ISPACE.DLL seg6:0x2d8 seg6:0x2e3 seg6:0x18cb seg6:0x18d8]
    - Its source colours are the entries at the far pointer DGROUP:0x1178 + 4, and its working palette is DGROUP:0x116c[slot] + 4, kept in DGROUP:0x1168. seg5:0x26a2 fills DGROUP:0x1178 from the DIB's 16 colour-table entries (peRed from RGBQUAD +2, peGreen +1, peBlue +0) when DGROUP:0x1ea4 = 0 or DGROUP:0x1e9a < 8, and ordinal 1 clears DGROUP:0x1ea4 on its normal exit. [BYTES ISPACE.DLL seg6:0x221 seg6:0x241 seg5:0x2bec seg5:0x2c6d seg5:0x5fd seg5:0x602]
    - In the third case's duplicate test seg5:0x2b0b-0x2b28 compares the byte at [bp − 0x5c + k] with [bp − 0x5c + j] for every j < k. Only that case writes the bytes (seg5:0x2afc), so an entry of the first case leaves the stack's residue in its byte, and an equal residue skips seg5:0x61b2 ([ADR 0016](../decisions/0016-undefined-reads.md) decision 1). [BYTES ISPACE.DLL seg5:0x2afc seg5:0x2b0b-0x2b2c seg5:0x2f57]
  - **Brightness.** Each source colour 0–9 gets L = seg6:0x7f52(q, m) + 5, with R' = r − (r >> 2), G' = g, B' = (b >> 1) + (b >> 3), m = (R' + G' + B')/3 and q = (R'² + G'² + B'²)/3. seg6:0x7f52(q, x) repeats three times x = max(x, 2), x += (q − x²)/(2x) and returns x, in signed 32-bit arithmetic that truncates (seg3:0xfe multiply, seg3:0x130 divide). [BYTES ISPACE.DLL seg6:0x1176 seg6:0x1231 seg6:0x1247 seg6:0x1263 seg6:0x7f64 seg6:0x7fc5]
  - **Colour ramps.** With mode = ISPACE.DLL DGROUP:0x1e9c[slot], a colour's ramp bounds are the words DGROUP:0x1398 and DGROUP:0x139a at (mode·19 + DGROUP:0x1dea[mode·25 + id])·4, each divided by 4 with truncation toward zero. The brightness of a ramp end uses working-palette entry DGROUP:0x1168 + 4·lo with R' = r − (r >> 2), G' = g and B' = b >> 1. Layer 0 keeps lo, hi, T1 and T0 per group k in DGROUP:0x1108, DGROUP:0x111c, DGROUP:0x1130 and DGROUP:0x1144; layer 1 in DGROUP:0x1ca4, DGROUP:0x1cae, DGROUP:0x1cb8 and DGROUP:0x1cc2. [BYTES ISPACE.DLL seg6:0xe1a seg6:0xe51 seg6:0xe5f seg6:0xee5 seg6:0xeee seg6:0x4cd2 seg6:0x51dd]
    - **Scheme-12 classifier.** When b1 = 12, each colour c = 0 … 9 gets its ramp id from seg5:0x66ea(r, g, b) (cdecl, three bytes), with r, g, b bytes 0, 1, 2 of entry c at DGROUP:0x1178 + 4 (call site seg6:0x12c6). When b2 = 12, colours 10 … 14 do the same at seg6:0x1850. seg5:0x66ea raises each byte to at least 1 and returns one of the ids 0–13 except 6 and 12. [BYTES ISPACE.DLL seg6:0x12b7 seg6:0x12c6 seg6:0x1841 seg6:0x1850 seg5:0x66f9 seg5:0x6723 seg5:0x6b67]
    - The thresholds by which seg5:0x66ea picks an id, and what seg5:0x6f58 and seg5:0x61b2 do, are [OPEN]; seg5:0x6b72, the walk to the nearest ramp entry, is read under ordinal 12. [BYTES ISPACE.DLL seg5:0x66ea seg5:0x6f58 seg5:0x61b2 seg5:0x6b72]
  - **2× expansion.** Every call allocates zero-filled (GMEM 0x42) 2h × 2h buffers, rows bottom-up: two intensity layers per row and direction, and one colour buffer per row and direction. It frees them before it returns. Source pixel x of frame f is nibble x of the byte stream that starts at (f·h) >> 1. When f·h is odd the column loop starts at 1, so the frame moves one column right, column 0 stays empty and the frame's last column is never read (TRANSFORMER's frame 3: 3 × 33 = 99). [BYTES ISPACE.DLL seg6:0x33b seg6:0x18de seg6:0x1902 seg6:0x2961 seg6:0x2994 seg6:0x5326]
    - How each source pixel fills its 2×2 block and the layer edges (seg6:0x18cb–0x3549), the staircase pass that follows, and the hole fill after the rotation (before seg6:0x3a83) are [OPEN]. [BYTES ISPACE.DLL seg6:0x18cb seg6:0x3549 seg6:0x3a83]
  - **Rotation.** For d = 1 … N − 1 and layers 0 and 1, every pixel (x, y) of the direction-0 buffer with intensity above 30 (unsigned) maps forward to X = ((C[d]·(h − x) − S[d]·(h − y)) sar 9) + h and Y = ((C[d]·(h − y) + S[d]·(h − x)) sar 9) + h. The products are 16-bit `imul` low words, and the ±0x100 rounding terms are zeroed before the add, so the shift floors. A pixel lands only when 0 ≤ X < 2h and 0 ≤ Y < 2h, at offset Y·2h + X, copying the intensity of buffer (r·N·2 + L) to (r·N·2 + L + 2d) and the colour of colour buffer r·N to r·N + d. Later sources overwrite earlier ones, in y-then-x order, and holes stay 0. [BYTES ISPACE.DLL seg6:0x373b seg6:0x3755 seg6:0x379a seg6:0x358a seg6:0x35a6 seg6:0x35ac seg6:0x35cb seg6:0x35d8 seg6:0x35f5 seg6:0x3636 seg6:0x37f7 seg6:0x3816]
    - S = ISPACE.DLL DGROUP:0x11a = {0, 196, 362, 473, 512, 473, 362, 196, 0, −196, −362, −473, −512, −473, −362, −196} and C = DGROUP:0x13a = {−512, −473, −362, −196, 0, 196, 362, 473, 512, 473, 362, 196, 0, −196, −362, −473}. [BYTES ISPACE.DLL DGROUP:0x11a] [BYTES ISPACE.DLL DGROUP:0x13a]
  - **Sheet.** For N ≠ 1 the sheet is CreateCompatibleBitmap(hdc, ((16h + 17g) << s) + E, ((h + g)·F + g) << s), with E = (h + g) << s for b3 = 1 and 0 otherwise, cleared with PatBlt BLACKNESS. The height counts all F frames even when only R rows are rendered. For N = 1 both are (h << s) × (h << s). [BYTES ISPACE.DLL seg6:0x3a83 seg6:0x3aa2 seg6:0x3ae4 seg6:0x3b1f seg6:0x3b39 seg6:0x3b6f]
    - Ordinal 2 returns a bitmap, which seg10:0x39a8 stores ([shell.md](shell.md#intro-and-title-screen), Logo graphics). Whether that bitmap is this sheet handle, carried from seg6:0x11c in AX through ordinal 2 unchanged, is [OPEN] (ISPACE.DLL seg6:0x3ae9 seg6:0x5527 seg6:0xa5).
  - **Rows.** Each rendered row r is an 8-bpp DIB from seg5:0x23a4(w, h, 8, hPal), which copies 236 entries of DGROUP:0x116c[slot] + 4 into its colour table and returns 0 for an hPal outside DGROUP:0x1cd6[0 … 2]. seg5:0x2080 then rewrites an 8-bpp table as the words 0 … 255 and calls CreateDIBitmap with DIB_PAL_COLORS on GetDC(0) with hPal selected and realised, so the pixel bytes are hPal indices. The row is BitBlt SRCCOPY to (0, ((h + g)·r) << s), size ((16h + 17g) << s) × ((2g + h) << s), so the rows overlap in their black gap lines. [BYTES ISPACE.DLL seg6:0x3bd5 seg6:0x53eb seg6:0x5434 seg6:0x5474 seg5:0x23a4 seg5:0x20fd seg5:0x215f]
  - **Pixels** (DGROUP:0x1e9a ≥ 8, which includes 8-bpp displays; below 8 the code takes seg6:0x3d54). For d = 0 … N − 1 and layer 0 then 1, at s = 0 output pixel (x, y) sums the four samples (2x, 2y), (2x + 1, 2y), (2x, 2y + 1), (2x + 1, 2y + 1), divides by the number of non-zero samples and takes the colour byte v of the last non-zero sample in that order. At s ≠ 0 it takes the one sample (x, y) with the count set to 4. A pixel is written only when the average byte is non-zero, the count is above 1 and v ≠ 100; layer 1 overwrites layer 0. [BYTES ISPACE.DLL seg6:0x3d4a seg6:0x4c51 seg6:0x4c5f seg6:0x4ca9 seg6:0x4caf seg6:0x4cc6 seg6:0x4fd2 seg6:0x51d7]
    - Layer 0: v > 100 becomes v − 101, an odd v becomes 0, and k = v >> 1. When T0[k] < 2·avg (signed), p = hi[k] − (hi[k] − lo[k])·(avg − T0[k])/(T1[k] − T0[k]) (signed long division, truncating), clamped to [lo[k], hi[k]], then the low byte of seg5:0x6b72(avg, lo[k], hi[k], p). Otherwise p = 0xf5. Layer 1 is the same with its own tables, except that an even v becomes 1. [BYTES ISPACE.DLL seg6:0x4cd2 seg6:0x4d9d seg6:0x51dd seg6:0x5296]
    - **Quarter turns.** p goes to cell d at (x, y) and, when N > 1, by index arithmetic to cell d + 8 at (H − 1 − x, H − 1 − y), cell d + 4 at (column y, row H − 1 − x) and cell d + 12 at (column H − 1 − y, row x), in bottom-up DIB coordinates with H = h << s. N = 4 so fills all 16 headings, and with N = 16 the extra writes land in cells 16 … 27, past the 16-cell width. The copies are exact, unlike a table rotation by d = 4, which would map x to 2h − x. [BYTES ISPACE.DLL seg6:0x4df9 seg6:0x4dfc seg6:0x4e97 seg6:0x4f09 seg6:0x4f8b]
    - In the Hall the eight 0xf5 pixels of the landed ship (2 × 2 blocks at Size 1) show the background, at depth 8 (the steps' ordered dither) and at depth 24 (the grey 616161): the original draws them as it draws its transparent pixels. Which palette entry 0xf5 holds is not shown by that; the port's 256-colour model (ADR 0007) draws them as opaque blocks. [ORACLE depth8-0003]
  - **seg6:0x78ba** (sel ≠ 0) always calls seg6:0x5538, ordinal 17. When DGROUP:0x1e92[slot] = 0 it first sets up the ramps through seg5:0x61b2: b1 = 12 takes the w3 bytes − 1 as ramp ids, b2 = 12 the w4 bytes − 1, and any other value seg5:0x6f58(b). It forwards (hPal, id, lib, hdc, w2, w3, w4, b1, b2, −1, 0, b3, extra) and drops w1, w5 and w6. [BYTES ISPACE.DLL seg6:0x78ba seg6:0x78eb seg6:0x78f5 seg6:0x7914 seg6:0x7922 seg6:0x7941 seg6:0x79ab]
  - **Ship sheets.** seg14:0x11a8(i) renders ship i's sheet as seg10:0x6ee6(0x28 + i, DGROUP:0x9708 + 0xad·n, far DS:0x9756 + 0xad·n, 1, 99, word DGROUP:0x977b + 0xad·n, word DGROUP:0x977d + 0xad·n, 1, 0, byte DGROUP:0x96ea + 0xad·n, byte DGROUP:0x96ec + 0xad·n, mode, sel), with n the design index, word DGROUP:0x70de + 0x15a·i. [BYTES seg14:0x11b7 seg14:0x11bc seg14:0x129c seg14:0x12d0]
    - **The shared branch.** Before it renders, seg14:0x11a8(i) takes a shared branch when ship word +0x50 ≠ i and the ship that +0x50 names has bytes +0xad and +0xac both set. With design word +0x46 (DGROUP:0x9718, the body-thrust word) ≠ 0 it calls seg10:0x86e2(i) and seg10:0x5d3c(i); with +0x46 = 0 it builds nothing. Both outcomes jump to seg14:0x13e4, past the render, the roster and object writes and the barrel offsets. seg10:0x86e2(i) frees slot 0x28 + i, creates a (16S + 17g) × (S + 2g) bitmap and BitBlts slot 0x28 + (+0x50)'s sheet into it with SRCCOPY at (0, 0), S being design +0x2a and g word +0x24 of the ship pool's record 0, not of record i. +0x50's only writer stores i before the sheet build (seg14:0xd0a), so the branch runs on no path that follows a ship's set-up; seg10:0x5d3c is called nowhere else in seg14:0x11a8. [BYTES seg14:0x11cf-0x1206 seg14:0x11e9-0x11f2 seg14:0x13e4 seg10:0x86f0-0x8724 seg10:0x873d-0x87d1 seg14:0xd0a]
    - mode is 0 when ship byte +0xe4 ≠ 0 and 2 when it is 0, and then 1 when ship byte +0xe9 ≠ 0. sel is 1 when (DGROUP:0x90f4 = 1, dword DGROUP:0x1e68 ≠ 0, DGROUP:0x931e = 1 and i ≠ DGROUP:0x9646) or DGROUP:0x931e = 2, and 0 otherwise. [BYTES seg14:0x1245 seg14:0x124c seg14:0x1252 seg14:0x125a seg14:0x1261 seg14:0x1265 seg14:0x1297]
    - After the call it takes the size from ordinal 5 (seg10:0x86ca) and the gap 5 for an odd size, else 6. It stores them in pool-record words +0x22/+0x24 (DGROUP:0x1df8[DGROUP:0x9324] + 0x70·i) when ship word +0xd6 = −1 and the slot DC was 0 before the call, and in roster bytes +0x7a/+0x7b when +0xd6 ≠ −1. [BYTES seg14:0x1229 seg14:0x123c seg14:0x12d8 seg14:0x12f5 seg14:0x130c seg14:0x1337 seg14:0x134d]
    - It skips the render when DGROUP:0x39e8[0x28 + i] ≠ 0 and ship bytes +0xac and +0xad are both set, and sets both to 1 at the end. [BYTES seg14:0x1209 seg14:0x1225 seg14:0x13e4 seg14:0x13ef]
    - Only when DGROUP:0x95a6 ≠ 0, it sets DGROUP:0x973a + 0xad·n = BOD +0x1e − size/2 − Size and DGROUP:0x973c = BOD +0x1f − size/2, then DGROUP:0x973e = −(DGROUP:0x973a + Size) and DGROUP:0x9740 = DGROUP:0x973c. The BOD bytes are signed and size/2 truncates toward zero; the BOD is the 0x2c-byte record (far DGROUP:0x6e1c) named by word +0x21 of the 0x41-byte SHP record (far DGROUP:0x6e20), and size is the ordinal-5 height that seg14:0x11a8 stores at seg14:0x12dd. DGROUP:0x95a6 is the MASTER.SHP block's handle, non-zero only between seg14:0x3eda and seg14:0x4074 ([globals.md](globals.md#global-table)); the placement brackets seg14:0x0(−1) with the two, so every placement that renders a sheet writes the offsets. The already-built and shared-sheet paths skip them. [BYTES seg14:0x1380 seg14:0x1385 seg14:0x1387 seg14:0x138f-0x13bf seg14:0x13a2 seg14:0x13c3 seg14:0x13ca seg14:0x13ce seg14:0x13e0 seg14:0x12dd seg9:0x6883 seg9:0x6890]
- **3, LoadBitmap:** the instance is ISPACE.DLL DGROUP:0x692, the IGRAPHIC.DLL handle. When `name` equals `SD_LOGO` (ISPACE.DLL DGROUP:0x26), the instance is ISPACE.DLL's own (ISPACE.DLL DGROUP:0x1a30). [BYTES ISPACE.DLL seg5:0x612] The oracle sees `LoadBitmap` of `ROCKS`, `BW_BLOCKS`, `BW_MBLOCKS` and `OUT_SIGN` return to ISPACE.DLL seg5:0x646. [ORACLE newgame-0002]
  - ISPACE.DLL BITMAP SD_LOGO is 130×32 at 1 bpp with colour table [ffffff, 000000], the letters at index 0. INSPACE loads it through seg10:0x6d38 into DGROUP:0x95f4 ([shell.md](shell.md#intro-and-title-screen)). [BYTES ISPACE.DLL BITMAP SD_LOGO] [BYTES seg15:0x591f seg15:0x5927 seg10:0x6d46]
  - ISPACE.DLL loads the font bitmap `ALPHABET` (ISPACE.DLL DGROUP:0x192) itself: inside ordinal 4 command 0, while ISPACE.DLL DGROUP:0x1ea2 is 0, seg5:0x3712 calls seg5:0x612 and stores the handle there. seg5:0x3aae deletes and zeroes it at seg5:0x3b95–0x3b9e. Its only other reference is the read in ordinal 33 at seg8:0x3cb, with no test for 0. [BYTES ISPACE.DLL seg5:0x3707 seg5:0x3712 seg5:0x3717 seg5:0x637 seg5:0x3b95 seg5:0x3b9e seg8:0x3cb]
  - INSPACE keeps its own `ALPHABET` handle in DGROUP:0x912c (loaded at seg6:0x199e, deleted at seg10:0x50a); nothing draws from it. [BYTES seg6:0x1993 seg6:0x199e seg10:0x503 seg10:0x50a seg10:0x513]
- **4, palette manager:** a jump table at ISPACE.DLL seg5:0x3578 picks the command routine. [BYTES ISPACE.DLL seg5:0x3573]

  | cmd | ISPACE.DLL routine | Arguments it reads | Effect |
  |---|---|---|---|
  | 0 | seg5:0x3596 | a | Create the game palette (`GetDeviceCaps`, `GetSystemPaletteEntries`, `CreatePalette`) and return it. INSPACE stores it in DGROUP:0x920e |
  | 1 | seg5:0x44ac | b, c | Load a palette scheme. INSPACE passes a dword |
  | 2 | seg5:0x3aae | none | Delete the palette and its working objects |
  | 3 | seg5:0x4378 | hwnd, hdc | Apply the working colours with `AnimatePalette` |
  | 4 | seg5:0x484a | b, c, hdc | Change a colour range |
  | 5 | seg5:0x474c | b, hdc | Select stored colour set `b` |
  | 6 | seg5:0x3dee | a, b, c | Return a computed value |
  | 7 | seg5:0x446e | c | Remap through ISPACE.DLL seg5:0x61b2 |
  | 8 | seg5:0x3bae | c | Not known |

  [BYTES ISPACE.DLL seg5:0x34d8] [BYTES ISPACE.DLL seg5:0x355c]
  - Every command routine except command 0's also receives `hPal`. Command 0's routine receives only `a`. Before it runs, the dispatcher stores `hPal` in ISPACE.DLL DGROUP:0x1ac when `hwnd` is non-zero and that word is −1. [BYTES ISPACE.DLL seg5:0x34d8] [BYTES ISPACE.DLL seg5:0x34e8] [BYTES ISPACE.DLL seg5:0x34eb]
  - Wrappers seg10:0x6da6, seg10:0x6dd4 and seg10:0x6e76 call command 3 after their own command. [BYTES seg10:0x6dc9] [BYTES seg10:0x6e95]
  - The oracle's `AnimatePalette(hpal, 10, 236, …)` calls return to ISPACE.DLL seg5:0x441f, inside the command 3 routine. [ORACLE depth8-0001]
  - Commands 1, 4, 5, 6, 7 and 8 load a scheme, save and optionally blank entries 10–245, restore a stored set, allocate a colour, allocate a colour ramp, and swap black and (1, 11, 111) entries of a kind-1 palette ([shell.md](shell.md#palette)). [BYTES ISPACE.DLL seg5:0x45f8 seg5:0x4675 seg5:0x491f seg5:0x481b seg5:0x3ff2 seg5:0x643e seg5:0x3ca4 seg5:0x3d0e]
- **6, mask:** creates a 1-bpp bitmap of the source's size and copies the source into it with background colour RGB(0,0,0). Source pixels of that colour become 1, all others 0. [BYTES ISPACE.DLL seg5:0x650] [REF Win16 SDK BitBlt]
- **7, module and sound manager:** a jump table at ISPACE.DLL seg9:0x96 picks the command. [BYTES ISPACE.DLL seg9:0x91]
  - Module handles live at ISPACE.DLL DGROUP:0x68c + 2·k, with reference counts at ISPACE.DLL DGROUP:0x19d8 + 2·k. k is 0 for `SND_FX.DLL`, 1 for `<Language>_FX.DLL`, 2 for `<Language>_LANG.DLL` and 3 for `IGRAPHIC.DLL`. [BYTES ISPACE.DLL seg9:0x17b] [BYTES ISPACE.DLL seg9:0x34a]
  - `SndPath`, `Path` and `LocalPath` come from INSPACE.INI. [BYTES ISPACE.DLL seg9:0x141]

  | cmd | Effect |
  |---|---|
  | 0 | Start sound. A negative `arg` low word is negated and sets a reduced mode. A non-zero `arg` goes to ISPACE.DLL DGROUP:0x19c8 (two words). It loads modules 0 and 1, calls ISPACE.DLL seg9:0x4e0 when sound is on (ISPACE.DLL DGROUP:0x2280), and prepares 82 (0x52) sound slots, or only slot 0x23 in the reduced mode. INSPACE passes DGROUP:0x5a0, which holds the words 3200 and 3200 |
  | 1 | Stop sound: stop the effects, purge the 82 slots, release modules 0 and 1, free the joystick's 8-byte block ISPACE.DLL DGROUP:0x2298 and set the saved system MIDI and wave volumes |
  | 2 | Stop all effects with ISPACE.DLL seg9:0x1174, then purge the deferred slots ([sound.md](sound.md#slots)) |
  | 3 | Focus lost: stop the playing effects through ISPACE.DLL seg9:0x1174, which flushes the WaveMix channel or calls `sndPlaySound(NULL, 0)`. Read the current MIDI and wave volumes into ISPACE.DLL DGROUP:0x6a8 and ISPACE.DLL DGROUP:0x6a4, and pause the music, when it is playing, with `mciSendCommand(MCI_PAUSE)` (ISPACE.DLL seg9:0x3a48). Set the saved system volumes (ISPACE.DLL DGROUP:0x6b0, ISPACE.DLL DGROUP:0x6ac) and call `WaveMixActivate(FALSE)` |
  | 4 | Focus gained: read the system volumes into ISPACE.DLL DGROUP:0x6b0 and ISPACE.DLL DGROUP:0x6ac, set the game volumes from ISPACE.DLL DGROUP:0x6a8 and ISPACE.DLL DGROUP:0x6a4, call `WaveMixActivate(TRUE)` and resume the music when focus loss paused it. With INI `ForceVol` set, the saved system volumes become 0xFFFFFFFF, so focus loss and stop set the system volumes to maximum |
  | 5, 7 | Take a reference to `<Language>_LANG.DLL` (5) or `IGRAPHIC.DLL` (7), loading it on first use; return success |
  | 6, 8 | Release those references |
  | 9 | `WaveMixPump`, while a WaveMix session is open and active |
  | 10 | Read INI `SaverVolume` (default 0) into ISPACE.DLL DGROUP:0x69e, the master volume that `SoundVolume` fills at start, and recompute the volumes |
  | 11 | Music: the low word of `arg` holds the track number (−5, −3, −2 and −1 are control codes) and the high word the seek flag, which ISPACE.DLL seg9:0x3906 handles ([sound.md](sound.md#music)) |

  [BYTES ISPACE.DLL seg9:0x448] [BYTES ISPACE.DLL seg9:0x6a0] [BYTES ISPACE.DLL seg9:0x73a] [BYTES ISPACE.DLL seg9:0xaf2] [BYTES ISPACE.DLL seg9:0xb04] [BYTES ISPACE.DLL seg9:0xb1f] [BYTES ISPACE.DLL seg9:0x11e8] [BYTES ISPACE.DLL seg9:0x3a80] [BYTES ISPACE.DLL seg9:0xbde] [BYTES ISPACE.DLL seg9:0x360a] [BYTES ISPACE.DLL seg9:0x6e] [BYTES ISPACE.DLL seg9:0x7c]
  - Commands 3 and 4 do nothing while sound is off (ISPACE.DLL DGROUP:0x2280 = 0). [BYTES ISPACE.DLL seg9:0xafc] [BYTES ISPACE.DLL seg9:0xbb0]
  - [sound.md](sound.md) holds the detail of commands 0–4 and 9–11: the device test, the WaveMix session, the slots, the volumes and the music. [BYTES ISPACE.DLL seg9:0x448 seg9:0x3906]
  - Ordinal 8 uses the two words from command 0 as wrap-around periods for sound positions. Whether 3200 × 3200 is the world size is [OPEN]. [BYTES ISPACE.DLL seg9:0x76c] [BYTES DGROUP:0x5a0]
- **8, sound position:** sets the one device-wide wave volume, left and right, from the offset of `p` from the play-area centre, and refreshes the MIDI volume. It does nothing unless the sound mode ISPACE.DLL DGROUP:0x2280 is at least 2. The formulas are in [sound.md](sound.md#position-and-volume). [BYTES ISPACE.DLL seg9:0x76c seg9:0x779 seg9:0xb8e]
  - INSPACE calls it once per wave frame (seg7:0xcaf → seg10:0x7b48) with `a` = `b` = 1 ([sound.md](sound.md#inspace-wrappers)). [BYTES seg7:0xcaf seg10:0x7cc0]
- **9, play sound:** plays slot `id` (0x00–0x51), the WAV file `SndPath` + `name` + `.WAV` for `id` −1, or one of the special ids 0x64–0x75, which remap, alternate, loop or stop. The checks, remaps, holds, priority rules and the single-channel and WaveMix paths are in [sound.md](sound.md#playing). [BYTES ISPACE.DLL seg9:0xc42 seg9:0xc72 seg9:0x10ae seg9:0x11f4]
- **10, dialogs:** ISPACE.DLL seg9:0x145e (`retf 0xe`) reads hwnd [bp+0x12], the hdc slot [bp+0x10], the hPal slot [bp+0xe], x4 [bp+0xc], x5 [bp+0xa], x6 [bp+8] and cmd [bp+6]. It first stores `x6` and `cmd` in ISPACE.DLL DGROUP:0x2136 and DGROUP:0x213c. Commands 1 and 4 then store x5 in DGROUP:0x1aa; 6 stores x4 in DGROUP:0x2134 and x5 in DGROUP:0x1aa; 5 and 7 store x4 in DGROUP:0x2138 and x5 in DGROUP:0x2134; 8 stores x4 in DGROUP:0x204e and x5 in DGROUP:0x213a. [BYTES ISPACE.DLL seg9:0x1468 seg9:0x146e seg9:0x1476 seg9:0x147c seg9:0x1484 seg9:0x1492]
  - seg10:0x42c6 stores the hdc slot in ISPACE.DLL DGROUP:0x2012, the index of the hPal slot in the palette table DGROUP:0x1cd6 in DGROUP:0x1f92 (3 when absent) and the command in DGROUP:0x1f90, and brackets every DialogBox with seg9:0x29c0, which creates the two dialog fonts ([shell.md](shell.md#game-start-dialogs)), and seg9:0x2a1e, which deletes them. [BYTES ISPACE.DLL seg10:0x42ef seg10:0x42f8 seg10:0x42fb seg10:0x4303 seg10:0x442e seg9:0x29e8 seg9:0x2a0f seg9:0x2a43]
    - ISPACE.DLL DGROUP:0x2012 is written only at seg10:0x42f8 and read only as the argument of CreateCompatibleDC at seg10:0x2b93, which makes the ship-preview memory DCs. INSPACE passes DGROUP:0x39f2, the memory DC of its image slot 5. A DC made from a memory DC is display-compatible, so any display-compatible DC, such as CreateCompatibleDC(NULL), serves the port. [BYTES ISPACE.DLL seg10:0x42f8 seg10:0x2b8f seg10:0x2b93 seg9:0x1508] [BYTES seg10:0x83d2 seg10:0x83e3 seg10:0x39ec] [REF Win32 SDK CreateCompatibleDC]
  - **Ship previews.** seg10:0x2aac(ship, slot, flags) builds the preview bitmap of the LevClass windows of Restore Game and New Game ([shell.md](shell.md#game-start-dialogs)). Slot argument 2 becomes slot 0 with mode 2; for any other slot the mode is the slot. It first frees the slot's memory DC DGROUP:0x1588[slot] and bitmap DGROUP:0x157c[slot]. A ship below 0 then leaves the slot without a bitmap. [BYTES ISPACE.DLL seg10:0x2aba seg10:0x2ac5 seg10:0x2acf seg10:0x2ad7 seg10:0x2b0c seg10:0x2b1b seg10:0x2b26 seg10:0x2b2a]
    - For a ship it calls seg5:0x0(hPal DGROUP:0x1cd6[DGROUP:0x1f92], BOD + 0x21, far BOD + 0x23, SHP + 0x07, SHP + 0x08, mode), with SHP the ship's 0x41-byte MASTER.SHP record (table DGROUP:0x14e4) and BOD the 0x2c-byte MASTER.BOD record SHP + 0x21 (table DGROUP:0x14e0). [BYTES ISPACE.DLL seg10:0x2b2f seg10:0x2b32 seg10:0x2b3e seg10:0x2b44 seg10:0x2b4a seg10:0x2b62 seg10:0x2b70]
    - seg5:0x0 passes b − 150 to ordinal 1, so for mode 0 ordinal 1 takes its flag path (ordinal 1 above): seg5:0x1b8e(hPal, id, name, d 0, a = SHP + 0x07, b = SHP + 0x08, 0). That loads the body graphic IGRAPHIC.DLL #4000 <BOD + 0x21>, or the BOD + 0x23 file when the id is negative. seg5:0x26a2 replaces colour-table entries 0–9 with DGROUP:0x117c row a and entries 10–14 with DGROUP:0x1cdc row b, each row unless its index is 12 or 0xff, and seg5:0x2080 converts the result. [BYTES ISPACE.DLL seg5:0x10 seg5:0x57 seg5:0x43f seg5:0x497 seg5:0x49d seg5:0x4a7 seg5:0x526 seg5:0x1c16 seg5:0x1d74]
    - The bitmap goes to DGROUP:0x157c[slot] and is selected into DGROUP:0x1588[slot] = CreateCompatibleDC(DGROUP:0x2012), with the palette selected when there is one. GetObject into DGROUP:0x2014 gives w = bmHeight (DGROUP:0x2018), stored in DGROUP:0x1f88 and DGROUP:0x1544[slot]. [BYTES ISPACE.DLL seg10:0x2b7d seg10:0x2b8a seg10:0x2b93 seg10:0x2b98 seg10:0x2bc7 seg10:0x2bd0 seg10:0x2bd3 seg10:0x2bdb]
    - With flags ≠ 0 it takes d = trunc((h − BOD + 0x1a)/2), BOD + 0x1a a signed byte and h = w. flags ≥ 2 does PatBlt(h − d, 0, d, h, BLACKNESS) on the ship bitmap and subtracts 2; a flag still set after that blacks (0, 0, d, h). Restore Game (seg10:0x1c57) passes the save header byte +0x170; the other callers seg10:0x19e2, seg10:0x1b0a (with ship −1), seg10:0x24bd, seg10:0x29db, seg10:0x2a90 and seg10:0x3a83 pass 0. It then repaints the slot with seg10:0x2c68. [BYTES ISPACE.DLL seg10:0x2bdf seg10:0x2bf8 seg10:0x2c06 seg10:0x2c0b seg10:0x2c2b seg10:0x2c30 seg10:0x2c52 seg10:0x2c5b seg10:0x1b02 seg10:0x1c49]
    - **Stretch helper.** seg10:0x2d3c measures the source DC's depth with CreateCompatibleBitmap(source, 2, 2) and GetObject and marks it 'mono' when planes × bits per pixel is 1 or above 8. It uses ordinal 36 (seg10:0x2e1a) only when BadVideo DGROUP:0x1f7e ≠ 0, the source is 2–8 bpp, and either the stretch is exactly 2× on both axes or one extent is negative and cx divides evenly by the source width. Every other case, true colour included, is a StretchBlt with the caller's ROP. [BYTES ISPACE.DLL seg10:0x2d55 seg10:0x2d6d seg10:0x2d72 seg10:0x2d87 seg10:0x2d94 seg10:0x2db8 seg10:0x2de4 seg10:0x2e0d]
  - **Order logo.** The Order dialog's LevClass child and its painter seg10:0x2f4 are under Order in [shell.md](shell.md#game-start-dialogs). [BYTES ISPACE.DLL seg10:0x2c6 seg10:0x2f4]
  - Command 0 opens Options/Setup (#0064) from the language DLL with dialog procedure ordinal 11. [BYTES ISPACE.DLL seg9:0x15ae]
  - Commands 1–8, 11, 12 and 14 go to ISPACE.DLL seg10:0x42c6. Command 9 calls ISPACE.DLL seg10:0x5b24(x5, x4) (cdecl), the INI writer of [formats.md](formats.md#resources-rewritten-in-place). Command 15 stores `hPal`, `x4` and `x5` in ISPACE.DLL DGROUP:0x2050–0x2054 and returns 1. Commands 10, 13 and values above 15 do nothing. [BYTES ISPACE.DLL seg9:0x1508] [BYTES ISPACE.DLL seg9:0x14c3]
    - Command 9 is ISPACE.DLL seg9:0x14da. INSTALL.EXE issues it as (0, 0, 0, x4 = day, x5 = 0x54, x6 = 0, 9) when it does not register, and the free v1.29.07 SETUP.EXE does the same on a fresh install, so both write the mode-0x54 values ([install.md](install.md#registration)). [BYTES ISPACE.DLL seg9:0x14da] [BYTES INSTALL.EXE seg2:0x447b] [BYTES v1.29.07/SETUP.EXE seg2:0x3fda]
  - INSPACE's command-0 call passes the effective `GameSpeed` (DGROUP:0x8ffa) as `x4` and `Calibrate` (DGROUP:0x8ffc) as `x5`. ISPACE.DLL stores them in ISPACE.DLL DGROUP:0x2278 and ISPACE.DLL DGROUP:0x227a, and no instruction reads those words. [BYTES seg10:0x7f42] [BYTES ISPACE.DLL seg9:0x1586]

  | cmd | Template in `<Language>_LANG.DLL` (ENG_LANG caption) | Dialog procedure |
  |---|---|---|
  | 1 | #010b Restore Game; when it returns 1, #0141 New Game | ordinal 25 (seg10:0xec2), then ordinal 22 (seg10:0xf26) |
  | 2 | #01b0 Inner Space Demo Options | ordinal 23 (seg10:0x3346) |
  | 3 | #00a7 Save Game | ordinal 26 (seg10:0xdc0) |
  | 4 | #024d New Demo | ordinal 22 |
  | 5, 7 | #00f4 Inner Space (buttons Save & Exit, Exit, Cancel) | ordinal 27 (seg10:0x103c) |
  | 6 | #011e New Ship Body | ordinal 28 (seg10:0xf9c) |
  | 8 | #02b5 Order Inner Space Now!; when it returns 1, #03dc Important Information! | ordinal 30 (seg10:0x664), then ordinal 39 (seg10:0x124a) |
  | 11 | #03dc Important Information! | ordinal 39 |
  | 12 | #031f Registration Benefits | ordinal 40 (seg10:0x5f96) |
  | 14 | #0750 Inner Space Plus Pack! | ordinal 40 |

  [BYTES ISPACE.DLL seg10:0x4386] [BYTES ISPACE.DLL seg10:0x4426] [BYTES ENG_LANG.DLL DIALOG 267] [BYTES ENG_LANG.DLL DIALOG 244]
  - seg10:0x42c6 treats every command it does not list as 3. The dispatcher never passes it 9, 10, 13 or 15. [BYTES ISPACE.DLL seg10:0x4414] [BYTES ISPACE.DLL seg9:0x151c]
  - The template instance is ISPACE.DLL DGROUP:0x690, the module handle of `<Language>_LANG.DLL` (k = 2). [BYTES ISPACE.DLL seg10:0x4374]
  - The oracle shows Restore Game opened from ISPACE.DLL seg10:0x438b and New Game from seg10:0x442b, the return addresses of the two `DialogBox` calls. [ORACLE newgame-0001]
- **12, the smoothed renderer:** stores `hdc` in ISPACE.DLL DGROUP:0x1a32 and clears DGROUP:0x1ea4. It returns 0 when byte b1 ([bp+8]) or b2 ([bp+6]) is 0xff, and otherwise calls ISPACE.DLL seg7:0x12d8 (pascal, `retf 0x16`, 15374 bytes, seg7:0x12d8–0x4ee5) without `hdc`. The picture is not a filter on colour indices: the routine turns each source colour into a brightness, builds two 2× brightness planes with edge and corner terms, blurs them along the diagonals, cuts the staircases and maps each brightness back to an entry of the colour's ramp. [BYTES ISPACE.DLL seg6:0xc4 seg6:0xce seg6:0xda seg6:0xe0 seg6:0x10d]
  - **Calls.** INSPACE's only wrapper seg10:0x73a6(a1 … a9) is cdecl. It pushes hPal DGROUP:0x920e, a1 (id), the dword a2 (lib), hdc DGROUP:0x13dc, the words a3 … a7 (w1 … w5) and the bytes a8 and a9 (b1, b2), and calls through DGROUP:0x3c34. [BYTES seg10:0x73b0-0x73d6]

    | Caller | id, lib | w1 … w5 | b1, b2 | Result |
    |---|---|---|---|---|
    | the title, seg15:0x757c | 300, DS:0x130b "" | −2, −2, 2, 0, 1 | 1, 12 | DGROUP:0x95be, selected into DGROUP:0x95c2 |
    | the desk's ship, seg15:0x2b8f in seg15:0x2a08 | BOD +0x21, the lstrcpy of BOD +0x23 | −2, −2, 2, 0, 1 | SHP +0x07, SHP +0x08 | DGROUP:0x92b0 |
    | the visit's ship, seg15:0x2165 in seg15:0x20ca | the design's word DGROUP:0x9708 + 0xad·n and name DS:0x9756 + 0xad·n | −2, −2, 2, 0, 1 | the design's bytes DGROUP:0x96ea and DGROUP:0x96ec + 0xad·n | DGROUP:0x92b0 |

    The bytes are pushed as `mov al, byte; push ax`, so the high byte is whatever AH held. n is the player's design, word DGROUP:0x70de + 0x15a·DGROUP:0x9646 ([shell.md](shell.md#the-landing-scene), The visit's ship). [BYTES seg15:0x7567-0x7591 seg15:0x2af5-0x2b10 seg15:0x2b2c-0x2b44 seg15:0x2b75-0x2b97 seg15:0x2137-0x216d]
  - **Arguments** in seg7:0x12d8's frame: hPal [bp+0x1a], id [bp+0x18], lib [bp+0x14] (far), w1 [bp+0x12], w2 [bp+0x10], w3 [bp+0xe], w4 [bp+0xc], w5 [bp+0xa], b1 [bp+8], b2 [bp+6]. ISPACE.DLL seg6:0xc4 also returns 0 for b1 or b2 = 0xff. [BYTES ISPACE.DLL seg6:0xce-0x10d]
    - w4 = 0 sets ordinal 2's direction count ISPACE.DLL DGROUP:0x1ccc = 0, so the bitmap is k·w1 wide. [BYTES ISPACE.DLL seg7:0x130a-0x1310]
    - When w1 < 0, w1 becomes −biHeight·w1 and w2 becomes −biHeight·w2 (16-bit `imul`); only w1's sign is tested. The calls' −2, −2 give 2H, a 1:1 copy of the 2H-square picture; there is no other size argument. [BYTES ISPACE.DLL seg7:0x1437-0x1455]
    - w3 = 1 adds L sar 2 to each pixel's half level (a byte add). The quarter shift [bp−0x90] is 2 for every w3, because the 3 that seg7:0x1463 stores for w3 = 1 falls through into the store of 2 at seg7:0x1469. [BYTES ISPACE.DLL seg7:0x1458-0x147c seg7:0x2062-0x206d seg7:0x2527-0x2532]
    - w5 is never read. [BYTES ISPACE.DLL seg7:0x12d8-0x4ee5]
  - **The load.** seg7:0x12d8 sets ISPACE.DLL DGROUP:0x188 = 1 and loads the graphic with seg5:0x1b8e(hPal, id, lib, 0, b1, b2, kind), kind = (DGROUP:0x1e92[slot] ≠ 0), slot being hPal's index in DGROUP:0x1cd6 (3 when absent); a 0 result returns 0. In the load seg5:0x26a2 recolours entries 0–9 with DGROUP:0x117c row b1 and entries 10–14 with DGROUP:0x1cdc row b2 (except for 12 and 0xff), replaces the whole table with the fixed 16-colour set when entry 15 is not black (DGROUP:0x188 = 1 makes its red byte count too) and nudges entries 10–14 that repeat one of 0–9 ([shell.md](shell.md#palette), Graphic colour tables). Neither happens for the test vectors below. The colours seg7:0x12d8 reads are the 16 entries at the far pointer DGROUP:0x1178 + 4. [BYTES ISPACE.DLL seg7:0x1367 seg7:0x134c-0x139a seg7:0x4edb seg7:0x13c0-0x13ce]
  - **The flags ISPACE.DLL DGROUP:0x1eaa and DGROUP:0x1eac.** In the load, seg5:0x26a2 sets DGROUP:0x1eaa = 1 and clears it at the first colour 0–9 that is brighter than the one before it (starting from 1000); it sets DGROUP:0x1eac = 1 and clears it likewise over colours 10–14; then it forces DGROUP:0x1eaa = 1 when a ≠ 12 and DGROUP:0x1eac = 1 when b ≠ 12. It writes the layer-0 ramp into the working palette only when DGROUP:0x1ea4 or DGROUP:0x1eaa is non-zero, and the layer-1 ramp only when DGROUP:0x1ea4 or DGROUP:0x1eac is ([palette-tables.md](palette-tables.md#title-palette-at-8-bpp)). seg7:0x12d8 then sets b1 = 100 when DGROUP:0x1eaa ≠ 0 and b2 = 100 when DGROUP:0x1eac ≠ 0. So at depth ≥ 8 a scheme byte other than 12 always becomes 100, and 12 stays 12 only when that layer's colours brighten somewhere along the table. [BYTES ISPACE.DLL seg5:0x2c9b-0x2caa seg5:0x2ec2 seg5:0x2fde seg5:0x2fe4 seg5:0x30f8-0x3118 seg5:0x311e-0x312c seg5:0x32c9-0x32d7 seg7:0x1541-0x1551]
  - **Measures and buffers.** W = biWidth and H = biHeight. seg5:0x22e6(&header, W, H, 4) rewrites the loaded header and seg5:0x24be(dib) gives the bits. Four planes P0 … P3 and a class buffer C, each GlobalAlloc(0x42, 4H²) and so zero-filled, have their handles at ISPACE.DLL DGROUP:0xda8 + 2k and DGROUP:0xe68 and their far pointers at DGROUP:0xec8 + 4k and DGROUP:0x1048. The plane stride is 2H. Only source columns and rows below H are read, so a body strip renders its first frame: the TRANSFORMER's 132 × 33 strip gives its first 33 × 33 cell. [BYTES ISPACE.DLL seg7:0x13fb-0x1424 seg7:0x1487-0x14ee seg7:0x2004 seg7:0x304e-0x3055 seg7:0x30b9-0x30db]
    - seg5:0x22e6(header far, long w, long h, bpp) (cdecl) zeroes 40 bytes, writes biSize 40, biWidth, biHeight and biPlanes 1, rounds bpp up to 1, 4, 8 or 24 and sets biSizeImage = (((bpp·w + 31) & ~0x18) >> 3)·h, the 4-byte-aligned row times h, because the shift drops bits 0–2. seg5:0x24be(dib far) returns dib + biSize + the colour table's size from seg5:0x252e, the pointer to the bits. [BYTES ISPACE.DLL seg5:0x22f0-0x2399 seg5:0x24c8-0x24da]
  - **Brightness.** Each colour k = 0 … 14 gets L[k] = seg6:0x7f52(q, m), with R' = r − (r sar 2), G' = g, B' = (b sar 1) + (b sar 3), m = (R' + G' + B')/3 and q = (R'² + G'² + B'²)/3, stored without an added constant (ordinal 2 adds 5). [BYTES ISPACE.DLL seg7:0x15ab-0x168a seg7:0x1add-0x1bbc seg6:0x7f64-0x7fc5]
  - **Groups** (depth ≥ 8). With b1 ≠ 12 it calls seg7:0x4ee8(slot, b1 + 100, 0, 10, 0) and puts colours 0–9 in group 0; with b2 ≠ 12 it calls seg7:0x4ee8(slot, b2 + 100, 0, 5, 10) and puts colours 10–14 in group 0. With b1 = 12, every maximal run of consecutive colours 0–9 whose seg5:0x66ea ids are equal gets one call seg7:0x4ee8(slot, id, group, run length, first colour) and the next group number; the id slot after colour 9 still holds its initial 100, so colour 9 always ends a run. Colours 10–14 do the same with b2 = 12. [BYTES ISPACE.DLL seg7:0x1555-0x156a seg7:0x1708-0x174a seg7:0x1c3a-0x1c7d seg7:0x1a4c-0x1a9c]
  - **The ramp builder ISPACE.DLL seg7:0x4ee8(slot, c, group, count, first)** (cdecl, five words): [BYTES ISPACE.DLL seg7:0x4ef7-0x4f09 seg7:0x4fe9 seg7:0x5386]
    - first ≥ 10 selects layer 1 and subtracts 10; c ≥ 100 adds 2 to the mode, so layer 0 runs mode 0 or 2 and layer 1 mode 1 or 3. c = −1 returns at once. For c < 14 the switch at seg7:0x4fc8 (table seg7:0x4fcd) picks the scheme row R: 0 → 8, 1 → 4, 2 → 0, 3 → 15, 4 → 10, 5 → 1, 6 → 3, 7 → 5, 8 → 7, 9 → 17, 10 → 13, 11 → 14, 12 → 6, 13 → 2 ([palette-tables.md](palette-tables.md#ten-colour-schemes), the c column); 14 ≤ c < 100 leaves R unset. [BYTES ISPACE.DLL seg7:0x4f2d-0x4fe7 seg7:0x4f5c-0x4fcd]
    - The bases a, b and e are the words ISPACE.DLL DGROUP:0x178, DGROUP:0x17c and DGROUP:0x180 indexed by the palette kind: 740, 852 and 920 for kind 0 (byte offsets of entries 185, 213 and 230), 40, 332 and 448 for kind 1 (entries 10, 83 and 112). They are initialised data that no instruction writes. [BYTES ISPACE.DLL seg7:0x4f4e DGROUP:0x178 DGROUP:0x17c DGROUP:0x180]
    - **Modes 2 and 3** write no palette entry: mode 2 takes lo = a/4 and hi = b/4 − 1 (185 and 212 for kind 0), mode 3 lo = b/4 and hi = e/4 − 1 (213 and 229). [BYTES ISPACE.DLL seg7:0x5708-0x572c seg7:0x595f-0x5983]
    - **Mode 0** writes working-palette entries from DGROUP:0x117c row R: entry i of the run takes t = (3600·i) / sext(lo16((b − a)·count)), a 32-bit dividend, capped at 89, and each channel j becomes the byte c0 + trunc((c1 − c0)·(t mod 10)/10), with c0 the byte at DGROUP:0x117c + 3·(10R + t/10) + j and c1 the byte 3 further. **Mode 1** does the same from DGROUP:0x1cdc with t = lo16(800·i) / lo16((e − b)·count) in 16 bits, capped at 39, and rows of 5 triples. The run's entry range and the lo and hi of modes 0 and 1 have an analyst's reading only (work/analysis/m4/s6-ord12.md §2.4), and no oracle picture shows a design that takes them. [BYTES ISPACE.DLL seg7:0x4ff6-0x50ad seg7:0x538f-0x5440] [OPEN]
    - Every mode stores, at the group, lo, hi, T1 = the brightness of working entry lo and T0 = that of entry hi, both with B' = b sar 1: layer 0 in DGROUP:0x1108, 0x111c, 0x1130 and 0x1144 (ten words each), layer 1 in DGROUP:0x1ca4, 0x1cae, 0x1cb8 and 0x1cc2 (five words each). Only modes 0 and 1 end with seg5:0x4378(DGROUP:0x1cd6[slot], 0, DGROUP:0x1a32), the animate. [BYTES ISPACE.DLL seg7:0x5245 seg7:0x536b seg7:0x55d8 seg7:0x56f8 seg7:0x5838 seg7:0x594f seg7:0x5a8f seg7:0x5ba6 seg7:0x536f-0x5383 seg7:0x56fc seg7:0x5953 seg7:0x5baa]
  - **The 2× expansion** runs two passes, [bp−0x168] = 2 and 3, over source rows and columns 0 … H − 1 (the nibble of an even x is the high one). Sub-pixel p = 2x + 2y·2H of a block is its first; the block is p, p + 1, p + 2H and p + 2H + 1. [BYTES ISPACE.DLL seg7:0x2004 seg7:0x304e-0x3055 seg7:0x30b9-0x30db]
    - A nibble of 15 writes 100 into the four class bytes of its block in both passes. [BYTES ISPACE.DLL seg7:0x24c7-0x24d2 seg7:0x2fc8-0x3047 seg7:0x3091-0x309c]
    - Any other colour v writes only in its own layer's pass (colours 0–9 in pass 2, 10–14 in pass 3) and only when its half level u8(L[v] sar 1) is non-zero. It stores the class byte (group − 1)·2 + pass, which is 2·group + layer, in its four class bytes and adds the half level to the four bytes of plane P[pass]. [BYTES ISPACE.DLL seg7:0x2445-0x244c seg7:0x2472-0x247e seg7:0x2900-0x2907 seg7:0x292c-0x2937 seg7:0x295d-0x2964 seg7:0x29a1-0x2a39 seg7:0x2a40-0x2b25]
    - Each of its four neighbours inside the source square that belongs to the other layer or is colour 15 clears that side's spread flag; one of the other layer that is not 15 also raises the counts of the two sub-pixels on that side. A sub-pixel whose count n is not 0 gets u8(q << (n − 1)) added, q = L[v] sar 2 (a byte shift). [BYTES ISPACE.DLL seg7:0x20b2-0x22a0 seg7:0x2575-0x2586 seg7:0x272e-0x275b seg7:0x2b28-0x2c34]
    - A side whose spread flag is still 1 adds q to the two sub-pixels of that neighbour which face the pixel: p − 2H and p − 2H + 1 up, p + 4H and p + 4H + 1 down, p − 1 and p + 2H − 1 left, p + 2 and p + 2H + 2 right, each only when the pixel is not on that edge. Every add is a byte add that wraps. [BYTES ISPACE.DLL seg7:0x2cdb-0x2f4b]
  - **The blur.** For k = 0 and 1 and every sub-pixel i at rows and columns 1 … 2H − 2 whose s = P[k + 2][i] is not 0, P[k][i] gains s >> 1 and s >> 2, and for each diagonal neighbour n (i ± 2H ± 1) (P[k + 2][n] > 20 ? P[k + 2][n] : s) >> 4, the test unsigned and the adds byte adds. P0 and P1 start at 0. Below 8 bpp the blur copies P[k + 2] to P[k]. [BYTES ISPACE.DLL seg7:0x30f4-0x3105 seg7:0x3108-0x345b seg7:0x3461-0x3468 seg7:0x349c seg7:0x34a2-0x34ce seg7:0x34df-0x3516]
  - **The staircase** runs over source x and y = 2 … H − 3 on the blurred planes P0 and P1, the class of a sub-pixel being 2 when its class byte is 100 and the byte & 1 otherwise. With p the block's first sub-pixel and the classes read before any fix: [BYTES ISPACE.DLL seg7:0x3518-0x3536 seg7:0x3d91-0x3e03]

    ```
    c0 = cls(p), cl = cls(p-2), cu = cls(p-2S), cr = cls(p+2), cd = cls(p+2S)       // S = 2H
    fix(dst, from, c): P1[dst] = 0; P0[dst] = 0
                       if c0 == 2 or c != 2: P[c][dst] = P[c][from]; C[dst] = u8(C[from] + 101)
    if cl != c0:
        if cu == cl and (c0 != 0 or (C[p+2S-2] & 1) == cl): fix(p,     p-S,    cl)
        if cd == cl and (c0 != 0 or (C[p-2S-2] & 1) == cl): fix(p+S,   p+2S,   cl)
    if cr != c0:
        if cu == cr and (c0 != 0 or (C[p+2S+2] & 1) == cr): fix(p+1,   p-S+1,  cr)
        if cd == cr and (c0 != 0 or (C[p-2S+2] & 1) == cr): fix(p+S+1, p+2S+1, cr)
    ```

    The tests read the raw class bytes, so a fixed sub-pixel (byte + 101) changes its parity for the pixels after it. Planes P2 and P3 are freed after the pass. The body is the Ghidra reading with spot checks in the listing; the test vectors below depend on it. [BYTES ISPACE.DLL seg7:0x3539-0x3d91 seg7:0x3ed7-0x3f19]
  - **The output** at depth ≥ 8. The scale k is 2 only below 8 bpp with id ≠ 300, else 1. The DIB is seg5:0x23a4(2kH, 2kH, 8, hPal), cdecl, a zero-filled DIB whose colour table is the slot's working-palette entries 0–235 (DGROUP:0x116c[slot] + 4), with its header rebuilt by seg5:0x22e6 and its bits from seg5:0x24be, rows of 2kH bytes rounded up to 4. Each sub-pixel e, in memory order: [BYTES ISPACE.DLL seg7:0x3e05-0x3e1b seg7:0x3e21-0x3e86 seg7:0x3e89-0x3eba seg5:0x23d7-0x24a7]
    - takes layer 0 when P0[e] > 2 and P1[e] < P0[e] (unsigned bytes), with v = P0[e]; otherwise layer 1 when P1[e] > 2, with v = P1[e]; otherwise it stays 0. [BYTES ISPACE.DLL seg7:0x4bb0-0x4be4 seg7:0x45bc-0x45c2]
    - takes its class byte, less 101 when above 100; layer 0 makes an odd class 0 and layer 1 an even class 1; the group is the class >> 1. [BYTES ISPACE.DLL seg7:0x4be7-0x4c00 seg7:0x45c5-0x45d8]
    - becomes 0xf5 when 2v ≤ T0 (signed words). Otherwise p = hi − seg3:0x130((v − T0)·(hi − lo), T1 − T0), the product a 16 × 16 → 32 `imul` and the divide signed and truncating; p < lo gives lo without the hi test, p > hi gives hi, and the pixel is the low byte of seg5:0x6b72(v, lo, hi, p). The result is min(max(p, lo), hi) while lo ≤ hi, which holds for the ramps of the test vectors below. [BYTES ISPACE.DLL seg7:0x4c29-0x4c38 seg7:0x45fe-0x460b seg7:0x4689 seg7:0x4c3b-0x4c78 seg7:0x454b-0x459c seg7:0x460d-0x4686 seg3:0x130-0x1c7]
    - **seg5:0x6b72(v, lo, hi, p)** (cdecl) walks the ramp to the entry nearest in brightness. With B(e) the brightness of working entry e (B' = b sar 1) and d(e) = |B(e) − v|: it returns p when d(p) < 3. When B(p) > v it walks e = p + 1, p + 2, … and returns hi once e passes hi, e − 1 when d(e) exceeds the previous d, and e when d(e) < 3; otherwise it walks e = p − 1, p − 2, … in the same way, bounded by lo, returning e + 1 when d(e) grows. [BYTES ISPACE.DLL seg5:0x6b81-0x6f4f seg2:0x802]
  - **The bitmap.** seg5:0x2080 makes a device bitmap of the DIB with DIB_PAL_COLORS ([shell.md](shell.md#palette), Bitmaps), and the DIB is freed. R = CreateCompatibleBitmap(DGROUP:0x1a32, k·w1·(DGROUP:0x1ccc + 1), k·w2) goes into a destination DC and the device bitmap into a source DC, each with SelectPalette(hPal, 0) when hPal ≠ 0; SetStretchBltMode(destination, COLORONCOLOR) and StretchBlt(destination, 0, 0, k·w1, k·w2, source, 0, 0, 2kH, 2kH, SRCCOPY). It then restores both palettes, selects the old bitmaps back, deletes the source DC, the device bitmap and the destination DC, calls seg5:0x3a68() (which deletes the 16-entry palette DGROUP:0x1eae) and seg5:0x4378(hPal, 0, DGROUP:0x1a32), and returns R, selected into no DC. [BYTES ISPACE.DLL seg7:0x4d75-0x4e5e seg7:0x4d98-0x4db8 seg7:0x4e63-0x4ed7]
  - **WaveMixPump.** seg9:0x360a calls the far pointer ISPACE.DLL DGROUP:0x1738 (WaveMixPump) while DGROUP:0x21aa and DGROUP:0x2222 are non-zero. seg7:0x12d8 calls it before every source row of each expansion pass (2H calls) and before every staircase row (H − 4 calls). [BYTES ISPACE.DLL seg9:0x3614-0x3622 seg7:0x30bc-0x30c5 seg7:0x3dee-0x3df9]
  - **Below 8 bpp** (not ported, [ADR 0007](../decisions/0007-palette.md)) the blur copies and the output scale is 2 for id ≠ 300, so w1 = w2 = −2 give a 4H square: seg15:0x2a08's s = bmHeight/4 is the body height there, as s = bmHeight/2 is at 8 bpp and above. [BYTES ISPACE.DLL seg7:0x34a2-0x34ce seg7:0x3e05-0x3e1b seg7:0x4d98-0x4db3] [BYTES seg15:0x2a17-0x2a25 seg15:0x2ba2-0x2bae]
  - **Test vectors** (kind-0 palette, depth ≥ 8, w1 … w5 = −2, −2, 2, 0, 1); `re/tests/test_re_facts_m4s6.py` pins their CRC-32 through the reading's model:
    - Graphic 300 with b1 = 1 and b2 = 12, both forced to 100 by the flags: L = 178 162 147 131 116 100 85 70 55 41 and 173 149 127 92 68; layer 0 lo 185, hi 212, T1 176, T0 41; layer 1 lo 213, hi 229, T1 167, T0 66; 466 staircase fixes. The 276 × 276 picture holds 54 338 zeros, 30 × 0xf5 and 21 808 ramp pixels in 44 index values, and the CRC-32 of its top-down bytes is 0x6b8677a8. Mapped through entries 185–229 (0 and 0xf5 black), its top 210 rows equal probe-0001's emblem at (374, 229) in all 57 960 pixels, 43 colours on both sides. core-0008's steady emblem has the same 43 colours and is pixel-identical across three launches. [BYTES ISPACE.DLL 4000 300] [ORACLE probe-0001] [ORACLE core-0008]
    - The TRANSFORMER's body, IGRAPHIC.DLL #4000 60 (132 × 33), with SHP +0x07 = 0 and +0x08 = 10, both forced to 100: L = 205 186 166 145 126 106 85 65 46 26 and 171 138 105 73 44; layer 0 T1 198, T0 24; layer 1 T1 171, T0 44; 79 fixes. The 66 × 66 picture holds 2622 zeros, 1734 ramp pixels and no 0xf5, CRC-32 0x3e518112. Doubled, its 6936 non-black screen pixels equal core-0003's landing scene at (446, 576), colour for colour, and its black pixels show the pad through the mask; a one-pixel shift breaks the match. The tables DGROUP:0x117c and DGROUP:0x1cdc for this check come from the probe-0001 title dump. [BYTES IGRAPHIC.DLL 4000 60] [ORACLE core-0003] [ORACLE probe-0001]
    - Every step counts: without the staircase the emblem area matches 57 509 of 57 960 pixels, without the seg5:0x6b72 walk 48 225, without the corner adds 56 449 and without the blur 50 001. [ORACLE probe-0001]
  - What a class byte whose group lies past the stored groups reads (neighbouring DGROUP words; neither vector reaches one) is [OPEN]. [BYTES ISPACE.DLL seg7:0x4c06] Entry 0xf5's pixels show the background in the Hall at depth 8 and 24; whether they do so during the launch and the visit is [OPEN]. [ORACLE depth8-0003]
  - seg6:0x7fc8(hPal, hDib) (cdecl) rewrites the DIB's header with seg5:0x22e6(header, W, H, 4): a fresh 40-byte BITMAPINFOHEADER with W and H from the old one, 1 plane, 4 bpp, biSizeImage = stride·H and the other fields 0. It then replaces each pixel's nibble v, row by row, by (15, 5, 1, 2, 9, 6, 10, 13, 14, 4, 0, 3, 8, 7, 11, 12)[v]. An even x is the high nibble, and the stride is trunc((W + 1)/2) rounded up to 4. It counts the mapped values in four classes (0–1, 2–5, 6–7, 8–9) and leaves two class indices in DGROUP:0x1670 and DGROUP:0x1672. Each of the two loops compares the counts of classes 1–3 with the word itself, which holds an index once set. Nothing in ISPACE.DLL reads either word. Its four callers call it only when DGROUP:0x1ea8 ≠ 0. Whether a graphic of the distribution reaches it is [OPEN]: the M4 stage 6 run reaches it with graphic 76 in the corridor ([ORACLE core-0008]), which settles on graphic 76's entry 15 or DGROUP:0x188. [BYTES ISPACE.DLL seg6:0x7fef-0x8042 seg6:0x8050-0x807e seg6:0x80a5-0x81fc seg6:0x8162-0x8174 seg6:0x81fe-0x8252 seg5:0x22f0-0x2399 seg5:0x571-0x57c seg6:0x1f5-0x200 seg6:0x5630-0x563b seg7:0x13aa-0x13b8 seg6:0x80bc-0x815b]
- **14, palette scale:** two branches, picked by the palette's word in ISPACE.DLL DGROUP:0x1e92. [BYTES ISPACE.DLL seg5:0x50cc]
  - When that word is 0, it multiplies the red, green and blue bytes of a range of the working palette by `percent`/100 and caps the quotient at 255 after a 16-bit wrap ([shell.md](shell.md#palette)). `mode` 3 selects the range.
  - Otherwise it caps `percent` at 40 and blends between two stored colour sets. For `mode` 0 it blends ten colours from ISPACE.DLL DGROUP:0x117c. For `mode` 1 and every other mode it blends five colours from ISPACE.DLL DGROUP:0x1cdc. [BYTES ISPACE.DLL seg5:0x5268] [BYTES ISPACE.DLL seg5:0x52af] [BYTES ISPACE.DLL seg5:0x5308] [BYTES ISPACE.DLL seg5:0x532d] [BYTES ISPACE.DLL seg5:0x53a2]
  - INSPACE calls it in pairs, mode 3 then mode 2 with a third of the step, as stepwise fades of entries 185–229 and 230–245 ([shell.md](shell.md#palette)). [BYTES seg15:0x299 seg15:0x2b0 seg15:0x3e99 seg15:0x3eb0] [BYTES ISPACE.DLL seg5:0x50cc]
- **15, the wing cut:** ISPACE.DLL seg5:0x11a4 (pascal, `retf 0x12`) blacks a torn wing out of row 0 of a ship sheet's 16 heading cells and, with `flag`, returns the torn wing's cell. INSPACE calls it once per wing tear ([core.md](core.md#wings-torn-off-seg80x2cd8)). [BYTES ISPACE.DLL seg5:0x11a4 seg5:0x17bf]
  - **Arguments.** It reads the sheet DC [bp+0x14], `cut` [bp+0x12] (1 when wing +0xac goes), the cell side s [bp+0x10], the band half-width D [bp+0xe], the gap g [bp+0xc], hPal [bp+0xa], the heading f [bp+8] and `flag` [bp+6]; [bp+0x16] is never read. INSPACE's wrapper seg10:0x7370 (cdecl, 7 words) pushes DGROUP:0x13dc, its arguments 1 … 5, DGROUP:0x920e and its arguments 6 and 7 through DGROUP:0x3c44, which seg10:0x6919 fills with GetProcAddress ordinal 15. [BYTES ISPACE.DLL seg5:0x11a4-0x17bf] [BYTES seg10:0x737d-0x739a seg10:0x6911-0x6921]
  - **The mask.** Ordinal 4 command 0 builds it while ISPACE.DLL DGROUP:0x186 = 0: CreateBitmap(450, 90, 1, 1, NULL) in DGROUP:0x186, selected into the DC DGROUP:0x184, blacked with PatBlt BLACKNESS, then whitened by PatBlt WHITENESS (0x00FF0062) at (45, 0, 46, 90) and (360, 45, 90, 46) and, under WHITE_PEN and WHITE_BRUSH, by the Polygons (180, 89) (269, 89) (269, 0), (112, 89) (179, 89) (179, 0) (157, 0) and (270, 68) (270, 89) (359, 89) (359, 21). Of its five 90 × 90 cells at x = 90k, cell k is white on the starboard side of heading k's axis, heading 0 up and 4 right. [BYTES ISPACE.DLL seg5:0x371a-0x386e]
  - **Windows.** o = 45 − trunc(s/2), and for k = 0 … 4 A[k] = lo16(T1[k]·D) sar 7 and B[k] = lo16(T2[k]·D) sar 7 with T1 = ISPACE.DLL DGROUP:0x1a = {−128, −118, −91, −50, 0} and T2 = DGROUP:0x10 = {0, 50, 91, 118, 128}. Window k starts at (90k − A[k] + o, B[k] + o) of the mask, with width min(A[k] − o + 89, s) and height min(89 − B[k] − o, s) (signed). It puts the sprite's centre at (45 − A[k], 45 + B[k]) of cell k, so the cut line runs D pixels from the axis and the kept side includes a band of D pixels past it. D = 5 gives A = (−5, −5, −4, −2, 0) and B = (0, 1, 3, 4, 5). [BYTES ISPACE.DLL seg5:0x11b3-0x11f4 seg5:0x12e2-0x1321 seg5:0x1494-0x14d3 seg5:0x152d-0x156c seg5:0x16dc-0x171b] [BYTES ISPACE.DLL DGROUP:0x10 DGROUP:0x1a]
  - **Cells.** The switch at seg5:0x12ab maps the heading f to a cell k(f): 0 and 8 → 0; 1, 7, 9 and 15 → 1; 2, 6, 10 and 14 → 2; 3, 5, 11 and 13 → 3; 4 and 12 → 4. [BYTES ISPACE.DLL seg5:0x127b-0x12ce]
  - **The wing's cell** (`flag` ≠ 0; seg5:0x11f6 skips this part for 0): an s × s bitmap compatible with the sheet DC in a new DC, hPal selected when non-zero, blacked with PatBlt BLACKNESS, then the sheet's cell of heading f in row 0, ((g + s)·f + g, g), copied in SRCCOPY. Window k(f) of the mask then goes over it with rop 0x00220326 (DSna, dest AND NOT source) at seg5:0x133e, seg5:0x1372, seg5:0x15b4 or seg5:0x15fd, erasing the side the sheet keeps. [BYTES ISPACE.DLL seg5:0x11f6 seg5:0x11ff-0x1276 seg5:0x124c seg5:0x133e seg5:0x1372 seg5:0x15b4 seg5:0x15fd]
  - **The cut** (always): for k = 0 … 4 window k goes into every heading f with k(f) = k at the cell origin ((g + s)·f + g, g), with rop 0x008800C6 (SRCAND) in all eight blits into the sheet DC. With `cut` ≠ 0, cell k goes unmirrored into heading k, cell 0 mirrored horizontally into 8 and cell 4 vertically into 12, and cells 1 … 3 mirrored horizontally into 8 − k, turned 180° into k + 8 and mirrored vertically into 16 − k. With `cut` = 0, cell k goes turned 180° into heading k, cells 0 and 4 unmirrored into 8 and 12, and cells 1 … 3 mirrored vertically into 8 − k, unmirrored into k + 8 and mirrored horizontally into 16 − k. A mirror is a StretchBlt with that extent negative, the origin at the far edge (x0 + s − 1 or y0 + s − 1), and an equal positive source extent, so nothing scales. [BYTES ISPACE.DLL seg5:0x13ad-0x1488 seg5:0x14d6-0x1521 seg5:0x160a-0x16cb seg5:0x1721-0x1780 seg5:0x140b seg5:0x144d seg5:0x1483 seg5:0x14fe seg5:0x165a seg5:0x168f seg5:0x16cb seg5:0x175c]
  - So one tear leaves row 0 of each heading cell with the far side and the band, and two tears only the band; rows ≥ 1 and the extra column 16 keep their wings. Mono-to-colour blits map mask 1 to the destination DC's background colour and 0 to its text colour, white and black by default, so SRCAND keeps the sheet where the mask is white. [REF Win16 SDK BitBlt]
  - **Return.** With `flag` ≠ 0 it reselects the old bitmap, and the old palette when hPal ≠ 0, deletes its DC and returns the wing's bitmap; otherwise it returns 0xffff, which INSPACE ignores. [BYTES ISPACE.DLL seg5:0x1783-0x17b7]
  - **Oracle.** Every non-black pixel of the 33 × 33 sprite cell of core-0001 after the first tear (heading 2, `cut` 1) lies in the region the cut keeps, and of the cell after the second tear (heading 3) in the region both cuts keep, with s = 33 and D = 5 and the polygon edges rounded to the nearest pixel. Which pixels GDI's Polygon fills on the sloped edges is Wine's rasteriser's in the oracle and is [OPEN]. [ORACLE core-0001]
- **17, the quick renderer:** ISPACE.DLL seg6:0x5538 (pascal, `retf 0x1c`) renders a body graphic one source pixel per destination pixel, rotated to one heading or to all 16, with a colour map of its own; with a DC it draws body frames 1 and 2 at one heading into the extra column 16 of a ship sheet. [BYTES ISPACE.DLL seg6:0x5538 seg6:0x5e72]
  - **Arguments.** hPal [bp+0x20], id [bp+0x1e], lib (far) [bp+0x1a], hdc [bp+0x18], gap [bp+0x16], two words [bp+0x14] and [bp+0x12] that it never reads, the scheme bytes b1 [bp+0x10] and b2 [bp+0xe], the heading [bp+0xc] (−1 for all 16), the destination DC [bp+0xa], the byte b3 [bp+8] and the byte scale [bp+6]. INSPACE's wrapper seg10:0x7328 pushes, through DGROUP:0x3c38, DGROUP:0x920e, its a1, the dword a2, DGROUP:0x13dc, the sign-extended byte 0x63 (99), the two words of a3, the bytes a4 and a5 with whatever high bytes the registers held, a6, a7, the byte a8 and the byte DGROUP:0x9156 (`Size`); its only caller is the shield toggle ([core.md](core.md#the-shield-seg110x4b00)). seg6:0x78ba, ordinal 2 with sel ≠ 0, calls it with heading −1 and DC 0. [BYTES seg10:0x7335-0x7365 seg11:0x4be4-0x4c37] [BYTES ISPACE.DLL seg6:0x5538-0x5e72 seg6:0x78ba]
  - **Iterations.** It renders twice with a DC and once without, and 16 times with heading −1, the only case that renders 16 columns, the iteration index taking the heading. Then the DIB gets 17 columns and 2 rows when b3 = 1 and the body has more than one frame, and only columns 0 … 15 are rendered. [BYTES ISPACE.DLL seg6:0x5573-0x55a2 seg6:0x5695-0x56ad seg6:0x5d74-0x5d8f]
  - **Load and colour map.** It sets ISPACE.DLL DGROUP:0x15a, DGROUP:0x15c and DGROUP:0x188 to 1 and loads the body with seg5:0x1b8e(hPal, id, lib, d, b1, b2, 0), d = 3 when DGROUP:0x1e92[slot] = 0 and 1 otherwise, slot being the index of hPal in DGROUP:0x1cd6[0 … 2], or 3. seg5:0x1b8e clears DGROUP:0x15c after its seg5:0x26a2 on the found-resource path. With DGROUP:0x15c ≠ 0 at depth ≥ 8 and DGROUP:0x1e92[slot] ≠ 1, seg5:0x26a2 fills the word table DGROUP:0x1484[k], k = 0 … 14, from colour-table entry k, R, G and B at +0x2a, +0x29 and +0x28 of +0x28 + 4k: for a scheme byte (b1 for k < 10, b2 above) other than 12, the low byte of seg5:0x64f8(slot, R, G, B, DGROUP:0x147c, DGROUP:0x1480), the nearest colour of ordinal 18 below; for 12, id = seg5:0x66ea(R, G, B), seg5:0x61b2(slot, id) unless an earlier entry has that id, and seg5:0x64f8(slot, R, G, B, id, −1). [BYTES ISPACE.DLL seg6:0x55e8-0x562c seg5:0x1bcb-0x1c04 seg5:0x2a69-0x2bb7]
  - **The cell.** With the body DIB W wide and h high, the gap 99 becomes 5 for an odd h and 6 for an even h, and the destination is the 8-bpp DIB seg5:0x23a4((h + gap)·ncols + gap, (h + gap)·R + gap, 8, hPal), allocated with GlobalAlloc flags 0x42, R being the row count: 1 below 16 columns, else the frame count W/h, or 2 with b3 = 1. With a DC, iteration it reads its source from byte offset trunc(h/2)·(it + 1), body frame it + 1, and starts its column loop at x = 1 when (it + 1)·h is odd. A source nibble of 15, the high nibble for an even x and the low one for an odd x, is skipped. [BYTES ISPACE.DLL seg6:0x5e1b-0x5e30 seg6:0x56c5-0x56ed seg5:0x23c3-0x240d seg6:0x5800-0x5865 seg6:0x5900-0x590a seg6:0x5932-0x597e]
  - **Rotation.** Source pixel (x, y) with nibble v goes to X = ((lo16(C[d]·(c − x)) + lo16(S[d]·(y − c)) + 0x100) sar 9) + c + gap and Y = ((lo16(S[d]·(c − x)) + lo16(C[d]·(c − y)) + 0x100) sar 9) + c + gap, c = trunc(h/2), S and C the tables of ordinal 2 (DGROUP:0x11a, DGROUP:0x13a), d the heading. It is written only when gap ≤ X < h + gap and gap ≤ Y < h + gap (32-bit signed compares), as the low byte at DGROUP:0x1484 + 2v, colour-map entry v. [BYTES ISPACE.DLL seg6:0x5981-0x59dc seg6:0x5a20-0x5a71 seg6:0x58c4-0x58cc seg6:0x5a99-0x5aa3] [BYTES ISPACE.DLL DGROUP:0x11a DGROUP:0x13a]
  - **Gap fill.** At headings 2, 6, 10 and 14 ((byte heading − 0xfe) & 3 = 0) a 0 pixel whose left and right neighbours are both non-zero takes the left value, in place, over h rows from the buffer's memory row 0 (plus the cell's offset in the 16-column case) and columns gap … h + gap − 1. [BYTES ISPACE.DLL seg6:0x5adb-0x5be2]
  - **Output.** After iteration 15, or after each iteration with one column, seg5:0x2080 makes the device bitmap. With a DC it BitBlts the h × h cell from (gap, gap) to (16h + 17·gap, (h + gap)·it + gap) of the DC, SRCCOPY, at scale 1, and otherwise StretchBlts it to those values shifted left by the scale and right by 1, side (h << scale) sar 1. It deletes that bitmap after the blit and still returns its handle, which seg11:0x4b00 ignores. [BYTES ISPACE.DLL seg6:0x5c1e-0x5d38 seg6:0x5d68-0x5d6c seg6:0x5e66]
  - core-0005's shield raise on the TRANSFORMER shows its frame 1 for steps 1–3 and frame 2 for steps 4–6 ([core.md](core.md#the-shield-seg110x4b00)). [ORACLE core-0005]
- **18, flame cells:** loads graphic resource 280 through ISPACE.DLL seg5:0x1b8e and builds a bitmap from it. [BYTES ISPACE.DLL seg6:0x5f4a]
  - **Arguments.** ISPACE.DLL seg6:0x5e76 (`retf 0xc`) reads hPal [bp+0x10], the bytes b1 [bp+0xe] and b2 [bp+0xc], x [bp+0xa], n [bp+8] and y [bp+6]. INSPACE's only wrapper seg10:0x7032 pushes (DGROUP:0x920e, 1, 1, its first argument, 5, its third argument) through DGROUP:0x3c3c, and seg10:0x5c42 calls it as seg10:0x7032(0, 0x10, 0), so x = 0, n = 5 and y = 0. When x ≠ 0 and DGROUP:0x1e9a < 8 the export hands off to ISPACE.DLL seg7:0x8e6. [BYTES ISPACE.DLL seg6:0x5eb8 seg6:0x5edd] [BYTES seg10:0x7041 seg10:0x7051 seg10:0x684b seg10:0x6852 seg10:0x5c79 seg10:0x5c80]
    - The ship builders seg15:0x2a08 and seg15:0x20ca call seg10:0x7032(1, 1, row) with `Size` DGROUP:0x9156 set to 1 around the call, so x = 1, n = 5 and y = row ([shell.md](shell.md#game-start-dialogs), Ship image). Its second argument 1 is below 0x10, so seg10:0x7032 returns ordinal 18's bitmap at once, unmirrored, after seg10:0x6308(−1, −1, bmp, −1) when DGROUP:0x9130 = 0. [BYTES seg15:0x2bd0-0x2bf9 seg10:0x7041-0x7051 seg10:0x7058-0x708f seg10:0x7098-0x70a1]
  - **Load.** With x = 0 it calls seg5:0x1b8e(hPal, 0x118, DGROUP:0x15e, 1, 12, 12, 0) and reads W and H from BITMAPINFOHEADER +4 and +8. With x ≠ 0 at depth ≥ 8 the load is seg5:0x1b8e(hPal, 0x118, DGROUP:0x15f, 0, 4, −1, 0). [BYTES ISPACE.DLL seg6:0x5f2f-0x5f59 seg6:0x5fe3 seg6:0x5fef]
  - **Rows.** The word [bp−0xe2] is 1 when (DGROUP:0x1e92[slot] = 1 or x ≠ 0) and DGROUP:0x1e9a ≥ 8, and 2 otherwise; the output is H·rows/2 pixels high. INSPACE's call (kind 0) gets 2 rows. With 1 row the upper block's offset is 0, so the lower write lands on the same bytes afterwards. [BYTES ISPACE.DLL seg6:0x5fa2 seg6:0x5fc4 seg6:0x6f49 seg6:0x6f56 seg6:0x709f seg6:0x70ac]
  - **Rotation.** For d = 0 … n − 1, memory row r = 0 … W − 1 and column c = 0 … H − 1, the source nibble v of (c, r) is the high nibble for an even c and the low one for an odd c, with the source stride (W + 1)/2 rounded up to 4 bytes. A non-zero v goes to X = q((r − c0)·T1[d] + (c0 − c)·T2[d]) + offx[d] + c0 and Y = q((c0 − r)·T2[d] + (c0 − c)·T1[d]) + offy[d] + c0, with c0 = H/2. [BYTES ISPACE.DLL seg6:0x61b3 seg6:0x61be seg6:0x6203 seg6:0x6371]
    - The products are 16-bit `imul`. q(A) adds ±0x100 by the sign of A and divides by 512 with truncation (`cdq; and dh, 1; add; sar 9`), which rounds half away from zero. [BYTES ISPACE.DLL seg6:0x61be seg6:0x6203]
    - T1 = ISPACE.DLL DGROUP:0xf6 starts {0, 196, 362, 473, 512} and T2 = DGROUP:0x108 starts {−512, −473, −362, −196, 0}. The offsets (offx, offy) are stack words set at entry to (0, 0), (−1, 2), (1, 1), (1, −1) and (0, −1) for d = 0 … 4. [BYTES ISPACE.DLL DGROUP:0xf6] [BYTES ISPACE.DLL DGROUP:0x108] [BYTES ISPACE.DLL seg6:0x5e86 seg6:0x5eb4]
    - A pixel lands only when 0 ≤ X < W and 0 ≤ Y < H, at Y·stride + X + H·d of an 8-bpp W·n × H buffer, stride W·n rounded up to 4. Later writes overwrite earlier ones. [BYTES ISPACE.DLL seg6:0x6275 seg6:0x62b1]
  - **Gap fill.** Over rows 1 … H − 2 and columns 1 … H·n − 2, left to right and in place, a 0 pixel whose left and right neighbours are both non-zero takes the left value. The pass crosses the direction-cell borders. [BYTES ISPACE.DLL seg6:0x638c seg6:0x6411]
  - **x ≠ 0.** After the rotation and the gap fill, x ≠ 0 goes to seg6:0x641c instead of the 2 × 2 average at seg6:0x6ce5. What seg6:0x641c builds (through seg5:0x23a4, with the DGROUP:0x1ea6 tests in seg5:0x2d88, seg5:0x2dba and seg5:0x4ea8) is [OPEN]: it is the one RE gap left for the launch ship's flame. [BYTES ISPACE.DLL seg6:0x6413-0x6432 seg6:0x6ce5-0x6d27]
  - **2×2 average.** With x = 0, each 2×2 block becomes one pixel of a 24-bit (H·n/2) × (H/2) buffer (DGROUP:0xd54, handle DGROUP:0x1c7a, rows 3·H·n/2 bytes with no padding): each channel is (sum of the four colours) `sar 2`. The colours are the entries at the far pointer DGROUP:0x1178 + 4, the picture's own table, not the slot's DGROUP:0x116c entry, so index 0 averages in as black. [BYTES ISPACE.DLL seg6:0x6413 seg6:0x6ce5 seg6:0x6e3d seg6:0x6f28]
  - **Upper rows.** At DGROUP:0x1e9a ≥ 8 with DGROUP:0x1e92[slot] ≠ 1, a pixel whose bytes 0, 1 and 2 are all ≤ 0x32 (unsigned) becomes 0, and any other becomes the low byte of seg5:0x64f8(slot, b0, b1, b2, 1, −1) (cdecl). It is stored at x + [bp−0xea], which starts at stride·H/2. A kind-1 palette takes seg5:0x4e96(slot, b0, b1, b2, 2) instead. [BYTES ISPACE.DLL seg6:0x7079 seg6:0x708b seg6:0x7097 seg6:0x71c1 seg6:0x77a3 seg6:0x7806]
  - **Lower rows.** Scheme 1's ramp record is the word pair lo (DGROUP:0x1398) and hi (DGROUP:0x139a) at 4·(19·mode + DGROUP:0x1dec[25·mode]), and scheme 0's the pair at 4·(19·mode + DGROUP:0x1dea[25·mode]). lo1 and lo0 are trunc(lo/4) of the two records, and span1 and span0 are trunc((hi − lo)/4). The lower value is 0 for v = 0 and otherwise ((v − lo1)·span0)/span1 + lo0, the product kept to 16 bits by `cdq` after the `imul`. It is stored at x + [bp−0xee], which starts at 0. [BYTES ISPACE.DLL seg6:0x700d seg6:0x7075 seg6:0x71c4 seg6:0x71ec seg6:0x76bb seg6:0x7712 seg6:0x771e]
  - **Nearest colour.** In palette mode 2, seg5:0x64f8 returns 0: seg5:0x6512 is `xor al, al` and ordinal 18 clears AH. Otherwise each of its two scheme arguments is looked up in DGROUP:0x1dea[mode·0x19 + s], and a value of −1 is skipped, so ordinal 18's (1, −1) scans scheme 1 only. The scan runs from byte offset lo to hi inclusive in steps of 4 over the palette at DGROUP:0x1168, with distance |Δr| + |Δg| + |Δb| and an initial best of 1000. A strictly smaller distance becomes the best and goes to DGROUP:0x1a6, and the scan returns DGROUP:0x1a6 >> 2 at the first distance below 14 or at its end. With no entry scanned, DGROUP:0x1a6 keeps its last value. [BYTES ISPACE.DLL seg5:0x64f8 seg5:0x6512 seg6:0x71a8 seg5:0x6661 seg5:0x666c]
  - **Mirror.** seg10:0x7032 copies ordinal 18's 5 directions into a 16f × 2f bitmap through the StretchBlt helper seg10:0x9962 ([shell.md](shell.md#intro-and-title-screen)): first the 5 cells × 2 rows unflipped, then for each row r: k = 0 to x 8f, w f, y (r + 1)f − 1, h −f; k = 4 to x 13f − 1, w −f, h f; k = 1 … 3 to (8 − k)f with h −f, to (k + 9)f − 1 with w −f and h −f, and to (17 − k)f − 1 with w −f. It returns early when its [bp+8] < 0x10. It then calls seg10:0x6308(−1, −1, bmp, −1), which returns the bitmap unchanged when DGROUP:0x9156 = 1 and [bp+0xc] ≠ 2. [BYTES seg10:0x70a4 seg10:0x70e0 seg10:0x70f1 seg10:0x72a7 seg10:0x707f seg10:0x708f seg10:0x632d seg10:0x633d]
- **24, registration records and CD-drive check:** ISPACE.DLL seg10:0x48d2 is pascal (a far, b far, cmd) and ends with `retf 0xa`. It uppercases a[0] and b[0] when they are a–z and switches on cmd through the 22-entry table at ISPACE.DLL seg10:0x4ae5; a cmd above 21 returns cmd. The records it reads and writes are in [formats.md](formats.md#resources-rewritten-in-place). [BYTES ISPACE.DLL seg10:0x48d2 seg10:0x48df seg10:0x4ae0 seg10:0x4ae5 seg10:0x4b17]

  | cmd | Action |
  |---|---|
  | 0 | seg10:0x5612(a, 5), then the install-record writer seg10:0x4b1a(b, 0) |
  | 1 | seg10:0x5416(a, b): the install-set check |
  | 3 | seg10:0x58ba |
  | 11 | seg10:0x4b1a(b, 0) |
  | 13 | seg10:0x5612(a, 8), then seg10:0x4b1a(b, 1) |
  | 2, 17 | the record check seg10:0x4f9c(b, 0) or (b, 1) |
  | 9 | seg10:0x4c68(a, 1, b, 0, 0): scramble and write the name record #5000 143 |
  | 10 | seg10:0x4c68(a, 0, b, 0, 0): read and descramble it |
  | 20 | seg10:0x62f0(a[0] − 'A'), the drive type |
  | 21 | the CD check |
  | 14, 19 | nothing; AX keeps the offset of b |

  [BYTES ISPACE.DLL seg10:0x490b seg10:0x4933 seg10:0x4a6b seg10:0x4a7a seg10:0x4a7e seg10:0x4a99 seg10:0x4a12 seg10:0x49bf seg10:0x4b11]
  - INSPACE issues commands 0x15 and 2 from seg10:0x885e and 10 from seg10:0x946a ([shell.md](shell.md#intro-and-title-screen)). INSTALL.EXE issues 1 and 3 during its validation and 9 and 0 after personalization ([install.md](install.md)). [BYTES seg10:0x88f5 seg10:0x8983 seg10:0x9482] [BYTES INSTALL.EXE seg2:0x45cb seg2:0x43a4 seg2:0x4433]
  - **Command 1** (seg10:0x5416(a, b), reached from case 1 at seg10:0x4a59) reads the source INSTALL.EXE's #5500 120 and #5500 110 ([formats.md](formats.md#resources-rewritten-in-place)). It copies the string at 120 + 0xa (or "") to b and the string at 110 + 4 (or "") to a, and returns flags. Bit 3 is set only together with bit 0, when changing to the recorded drive (seg3:0x466 at seg10:0x55e7) fails. [BYTES ISPACE.DLL seg10:0x4a59 seg10:0x5416 seg10:0x546c seg10:0x558a seg10:0x55e7]
  - **Media writer.** seg10:0x5612(path, mode) is called by commands 0 (mode 5), 4–8 (mode = cmd), 12 (4), 13 (8), 15 (0xe) and 18 (0x13). It returns 0 at once when path[0] − '@' > 2 unsigned, that is for any drive other than A: or B:, and 1 without acting when GetWinFlags has WF_WINNT or ISPACE.DLL DGROUP:0x1ac = 0. Otherwise it issues int 21h AX = 440Dh through seg10:0x4602, which writes a volume label or media ID and no file. Command 0 ignores its result. [BYTES ISPACE.DLL seg10:0x5628 seg10:0x562e seg10:0x5638 seg10:0x564a seg10:0x568c]
  - Command 3 (seg10:0x58ba) and the rest of commands 4–8, 12, 15, 16 and 18 are [OPEN]. [BYTES ISPACE.DLL seg10:0x58ba]
  - **Command 21 (0x15)** takes drive = a[0] − 'A' and t = seg10:0x62f0(drive). seg10:0x62f0 returns 0 for a drive above 25 and otherwise maps GetDriveType: 2 (removable) to 1 or 5, 3 (fixed) to 2 or 6, 4 (remote) to 4 when seg10:0x628e succeeds, else to 7 when seg10:0x44cc(drive + 1) returns 1, else to 3, and anything else to 0. For t = 4 or 7 the command copies `A:\*.*` (ISPACE.DLL DGROUP:0x4d1) to DGROUP:0x1f96, adds the drive to its first byte and runs the volume-label find-first seg3:0x4c2(path, attribute 8, DGROUP:0x14f4). A result of 0 clears the byte DGROUP:0x1519 and returns 0; every other case returns 1. The label text is not compared, so the command answers only 0 or 1. [BYTES ISPACE.DLL seg10:0x49bf seg10:0x49cd seg10:0x49d2 seg10:0x49e4 seg10:0x49f8 seg10:0x4a04 seg10:0x4a0c seg10:0x62f0]
    - seg10:0x628e(d), d 0-based, is a CD-ROM test. Under WF_WINNT it returns 1 exactly when seg10:0x44cc(d + 1) returns 1; otherwise it issues int 2Fh AX = 150Bh, CX = d (the MSCDEX drive check) and returns 1 when BX = 0xADAD and AX ≠ 0. seg10:0x44cc(d), d 1-based, calls _dos_getdiskfree(d, DGROUP:0x14ec) and returns 0 when that fails, 1 for 0xFFFF total clusters, 0 available, 1 sector per cluster and 0x800 bytes per sector, and otherwise total × sectors × bytes / 1024. Only command 0x15 uses them; the New Game DRIVE list shares only seg3:0x4c2, the DTA DGROUP:0x14f4 and the path buffer DGROUP:0x1f96 with it ([shell.md](shell.md#game-start-dialogs)). [BYTES ISPACE.DLL seg10:0x628e seg10:0x62ab seg10:0x62b6 seg10:0x62d5 seg10:0x62d7 seg10:0x44cc seg10:0x44e1 seg10:0x4510 seg10:0x4520 seg10:0x454e]
  - **Command 2** (seg10:0x4f9c(b, 0)) builds the path from INSPACE.INI [Inner Space] `LocalPath`, with `\` added when missing, plus "INSPACE.EXE", and reads the 10 bytes of #5500 110 through seg10:0x4666 into a GMEM_ZEROINIT block: D = dword +0, drive = word +4. With V = `vidsp` and P = `PDev` it returns 2 when P − V < 0 and 3 when D = 0. Otherwise it takes t = seg10:0x4440(drive): t ≠ 0 returns 0 when t = D and 1000 otherwise; t = 0 returns 1 when P = V, 0 when P − V = (D & 0xFFFF) mod 653 + 654 (seg10:0x51b6, unsigned division, which reads both INI values again) and 1000 otherwise. [BYTES ISPACE.DLL seg10:0x4f9c seg10:0x5039 seg10:0x5042 seg10:0x5050 seg10:0x5107 seg10:0x5118 seg10:0x512f seg10:0x513c seg10:0x5157 seg10:0x5168 seg10:0x517e seg10:0x518b seg10:0x5243 seg10:0x5252] [ORACLE install-0001]
  - **Serial.** seg10:0x4440(drive) returns 0 when GetWinFlags has WF_WINNT (0x4000). Otherwise seg10:0x4568 issues a real-mode int 21h AX = 440Dh, BX = drive, CX = 0866h (get media ID) into a 25-byte buffer, and seg10:0x4440 returns the buffer's dword at +2, the volume serial, or 0 when the call fails. [BYTES ISPACE.DLL seg10:0x444d seg10:0x4452 seg10:0x4457 seg10:0x4482 seg10:0x4498 seg10:0x457b seg10:0x459d seg10:0x45a9 seg10:0x45bc]
  - Under Wine GetWinFlags reports WF_WINNT in the installer and in the game, so the media-ID call never runs, the install record's D is random and command 2 takes the INI branch through seg10:0x51b6. [BYTES ISPACE.DLL seg10:0x4452 seg10:0x4457 seg10:0x513c seg10:0x517e] [ORACLE install-0001] WOW on the Windows NT family sets WF_WINNT as well, so that branch is the one a port reproduces. [DESIGN]
- **29, collision response:** works on positions and velocities through pointers and uses ISPACE.DLL seg2:0x850, an integer approximation of √(a² + b²). [BYTES ISPACE.DLL seg2:0x3c] [BYTES ISPACE.DLL seg2:0x850]
  - **Parameters.** The wrapper seg10:0x7dd4 forwards 12 dwords unchanged and pops 0x30 bytes. The collision response seg8:0x546c (wrapper calls at seg8:0x57db and seg8:0x5a10) passes, in push order (Ghidra's param_14 … param_1): &B.vx (DGROUP:0x52dc), &B.vy (DGROUP:0x52de), &A.vx (DGROUP:0x52e0), &A.vy (DGROUP:0x52e2), &B.x (DGROUP:0x52e8), &B.y (DGROUP:0x52ea), &A.x (DGROUP:0x52e4), &A.y (DGROUP:0x52e6), B's and A's extents, B's and A's masses, &dB (DGROUP:0x9436, B's damage) and &dA (DGROUP:0x9438, A's damage). A and B are the two parties of seg8:0x6afa ([core.md](core.md#pair-test-seg80x6afa)). [BYTES seg8:0x57a3 seg8:0x57db] [BYTES seg10:0x7dde seg10:0x7e0a seg10:0x7e0e seg10:0x7e18]
  - **Frame.** Ordinal 29 is Pascal far with `retf 0x30`. The last argument pushed, &dA, lies at [bp+6], so from [bp+6] up the arguments are &dA, &dB, mA, mB, eA, eB, &A.y, &A.x, &B.y, &B.x, &A.vy, &A.vx, &B.vy and &B.vx, each pointer a far one. The extents arrive as (extent >> s) + 1 ([core.md](core.md#response-seg80x546c), step 5). Every 16-bit value is signed. [BYTES ISPACE.DLL seg2:0x40 seg2:0x7fe] [BYTES seg8:0x57a3 seg8:0x57c3 seg8:0x57cf seg8:0x57d3 seg8:0x57d7 seg8:0x57db]
  - **Helpers.** Ordinal 29 calls these helpers. [BYTES ISPACE.DLL seg2:0x3c]
    - ISPACE.DLL seg2:0x802 is abs16 (−32768 stays −32768) and ISPACE.DLL seg2:0x824 abs32 on DX:AX. [BYTES ISPACE.DLL seg2:0x80c seg2:0x81a seg2:0x82e seg2:0x842]
    - ISPACE.DLL seg3:0xfe returns the low 32 bits of the product of its two dword arguments, and ISPACE.DLL seg3:0x130 divides its last-pushed dword by its first-pushed one, signed, truncating toward zero; both end in `retf 8`. [BYTES ISPACE.DLL seg3:0xfe seg3:0x114 seg3:0x12d seg3:0x130 seg3:0x13f seg3:0x157 seg3:0x1b9 seg3:0x1c7]
    - ISPACE.DLL seg2:0x850(a, b) returns 1 when g = 0 and otherwise (ISPACE.DLL seg3:0x130(a² + b², g) + g) >> 1, with g = max(|a|, |b|) + (min(|a|, |b|) >> 1), the squares and the sum taken as their low 32 bits and the shifts arithmetic. Ordinal 29 keeps only AX. [BYTES ISPACE.DLL seg2:0x885 seg2:0x891 seg2:0x89d seg2:0x8b8 seg2:0x8ca seg2:0x8df seg2:0x8ea seg2:0x8f5 seg2:0x8fb]
  - **The sequence.** All products marked 16-bit keep the low 16 bits (`imul r, r, imm`), "/2" on a word is the truncating `cdq; sub; sar` idiom, and a 32-bit quotient added to a word adds its low word. [BYTES ISPACE.DLL seg2:0x3c]
    1. **Offsets.** h = eB/2 − eA/2, each half truncated toward zero; DX = 10·(h − A.x + B.x) and DY = 10·(h − A.y + B.y), 16-bit, so d runs from A's centre to B's in tenths of a pixel; R = 5·(eA + eB) + 18; DVX = 10·(B.vx − A.vx), DVY = 10·(B.vy − A.vy); D = ISPACE.DLL seg2:0x850(DX, DY). [BYTES ISPACE.DLL seg2:0x5f seg2:0x71 seg2:0x81 seg2:0x93 seg2:0x9f seg2:0xa2 seg2:0xb4 seg2:0xc6 seg2:0xd9]
    2. **Slow contact.** When |DVX| ≤ 40 and |DVY| ≤ 40 it sets B.vx = A.vx − (5·DX)/D and B.vy = A.vy − (5·DY)/D (16-bit `idiv`), so B moves at about 5 units toward A, and recomputes DVX and DVY. This branch writes no position. [BYTES ISPACE.DLL seg2:0xea seg2:0xed seg2:0xf7 seg2:0xfa seg2:0xfc seg2:0x101 seg2:0x10a seg2:0x10f seg2:0x125 seg2:0x137 seg2:0x149]
    3. **The cosine test.** c = ISPACE.DLL seg3:0x130(100·(DX·DVX + DY·DVY), V·D), with V = ISPACE.DLL seg2:0x850(DVX, DVY), the dot product and 100× its low 32 bits, and V·D a 16 × 16 → 32 signed `imul`. Only the low word of c is tested: (int16)c > 0 is the separating branch. [BYTES ISPACE.DLL seg2:0x160 seg2:0x181 seg2:0x186 seg2:0x189 seg2:0x199 seg2:0x1a2 seg2:0x1ad seg2:0x1b4 seg2:0x1b9 seg2:0x1bb]
    4. **Separating.** It rewrites B.vx, B.vy, A.vx and A.vy in that order: v·2 when |v| < 3, (4v)/3 when |v| < 7, (7v)/6 when |v| < 11, else (11v)/10, 16-bit products and signed 16-bit `idiv`. It returns 0 and writes neither damage word. [BYTES ISPACE.DLL seg2:0x1c0 seg2:0x1d3 seg2:0x1ee seg2:0x209 seg2:0x215 seg2:0x21d seg2:0x222 seg2:0x284 seg2:0x2e6 seg2:0x348 seg2:0x34a]
    5. **Direction.** Otherwise WX = (1000·DVX)/V and WY = (1000·DVY)/V, signed 32-bit quotients. [BYTES ISPACE.DLL seg2:0x35b seg2:0x360 seg2:0x369 seg2:0x376 seg2:0x379 seg2:0x37e]
    6. **Contact time.** TY = (1000·(DY + R))/max(1, |WY|) when DVY > 0 and (1000·(R − DY))/max(1, |WY|) when DVY ≤ 0, the sum 16-bit; TX likewise from DX, DVX and WX. T = TX when |TY| > |TX| (signed 32-bit compare), else TY, so ties keep TY. [BYTES ISPACE.DLL seg2:0x389 seg2:0x38d seg2:0x3a3 seg2:0x3c1 seg2:0x3f8 seg2:0x3fe seg2:0x402 seg2:0x40d seg2:0x411 seg2:0x42b seg2:0x449 seg2:0x484 seg2:0x48a seg2:0x48e seg2:0x4a0 seg2:0x4b1 seg2:0x4b7 seg2:0x4b9 seg2:0x4bb seg2:0x4bf seg2:0x4c1 seg2:0x4c9]
    7. **The step moves B only:** B.x += (WX·T)/(−10000) and B.y += (WY·T)/(−10000), back along the relative velocity, 32-bit multiply and signed divide. No instruction writes A's position. [BYTES ISPACE.DLL seg2:0x4d5 seg2:0x4d7 seg2:0x4e2 seg2:0x4e9 seg2:0x4f1 seg2:0x505 seg2:0x50c seg2:0x514]
    8. **Normal.** From B's moved position it recomputes DX and DY and sets NX = (−DX·1000)/D2 and NY = (−DY·1000)/D2 with D2 = ISPACE.DLL seg2:0x850(DX, DY), the negation a 16-bit `neg` before the 16 × 16 multiply; n points from B's centre to A's, × 1000. [BYTES ISPACE.DLL seg2:0x53c seg2:0x55c seg2:0x56f seg2:0x580 seg2:0x588 seg2:0x58c seg2:0x59f seg2:0x5a7 seg2:0x5ab]
    9. **Normal components.** uB = (NY·B.vy)/1000 + (NX·B.vx)/1000 and uA = (NY·A.vy)/1000 + (NX·A.vx)/1000, each quotient truncated on its own, the sum 16-bit. [BYTES ISPACE.DLL seg2:0x5ca seg2:0x5d1 seg2:0x5ef seg2:0x5f6 seg2:0x5fb seg2:0x5fe seg2:0x61a seg2:0x621 seg2:0x642 seg2:0x649 seg2:0x64e seg2:0x651]
    10. **Strip.** B.vx += (uB·NX)/(−1000), B.vy += (uB·NY)/(−1000), A.vx += (uA·NX)/(−1000), A.vy += (uA·NY)/(−1000), in that order. [BYTES ISPACE.DLL seg2:0x654 seg2:0x656 seg2:0x674 seg2:0x69d seg2:0x6c6 seg2:0x6e9]
    11. **Exchange.** vA' = ((mA − mB)·uA + 2·(uB·mB))/(mA + mB), the masses sign-extended, the sum and difference 32-bit and the divide signed; vB' = vA' − uB + uA, 16-bit. [BYTES ISPACE.DLL seg2:0x4b seg2:0x55 seg2:0x545 seg2:0x548 seg2:0x6ec seg2:0x6fa seg2:0x6fd seg2:0x702 seg2:0x717 seg2:0x71c seg2:0x71e seg2:0x726 seg2:0x72d seg2:0x730]
    12. **Restore.** B.vx += (vB'·NX)/1000, B.vy += (vB'·NY)/1000, A.vx += (vA'·NX)/1000, A.vy += (vA'·NY)/1000. The two truncations of steps 10 and 12 stay separate. [BYTES ISPACE.DLL seg2:0x733 seg2:0x735 seg2:0x75a seg2:0x77d seg2:0x7a5 seg2:0x7c8]
    13. **Damage.** It writes dB = |vB' − uB|/2 through [bp+0xa] first, then dA = |vA' − uA|/2 through [bp+6], and returns 1. [BYTES ISPACE.DLL seg2:0x7cb seg2:0x7d0 seg2:0x7d7 seg2:0x7dc seg2:0x7df seg2:0x7e4 seg2:0x7eb seg2:0x7f0 seg2:0x7f3]
  - **No state.** Ordinal 29 calls only ISPACE.DLL seg2:0x802, ISPACE.DLL seg2:0x824, ISPACE.DLL seg2:0x850, ISPACE.DLL seg3:0xfe and ISPACE.DLL seg3:0x130, references no DGROUP word and draws no `rand()`. [BYTES ISPACE.DLL seg2:0x3c]
  - **Example.** mA 1400, mB 160, eA 22, eB 12, A at (100, 100) with velocity (2, 0), B at (120, 105) with velocity (−6, 0): it returns 1 with A's velocity (0, 0), B's (8, 0), B at (123, 105), dB 7 and dA 1. [BYTES ISPACE.DLL seg2:0x3c]
- **32, scene renderer:** ISPACE.DLL seg8:0x0 is pascal with 17 argument words (`retf 0x22`). INSPACE's wrapper seg10:0x9526 passes hdc DGROUP:0x13dc and hPal DGROUP:0x920e; the desk scene (seg15:0xda9) passes the out pointer DGROUP:0x3cc0, the out handle DGROUP:0x92a6, id 100, W = DGROUP:0x90ea and H = DGROUP:0x10. Ordinal 32 loads IGRAPHIC.DLL #6600 <id> through seg8:0x5b76 ([formats.md](formats.md#igraphicdll-6600)), draws into its own CreateCompatibleBitmap(hdc, W, H), cleared with PatBlt BLACKNESS, and returns that bitmap, which INSPACE stores in DGROUP:0x9294. Scene 100 is the desk ([shell.md](shell.md#game-start-dialogs)). [BYTES ISPACE.DLL seg8:0x0 seg8:0x44 seg8:0x2d0 seg8:0x31b seg8:0x36b] [BYTES seg10:0x9530 seg10:0x955d seg15:0xda9 seg15:0xdb1]
  - **Calls.** Every call first runs seg8:0x5c86, the device texts ([below](#ordinal-notes), Device texts), then seg8:0xa36 (the solver and the ramps) and seg8:0x1b66, and sets SetStretchBltMode(DGROUP:0x1c66, COLORONCOLOR) before the BLACKNESS PatBlt. The landing scene seg15:0x302e passes id 105 with W = DGROUP:0x90ea, H = DGROUP:0x10, both override words 0 and Z delta 0 ([shell.md](shell.md#the-landing-scene)). [BYTES ISPACE.DLL seg8:0x23b seg8:0x2b0 seg8:0x302 seg8:0x31b] [BYTES seg15:0x31e0-0x320b seg10:0x9530-0x955d]
  - **Colours.** The header holds up to six colours: colour i is the three words at +6i, its dark colour the three at +0x2c + 6i and its divisor the word at +0x26 + 2i, for i below the count word +0x24. For i ≥ 3 the divisor overlaps dark colour 0: scene 105, with four colours, divides colour 3 by dark colour 0's red, 8. seg8:0xa36 allocates, for each colour, trunc((colour[peak] − dark[peak]) / divisor) shades through palette command 6 (seg5:0x3dee): 55, 31 and 12 for scene 100. It keeps the first index in ISPACE.DLL DGROUP:0x1c4c[i] and the last in DGROUP:0x1c56[i]. [BYTES ISPACE.DLL seg8:0xa36 seg8:0x14ac seg8:0x14bf seg8:0x1468 seg8:0x1475 seg8:0x14d7 seg8:0x1537-0x1548 seg8:0x157d] [BYTES IGRAPHIC.DLL 6600 105]
    - The peak channel starts from a best of 0xffff and takes channel j only when colour[j] is greater, signed (`jle` skips), so the first maximal channel wins, red before green before blue; it goes to DGROUP:0x1c42[i], which starts at 0. [BYTES ISPACE.DLL seg8:0x14e2-0x151d]
  - **Level.** A record's level is L = trunc(lo16(colour[col][peak] · sext8(brightness)) / 50): the brightness byte +0x20 is sign-extended by CBW before the 16 × 16 `imul`, CWD replaces the product's high word, and `idiv` 50 truncates. Type 3 computes it the same way. A brightness of 128 or more is negative: scene 105's records 2 and 4 (colour 0, white, brightness 240 = −16) get L = 255·(−16)/50 = −81. [BYTES ISPACE.DLL seg8:0x171c-0x1721 seg8:0x1749-0x1754 seg8:0x18ba-0x18f2] [BYTES IGRAPHIC.DLL 6600 105]
  - **Draw loop.** seg8:0x1afb visits records 1 … n − 1 in index order and skips a record whose colour and slot are both negative. Type 1 is the box seg8:0x28de, 2 the line seg8:0x5470, 3 the cylinder seg8:0x3874, 4 seg8:0x50ec and 5 seg8:0x4206 ([formats.md](formats.md#igraphicdll-6600)). The ordinal-32 tree draws with PatBlt, CreateSolidBrush, CreatePatternBrush, CreatePen, MoveTo/LineTo, CreateFont and TextOut; in seg8 SetPixel appears only in export 35 (seg8:0x768) and StretchBlt only in export 33. [BYTES ISPACE.DLL seg8:0x1afb seg8:0x1b31 seg8:0x1b38 seg8:0x1b54 seg8:0x28de seg8:0x5978 seg8:0x34d1 seg8:0x34ef seg8:0x3503 seg8:0x768]
    - **A type-1 record's text** is word +0x19: above 1 a LoadString of that id (strings 1950–1957 in scene 105); −13, −12, −11 and −10 lstrcpy the device texts DGROUP:0xd1c (the CPU), DGROUP:0x1b34 (the video card), DGROUP:0x1b8e (the sound card) and DGROUP:0x1be8 (the network card) into the local text buffer [bp−0x30]. [BYTES ISPACE.DLL seg8:0x1612-0x1699 seg8:0x1b3b-0x1b54]
    - There is no depth sort. seg8:0x1b66 sets ISPACE.DLL DGROUP:0x1a3a[i] = i for every i below the record count DGROUP:0x1c6e and zeroes a local array; its bubble sort through the comparator seg8:0x1c14 (seg8:0x1baa–0x1c0a) is unreachable, and the draw loop starts at i = 1. [BYTES ISPACE.DLL seg8:0x1b7c seg8:0x1b82 seg8:0x1b9e seg8:0x1baa seg8:0x1c14 seg8:0x15fb seg8:0x1afb]
  - **Output slots.** After a record with slot s ≥ 0, seg8:0x15ec writes its left, top, right and bottom + 1 (ISPACE.DLL DGROUP:0xd30–0xd36) at out + 8s. seg8:0xa36 first GlobalReAllocs the out block (handle ISPACE.DLL DGROUP:0x1a36) to (max slot + 1) × 8 bytes, 40 for scene 100; INSPACE allocated 8. [BYTES ISPACE.DLL seg8:0x15ec seg8:0x15a5 seg8:0x1832] [BYTES seg15:0xd44]
  - **Conditions.** seg8:0x1641 maps a type-1 record's condition v to header byte 0x48 − v and draws the record when that byte is 1 and ISPACE.DLL DGROUP:0x22a8 = 1, 2 and DGROUP:0x1c70 > 3, 3 and DGROUP:0x22aa ≠ 0, 4 and DGROUP:0x1c70 < 4, or 5 and DGROUP:0x22ab ≠ 0; any other value never draws. seg8:0x5c86 sets DGROUP:0x22aa = 1 only when waveOutGetNumDevs > 0 and device 0's dwSupport lacks WAVECAPS_SYNC (0x10), and DGROUP:0x22ab = 1 when device 0 has more than one channel. Line records never test the condition (seg8:0x1a58). In scene 100 the speaker boxes 36–39 are conditional, the cables 32–35 always draw and record 2 never draws; the newgame-0002 desk shows the cables rising behind the monitor and no speakers. [BYTES ISPACE.DLL seg8:0x1641 seg8:0x169b seg8:0x1791 seg8:0x179e seg8:0x17a8 seg8:0x17af seg8:0x5c86 seg8:0x5dd5 seg8:0x5dfe seg8:0x5e0a seg8:0x1a58 seg8:0x1b31] [ORACLE newgame-0002]
  - **Projection constants.** seg8:0x0 takes W = ISPACE.DLL DGROUP:0xd18 and H = DGROUP:0xd1a and computes, with the long multiply seg3:0xfe and the signed long divide seg3:0x130, which truncate toward zero: [BYTES ISPACE.DLL seg8:0x1b seg8:0xd0 seg8:0x11b seg8:0x162 seg8:0x18c seg8:0x1f5 seg8:0x254 seg8:0x27f seg3:0xfe seg3:0x130]
    - d28 = (H << 2)/3 (DGROUP:0xd28);
    - d2c = header dword +0x5c × W/1000 when mode byte +0x50 is 6, × H/1000 when it is 7, its low word when it is 8 (DGROUP:0xd2c), and d2e the same from +0x60 and mode +0x51 (DGROUP:0xd2e). Any other mode jumps past the store, so DGROUP:0xd2c (or 0xd2e) keeps the previous call's value; the store at seg8:0x114 is the only writer of DGROUP:0xd2c, read at seg8:0x260 and seg8:0x1e8d. All five scenes use modes 6 and 7. [BYTES ISPACE.DLL seg8:0xd0-0x117 seg8:0x11b-0x162] [BYTES IGRAPHIC.DLL 6600];
    - d4c = header +0x64 × d28/1000 (DGROUP:0xd4c) and c6c = header +0x68 × H/1000 (DGROUP:0x1c6c);
    - d48 = (c6c − d2e) × 2000/d28 (DGROUP:0xd48) and d44 = (c6c − d2e) × 1000/((d28 − W)/2 + d2c) (DGROUP:0xd44), where a zero divisor or a zero result becomes 1.
    - Scene 100 holds +0x5c = 500 (mode 6), +0x60 = 217 (mode 7), +0x64 = 1000 and +0x68 = 0, so at 1024×768 d28 = 1024, d2c = 512, d2e = 166, d4c = 1024, c6c = 0, d48 = −324 and d44 = −324. The desk call passes 0 for both override words, so the header keeps its values. [BYTES IGRAPHIC.DLL 6600 100] [BYTES seg15:0xcbf seg15:0xcc2 seg15:0xd7f]
  - **Box projection.** seg8:0x28de takes X (+1), Y (+3), SY (+9), SX (+7), Z (+5) and SZ (+0xb) of the record: Y is depth, Z height (positive upward) and X the box centre. With s = d4c × d28/(Y × d28/1000 + d4c) and Yb = s × d48/2000 + d2e, the front face has centre x = (c6c − Yb) × 1000/d44 + X × s/1000 + (W − d28)/2, left = centre − (SX × s/1000)/2, top = Yb − SZ × s/1000 − Z × s/1000, width SX × s/1000 and height SZ × s/1000. The back face uses Y + SY in the same formulas. Each face's right edge is centre + trunc(SX′/2) ([bp−0x36] front, [bp−0x3a] back), which differs from left + SX′ by 1 for an odd SX′; only the first SetRect uses left + SX′. For scene 100 the vanishing point is (W/2, d2e). [BYTES ISPACE.DLL seg8:0x2920 seg8:0x2966 seg8:0x298b seg8:0x2a34 seg8:0x2a6f seg8:0x2a72-0x2a8f seg8:0x2aaa seg8:0x2ac5 seg8:0x2c0f-0x2c27]
  - **Layout solver.** seg8:0xa36 resolves the record fields of [formats.md](formats.md#igraphicdll-6600) in passes over records 1 … n − 1 until a pass resolves nothing; record 0 starts resolved. [BYTES ISPACE.DLL seg8:0xa36 seg8:0xa45 seg8:0x1455]
    - Phase 1 runs for a record of type 1–5 once its parent (+0x1b) is resolved, and for type 2 also the second parent (+0x1c). Per axis k, position code 0 takes ref = the parent's size[k], code 5 record 0's SX and codes 1–4 the parent's word at +5 + 2·code (SX, SY, SZ, the parent's +0xd); codes 6 and above set no ref. When ref ≠ −1, pos[k] = pos[k] × ref/1000 + the parent's pos[k]; then k = 0 subtracts the parent's SX/2 and k = 2 adds the parent's SZ. [BYTES ISPACE.DLL seg8:0xa57 seg8:0xa60 seg8:0xa76 seg8:0xa93 seg8:0xa9a seg8:0xb00 seg8:0xd92 seg8:0x13fa]
    - Sizes of types 1, 3, 4 and 5: code 0 takes the parent's SX for every k, code 4 with k > 0 the record's own SX, code 5 record 0's SX and any other code below 6 the parent's word at +5 + 2·code; then size[k] = size[k] × ref/1000. [BYTES ISPACE.DLL seg8:0xb5d seg8:0xc41]
    - A line's end point (type 2) is resolved against the second parent with its code at +0x13 + 2k: code 0 takes the second parent's size[k], code 5 record 0's SX and every other code, 6 and above included, the second parent's word at +5 + 2·code. There is no −1 guard, and the k = 0 and k = 2 adjustments use the second parent's SX and SZ. [BYTES ISPACE.DLL seg8:0xc5d seg8:0xd64]
    - Phase 2 then computes s and Yb from the record's Y. The X code (+0xd) gives a screen x: codes 6, 7, 9 and 10 read X as per mille of W, H, SM_CXSCREEN or SM_CYSCREEN, code 8 as raw pixels and codes above 10 as max(X × H/1000, code); X becomes (x − (c6c − Yb) × 1000/d44 − (W − d28)/2) × 1000/s. The Z code (+0x11) gives a screen y the same way, and Z becomes (Yb − y) × 1000/s. The SX code (+0x13) and SZ code (+0x17) turn a size v into v·W/s, v·H/s, v·1000/s, v·CX/s or v·CY/s for codes 6–10 and max(v·H, code·1000)/s above 10. Y, SY and the codes at +0xf and +0x15 are never read. [BYTES ISPACE.DLL seg8:0xdaa seg8:0xe00 seg8:0xe40 seg8:0xfd9 seg8:0x1036 seg8:0x120a seg8:0x12ef]
    - The record is then flagged resolved, and ISPACE.DLL DGROUP:0x1c68 becomes the highest slot byte seen (from −1). [BYTES ISPACE.DLL seg8:0x13d0 seg8:0x13dc]
  - **Slots of scene 100.** At 1024×768 scene 100 returns five slots as (left, top, right, bottom + 1): slot 0, record 42, (350, 22, 672, 253); slot 1, record 17, (197, 435, 300, 684); slot 2, record 5, (281, 268, 744, 328); slot 3, record 18, (42, 345, 978, 360); slot 4, record 60, (812, 267, 873, 329). INSPACE stores max(slot 2 bottom, slot 3 bottom) = 360 in DGROUP:0x92de. In newgame-0002 the monitor (x 350–671, y 22–252), the tower (197–299, 435–683) and the desk front (42–977, 345–359) match these slots to the pixel; slots 2 and 4 have no visible edge. [BYTES ISPACE.DLL seg8:0x15ec seg8:0x1832 seg8:0xa36 seg8:0x28de] [BYTES seg15:0xe58 seg15:0xe66] [ORACLE newgame-0002]
  - **Slot rectangle.** A box's slot is its front face. When the back face's left edge lies left of the front's, the left edge moves right by 2 and the width shrinks by 2; it is always 2, because the side-face width test compares a boolean with 45, 35 and 20. Right = left + width and bottom + 1 = top + SZ' + 1. A box with colour −1 (record 60) returns right after the first SetRect, with the front face unadjusted. [BYTES ISPACE.DLL seg8:0x3464 seg8:0x3475 seg8:0x34b8 seg8:0x35af seg8:0x188d seg8:0x2aaa seg8:0x2aaf]
  - **Front face.** PatBlt PATCOPY over (left′, top, SX″, SZ′ + 1), left′ and SX″ being the slot-adjusted left and width, with CreateSolidBrush(seg8:0x27f0(colour, peak, shade)), shade = sar16(lo16(q), 1) with q = trunc(trunc(2L·12/13)·(Yb − d2e)/(c6c − d2e)) in 32 bits and 2L = sext(lo16(2·L)). Record 18 of scene 100 (white, brightness 40, Yb 40) gives grey 142, the desk front's grey in newgame-0002. [BYTES ISPACE.DLL seg8:0x1743 seg8:0x2914-0x291a seg8:0x3423-0x3461 seg8:0x3544 seg8:0x357c] [ORACLE newgame-0002]
  - **The shade colour seg8:0x27f0(colour, peak, level)** (pascal, `retf 6`) clamps the level only from above, with a signed `cmp ax, 0xff; jle`; a negative level is not raised to 0. At 8 bpp it returns PALETTEINDEX(last − (peak − level) × (last − first)/(peak − dark peak)), clamped to the ramp DGROUP:0x1c4c … 0x1c56; at other depths PALETTERGB with the peak channel = level and each other channel = colour[k] × level/peak, packed as bytes, so a negative level gives the low bytes of negative values. [BYTES ISPACE.DLL seg8:0x27f0 seg8:0x2802-0x2807 seg8:0x2879-0x28d1]
  - **The box seg8:0x28de** (cdecl) in order of execution; f21 … f25 are the record's bytes +0x21 … +0x25 ([formats.md](formats.md#igraphicdll-6600)): [BYTES ISPACE.DLL seg8:0x28de]
    1. A negative level becomes −lo16(10·L): scene 105's records 2 and 4 use 810. [BYTES ISPACE.DLL seg8:0x28ee-0x28fa]
    2. f21 = 1 sets the bevel flag; f21 = 1 and f21 ≥ 100 clear the vent count. [BYTES ISPACE.DLL seg8:0x28fd-0x290f seg8:0x3742]
    3. The front face and its first SetRect(DGROUP:0xd30, left, top, left + SX′, top + SZ′); a colour of −1 returns here (record 60 of scene 100). [BYTES ISPACE.DLL seg8:0x2aaa seg8:0x2aaf]
    4. The back face. The four points P0 = (back left, back top), P1 = (back right, back top), P2 = (front right, front top) and P3 = (front left, front top) go to the strip filler seg8:0x1fe6 in rows mode as the top face when the front top lies below d2e (front top > d2e); otherwise, when the front bottom (top + SZ′) lies above d2e, the bottom face goes with the back y values moved down by the back SZ′ and the front y values by the front SZ′, restored afterwards. [BYTES ISPACE.DLL seg8:0x2a34 seg8:0x2bb2 seg8:0x2c21 seg8:0x2c27 seg8:0x2c2a seg8:0x2c50 seg8:0x2cd9 seg8:0x2ce5-0x2cf4 seg8:0x2d17-0x2d2c]
    5. The top face's text, inside the top-face branch only (below). [BYTES ISPACE.DLL seg8:0x2c56-0x2cd4]
    6. The right side face, when back right > front right, in columns mode with level trunc(3L/4); else the left side face, when front left > back left, with trunc(5L/4) (`imul ax, L, 5; cwd; and dx, 3; add; sar 2`). The visible side face then gets its pins (below). [BYTES ISPACE.DLL seg8:0x2d2f seg8:0x2d6c-0x2d76 seg8:0x306a seg8:0x30a7-0x30b1]
    7. The front face again with the +2/−2 adjustment of the slot rectangle, filled with a pattern for f21 ≥ 100 or the shaded solid brush, then the second SetRect(DGROUP:0xd30, left′, top, left′ + SX″, top + SZ′); seg8:0x15ec adds 1 to the bottom when it writes the slot. [BYTES ISPACE.DLL seg8:0x34b8-0x34c2 seg8:0x3593-0x35af seg8:0x188a seg8:0x188d]
    8. The bevel, the front texts and the vents (below). [BYTES ISPACE.DLL seg8:0x35b4-0x3866]
  - **The strip filler seg8:0x1fe6** (cdecl) takes the points (far), colour, peak, level, A, B, a word it overwrites with 5 at entry and the rows flag. A is the Yb at the P3 side and B at the far side. The strip thickness t is 5, then 4, 3 or 2 when the extent is below 45, 35 or 20: |P3.y − P0.y| (through seg2:0x802) in rows mode, the signed dxa = P2.x − P3.x in columns mode. A zero P3.y − P0.y becomes −1 first, in both modes. The loop runs a = 0, t, 2t, … while a ≤ sext(lo16(extent + t)), with c = min(a, extent), so the last strip can be drawn twice and reach t − 1 pixels past the far edge. Each strip creates, selects and deletes its own solid brush, every PatBlt is PATCOPY on DGROUP:0x1c66, and negative extents go to GDI unchanged. With e = P3.y − P0.y, E = |e|, dx0 = P0.x − P3.x, dx1 = P1.x − P2.x and `s16(d)·k/t` = lo16(d·k)/t truncating (`imul; cwd; idiv`): [BYTES ISPACE.DLL seg8:0x1ff5 seg8:0x2013-0x2017 seg8:0x2064-0x2098 seg8:0x2515-0x2531 seg8:0x2321 seg8:0x2327-0x236c seg8:0x2645 seg8:0x264b-0x2681 seg8:0x2154 seg8:0x215a seg8:0x2312 seg8:0x2318 seg8:0x263c seg8:0x26f7]

    ```
    shade(Yi) = sar16(lo16(trunc(sext(lo16(2L)) * sq(Yi - d2e) / sq(c6c - d2e))), 1)
    ROWS:    Yi = A - trunc((A - B) * c / E)
             x  = e > 0 ? P3.x + c*dx0/e : P3.x - c*dx0/e;   y = e > 0 ? P3.y - c : P3.y + c
             PatBlt(x, y, c*(dx1 - dx0)/E + dxa + 1, t)
             if c > 0, for k = 1 .. t-1, with the previous strip's pxl, pxr, py and xr = x + w:
               e > 0: pxl > x: PatBlt(pxl, py-k+t-1, s16(x-pxl)*k/t, 1)    pxl < x: PatBlt(x,  y+k, s16(pxl-x)*k/t, 1)
                      pxr > xr: PatBlt(xr, y+k, s16(pxr-xr)*k/t, 1)        pxr < xr: PatBlt(pxr, py-k+t-1, s16(xr-pxr)*k/t, 1)
               e < 0: pxl > x: PatBlt(pxl, y-t+k, s16(x-pxl)*k/t, 1)       pxl < x: PatBlt(x,  y+k-1, s16(pxl-x)*(t-k)/t, 1)
                      pxr > xr: PatBlt(xr, y+k-1, s16(pxr-xr)*(t-k)/t, 1)  pxr < xr: PatBlt(pxr, y-t+k, s16(xr-pxr)*k/t, 1)
    COLUMNS: Yi = A - trunc((A - B) * c / dxa)
             top = P0.y + c*(P1.y - P0.y)/dxa;   h = c*((P2.y - P3.y) - (P1.y - P0.y))/dxa + e + 1
             x = P3.x + c;   PatBlt(x, top, t, h)
             if a > 0, for k = 1 .. t-1, with the previous ptop and pbot and bot = top + h:
               ptop > top: PatBlt(x-t+k, ptop, 1, s16(top-ptop)*k/t)       ptop < top: PatBlt(x+k-1, top, 1, s16(ptop-top)*(t-k)/t)
               pbot > bot: PatBlt(x+k-1, bot, 1, s16(pbot-bot)*(t-k)/t)    pbot < bot: PatBlt(x-t+k, pbot, 1, s16(bot-pbot)*k/t)
    ```

    The products and quotients are 32-bit through seg3:0xfe and seg3:0x130, `sq` the low 32 bits of a square. The first strip lies at c = 0, on P3's row or column, which the front face covers for top and right faces. [BYTES ISPACE.DLL seg8:0x20b4-0x214b seg8:0x216b-0x21e1 seg8:0x2234-0x22cd seg8:0x236f-0x23e7 seg8:0x243a-0x24e2 seg8:0x25e7-0x2614 seg8:0x2684-0x26e4 seg8:0x2705-0x277f seg8:0x27ca-0x27e3]
  - **Front-face extras** (type 1):
    - **Patterns.** f21 = 100 fills the front face with CreatePatternBrush of ordinal 3's LoadBitmap(IGRAPHIC, "METAL") (ISPACE.DLL DGROUP:0x31), f21 = 120 with one of ordinal 1(hPal, 76, "" (DGROUP:0x37), hdc, 0, −1), IGRAPHIC #4000 76; PatBlt(left′, top, SX″, SZ′ + 1), then the brush and the bitmap are deleted. Any other f21 from 101 to 127 takes this path with the bitmap word [bp−0x76] uninitialised; no scene has one. [BYTES ISPACE.DLL seg8:0x34c5-0x3542 DGROUP:0x31 DGROUP:0x37] [BYTES IGRAPHIC.DLL 6600]
    - **Bevel.** f21 = 1 adds PatBlt(left′ + (SX″ >> 3), top + (SX″ >> 3), SX″ − (SX″ >> 2), SX″ − (SX″ >> 2), BLACKNESS), arithmetic 32-bit shifts of the adjusted width through seg3:0x2b0, after the front fill and the second SetRect. [BYTES ISPACE.DLL seg8:0x28fd-0x290d seg8:0x35b4-0x35ea]
    - **Vents.** 2 ≤ f21 ≤ 99 draws f21 two-tone vents of width w = SX″/(5·f21), spaced (SX″ − w)/(f21 − 1) apart from left′ + w: each an upper PatBlt in colour 0 at level trunc(7·shade/4) and a lower one in the record's colour at level 2·shade, both (SZ′ >> 2) + 1 high, from top + (SZ′ >> 1). [BYTES ISPACE.DLL seg8:0x3742-0x3866]
    - **Pins.** f22 = n draws n pin pairs on the visible side face, inside the side-face branch only, at depths Y + i·SY/n, with brushes seg8:0x27f0(0, 0, level), colour 0's peak (colour 0 is white in all five scenes). For i = 0 … n − 1: yi = trunc(i·SY/n) + Y, s and Yb at yi, xp = X·s/1000, zp = Z·s/1000, h2 = SZ·s/2000, sxp = SX·s/1000, w = max(1, trunc(s·sext(lo16(trunc(trunc(SY/n)/6)))/1500)) in 32 bits, mid = Yb − lo16(zp) − lo16(h2) and h = lo16(h2 sar 1). On the right side, edge = centre + lo16(sxp/2) and v = sar16(lo16((Yb − d2e)·1800/sext(c6c − d2e)) + 0x280, 4); it PatBlts (edge, mid, w, h) with seg8:0x27f0 of level trunc(lo16(v << 2)/5) and (edge + (w sar 2), mid + h, w, h) with level v. On the left side, edge = centre − lo16(sxp/2) and v = sar16(lo16(((Yb − d2e) << 11)/sext(c6c − d2e)) + 0x300, 4), with PatBlts at (edge − w, mid) and (edge − (w sar 2) − w, mid + h). Colour and peak are 0 in both brushes. [BYTES ISPACE.DLL seg8:0x2d9d-0x2f05 seg8:0x2f08-0x2fa5 seg8:0x2fa8-0x3064 seg8:0x30d8-0x3241 seg8:0x3244-0x32e8 seg8:0x32eb-0x33b0 seg8:0x2d8c-0x3064 seg8:0x30c7-0x33b0]
  - **Texts** go through seg8:0x5978(x, y, size, text, mode, Yb, r, g, b) (cdecl): [BYTES ISPACE.DLL seg8:0x5978]
    - **The top-face text,** drawn only after the top face, when f23 ≠ 0, f24 = 0 and f23 ≠ 1000, whatever f25: seg8:0x5978(trunc((front right + front left)/2), trunc((back top + front top)/2), size, text, 1, trunc((Yb front + Yb back)/2), 300, 300, 300), size = trunc(lo16(((back right − back left) + (front right − front left))·f23)/200). [BYTES ISPACE.DLL seg8:0x2c56-0x2cd4]
    - **The front label,** when f23 ≠ 0, f24 ≠ 0 and f25 = 0: seg8:0x5978(left′ + trunc(SX″/20), top + trunc(SZ′/17), trunc(lo16(SX″·f23)/100), text, 2, Yb front, 300, 260, 100), on the slot-adjusted face (the right-hand cards of scene 105 show their left side faces, so left′ = left + 2 and SX″ = SX′ − 2). [BYTES ISPACE.DLL seg8:0x34b8-0x34c2 seg8:0x35ef-0x364a]
    - **The plate,** when f23 ≠ 0, f24 ≠ 0 and f25 ≠ 0, only for a text whose first byte is 'H': two ordinal-34 frames (mode 2, then mode 3) and seg8:0x5978 of "HIGH" (ISPACE.DLL DGROUP:0x38) and "VOLTAGE" (DGROUP:0x3d) in mode 3, colour (192, 0, 0), at x = left′ + SX″/2. The record's own text is used only for its 'H'. [BYTES ISPACE.DLL seg8:0x35ef-0x35fe seg8:0x364d-0x373c DGROUP:0x38 DGROUP:0x3d]
    - **seg8:0x5978** makes CreateFont(h, trunc(size/3), 0, 0, mode 3 ? 700 : 0, 0, 0, 0, 0, 0, 0, 2, 0x22, "Arial" (DGROUP:0x66e)), h = trunc(size/6) for mode 1 and trunc(size/2) for modes 2 and 3. Modes 1 and 3 call SetTextAlign(6) and add trunc(size/−12) to y; mode 2 calls SetTextAlign(0). Each channel v becomes ((v·16)·(Yb − d2e)/(c6c − d2e) + 400, at most 0xff0, kept 0 when 0) >> 4, sent as PALETTERGB; below 8 bpp every channel is 0xff0, white. Negative values are not clamped. [BYTES ISPACE.DLL seg8:0x5986-0x5b04 seg8:0x59ad-0x5a14 seg8:0x5a47-0x5a78 DGROUP:0x66e]
    - In core-0008's corridor the trace shows these TextOuts: "HIGH" and "VOLTAGE" at (103, 221) and (103, 263), 21 × 14 weight 700, #980000; the four chips' "That's", "A Good", "Video ", "Card    " in a 2-px font; "Green Card", "56777" and the empty network label on the far cards; "486" at (512, 393), 20 × 41; "Sound Card" at (739, 138) and "Video Card" at (816, 131). [ORACLE core-0008]
  - **The cylinder seg8:0x3874** (type 3, cdecl: X, Y, Z, SX, SY, SZ as dwords, colour, peak, level, f21 and 2) uses the level only as sext(lo16(2·level)), with no negation and no ×10. With the middle depth Y + SY/2 (its left_m, right_m, width SX_m′ and R = (right_m − left_m)/2) it draws its side as 2-px PatBlt columns (the caller pushes the width 2 at seg8:0x18b2), x = 0 … SX_m′ − 1 at left_m + x, each from the middle depth's top ellipse to its bottom ellipse, with the brightness profile 192 − 128·(x − R)²/R² over 128; a column's product is clamped to 0xfff when positive (negative values pass) before the 32-bit `sar 1`. The ellipse half-heights come from seg6:0x7f52(x, q) (`retf 8`), three Newton steps that raise x to at least 2 (signed 32-bit) before each x += (q − x²)/(2x), called at seg8:0x3c7a and seg8:0x4100. f21 = 1 adds a cross near the top of the front: a = SX_m′/3 and b = SX_m′/10, both made odd, the vertical bar (left_m + SX_m′/2 − b/2, front top + SZ_f′/6, b, a) and the bar across (left_m + SX_m′/2 − a/2, front top + SZ_f′/6 + a/2 − b/2, a, b), brush seg8:0x27f0((((Yb front − d2e) << 12)/(c6c − d2e)) >> 4, 0, 0). The top cap is drawn only when the middle top lies below d2e, in strips t = 4 px high, 3 when the top half-height is below 25 and 2 below 12, rows from −half-height to +half-height in steps of t, with 1-px staircase ends after the first strip. [BYTES ISPACE.DLL seg8:0x3884-0x388d seg8:0x3b69-0x3dbc seg8:0x3d5d-0x3d6f seg8:0x3dd6-0x3ece seg8:0x3ee5-0x3f18 seg8:0x3f26-0x3fd6 seg8:0x4009-0x41f9 seg6:0x7f64-0x7fbd seg8:0x3c7a seg8:0x4100]
    - The analyst's full reading of the cylinder (the side's column heights, the cap's widths and levels) is work/analysis/m4/s6-scene.md §1.7; the parts above are verified. Scene 100's records 40 (the monitor's foot disc) and 43 (its neck) and scene 105's records 6, 31, 32, 43 and 59 are type 3, and 31, 32, 43 and 59 (the blue capacitors) carry the cross. [BYTES IGRAPHIC.DLL 6600 100] [BYTES IGRAPHIC.DLL 6600 105]
  - **Lines** (type 2). seg8:0x15ec calls seg8:0x5470 twice. The first call passes the start point (+1/+3/+5) with colour 0, peak 0, level 255, width 2 and flag 0; it only projects the point into DGROUP:0xcde/0xce0 and its Yb into DGROUP:0xce6. The second passes the end point (+7/+9/+0xb), the record's colour, peak and level L, width 2 and flag 1, and calls seg8:0x5632 with the point of smaller y first, for equal y the one of smaller x first; equal points draw nothing. seg8:0x5632's eighth argument is the second point's Yb and its ninth the first's. [BYTES ISPACE.DLL seg8:0x1a6c seg8:0x5470 seg8:0x5566 seg8:0x556f-0x5616]
    - seg8:0x5632 draws a horizontal line (dy = 0) as one 2-px-high PatBlt PATCOPY with a solid brush shaded with the first point's Yb, the one with the smaller x. Otherwise it walks a = 0, 5, 10, … while a < |dy|, with Yi = Yb1 − (Yb1 − Yb2)·a/dy (Yb1 the first point's), a new CreatePen(PS_SOLID, 2, seg8:0x27f0(shade)) per step with shade = (2L × (Yi − d2e)²/(c6c − d2e)²) >> 1, a MoveTo at a = 0 only and a LineTo to the point at min(a + 5, dy). Widths 100 and 200 take other paths. [BYTES ISPACE.DLL seg8:0x56a3 seg8:0x56ac-0x571e seg8:0x579b seg8:0x57c2 seg8:0x5812 seg8:0x5826-0x591f seg8:0x5946-0x596c seg8:0x565b seg8:0x5735]
  - **Device texts.** seg8:0x5c86, called once per ordinal-32 call, fills the texts that the string words −13 … −10 copy and the condition flags ([formats.md](formats.md#winini-systemini-and-other-files)): [BYTES ISPACE.DLL seg8:0x23b seg8:0x5c86]
    - **Video**, DGROUP:0x1b34: GetPrivateProfileString("Boot.description" (DGROUP:0x68), "display.drv" (DGROUP:0x5c), "Video Card" (DGROUP:0x51), DGROUP:0x1b34, 0x5a, the Windows directory + "\system.ini" (DGROUP:0x45)). [BYTES ISPACE.DLL seg8:0x5cae-0x5cd5 DGROUP:0x45 DGROUP:0x51 DGROUP:0x5c DGROUP:0x68]
    - **Sound**, DGROUP:0x1b8e: GetPrivateProfileString("drivers" (DGROUP:0x7f), "Wave" (DGROUP:0x7a), "" (DGROUP:0x79), a local buffer, 0x28, system.ini), then GetPrivateProfileString("drivers.desc" (DGROUP:0x9f), that value, "Sound Card" (DGROUP:0x94), DGROUP:0x1b8e, 0x5a, the Windows directory + "\control.ini" (DGROUP:0x87)). A text whose bytes 0–3 are 'C', 'r', 'e', 'a' becomes "Sound Blaster" (DGROUP:0xac). [BYTES ISPACE.DLL seg8:0x5d16-0x5d6b seg8:0x5d70-0x5d94 DGROUP:0x79 DGROUP:0x7a DGROUP:0x7f DGROUP:0x87 DGROUP:0x94 DGROUP:0x9f DGROUP:0xac]
    - **Cuts.** The video and sound texts are cut at the first '(' and at a space whose index is above 16; lstrlen is re-read on every pass, so the first cut ends the loop. [BYTES ISPACE.DLL seg8:0x5ce1-0x5d14 seg8:0x5da0-0x5dd3]
    - **Wave flags**: DGROUP:0x22aa and DGROUP:0x22ab from waveOutGetNumDevs and waveOutGetDevCaps(0, …, 0x30), as under Conditions. [BYTES ISPACE.DLL seg8:0x5dd5-0x5e11]
    - **Network**, DGROUP:0x1be8: DGROUP:0x22a9 = 1; GetPrivateProfileString("network.setup" (DGROUP:0xd1), "netcard" (DGROUP:0xc9), "" (DGROUP:0xc8), a local buffer, 0x28, the Windows directory + "\protocol.ini" (DGROUP:0xba)), cut at its first ','; then GetPrivateProfileString("netcard" (DGROUP:0xed), that value, "" (DGROUP:0xec), DGROUP:0x1be8, 0x5a, the system directory + "\network.inf" (DGROUP:0xdf)). A leading '"' is removed, and the text is cut at a space past index 16, '(', ',' or '"'. DGROUP:0x22a9 ends as 1 only when both reads were non-empty; no instruction of the draw path reads it. [BYTES ISPACE.DLL seg8:0x5e16-0x5f45 DGROUP:0xba DGROUP:0xc8 DGROUP:0xc9 DGROUP:0xd1 DGROUP:0xdf DGROUP:0xec DGROUP:0xed]
    - **CPU**, DGROUP:0xd1c: DGROUP:0x22a8 = 0xff; f = GetWinFlags(); WF_CPU286 gives cpu 2; else WF_CPU386 gives cpu 3 and, with WF_80x87 (0x400), DGROUP:0x22a8 = 1; else WF_CPU486 gives cpu 4 and DGROUP:0x22a8 = 0; else cpu 0. DGROUP:0x22a8 stays 0xff for a 286, a 386 without a coprocessor and no CPU bit. DGROUP:0x1c70 = cpu, and seg3:0x236(100·cpu + 86, DGROUP:0xd1c, 10) (cdecl, itoa) writes "486", "386", "286" or "86". So the "80x87" chip of scene 105 (record 40, condition 1) draws only on a 386 with a coprocessor. [BYTES ISPACE.DLL seg8:0x5f47-0x5fa5]
    - **Under Wine** every read returns its default: core-0007's trial visits and core-0008's registered ones trace the five GetPrivateProfileString calls, returning 10, 0, 10, 0 and 0, and core-0008 traces GetWinFlags 0x6c29 (WF_CPU486 set). The registered prefix's system.ini has a [drivers] section holding only `MSACM.imaadpcm=imaadpcm.acm` and no Wave key, neither prefix has control.ini or protocol.ini, and the cards read "Video Card", "Sound Card" (seen "Sound Ca…" behind the next card) and an empty network label, with "486" on the chip. [ORACLE core-0003] [ORACLE core-0007] [ORACLE core-0008]
    - The port reads the same four files with the same keys, defaults and cuts; GetWinFlags has no Win32 counterpart, so it takes cpu 4 and no coprocessor ([win16-translation.md](win16-translation.md#win16-only-apis)). [DESIGN]
  - **The scenes.** INSPACE passes five scene ids ([formats.md](formats.md#igraphicdll-6600)):

    | Scene | Rendered by | Types | Extras |
    |---|---|---|---|
    | 100, the desk | seg15:0xd9b (state 0), seg15:0x3405 (state 9) | 1, 2, 3 | conditions only |
    | 105, the motherboard corridor | seg15:0x31fd (state 6) | 1, 2, 3 | patterns, bevel, vents, pins, texts, the plate, conditions; type 3's cross |
    | 110 | seg15:0x3284 (state 8) | 1, 3, 4, 5 | f21 = 7 and −3 (253) on type 4: heights of 70 and −30 world units |
    | 115 | seg15:0x903, in seg15:0x760 (the state-8 scene, [law.md](law.md)) | 1, 3, 4, 5 | f21 = 4 on type 4: height 40 |
    | 120 | seg15:0x332b (state 9) | 1 | none |

    [BYTES IGRAPHIC.DLL 6600 100] [BYTES IGRAPHIC.DLL 6600 105] [BYTES IGRAPHIC.DLL 6600 110] [BYTES IGRAPHIC.DLL 6600 115] [BYTES IGRAPHIC.DLL 6600 120] [BYTES seg15:0x31fd seg15:0x3284 seg15:0x332b seg15:0x3405 seg15:0x903]
  - **Scene 105** at 1024 × 768 has d28 = 1024, d2c = 512, d2e = 154, d4c = 819, c6c = 629, d48 = 927 and d44 = 927. Record 1 gives slot 0 = (−255, 618, 1281, 629) and record 3 slot 1 = (419, 201, 457, 238), neither with the left-face adjustment; core-0003's board ends at y 628 and the far screen between the two computers is black at x 418–458, y 200–238. [BYTES IGRAPHIC.DLL 6600 105] [BYTES ISPACE.DLL seg8:0x0 seg8:0x2920-0x2aaa seg8:0x1832-0x188e] [ORACLE core-0003]
  - The type-4 and type-5 primitives seg8:0x50ec and seg8:0x4206, which only scenes 110 (state 8) and 115 use, are in [Scene record types 4 and 5](#scene-record-types-4-and-5-the-star-disc). [BYTES ISPACE.DLL seg8:0x50ec seg8:0x4206]
- **33, bitmap font:** maps each character to a glyph of the font bitmap in ISPACE.DLL DGROUP:0x1ea2. It stretches the glyph into `hdc` with a brush of `colour`. `align` 2 right-aligns and 6 centres. The INSPACE wrapper passes cells of 18×20, 12×18 or 9×10 pixels for fonts 0, 1 and 2. [BYTES ISPACE.DLL seg8:0x37a] [BYTES seg10:0x94d6]
  - **Font bitmap.** IGRAPHIC.DLL BITMAP `ALPHABET` is a 1-bpp BI_RGB DIB of 828×20 with colour table [ffffff, 000000]: glyph pixels are index 0 (white), the background index 1. It is one row of 46 cells of 18×20; cell n starts at (18n, 0). Cells 0–25 are A–Z, 26 `\`, 27 '(', 28 ')', 29 ':', 30 '!', 31 '?', 32 ',', 33 '.', 34 '-', 35–44 '0'–'9' and 45 '%'; letters and digits are slanted, segmented shapes. [BYTES IGRAPHIC.DLL BITMAP ALPHABET] [BYTES ISPACE.DLL seg8:0x519 seg8:0x520 seg8:0x522]
  - **Frame.** Ordinal 33 is pascal (`retf 0x16`): hdc [bp+0x1a], hPal [bp+0x18], cell height [bp+0x16], cell width [bp+0x14], align [bp+0x12], colour dword [bp+0xe], x [bp+0xc], y [bp+0xa], text far [bp+6]. [BYTES ISPACE.DLL seg8:0x37a seg8:0x5a9 seg8:0x4a7]
  - **Characters.** With c the sign-extended byte: '0'–'9' → c − 0x0d; 'a'–'z' → c − 0x61 and 'A'–'Z' → c − 0x41 (case folded); ' ' and '_' → 0x84 (blank); '!' → 30, '%' → 45, '(' → 27, ')' → 28, ',' → 32, '-' → 34, '.' → 33, '/' → 26, ':' → 29, '?' → 31, `\` → 26. Every other byte, control codes, quotes, `+ # & ; = @ [ ]`, 0x7b–0x7f and all bytes ≥ 0x80 included, maps to 0xff and is skipped: nothing is drawn and x does not advance. So '/' draws the backslash glyph. [BYTES ISPACE.DLL seg8:0x548 seg8:0x54e seg8:0x562 seg8:0x42a seg8:0x434 seg8:0x444 seg8:0x44a seg8:0x47c seg8:0x48a seg8:0x491 seg8:0x4c1 seg8:0x500]
  - **Start x.** `align` 0 → x; 2 → x − len·cw; 6 → x − (len·cw)/2, signed and truncating, with len = `lstrlen`, which counts skipped characters. Any other value leaves x as the uninitialised word [bp−8]. y is always the top of the cell. All 39 calls of the wrapper pass align 0, 2 or 6. [BYTES ISPACE.DLL seg8:0x388 seg8:0x39c seg8:0x3a5 seg8:0x3ff seg8:0x410 seg8:0x414 seg8:0x422]
  - **Drawing.** Setup: SelectObject(hdc, CreateSolidBrush(colour)) with the colour unchanged; mdc = CreateCompatibleDC(hdc); SelectObject(mdc, ALPHABET); when hPal ≠ 0, oldPal = SelectPalette(mdc, hPal, FALSE); SetStretchBltMode(hdc, COLORONCOLOR), never restored. For each character (lstrlen is re-read on every pass): cell 0xff draws nothing; cell 0x84 does PatBlt(hdc, cx, y, cw, ch, BLACKNESS); any other cell does StretchBlt(hdc, cx, y, cw, ch, mdc, 18·cell, 0, 18, 20, MERGECOPY 0x00C000CA). After a blank or a glyph cx += cw: no spacing, no mask pass and no SetTextColor or SetBkColor. Teardown: DeleteObject(SelectObject(hdc, oldBrush)), SelectObject(mdc, oldBmp), SelectPalette(mdc, oldPal, FALSE) when the saved [bp−0x10] ≠ 0, DeleteDC(mdc). [bp−0x10] is written only when hPal ≠ 0, so with hPal = 0 the restore test reads an uninitialised stack word. [BYTES ISPACE.DLL seg8:0x3b1 seg8:0x3c2 seg8:0x3cf seg8:0x3e5 seg8:0x3ea seg8:0x3f2 seg8:0x496 seg8:0x4ba seg8:0x52a seg8:0x52f seg8:0x535 seg8:0x53e seg8:0x571 seg8:0x582 seg8:0x587 seg8:0x595 seg8:0x59d]
  - **Colours.** A monochrome-to-colour StretchBlt maps source bit 1 (the white glyph ink) to the DC's background colour and bit 0 to its text colour. With text black and background white the glyph is white on black, and MERGECOPY (source AND brush) draws the glyph in the brush colour and the rest of the cw × ch cell black: each cell is an opaque box. The result depends on the colours current in DGROUP:0x13dc, which other routines change and restore (for example seg15:0x694e–0x6994 set background 0 and text 0x02FF8080, restored at seg15:0x6aab and seg15:0x6ac0). At 8 bpp the AND works on palette indices (black 0, white 255), so PALETTERGB brushes and static colours give the same result. [BYTES ISPACE.DLL seg8:0x524 seg8:0x52a seg8:0x4ba] [BYTES seg15:0x694e seg15:0x6aab seg15:0x6ac0] [REF Win16 SDK BitBlt]
  - **Wrapper.** seg10:0x94c4 is cdecl: font, align, colour dword, x, y, text far. Font 0 passes the cell 18×20, font 1 12×18 and font 2 9×10; any other font leaves the cell uninitialised. It passes hdc DGROUP:0x13dc and hPal DGROUP:0x920e, calls through DGROUP:0x3c74 and converts no colour, so the caller chooses RGB (0x0000FF00 at seg6:0x1e13, 0x000000FF at seg15:0x6b90, 0x00FF008C at seg15:0x6909) or PALETTERGB (0x0200FF00 at seg9:0x2333, 0x020080FF at seg9:0x6a52, 0x02FFFFFF at seg6:0x655b, 0x02003DF5 at seg18:0x6144). Font 0's cell equals the glyph, so font 0 text is a 1:1 MERGECOPY of the glyphs; fonts 1 and 2 shrink both axes under COLORONCOLOR. [BYTES seg10:0x94c4 seg10:0x94d6 seg10:0x94e0 seg10:0x94ea seg10:0x951b seg6:0x1e13 seg15:0x6b90 seg15:0x6909 seg9:0x2333 seg9:0x6a52 seg6:0x655b seg18:0x6144]
  - Which rows and columns COLORONCOLOR keeps when fonts 1 and 2 shrink a glyph is decided by the driver, not the code (font-2 call sites seg9:0x233d and seg18:0x1d70; the HUD counter in depth8-0002 does not match font 2). Whether any call site runs with non-default text or background colours (the cell background would then be tinted), and whether a plain-RGB brush that is not a static colour (for example 0x00FF008C at seg15:0x6909, or phase 5's RGB(255 − 13i, 0, 12i + 11)) dithers at 8 bpp, are [OPEN]. [BYTES seg9:0x233d seg18:0x1d70 seg15:0x6909] [ORACLE depth8-0002]
- **34, frame:** fills the rectangle with `PatBlt`, then draws the right and bottom edges with one pen and the top and left edges with another. [BYTES ISPACE.DLL seg8:0x5ac]
  - It takes hdc, x, y, w, h and style (`retf 0xc`) and fills PatBlt(x, y, w, h, PATCOPY). Pens are PS_SOLID, width 1, with the grey byte in R, G and B. Pen 1 draws (x + w, y) → (x + w, y + h) → (x, y + h): column x + w rows y … y + h − 1 and row y + h columns x + 1 … x + w. Pen 2 (none for style 0) draws (x + w, y) → (x, y) → (x, y + h): row y columns x + 1 … x + w and column x rows y … y + h − 1. Style 2 then draws (x, y + h) → (x + w, y + h) in grey 0x808080. Any style above 3 uses uninitialised brush and pens. [BYTES ISPACE.DLL seg8:0x602 seg8:0x60b seg8:0x611 seg8:0x633 seg8:0x657 seg8:0x6c2 seg8:0x707 seg8:0x71a]

  | style | Fill | Right and bottom | Top and left |
  |---|---|---|---|
  | 0 | black | RGB(0xC0,0xC0,0xC0) | none |
  | 1 | light grey | black | white |
  | 2 | light grey | black | white, plus a grey line along the bottom |
  | 3 | light grey | white | RGB(0x80,0x80,0x80) |

- **35, bar:** takes hdc, x, y, w, h and value and computes fw = value·w/100 (signed). It always draws white (x − 2, y + h + 1, w + 4, 1) and (x + w + 1, y − 2, 1, h + 3), dark grey (x − 2, y − 2, 1, h + 3) and (x − 1, y − 2, w + 2, 1), and black (x + fw, y, w − fw, h). If fw = 0 it stops there. Otherwise it draws green 0x00FF00 (x + 3, y + 3, fw − 6, h − 6), yellow 0x00FFFF (x, y, fw, 3) and (x, y, 3, h), dark green 0x008000 (x, y + h − 3, fw, 3) and (x + fw − 3, y, 3, h), and yellow pixels at (x, y + h − 3), (x, y + h − 2), (x + 1, y + h − 3), (x + fw − 3, y), (x + fw − 2, y) and (x + fw − 3, y + 1). [BYTES ISPACE.DLL seg8:0x768 seg8:0x783 seg8:0x7c8 seg8:0x7e8 seg8:0x886 seg8:0x8cd seg8:0x90d seg8:0x972 seg8:0x9bc seg8:0xa26]
- **36, mirror blit:** a negative `w` or `h` mirrors the copy. ISPACE.DLL seg5:0x62 builds the transformed bitmap. [BYTES ISPACE.DLL seg10:0x2e1a] INSPACE reaches it only from seg10:0x9962, its StretchBlt helper, through seg10:0x6bca ([shell.md](shell.md#intro-and-title-screen)). [BYTES seg10:0x99f3 seg10:0x6bf6]
- **41, joystick:** returns 0xA5 for a joystick number of 2 or more, and 0xA7 with a `MessageBeep` when the read fails. These are the values of `JOYERR_PARMS` and `JOYERR_UNPLUGGED`. On success it fills `info` with two position words and four button bytes and returns 0. [BYTES ISPACE.DLL seg9:0x3e8a] [REF Win16 SDK mmsystem.h]
  - **Game port.** The read is ISPACE.DLL seg9:0x3ffe, which takes no multimedia joystick call: it reads port 0x201 directly, takes the buttons as ((al >> 4) & 0xf) ^ 0xf into ISPACE.DLL DGROUP:0x229c and, with interrupts off, times axis bits 0 and 1 of the port in a counting loop. It never reads its arguments, so the joystick number only selects the 0xA5 return. [BYTES ISPACE.DLL seg9:0x400d seg9:0x401b seg9:0x401f seg9:0x405d seg9:0x4091 seg9:0x3e98 seg9:0x3eb5]
    - In the first pass the trigger `out` at seg9:0x4058 is skipped; only when both axis bits read 0 does the loop restart, write the trigger and time the one-shots. [BYTES ISPACE.DLL seg9:0x4058 seg9:0x4098 seg9:0x409d]
    - **Time-out.** seg9:0x3ffe returns the loop's AH: 3 after a normal exit, with both axis bits 0. When a counter's high word reaches 3 the loop runs `xor ax, ax`, so it returns 0, and that axis's DGROUP:0x229e or DGROUP:0x22a0 is clamped to 0xffff. Ordinal 41 treats 0 as the failed read: MessageBeep and 0xA7, on which INSPACE seg11:0x72ce clears `JoyStick` DGROUP:0x8ff4. An axis bit that stays 1, as on a port with no joystick, ends this way. [BYTES ISPACE.DLL seg9:0x4060 seg9:0x406f seg9:0x4079 seg9:0x408a seg9:0x4094 seg9:0x40aa seg9:0x40c2 seg9:0x40c6 seg9:0x3ebf seg9:0x3ec9] [BYTES seg11:0x72ce seg11:0x72d3]
    - What Wine returns for `in al, 0x201` is [OPEN]. [BYTES ISPACE.DLL seg9:0x400d]
  - It always scales each position word to position × 771 / 1000 + 14 (ISPACE.DLL DGROUP:0x229e and ISPACE.DLL DGROUP:0x22a0). A calibration, when set up, scales the result further. [BYTES ISPACE.DLL seg9:0x3ed4] [BYTES ISPACE.DLL seg9:0x3f06] [BYTES ISPACE.DLL seg9:0x3f51]

### Scene record types 4 and 5 (the star disc)

Types 4 and 5 of the scene renderer (ordinal 32) draw the five-pointed stars and the discs of scenes 110 and 115 (the Hall of Justice's landing and the Hall proper, [law.md](law.md)). Type 4 (ISPACE.DLL seg8:0x50ec) is a flat triangle on three floor points, type 5 (ISPACE.DLL seg8:0x4206) a disc: a short cylinder of diameter SX lying on the floor. In this section `seg2`, `seg3`, `seg6` and `seg8` addresses are ISPACE.DLL's; the notation is `mul` = ISPACE.DLL seg3:0xfe (32 × 32, low 32 bits), `ldiv` = ISPACE.DLL seg3:0x130 (signed 32-bit, truncating; the dividend is the dword pushed last, [win16-translation.md](win16-translation.md)), `lo16` = the low word sign-extended, `sext` = sign extension, `isqrt(q, x)` = ISPACE.DLL seg6:0x7f52. `s(y)`, `Yb(s)` and `centre(Yb)` are the box's projection ("Box projection" above). A rendering of both primitives at 1024 × 768 matches the oracle frames of [ORACLE ships-0003] (scene 110, the first Hall frame; scene 115, the Hall with the monitor text) in every pixel except the overlays the Hall draws itself (the ship sprite and the monitor slot): rows 380 to 767 of scene 110 and rows 570 to 767 of scene 115 have the CRC-32 of their RGB bytes 0xd0d19698 and 0x891699e1 in both. Flipping the far-edge loop's test to `jl` changes 238 (scene 110) and 206 (scene 115) pixels there, which confirms the `jg` reading. Scene 110 draws 1808 PatBlts and scene 115 782 for these records. [ORACLE ships-0003]

The record walk (above) visits records 1 ... n − 1 in index order and skips a record whose
colour and slot bytes are both negative [BYTES ISPACE.DLL seg8:0x1afb-0x1b42]. The type switch in
seg8:0x15ec tests byte +0x1e for 3, then 5, then 4, then 2 (type 1 earlier) [BYTES ISPACE.DLL
seg8:0x1895-0x18a4 seg8:0x192d-0x193c seg8:0x19c2-0x19d1 seg8:0x1a58-0x1a69]. Types 4 and 5:
- test no condition byte and write no output slot (the slot write is inside the type-1 branch,
  above) and have no text; every record of types 4 and 5 in scenes 110 and 115 has a colour
  ≥ 0 and slot −1, so all are drawn;
- compute col = sext8(+0x1d), peak = byte DGROUP:0x1c42[col] (zero-extended), and the level
  L = trunc(lo16(colour[col][peak] · sext8(+0x20)) / 50) exactly as type 3 (`cbw`, 16 x 16 `imul`,
  `cwd`, `idiv 0x32`) [BYTES ISPACE.DLL seg8:0x193f-0x198c seg8:0x19d4-0x1a19].

**Type 5 call** (seg8:0x193f-0x19bf, then `add sp, 0x22` at seg8:0x1927): cdecl, far frame
(`push cs; call near`), arguments from [bp+6] up:

| [bp+] | width | value |
|---|---|---|
| +0x06 | dword | X = sext(word +0x01) |
| +0x0a | dword | Y = sext(word +0x03) (depth) |
| +0x0e | dword | Z = sext(word +0x05) (height) |
| +0x12 | dword | SX = sext(word +0x07) |
| +0x16 | dword | SY = sext(word +0x09) |
| +0x1a | dword | SZ = sext(word +0x0b) |
| +0x1e | word | col |
| +0x20 | word | peak |
| +0x22 | word | L |
| +0x24 | word | sext8(f21), **never read** by seg8:0x4206 |
| +0x26 | word | 2, used by seg8:0x4206 only as scratch (overwritten) |

The same list as the cylinder's call (seg8:0x18a7-0x1924) [BYTES ISPACE.DLL seg8:0x193f-0x19bf].

**Type 4 call** (seg8:0x19d4-0x1a55): cdecl, far frame, `add sp, 0x22`; the dwords are pushed in a
different order [BYTES ISPACE.DLL seg8:0x1a19-0x1a52]:

| [bp+] | width | value |
|---|---|---|
| +0x06 | dword | sext(word +0x01) = x1 |
| +0x0a | dword | sext(word +0x07) = depth1 |
| +0x0e | dword | sext(word +0x03) = x2 |
| +0x12 | dword | sext(word +0x09) = depth2 |
| +0x16 | dword | sext(word +0x05) = x3 |
| +0x1a | dword | sext(word +0x0b) = depth3 |
| +0x1e | dword | k = sext(AX) with AX = 10 · sext8(f21): `mov al, 0xa; imul byte ptr es:[bx+0x21]; cwd` (8-bit signed multiply) |
| +0x22 | word | col |
| +0x24 | word | peak |
| +0x26 | word | L |

So a type-4 record holds three floor points (x, depth) = (+1, +7), (+3, +9), (+5, +0xb), all
**after the layout solver** (the solver treats them as pos[0..2] and size[0..2]: x2 gets the
parent's Y added, x3 the parent's Z and SZ; scene 110's records 30 and 31 thus have x3 = 510, not
500, and the oracle shows exactly that). The renderer takes the solver's resolved `pos` and `size` with no special case.

#### The records of scenes 110 and 115

Headers ([formats.md](formats.md) "Header colours") [BYTES IGRAPHIC.DLL 6600 110] [BYTES IGRAPHIC.DLL 6600 115]:
- Scene 110: colours (255,255,255), (0,128,255), (255,235,80); count 3; divisors 4, 4, 8; dark
  (12,12,12), (0,0,40), (60,54,19); peaks 0, 2, 0; ramps 60, 53, 24 shades. Dwords +0x5c 500
  (mode 6), +0x60 263 (mode 7), +0x64 600, +0x68 800.
- Scene 115: colours (255,255,255), (0,100,200); count 2; divisors 4, 4; dark (12,12,12),
  (0,32,96); peaks 0, 2; ramps 60, 26 shades. Dwords 500 (mode 6), 632 (mode 7), 1200, 900.
- Projection at W = 1024, H = 768 (the Hall passes W, H and zero override words, law.md):
  scene 110 d28 1024, d2c 512, d2e 201, c6c 614, d4c 614, d48 806, d44 806; scene 115 d28 1024,
  d2c 512, d2e 485, c6c 691, d4c 1228, d48 402, d44 402.

Records of types 4 and 5, resolved by the layout solver at 1024 x 768:

| scene | rec | type | pos (+1, +3, +5) | size (+7, +9, +0xb) | col | bright | f21 | L |
|---|---|---|---|---|---|---|---|---|
| 110 | 28 | 5 | 500, 650, 10 | 250, 250, 30 | 0 | 60 | 0 | 306 |
| 110 | 29 | 5 | 500, 662, 40 | 225, 225, 30 | 0 | 65 | 0 | 331 |
| 110 | 30 | 4 | 434, 500, 510 | 683, 731, 887 | 1 | 50 | 7 | 255 |
| 110 | 31 | 4 | 566, 500, 510 | 683, 731, 887 | 1 | 50 | 7 | 255 |
| 110 | 32 | 4 | 500, 607, 403 | 731, 809, 810 | 1 | 50 | 7 | 255 |
| 110 | 55 | 5 | 500, −10, −40 | 700, 700, 20 | 1 | 50 | 0 | 255 |
| 110 | 56 | 5 | 500, 40, −20 | 600, 600, 0 | 0 | 0 | 0 | 0 |
| 110 | 57 | 4 | 323, 500, 510 | 107, 235, 650 | 1 | 50 | −3 (253) | 255 |
| 110 | 58 | 4 | 677, 500, 510 | 107, 235, 650 | 1 | 50 | −3 | 255 |
| 110 | 59 | 4 | 500, 786, 224 | 235, 442, 443 | 1 | 50 | −3 | 255 |
| 115 | 17 | 5 | 500, −200, −20 | 500, 500, 30 | 0 | 25 | 0 | 127 |
| 115 | 18 | 5 | 500, −175, 10 | 450, 450, 30 | 0 | 30 | 0 | 153 |
| 115 | 19 | 4 | 367, 500, 500 | −132, −36, 275 | 1 | 40 | 4 | 160 |
| 115 | 20 | 4 | 633, 500, 500 | −132, −36, 275 | 1 | 40 | 4 | 160 |
| 115 | 21 | 4 | 500, 715, 286 | −36, 119, 120 | 1 | 40 | 4 | 160 |

What they are: a five-pointed star is three triangles, two "legs" (bottom tip, inner bottom vertex,
top tip: records 30/31, 57/58, 19/20) and the cross-bar (inner bottom vertex, right tip, left tip:
32, 59, 21). Scene 110: the far pedestal's two discs 28 and 29 carry the small star 30–32 raised 70
units; the big blue ring is disc 55 with the black disc 56 (level 0, SZ 0) over its middle, and the
big star 57–59 lies 30 units below the floor plane on it. Scene 115 (the Hall proper): the two
white discs 17 (lower, wider) and 18 under the ship's pedestal, with the blue star 19–21 raised 40
units. In both scenes the points of each triangle run front to back (depth1 ≤ depth2 ≤ depth3),
which the fill relies on (below).

Order against the other types: index order only. Scene 110 draws 28, 29 and the small star after
the pillars and stairs (records ≤ 27) and before the pedestal column 33 (type 3) and box 34; the
ring, the black disc and the big star (55–59) last. Scene 115 draws 17–21 after the stairs and
pillars (2–16) and before the pedestal column 22 (type 3) and the stand box 23 (slot 1), which
therefore cover the discs' middle.

#### Type 4: seg8:0x50ec, the flat triangle (333 instructions)

```
// cdecl; args as in 1.1. All "word" results are lo16 of the value shown.
// P = mul(d4c, d3c), d3c = DGROUP:0xd3c = sext(d28) (the box's projection above)
for i in 1..3 (point i = (x_i, depth_i)):                  [seg8:0x50fb-0x51c0, 0x51e9-0x5291, 0x52b7-0x537b]
    s_i  = ldiv(P, ldiv(mul(depth_i, d3c), 1000) + d4c)    // dword, = Projection::scale(depth_i)
    Yb_i = word(ldiv(mul(s_i, d48), 2000)) + d2e           // = Projection::yb(s_i)
    x_i' = word( word(ldiv(sext16(c6c − Yb_i) * 1000, d44))   // 16x16 imul kept whole
               + word(ldiv(mul(x_i, s_i), 1000))
               + trunc16((W − d28) / 2) )                   // = Projection::centre(Yb_i) + lo16(x_i·s_i/1000)
    h_i  = word(ldiv(mul(s_i, k), 1000))                    // [bp-0x16], [bp-0x1a], [bp-0x1e]
// first half: from point 1 (front) to the depth of point 2       [seg8:0x537e-0x541b]
xi = word(x1' − word(ldiv((i32)sext16(x1' − x3') * (i32)sext16(Yb1 − Yb2),   // 16x16 `imul si`, 32-bit product
                           sext16(Yb1 − Yb3))))                               // `cwd` divisor; Yb1 = Yb3 faults
P0 = (xi, Yb2 − h2), P1 = (x2', Yb2 − h2)
if (xi > x2') swap P0.x, P1.x                                  // signed `jle` at seg8:0x53dc
P2 = P3 = (x1', Yb1 − h1)
seg8:0x1fe6(P, col, peak, L, A = Yb1, B = Yb2, 2, rows = 1)
// second half: from the depth of point 2 to point 3 (back)        [seg8:0x541e-0x5464]
P3 = (P0.x, P0.y), P2 = (P1.x, P1.y)          // the previous back edge becomes the front edge
P0 = P1 = (x3', Yb3 − h3)
seg8:0x1fe6(P, col, peak, L, A = Yb2, B = Yb3, 2, rows = 1)
```

The point array is at [bp−0x3e]: P0 = ([bp−0x3e], [bp−0x3c]), P1 = ([bp−0x3a], [bp−0x38]),
P2 = ([bp−0x36], [bp−0x34]), P3 = ([bp−0x32], [bp−0x30]); the strip filler reads P[k] at +4k
(seg8:0x1ffa-0x2010) [BYTES ISPACE.DLL seg8:0x1ffa-0x2010]. Its arguments are (points far,
colour, peak, level, A, B, a word it overwrites with 5, rows flag) (the strip filler above), here pushed
`1, 2, B, A, L, peak, col, ss:[bp−0x3e]` [BYTES ISPACE.DLL seg8:0x53ff-0x541b seg8:0x5448-0x5464].
Note the first half's left/right P0.x/P1.x are the projected x2' and xi (the point on the edge
1–3 at Yb2's row, interpolated by Yb), both at the height h2 of point 2. No GDI call of its own,
no rand(), no sound, no slot. The shading is the strip filler's: each strip's level
sar16(lo16(L2·(Yi − d2e)²/(c6c − d2e)²), 1), L2 = sext(lo16(2L)) (the strip filler above), so the
star is darker at the back.

#### Type 5: seg8:0x4206, the disc (1338 instructions)

Locals and their roles (all `[bp−n]`): 0x74/0x72 L2 dword; 0x9c/0x9a R dword; 0xc0/0xbe s_f;
0xc2 Yb_f; 0xc6 zp_f; 0xca szp_f; 0x0e/0x0c s (current sample); 0xcc Yb_m; 0xd0 xp_m; 0xd4 sxp_m;
0x42 centre_m; 0x8c / 0x84 left_m; 0x88 / 0x80 right_m; 0x8a bot_m; 0x82 top_m; 0x86 bot_f; 0x7e
top_f; 0x1e/0x1c Ry dword; 0x1a/0x18 Rs dword; 0x94/0x92 Xl; 0x98/0x96 Xr; 0xac/0xaa Y + SX;
0xb0/0xae Y; 0xa0/0x9e the loop variable (xw, later yw); 0xb4/0xb2 Yc = Y + R; 0x38, 0x3a, 0x3c
the current sample's x, bottom, top (cap: x_left, —, y); 0x36 the cap's x_right; 0xba, 0xb8,
0xb6, 0xbc the previous sample's x, bottom, top, x_right; 0x60/0x64/0x5e/0x62 the last drawn
strip's left/right/y; 0x68/0x6c the strip before it (pl, pr); 0x6e the old brush.

```
// set-up                                                        [seg8:0x4216-0x450c]
L2  = sext(word(2·L))                                           // [bp-0x74] dword
R   = ldiv(SX, 2)                                               // [bp-0x9c] dword, 32-bit divide
s_f = s(Y);  Yb_f = Yb(s_f)
zp_f = ldiv(mul(Z, s_f), 1000);  szp_f = ldiv(mul(SZ, s_f), 1000)
s_m = s(ldiv(SY, 2) + Y);  Yb_m = Yb(s_m)                       // SY is read only here
xp_m = ldiv(mul(X, s_m), 1000);  sxp_m = ldiv(mul(SX, s_m), 1000)
centre_m = word(centre(Yb_m) + word(xp_m))
hm = word(ldiv(sxp_m, 2))
left_m = centre_m − hm;  right_m = hm + centre_m
bot_m = Yb_m − word(ldiv(mul(Z, s_m), 1000))
top_m = bot_m − word(ldiv(mul(SZ, s_m), 1000))
Rs  = sext(trunc16((right_m − left_m) / 2))                     // `cwd; sub ax,dx; sar ax,1; cwd`
bot_f = Yb_f − word(zp_f);  top_f = bot_f − word(szp_f)
Ry  = sext(word(top_f − top_m));  if (Ry == 0) Ry = 1           // [bp-0x1e] dword
Xl  = X − ldiv(SX, 2);  Xr = ldiv(SX, 2) + X;  Yfar = SX + Y    // 32-bit
dc2 = mul(sext(c6c − d2e), sext(c6c − d2e))
K(Yb) = ldiv(mul(L2, mul(sext16(Yb − d2e), sext16(Yb − d2e))), dc2)   // pushes: dc², L2, (Yb−d2e)²
// a sample on the circle's edge at x = xw (both side loops)       [seg8:0x4556-0x4757, 0x48d3-0x4ad8]
sample(xw, far):
    negsq = mul(X − xw, xw − X)                                 // [bp-0xd4] = −(xw − X)²
    q     = mul(R, R) + negsq                                   // [bp-0x78]
    g     = labs32(R) − ldiv(mul(labs32(xw − X), 3), 4)         // seg2:0x824 twice; 3|d|/4
    r     = sext(word(isqrt(q, g)))                             // seg6:0x7f52, AX only, then `cwd`
    depth = far ? r + R + Y : R − r + Y                         // far edge / near edge
    s     = s(depth);  Yb = Yb(s)                               // [bp-0xe], [bp-0x5a] = [bp-0xd8]
    x     = word(centre(Yb) + word(ldiv(mul(xw, s), 1000)))     // [bp-0x38]
    (dead: ldiv(mul(Z, sext(word(s))), −1000) is computed and dropped at seg8:0x46eb / 0x4a6c)
    bottom = word(word(ldiv(mul(Z, s), −1000)) + word(ldiv(mul(s, d48), 2000)) + d2e)   // = Yb − word(Z·s/1000)
    top    = bottom − word(ldiv(mul(SZ, sext(word(s))), 1000))  // note sext(lo16(s)) here
// loop 1, far edge; loop 2, near edge                             [seg8:0x4512-0x487a, 0x487d-0x4bfb]
for far in (1, 0):
    for (xw = Xl; xw < ldiv(0, Rs) + Xr; xw += ldiv(SX, Rs)):  // ldiv(0, Rs) = 0; Rs = 0 faults
        prev = (x, bottom, top)                                 // saved before the sample: [bp-0xba], [bp-0xb8], [bp-0xb6]
        sample(xw, far)
        if !(xw > Xl): continue                                 // the first sample never draws
        if far  and !(prev.x > x): continue                     // `jg`  at seg8:0x477a
        if !far and !(prev.x < x): continue                     // `jl`  at seg8:0x4afb
        F = ldiv(mul(negsq, 128), mul(Xl − X, Xl − X)) + 192    // `shl` by 7 through seg3:0x1ca; + 0xc0 with adc
        v = ldiv(mul(F, sext(word(K(Yb)))), 128)
        if v > 0xfff (signed 32): v = 0xfff
        level = word(v sar 1)                                   // 32-bit `sar dx,1; rcr ax,1`
        brush = CreateSolidBrush(seg8:0x27f0(col, peak, level)); old = SelectObject(DC, brush)
        PatBlt(DC, prev.x, prev.top, word(x − prev.x), word(prev.bottom − prev.top), PATCOPY)
        DeleteObject(SelectObject(DC, old))
// the top cap                                                   [seg8:0x4bfe-0x50dd]
Yc = R + Y
if !(top_m > d2e): return                                       // signed `jg` at seg8:0x4c1b
step = ldiv(SX, Ry < 2 ? 2 : Ry)                                // max(Ry, 2), signed 32-bit test
cap: prev row values start as loop 2's last (x, top) and an unwritten [bp-0x36]
for (yw = Yfar; Y − step < yw; yw −= step):                     // signed 32-bit compare
    s = s(yw)
    q = mul(R, R) + mul(Yc − yw, yw − Yc)
    prev = (xl, y, xr)                                          // [bp-0xba], [bp-0xb6], [bp-0xbc]
    g  = labs32(R) − ldiv(mul(labs32(yw − Yc), 3), 4)
    hw = sext(word(isqrt(q, g)))                                // called twice with the same (q, g)
    Ybr = Yb(s)                                                 // [bp-0x5a]
    xl = word(centre(Ybr) + word(ldiv(mul(X − hw, s), 1000)))   // [bp-0x38]
    xr = word(centre(Ybr) + word(ldiv(mul(hw + X, s), 1000)))   // [bp-0x36]
    s16 = sext(word(s))
    y  = word(Ybr − (word(ldiv(mul(Z, s16), 1000)) − word(ldiv(mul(SZ, s16), −1000))))   // = Ybr − Zp − SZp
    if !(Yfar > yw): continue                                   // the first row draws nothing
    h = word(y − prev.y)                                        // [bp+0x26], [bp-0xde]
    level = sar16(word(K(Ybr)), 1)                              // 16-bit `sar ax, 1`
    brush = CreateSolidBrush(seg8:0x27f0(col, peak, level)); old = SelectObject(DC, brush)
    PatBlt(DC, prev.xl, prev.y, word(prev.xr − prev.xl), h, PATCOPY)
    nl, nr, ny = prev.xl, prev.xr, prev.y
    if (Yfar − step > yw):                                      // from the third row on
        for k = 1 .. h − 1:                                     // 16-bit: w = idiv16(mul16(d, k), h)
            if (pl > nl) PatBlt(DC, pl, ny − h + k,     (nl − pl)·k/h, 1, PATCOPY)
            elif (pl < nl) PatBlt(DC, nl, ny − k + h − 1, (pl − nl)·k/h, 1, PATCOPY)
            if (pr > nr) PatBlt(DC, nr, ny − k + h − 1, (pr − nr)·k/h, 1, PATCOPY)
            elif (pr < nr) PatBlt(DC, pr, ny − h + k,     (nr − pr)·k/h, 1, PATCOPY)
    pl, pr = nl, nr
    DeleteObject(SelectObject(DC, old))                         // after the staircases
```

Notes for the implementer:
- Widths: every `word(...)` is a 16-bit register value; sums of words wrap at 16 bits; the
  products and quotients named `mul`/`ldiv` are 32-bit. `labs32` is ISPACE.DLL seg2:0x824 (a cdecl
  one-dword call, `add sp, 4`; above). The shift by 7 is ISPACE.DLL seg3:0x1ca (DX:AX by CL)
  [BYTES ISPACE.DLL seg8:0x47ec-0x47fb seg8:0x4b6d-0x4b7c].
- `isqrt(q, x)` = ISPACE.DLL seg6:0x7f52 (`retf 8`): **q is the first push** ([bp+0xa]) and **x the
  last** ([bp+6]); three passes of { if x < 2 (signed 32) then x = 2; x += ldiv(q − mul(x, x),
  mul(x, 2)) }; it returns AX only, which every caller sign-extends with `cwd` [BYTES ISPACE.DLL
  seg6:0x7f5f-0x7fc5 seg8:0x45ea-0x45f1 seg8:0x4967-0x496e seg8:0x4e91-0x4e98 seg8:0x4f3f-0x4f4a].
  In declaration order ([pitfalls.md](pitfalls.md) "Calls are written in declaration order") it is seg6:0x7f52(q, x); the cylinder uses the same routine. With q = 0 (the far tip
  and the side ends) three steps do not converge: the cap's first drawn strip is about R/32 wide,
  the original's shape.
- seg8:0x27f0(colour, peak, level) is pascal (`retf 6`), here pushed `col, peak, level` after the
  hdc that SelectObject consumes [BYTES ISPACE.DLL seg8:0x47c4-0x4840 seg8:0x4b45-0x4bc1
  seg8:0x501d-0x5075].
- The far-edge loop draws only where the projected x of successive samples falls (rounding steps
  near the ends; for scenes 110 and 115 it draws 3 columns of record 17 and 2 of record 18, then
  the cap covers most of them). The near-edge loop is the visible rim band. Uninitialised locals
  (the first sample's prev values, the cap's first prev x_right, pl/pr before the first strip)
  never reach GDI: the first sample of each loop and the first two cap rows skip the reads.
- The cap's last row can lie past Y (yw ≤ Y, q < 0): its hw is garbage but only its y is used
  (the h of the last strip).
- Loops that would hang or fault in the original, none reached by the five scenes: Rs = 0 (divide
  fault at seg8:0x4535), ldiv(SX, Rs) = 0 or ldiv(SX, max(Ry, 2)) = 0 (an endless loop), Yb1 = Yb3
  in type 4 (divide fault at seg8:0x53b7).  A zero step is an endless loop (an ADR 0016 site).
- GDI: only CreateSolidBrush, SelectObject, PatBlt (PATCOPY 0x00F00021) and DeleteObject on the
  memory DC ISPACE.DLL DGROUP:0x1c66 [BYTES ISPACE.DLL seg8:0x4206-0x50e8]; one brush per column
  or row, created, selected, used and deleted (the staircases use the row's brush). No rand(), no
  sound, no slot.
- Palette entries: through seg8:0x27f0 only, the colour's command-6 ramp DGROUP:0x1c4c[col] ...
  DGROUP:0x1c56[col] at 8 bpp, PALETTERGB above (above). Scene 110 uses ramps 0 (white, 60
  shades) and 1 (blue, 53); scene 115 ramps 0 (60) and 1 (blue, 26).
#### How the disc looks in the oracle

Frames: **k1/f6-47** (13:13:47, the first Hall frame, scene 110: the corridor, the big blue ring and
star in front, the small star on the far pedestal under the arriving ship) and **k1/f6-50** (scene
115: the pillars, the monitor, the stairs and the two white discs with the blue star; f6-48 ...
f6-95 all hold scene 115 with the monitor text). Measured visible extents (from the oracle pixels
owned by each record; x, y inclusive):
- Scene 115 lower disc (r17): x 260..764 (centre 512, half-width 252), y 662..754; greys (70,70,70)
  ... (255,255,255); (512, 750) = (255,255,255), (270, 700) = (94,94,94). Upper disc (r18): x
  286..738 (centre 512, half-width 226), y 620..713; (80,80,80) ... (255,255,255); (330, 645) =
  (142,142,142). Star (r19–21): x 313..713, y 634..671; (0,65,131) ... (0,100,201); (400, 660) =
  (0,90,180).
- Scene 110 ring (r55): x 264..758 (centre 511, half-width 247), y 402..660; (0,27,55) ...
  (0,128,255); (512, 655) = (0,128,255), (300, 560) = (0,88,176). Inner black disc (r56): x
  304..719, y 409..606. Big star (r57–59): x 349..680, y 412..581; (0,29,58) ... (0,91,183);
  (512, 500) = (0,57,115). Pedestal discs (r28, r29): x 456..567, y 339..393.

These are depth-24 colours (the oracle's Wine); a 256-colour display maps them through the command-6 ramps as for scenes 100 and 105 ([ADR 0007](../decisions/0007-palette.md)).

---------------------------------------------------------------------------------------------------
#### Guards the arithmetic needs
- seg8:0x50ec divides by sext(Yb1 − Yb3) (seg8:0x53a5-0x53b7), zero when points 1 and 3 project to the same row. seg8:0x4206 divides by Rs in every loop test and step (seg8:0x452b-0x4535, seg8:0x4512-0x451e and the near-loop copies), zero when right_m − left_m is −1, 0 or 1 (a disc under 2 px wide at its middle depth); by (c6c − d2e)² in K (seg8:0x478e-0x47bc, seg8:0x4b0f-0x4b3d, seg8:0x502f-0x505e), zero when header +0x68·H/1000 equals d2e; and by ldiv(SX, 2)² in F (zero for SX of −1 … 1). What seg3:0x130 does with a zero divisor is not known; the original faults (ADR 0016 sites). [BYTES ISPACE.DLL seg8:0x53a5-0x53b7 seg8:0x452b-0x4535]
- A far-edge column is drawn only when prev_x > cur_x, so its width cur_x − prev_x is always negative; the left-side staircases always have negative widths; the heights prev_bottom − prev_top and cur_y − prev_y can be negative too. The rendering matched the oracle only with Wine's rule for a PatBlt of negative extent (the rectangle spans x + w + 1 … x, [REF Wine dlls/gdi32 get_bounding_rect]); real Windows may place such a rectangle one pixel differently. [OPEN]
- [bp+0x24] (sext8(+0x21)) is never read by the disc, so byte +0x21 has no effect on a type-5 record; [bp+0x26] (the pushed 2) is reused as a scratch word. [BYTES ISPACE.DLL seg8:0x4206-0x50e8]

## What ISPACE.DLL owns
| Area | Owner | Evidence |
|---|---|---|
| Bitmap loading from resources and files, and conversion to device bitmaps | ISPACE.DLL: ordinals 1, 2, 12, 17 and 18 through seg5:0x1b8e and seg5:0x2080 | [BYTES ISPACE.DLL seg5:0x1b8e] [BYTES ISPACE.DLL seg5:0x2080] |
| Sprite helpers: masks, direction frames, mirror blit, bitmap font, frames, bars | ISPACE.DLL: ordinals 6, 15 and 33–36 | see Ordinal notes |
| Drawing the game world each frame | INSPACE. It calls `BitBlt`, `StretchBlt` and `PatBlt` itself with the bitmaps that ISPACE.DLL returns | [BYTES INSPACE.EXE relocation records] |
| Palettes: create, animate, fade | ISPACE.DLL: ordinals 4 and 14. INSPACE selects DGROUP:0x920e into its DCs and calls `RealizePalette` | [BYTES ISPACE.DLL seg5:0x3596] [BYTES seg2:0x1c8f] |
| Sound effects, WaveMix, MIDI music, volumes ([sound.md](sound.md)) | ISPACE.DLL: ordinals 7–9 | [BYTES ISPACE.DLL seg9:0x3677] |
| Options/Setup and its sub-dialogs | ISPACE.DLL: ordinal 10 command 0, dialog procedures 11, 37, 38 and 42 | [BYTES ISPACE.DLL seg9:0x15ae] |
| Restore Game, New Game, Save Game, exit, demo and order dialogs | ISPACE.DLL: ordinal 10 | [BYTES ISPACE.DLL seg10:0x4386] |
| Reading and writing saved-game data | [OPEN]. Both modules do file I/O. INSPACE calls `OpenFile` 20 times, `_lread` once and `_lwrite` twice. Its runtime library's open routine seg5:0xe64 calls `DOS3Call` to open (seg5:0xea6, seg5:0x1075) and create (seg5:0x102f) files. It also reads one byte (seg5:0xfa5) to strip a trailing Ctrl-Z and truncates with zero-length writes (seg5:0xf2c, seg5:0xfdf). ISPACE.DLL calls `OpenFile` 8 times, `_lread` 9 times and `_lwrite` once, in seg10:0x4696 | [BYTES seg5:0xea6] [BYTES seg5:0x102f] [BYTES seg5:0xf2c] [BYTES seg5:0xfb3] [BYTES ISPACE.DLL seg10:0x47dc] |
| Joystick reading | ISPACE.DLL: ordinal 41 | [BYTES ISPACE.DLL seg9:0x3e8a] |
| Frame pacing and game time | INSPACE ([timing.md](timing.md)) | [BYTES seg7:0x0] |

- **WaveMix:** ISPACE.DLL seg9:0x362e loads `WAVEMIX.DLL` once. It checks with `OpenFile(<Windows directory>\WAVEMIX.DLL, OF_EXIST)` that the file exists there, and skips WaveMix when it does not. Otherwise it calls `LoadLibrary("WAVEMIX.DLL")` with the bare name, stores the handle in ISPACE.DLL DGROUP:0x6b4, and resolves eleven functions by name from the name table at ISPACE.DLL DGROUP:0x772. [BYTES ISPACE.DLL seg9:0x364a] [BYTES ISPACE.DLL seg9:0x366b] [BYTES ISPACE.DLL seg9:0x3671] [BYTES ISPACE.DLL seg9:0x3677]

  | Function | Pointer (ISPACE.DLL DGROUP) |
  |---|---|
  | WaveMixGetInfo | 0x17cc |
  | WaveMixConfigureInit | 0x17d0 |
  | WaveMixOpenChannel | 0x19d0 |
  | WaveMixActivate | 0x17d4 |
  | WaveMixFlushChannel | 0x19e0 |
  | WaveMixOpenWave | 0x19cc |
  | WaveMixPlay | 0x19d4 |
  | WaveMixFreeWave | 0x1730 |
  | WaveMixPump | 0x1738 |
  | WaveMixCloseChannel | 0x1718 |
  | WaveMixCloseSession | 0x1734 |

- **Imports:** among INSPACE.EXE, ISPACE.DLL and both FACTORY.EXE builds, only ISPACE.DLL imports `CreatePalette` (GDI.360), `AnimatePalette` (GDI.367), `GetSystemPaletteEntries` (GDI.375), `GetDIBits` (GDI.441) and `CreateDIBitmap` (GDI.442). None of the four imports `StretchDIBits` (GDI.439) or `SetDIBitsToDevice` (GDI.443). [BYTES ISPACE.DLL relocation records] [BYTES INSPACE.EXE relocation records] [BYTES FACTORY.EXE relocation records] [BYTES theworks/FACTORY.EXE relocation records]
  - ISPACE.DLL's MMSYSTEM imports are `sndPlaySound`, `midiOutGetDevCaps`, `midiOutGetVolume`, `midiOutSetVolume`, `waveOutGetNumDevs`, `waveOutGetDevCaps`, `waveOutGetVolume`, `waveOutSetVolume`, `timeGetTime` and `mciSendCommand`. [BYTES ISPACE.DLL relocation records]
- **Timer:** ISPACE.DLL sets one window timer, timer 1 at 50 ms on the window in ISPACE.DLL DGROUP:0x21ae, with `SetTimer` at ISPACE.DLL seg9:0x46d4. It sits in seg9:0x4298, which the Joystick dialog procedure (ordinal 42) calls, and seg9:0x4712 kills it. [BYTES ISPACE.DLL seg9:0x46d4] [BYTES ISPACE.DLL seg9:0x48d9]

## Exports INSPACE does not request
| Ordinals | ISPACE.DLL entries | Role |
|---|---|---|
| 11, 22, 23, 25–28, 30, 37–40, 42 | seg9:0x15cc, seg10:0xf26, seg10:0x3346, seg10:0xec2, seg10:0xdc0, seg10:0x103c, seg10:0xf9c, seg10:0x664, seg9:0x2bf8, seg9:0x2f30, seg10:0x124a, seg10:0x5f96, seg9:0x40da | Dialog procedures. ISPACE.DLL passes their addresses to `DialogBox` |
| 21, 31 | seg10:0x309c, seg9:0x2ac4 | Window procedures. ISPACE.DLL writes them into the `WNDCLASS` at ISPACE.DLL DGROUP:0x2022 and calls `RegisterClass` (seg10:0x42b9, seg9:0x2ab8) |
| 13, 16, 19, 20 | seg5:0x505a, seg5:0x700a, seg6:0x79b8, seg6:0x8266 | Requested by FACTORY.EXE only |
| 43 | seg2:0x26 | `WEP` (resident name), returns 1 |
| 44 | seg3:0xbc2 | Returns 0. No module requests it |

[BYTES ISPACE.DLL seg9:0x15a8] [BYTES ISPACE.DLL seg10:0x4266] [BYTES ISPACE.DLL seg9:0x2a76] [BYTES ISPACE.DLL seg2:0x26] [BYTES ISPACE.DLL seg3:0xbc2]

- FACTORY.EXE from the game requests 21 ordinals from ISPACE.DLL: 1–10, 12–20, 29 and 36. [BYTES FACTORY.EXE seg4:0x30eb] [BYTES FACTORY.EXE seg4:0x3393]
- INSPACE.SCR contains the string `ISPACE.DLL`. Whether the screen saver loads it, and which ordinals it uses, is [OPEN].
