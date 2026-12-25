// VIRUSES (pool 9; docs/re/hazards.md 2.1-2.3 and 2.7, work/analysis/m5/s5-viruses.md section 2
// and its Port plan items 1 and 3, with s5-viruses-verify.md: claims 11-24 CONFIRMED, Omissions
// 1, 2, 4 and 9): the mover seg12:0x532c with the recharge clock DGROUP:0x1c2e, and the cells of
// image slot 0x16 that it draws from, seg10:0x58ce. M5 stage 5 part B, track VIRUSES.
//
// The template (seg10:0xb94's pool-9 block) and the placement seg10:0xa26 are the set-up's
// (src/world/setup_templates.cpp apply_templates, setup_place.cpp place_pool9) and write neither the charge byte +0x50 nor
// `damage` +0x1e [BYTES seg10:0x11ec-0x12a7 seg10:0xa26-0xb93] (verified claim 9). The pools keep
// their records across waves (records.h Pools::realloc keeps the leading records, as
// GlobalReAlloc(…, 0x42) does), so a pool-9 record reused by a later wave of the process starts
// with the charge and the damage the last wave left in it, as the bytes do; whether another site
// resets them is [OPEN] (hazards.md 2.3, s5-viruses-verify.md Omission 4: a scan of every store
// to +0x1e and +0x50 finds no pool-9 site) [BYTES seg6:0x1bb1 seg9:0x2619].
//
// The strike itself is lightning.h's seg11:0xa234 with a pool-9 source (the green bolt, the
// virus's amount rand() % (c / 2) + c / 3, the infection of an icon, the dispatch and both
// charges); the hit and the death of a virus are the dispatcher's (collide.h dispatch) and the
// generic seg7:0x2652 / seg12:0x274a; the virused icon and the virused ship are capture.h's and
// the pilots'.
//
// 16-bit arithmetic as the original's (ADR 0013 decision 7). Portable, no Win32.
#pragma once

#include <cstdint>
#include <functional>

#include "world/lightning.h"
#include "world/records.h"
#include "world/sprite.h"

namespace is::world {

struct UpdateCtx;
class World;

// ---- constants [BYTES seg12:0x54f1 seg12:0x5546 seg12:0x5565 seg12:0x5582 seg12:0x552a
// seg12:0x55f5 seg12:0x53c5 seg12:0x53de seg12:0x542c seg12:0x55a2 seg12:0x5436 seg12:0x55ac
// seg12:0x55e4 seg12:0x5620 seg12:0x541a]
constexpr int kSlotVirus = 0x16;                 // DGROUP:0x3a14 = DGROUP:0x39e8 + 2·0x16
constexpr std::int8_t kVirusChargeCap = 100;     // `cmp byte [bx+0x50], 0x64; jge`
constexpr std::int8_t kVirusSpinFloor = 12;      // `cmp al, 0xc; jge`
constexpr std::int16_t kVirusAngleMax = 899;     // 0x383
constexpr std::int16_t kVirusCellAngle = 100;    // `mov cx, 0x64; idiv`: frame = angle / 100
constexpr std::int8_t kVirusStrikeCharge = 20;   // `cmp byte [bx+si+0x50], 0x14; jg`
constexpr std::int16_t kVirusStrikeRange = 200;  // `cmp ax, 0xc8; jl`: seg8:0x285a cells (1600 units)
constexpr std::int16_t kVirusSpeedLimit = 30;    // `push 0x1e` before seg8:0x1d54
constexpr std::uint32_t kVirusRechargeMs = 1000; // `add ax, 0x3e8; adc dx, 0`

// The mover's state beyond the pools: dword DGROUP:0x1c2e, the one recharge clock of every virus.
// BSS, so 0 at start-up; written only at seg12:0x5626 / 0x5629 and never reset at a wave start,
// so the first virus pass of the process recharges at once (verified claim 12) [BYTES
// seg12:0x5607-0x5629].
struct VirusState {
    std::uint32_t recharge_due = 0;  // DGROUP:0x1c2e (low word) / DGROUP:0x1c30 (high word)
};
// The World's VirusState.
VirusState& virus_state(World& w);
const VirusState& virus_state(const World& w);

// The key seg12:0x532c builds for its calls: `mov al, [bp-4]; cbw; or ah, 9`, sext8(i) | 0x900,
// which is pool·256 + i for i < 128 [BYTES seg12:0x5424-0x5428 seg12:0x559a-0x559e].
std::int16_t virus_key(int i);

// The spin step of a charge c: max(c, 12) by a signed byte compare, negated for a negative charge
// (so -12) (verified claim 14) [BYTES seg12:0x5540-0x5556].
std::int16_t virus_spin_step(std::int8_t charge);
// The spin of record V: `frame` +0x28 = word +0x26 / 100 (16-bit signed `idiv`) first, then +0x26
// += the step, 0 when it exceeds 899 and 899 when it is negative, the overshoot dropped (verified
// claims 13, 15) [BYTES seg12:0x552a-0x5582].
void virus_spin(ObjectRecord& v);

// ---- the calls out
class VirusHost {
public:
    virtual ~VirusHost() = default;
    // seg13:0x59e8(pool, rec), cdecl, "shown in a target display" (track PICTURES' target_shown.h
    // with the HUD's words): the default asks virus_links().shown, and without a link logs once
    // and answers 0 (the virus spins only while on screen then).
    virtual bool shown(int pool, int rec);
    // seg11:0xa234(9, i, tpool, trec), cdecl [BYTES seg12:0x53f1-0x5401] (verified claim 23): the
    // default runs lightning.h lightning_strike on World w with lightning() and bolt(), the frame's
    // rand() (c.flight.rng), `now` DGROUP:0x1e50, the frame's Blitter and DGROUP:0x943a / 0x943c.
    virtual StrikeOutcome strike(UpdateCtx& c, World& w, int i, int tpool, int trec);
    // The LightningHost and the bolt's words the default strike uses: lightning.h
    // linked_lightning_host() and the World's bolt_state().
    virtual LightningHost& lightning();
    virtual BoltState& bolt(World& w);
};

// The program's links (the glue fills them; an empty slot keeps VirusHost's default).
struct VirusLinks {
    std::function<bool(int pool, int rec)> shown;  // seg13:0x59e8
};
VirusLinks& virus_links();
// The VirusHost over virus_links().
VirusHost& linked_virus_host();

// seg12:0x532c, far, no arguments (verified claims 11-24, Omission 9) [BYTES seg12:0x532c-0x5635]:
// for i < DGROUP:0x9418 (re-read per turn) with `state` 0, in this order:
//  1. the recharge: while dword DGROUP:0x1c2e < now (32-bit unsigned, strict) a signed charge
//     below 100 gains 1 (8-bit `inc`), on or off screen;
//  2. the spin (virus_spin) when `on_screen` != 0 or seg13:0x59e8(9, i) != 0;
//  3. off screen: seg8:0x1d54(key, 30) and seg8:0x1b54(key, 3) when DGROUP:0x9142 % 3 = 0 (16-bit
//     signed `idiv`); on screen: seg8:0x1d54(key, 30), seg8:0x1b54(key, 1), `src_x` = (size +
//     gap)·frame + gap (16-bit), `src_y` = gap, seg8:0xb76(key, 1, DGROUP:0x3a14, 0), and with a
//     signed charge above 20 the strike search: for p = 0 ... DGROUP:0x9324 (signed) the records
//     r < DGROUP:0x9406 + 2p in index order, skipping `state` != 0, pool 9, `mass` 0 and an icon
//     with `capturable` +0x53 = 2, and a seg8:0x285a distance of 200 cells or more; the first
//     record left is struck at once in pools 0 and 6, elsewhere only when sext8(charge) >
//     rand() % 100 (the charge re-read per pool); struck or not, the search goes on with the next
//     pool;
//  4. on screen and not `collided` (+0x1c, both read after the draw): DGROUP:0x943a = 9,
//     DGROUP:0x943c = i, the pair finder seg8:0x50aa(key), and on a hit the response
//     seg8:0x546c(hit, &vx, &vy, extent + 2, mass) and the dispatch seg8:0x5df2(9, i, hit >> 8,
//     hit & 0xff, its result).
// After the loop, with DGROUP:0x9418 != 0 and DGROUP:0x1c2e < now: DGROUP:0x1c2e = now + 1000.
// The mover plays no sound itself (BOLT.WAV is the strike's, CRACK.WAV the dispatcher's, KABOOM
// the destroy's). The draw, the pair finder, the speed limit and the integrator are UpdateHost's
// and flight.h's, as for the rocks.
void move_viruses(UpdateCtx& c, World& w, VirusState& s, VirusHost& h);
// The same on the World's virus_state() and linked_virus_host(): the wave frame's call at
// seg7:0xcdd, after the rock mover.
void move_viruses(UpdateCtx& c, World& w);

// ---- the cells, seg10:0x58ce(arg) [BYTES seg10:0x58ce-0x5b2f] (shell.md "Logo cells",
// ship-contact.md: slot 0x16 from IGRAPHIC #340)

constexpr int kGraphicVirus = 0x154;  // IGRAPHIC.DLL #4000 340: 333 x 37, nine 37 x 37 cells [BYTES seg10:0x5921]
constexpr int kVirusCell = 0x25;      // 37, [bp-8] [BYTES seg10:0x58ff]
constexpr int kVirusCellGap = 5;      // [bp-0xa] [BYTES seg10:0x5904]
constexpr int kVirusCells = 9;        // `cmp [bp-4], 9; jge` [BYTES seg10:0x59e9]
constexpr int kVirusSheetW = kVirusCell * 9 + kVirusCellGap * 10;  // 383 [BYTES seg10:0x596c-0x5976]
constexpr int kVirusSheetH = kVirusCellGap * 2 + kVirusCell;       // 47 [BYTES seg10:0x5977-0x597f]

// seg10:0x58ce(arg) in the normal mode (DGROUP:0x9130 = 0): returns at once while slot 0x16
// (DGROUP:0x3a14) holds a DC [BYTES seg10:0x58db-0x58e7]; else #4000 340 through
// seg10:0x6c02(340, 3 when `enhance` (INI Enhance, DGROUP:0x8fe8) != 0 else 0, -1) into a DC of
// its own, a 383 x 47 image in slot 0x16 (bitmap DGROUP:0x3afc), PatBlt BLACKNESS, the nine cells
// k = 0 ... 8 BitBlt SRCCOPY from (37k, 0) to (5 + 42k, 5) at 37 x 37, the source freed, and with
// arg != 0 seg10:0x6308(0x16, -1, -1, -1) at `size_level` (DGROUP:0x9156, rescale.h
// rescale_image) [BYTES seg10:0x58fb-0x5a21 seg10:0x5aea-0x5b26]. The wave load calls it with 1
// when pool 9 has an in-use count (seg9:0x2707-0x2710), the rescale's reload with 1
// (seg10:0x959d), the intro with 0 (src/intro keeps its own cells). The DGROUP:0x9130 != 0 mode
// (DGROUP:0x9656, the seg18 cells) is M6: logged once, nothing built. The word DGROUP:0x928a and
// the palette selections are the renderer's (ADR 0007).
void build_virus_cells(Blitter& out, ImageSlotTable& images, std::int16_t enhance, int size_level,
                       int arg = 1, std::int16_t inner_demon = 0);

// ---- the virused ship's key exit, seg11:0x6b72-0x6c67 (hazards.md 2.5 "The keys", verified claim
// 36) [BYTES seg11:0x6b72-0x6c67]

// What a state-1 WM_KEYUP (0x101) does in the head of seg11:0x6b64 before the rest of the key-up
// decode (seg11:0x6c6c):
enum class KeyUpExit : std::uint8_t {
    kNone,      // not ESC, nor 'R' with DGROUP:0x95bc = 0: on to the rest of the decode
    kRaceEnd,   // a kind-6 race's ESC (seg11:0x6bb7-0x6c31): seg10:0x744c(0x14), DGROUP:0x9eb5 = 1,
                //   seg11:0x488c(0), seg12:0x3e98 over the course, the ships' race words (M6)
    kAbort,     // PostMessage(DGROUP:0x16, 0x991, 0, 0), the exit dialog (seg11:0x6c47-0x6c54)
    kHeld,      // ESC in a player game while DGROUP:0x934e <= 2 (signed): nothing (seg11:0x6c40-0x6c45)
    kGameOver,  // DGROUP:0x13de = 1, DGROUP:0x968e = 0, seg9:0xd6c: the game ends to the title with
                //   no exit dialog, as in the demo (seg11:0x6c5b-0x6c67)
};
// `key` is the WM_KEYUP's wParam ([bp+0xa]); `player_game` DGROUP:0x95bc (0 in the demo and while the
// computer flies a virused player's ship); `wave_kind` DGROUP:0x9320; the race bytes DGROUP:0x9eb5,
// DGROUP:0x9eb4 and DGROUP:0x38c9, the second character of the wave's directory path (':' means a disk
// directory, core.md); `seconds` the wave's seconds DGROUP:0x934e:
//  - ESC (0x1b), or 'R' (0x52) only with DGROUP:0x95bc = 0, goes on; any other key is kNone
//    [BYTES seg11:0x6b7b-0x6b8e];
//  - in a kind-6 wave with byte DGROUP:0x9eb5 = 0, byte DGROUP:0x9eb4 != 0 and byte DGROUP:0x38c9
//    != ':' an ESC ends the race [BYTES seg11:0x6b91-0x6bb7];
//  - otherwise DGROUP:0x95bc != 0 with ESC posts 0x991 when DGROUP:0x934e > 2, else nothing; and
//    DGROUP:0x95bc = 0 (ESC or 'R') ends the game [BYTES seg11:0x6c33-0x6c67].
KeyUpExit key_up_exit(std::uint16_t key, std::int16_t player_game, std::int16_t wave_kind, std::uint8_t race_over,
                      std::uint8_t race_started, std::uint8_t path_second_char, std::int16_t seconds);

}  // namespace is::world
