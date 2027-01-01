# Defenders (pool 2)

The pool-2 objects an icon launches, the 0x24-byte entry that steers them, the mover seg8:0x8256, the shot, the death and the changes of owner and target. Addresses are `INSPACE.EXE` `segN:0xOFF` (DGROUP is seg19) unless a module is named. Notation as [world.md](world.md): `/` truncates toward zero, `lo16()` keeps the low word of a 16-bit `imul`, `sext()` sign-extends, "now" is the dword DGROUP:0x1e50. The hit dispatcher is in [core.md](core.md), the commands that order defenders in [pilots.md](pilots.md), the viruses and hazards in [hazards.md](hazards.md). [DESIGN]

## 1. The count, the launch and the warning

### 1.1 How many a wave holds

- **Units at generation.** The generator seg9:0x3202 sets the unit count DGROUP:0x932e (8 pool-2 records per unit) at seg9:0x46ef-0x4775:
   - 0 when the completed-wave count DGROUP:0x91f8 < 1 at generation, so **the generator gives wave 1 of a new game no defenders** (the rewrite of 1.2 can add some) [BYTES seg9:0x46ef seg9:0x46f6];
   - else `u = rand() % 3 + L/2 − 1` (16-bit signed, L/2 toward zero), floored at 0 [BYTES seg9:0x46fe-0x4721], where L = DGROUP:0x9334 is the rating level (count of the 12 thresholds 26000 … 700000 at DGROUP:0x9bc below the rating DGROUP:0x5078, globals.md) **as the generator has already adjusted it** in this run (its opponent-mix switch at seg9:0x3833 can lower it by 1, set max(L − 2, 1), raise it by 1 or by 6: seg9:0x388b seg9:0x38fc seg9:0x39b6 seg9:0x39f1; seg9:0x3cff and seg9:0x3d1d add 1 in further cases);
   - capped at 4 when `Detail` DGROUP:0x9208 ≥ 3, 3 when `Detail` = 2, 2 when `Detail` ≤ 1 [BYTES seg9:0x4727-0x4761];
   - 0 in Demon's Gate (DGROUP:0x92e8 ≠ 0) and in a race (kind DGROUP:0x9320 = 6) [BYTES seg9:0x4767-0x4775].
   - So per wave from wave 2 on: L ≤ 1 → u = 1 with chance 1/3 (rand()%3 = 2), else 0; L = 2 or 3 → u ∈ {0, 1, 2}, chance 2/3; L ≥ 4 → u ≥ 1 always.
- **The rewrite at the briefing entry** (seg9:0x5cca, after the placement) [BYTES seg9:0x5e64-0x5ee4]: n = icons 0 … 7 with `state` 0 (seg9:0x5df0-0x5e1e). n = 0 → u = 0. Else, when lo16(n·u)·4 + DGROUP:0x992 > DGROUP:0x932a + 10 (signed), u = max(0, (DGROUP:0x932a − DGROUP:0x992 + 20) / (4n)) (16-bit signed idiv). Then INI `Complex` (DGROUP:0x8ff8) = 0 caps u at 1, `Complex` = 1 caps it at 2; `Complex` ≥ 2 leaves it. DGROUP:0x992 += lo16(n·u)·4; the pool-2 allocated count DGROUP:0x92f0 = u << 3.
   - DGROUP:0x932a is the wave budget (Complex 0 → 130, 1 → 220, 2 → 310, 3 → 420, 4 → 2000; ramped while DGROUP:0x91f8 < 10, world.md "Difficulty inputs"). With `Complex=4` the budget test practically never cuts u; with `Complex=0` it can cut u to 0 at early waves.
- **They do not exist at the wave start.** The load sets the pool-2 in-use count DGROUP:0x940a = 0 [BYTES seg9:0x24c0] and only seg7:0x2080(2, −1) at the end of a launch raises it. The placement seg9:0x6624 sets the launch clock DGROUP:0x1e6c = now + 10000 [BYTES seg9:0x693c-0x6946]. In each wave pass (state 1) with DGROUP:0x1048 ≠ 0 (cheat F9 clears it), once now ≥ DGROUP:0x1e6c (unsigned) and DGROUP:0x92f0 ≠ 0, the pass sets DGROUP:0x1e6c = now + 10000 and calls the launch seg8:0x9464 [BYTES seg7:0x886-0x8b2]. Because the briefing normally lasts more than 10 s after the placement, **the first launch is on the first wave frame**, unless ESC ended the briefing within 10 s of its start; then one launch every 10 s.
- **Each launch** (seg8:0x9464, nothing in Demon's Gate): for every icon i < DGROUP:0x9406 (= 8) with `state` 0, the first record k = i, i + 8, i + 16, … < DGROUP:0x92f0 whose `state` ≠ 0 is launched (one per icon per launch), with sound 0x18 at the icon. So **each icon holds u defenders, records i + 8m**, and a destroyed defender is relaunched by its icon at the next 10 s tick while that icon is in play. The defender appears at its icon + (−48, −240) world units on its first mover pass.

- **Memory words.** DGROUP:0x932e (units), DGROUP:0x92f0 (allocated pool-2 records, 8 per unit, also the word DGROUP:0x92ec + 2·2), DGROUP:0x940a (in-use count: highest launched record + 1), dword DGROUP:0x1e6c (next launch time), DGROUP:0x914e (warning played), DGROUP:0x1048 (1 = launches on), DGROUP:0x9334 (rating level), DGROUP:0x8ff8 (`Complex`), DGROUP:0x9208 (`Detail`), the entries (0x24 bytes from DGROUP:0x52ec) and the pool-2 objects through the far pointer DGROUP:0x1e00 (0x70 bytes each: +0x04 x, +0x06 y, +0x0c vx, +0x0e vy, +0x18 `state`, +0x1a `on_screen`, +0x1e damage, +0x28 heading). [BYTES seg9:0x46ef seg9:0x5e64 seg8:0x9464]
- **The briefing's DEFENDERS page** (phase 7) runs only when DGROUP:0x91f8 = 1 (or the help window DGROUP:0x9460 is open) and DGROUP:0x92f0 ≠ 0. A wave with DGROUP:0x91f8 = 1 at its briefing was generated with DGROUP:0x91f8 = 0, which holds no defenders, so without the help window the page never shows. [BYTES seg17:0x25b-0x26e seg17:0x47a-0x48d]
- **The wave number's effect** ("more defenders at higher waves and more aggressive" [MANUAL Icons]): the count comes only through DGROUP:0x91f8 ≥ 1 at generation, the rating level L (u = rand() % 3 + L/2 − 1) and the budget ramp of the first ten waves; the steer and shoot tick DGROUP:0x9452 comes every max((55 − DGROUP:0x91f8)·4, 110) ms (216 ms in wave 1, 110 ms from wave 28) [BYTES seg8:0x8288-0x82ad]; shots only while DGROUP:0x91f8 ≥ 4 and L ≥ 5 [BYTES seg8:0x9109-0x9115]; the escalation 10 → 15 only while DGROUP:0x91f8 > 4 [BYTES seg8:0x8ddf]; a defender is destroyed when its damage exceeds lo16((L + 26)·5) [BYTES seg8:0x9661-0x9676].

### 1.2 The placement's rewrite can add records
The placement seg9:0x5cca calls the load seg9:0x22b4 (at seg9:0x5d3c), which runs the generator, sets DGROUP:0x92f0 = 8u, reallocates pool 2 to that many records and runs the templates (seg10:0xb94, seg10:0x69a); the rewrite of 1.1 comes after. With S = DGROUP:0x932a − DGROUP:0x992 (DGROUP:0x992 already holds the icons' cost: seg9:0x5e20-0x5e26 adds 4n before the call to seg9:0x6624, and the test at seg9:0x5e64-0x5e81 runs after it), the rewrite fires when 4nu > S + 10 and gives floor((S + 20)/(4n)); all arithmetic is 16-bit signed. It raises u exactly when S + 10 < 4nu ≤ S + 20 − 4n, which needs n ≤ 2: for n = 1, S in 4u − 16 … 4u − 11 (u = 4 and S = 2 give 5; u = 1 and S = −7 give 3; u = 0 and S in −16 … −11 give 1 or 2, so even wave 1, Demon's Gate and race waves, which have u = 0, can get defenders); for n = 2, S in 8u − 12 … 8u − 11 (u = 2, S = 4 gives 3). `Complex` 0 and 1 cap the result at 1 and 2. DGROUP:0x92f0 is also pool 2's allocated-count word, so the launch pass reaches records past the pool block the load allocated (above k = 31 the entries would fall in the brush table at DGROUP:0x576c). The records above the load's count get neither the template nor the reset of 2.1. Such waves occur in play: they need one or two icons and a slack in the narrow ranges above, and `tests/debug/no-defenders.txt` plays the port into one whose load made no defender. The port's guard is [ADR 0016](../decisions/0016-undefined-reads.md)'s [DESIGN]. The launch's own guard for Demon's Gate and the kind-6 reset of DGROUP:0x92f0 at seg9:0x25a7 (which the rewrite overwrites later) do not prevent it in a race wave. [BYTES seg9:0x5d3c seg9:0x24dc-0x24e3 seg9:0x2600-0x2619 seg9:0x5e64-0x5ee4]
- **The original faults in such a wave.** A wave loaded without defenders whose count the rewrite raised ended in a page fault on read access to 0xffffffff on the first wave frame, which is how this Wine reports a read past the block, in three natural waves at `Complex` 0 with one icon. The fault is the recount of seg7:0x2080(2, −1) at seg7:0x20f6, which ends every launch pass and starts from the allocated count, so it needs no defender to be launched. The block's one record can be zero or hold an earlier wave's data (`state` 1); both fault. [ORACLE defenders-0002] [BYTES seg8:0x954f seg7:0x20f6]
- The same holds for any count raised above the load's block: at `Complex` 1 a load of one unit raised to two faulted at the same address (seen once). With the count forced into a wave of two icons the fault comes in the launch at seg8:0x94a3, reading icon 1's record 1. [ORACLE defenders-0002]

### 1.3 The launch seg8:0x9464 and the clock

The launch is cdecl with no arguments; its caller is seg7:0x8ad.
```
if DGROUP:0x92e8 != 0 or DGROUP:0x1048 == 0: return            ; seg8:0x9472-0x9480
for i = 0; i < DGROUP:0x9406; i++:                                ; pool-0 in-use count (8)
    if icon(i).state (+0x18 via DGROUP:0x1df8) != 0: continue     ; seg8:0x953b-0x9544
    for k = i; k < DGROUP:0x92f0; k += DGROUP:0x9406:             ; seg8:0x948b-0x9497
        if pool2(k).state == 0: continue                          ; seg8:0x949f-0x94a8
        seg10:0x754a(0x18, 0, i, 1)                               ; sound at the icon
        E(k).ox, oy = -48, -240                                   ; dword 0xff10ffd0 at DGROUP:0x52ec
        pool2(k).vx = 70; pool2(k).vy = -130; pool2(k).state = 0; byte +0x2e = 0
        E(k)+0x10 = -1; pool2(k).damage(+0x1e) = 0; E(k)+0x08 = 0
        owner = (0, i); row = 0; target = (0, i); state = 0
        break                                                      ; [bp-6] = DGROUP:0x92f0
seg7:0x2080(2, -1)                                                ; in-use count = last in play + 1
```
[BYTES seg8:0x9464-0x9562] No rand(), no message line. Untouched at launch: the homing flag, the spin dword, the gain, x/y (the first mover pass sets them), heading. The inner loop's step DGROUP:0x9406 is the pool-0 in-use count, 8 in every wave (seg9:0x24b5).
- seg7:0x2080(p, −1) (cdecl; second argument unread): for p in {1, 2, 4, 5, 6, 7, 8, 9, 10, 11, 0x13} it scans r = DGROUP:0x92ec + 2p down to 1 and sets the in-use count DGROUP:0x9406 + 2p = r at the first r whose record r − 1 has `state` 0 or byte +0x51 ≠ 0, and 0 when none [BYTES seg7:0x2080-0x2127].

### 1.4 The warning seg8:0x9564

```
if DGROUP:0x92e8 != 0 or DGROUP:0x1048 == 0: return
for i = 0; i < DGROUP:0x9406; i++:
    if icon(i).state != 0 or icon(i).on_screen == 0: continue
    for k = i; k < DGROUP:0x940a; k += DGROUP:0x9406:             ; bound: the IN-USE count
        if pool2(k).state != 0:
            seg10:0x754a(0x17, 0, i, 1); DGROUP:0x914e = 1; return
```
[BYTES seg8:0x9564-0x95f1] So it plays only when an on-screen icon has a dead defender among the records already launched, once per launch period (the pass clears DGROUP:0x914e at each launch, seg7:0x8b2, and calls it while now ≥ DGROUP:0x1e6c − 500 with DGROUP:0x914e = 0, seg7:0x8b8-0x8d0).

The call site is inside the DGROUP:0x1048 ≠ 0 block of the wave pass: it calls seg8:0x9564 when dword DGROUP:0x1e6c − 500 ≤ now (unsigned) and DGROUP:0x914e = 0, so the warning sounds from 500 ms before a launch and once per launch period. Because seg8:0x9564 scans k < DGROUP:0x940a (0 after the load until the first launch, then one past the highest live defender), the first launch of a wave gets no warning, and a later one only when a dead defender lies below the highest live one. [BYTES seg7:0x8b8-0x8d0]

### 1.5 The pool-2 object and the entry at the wave start

- The template seg10:0x69a (called by the load seg9:0x22b4 at seg9:0x264b on every load) runs for k < DGROUP:0x92f0 as the load set it: pool-2 object `state` = 1, E+0x10 = −1, state = row = E+0x08 = flag = 0, gain by unit. It does not touch the owner, target, offset or spin words. [BYTES seg10:0x6a8-0x72b seg9:0x264b]
- The pool-2 object template (seg10:0xb94, k < DGROUP:0x92f0) [BYTES seg10:0xd31-0xdc5]: `size` +0x22 = (14 << Size) >> 1, `gap` +0x24 = (2 << Size) >> 1, `extent` +0x20 = 104, `mass` +0x44 = 55, `blast_size` +0x48 = 0, `hit_sound` +0x42 = 7, byte +0x2f = 4, `radar_color` +0x4c = 0x0000FFFF, `radar_draw` +0x62 = seg11:0x3914, `on_damage` +0x5e = seg8:0x95f2, `capturable` +0x53 = 0. It sets no `on_destroy`, `max_damage` or `radar_brush`. world.md Record templates lacks the pool-2 line (its Extent line has "pool 2 104 for 14 px").
- The object fields the defenders use: +0x04/+0x06 x, y (the mover writes both words); +0x0c/+0x0e vx, vy; +0x10/+0x12 src_x/src_y; +0x18 state (1 = not in play: template, burst seg8:0x92a0, gate seg12:0x2288; 0 = launched); +0x1a on_screen (visibility pass); +0x1e damage (launch 0, on_damage adds, Alt+H clears); +0x28 heading 0…15; +0x2e byte cleared at launch; +0x32 `owner_pool` = −1 (seg9:0x6624 at wave start; nothing in the defender code writes it).

- The load calls seg10:0x464a (the DEF picture, 3.6) when DGROUP:0x932e ≠ 0 and slot 0's DC DGROUP:0x39e8 = 0. [BYTES seg9:0x26a7-0x26b5]
- seg9:0x6624 sets, for every allocated record of pools 0-14 (pool 2 included), `src_y` = `gap`, byte +0x2e = 0, +0x32 = −1 and +0x36 = −1. With +0x32 = −1 the integrator does not call seg8:0x1e32 for a defender. [BYTES seg9:0x689b-0x68ef]
- The placement sets the launch clock DGROUP:0x1e6c = now + 10000 with its own GetCurrentTime sample (dword DGROUP:0x1e50/0x1e52 at seg9:0x6859, the clock at seg9:0x693c-0x6946). [BYTES seg9:0x6859-0x6861 seg9:0x693c-0x6946]
## 2. The entry (0x24 bytes at DGROUP:0x52ec + 0x24k)

The entry starts at DGROUP:0x52ec; the other documents name its fields from the base B = DGROUP:0x52fe = entry +0x12. Below: entry offset (B-relative), address, width, meaning, writers, readers. All words are signed 16-bit unless said. [BYTES entry-refs.txt; every address below]

| Entry off (B rel) | Address | Field | Writers | Readers |
|---|---|---|---|---|
| +0x00 (−0x12) | DGROUP:0x52ec | ox, the orbit offset x from the owner (world units) | launch −48 (seg8:0x94bf dword 0xff10ffd0); mover end seg8:0x8eb3 (= DGROUP:0x5794); 1/6 return seg8:0x85c9 (= defender x − owner x); Alt+H seg13:0x9b51 | mover seg8:0x8728, 0x8825, 0x8957, 0x8996, 0x8b0a, 0x8d6b |
| +0x02 (−0x10) | DGROUP:0x52ee | oy, the orbit offset y | launch −240; mover end seg8:0x8eba; seg8:0x85eb; seg13:0x9b7b | mover seg8:0x8735, 0x884f, 0x8962, 0x899d, 0x8b17 |
| +0x04, +0x06 | DGROUP:0x52f0, 0x52f2 | none: no instruction references them | — | — |
| +0x08 (−0x0a) | DGROUP:0x52f4 | dead: cleared, never read | template seg10:0x6e6, launch seg8:0x9507 | none |
| +0x0a (−0x08) | DGROUP:0x52f6 | homing flag of state 15 (0 coast, 1 home) | template seg10:0x6ea = 0; mover seg8:0x83a5 = 1; seg8:0x90eb = 0 (order 15); seg13:0x9ab1 = 0 (Alt+A) | mover seg8:0x837f |
| +0x0c | DGROUP:0x52f8 | none | — | — |
| +0x0e (−0x04) | DGROUP:0x52fa | dead: 100 or 50 by the sign agreement of ox and vx, 50 on the 10→15 switch | mover seg8:0x8d9f, 0x8dab, 0x8e18 | none |
| +0x10 (−0x02) | DGROUP:0x52fc | dead: −1 | template seg10:0x6d6, launch seg8:0x94f3 | none |
| +0x12 (+0x00) | DGROUP:0x52fe | state: 0, 5, 10, 15 (any value is possible in principle; these four are the only ones stored) | template seg10:0x6de = 0; launch seg8:0x9522 = 0; mover seg8:0x8593 = 10, 0x86fe = 15, 0x8e12 = 15; seg8:0x90a9 = 5, 0x90d3 = max(state, s); seg8:0x4d19 = 15 (owner ship died); seg8:0x9b67 = 5; seg13:0x9a9d = 15; seg13:0x9b1d = 0 | mover (brush index, branches), seg3:0x9b, seg3:0x30ea, seg4:0x4b1e, 0x4d99, 0x81a8, 0x86e3, seg8:0x903e, 0x90a2, 0x90c7, seg8:0x93c4 (burst colour), seg8:0x9a48, 0x9a93, seg8:0x9b92, seg13:0x5cbc, 0x768a, 0x7cea, 0x9a83, 0x9b16 |
| +0x14 (+0x02) | DGROUP:0x5300 | sprite row: 0 normal, 1 damaged | template seg10:0x6e2 = 0, launch seg8:0x9516 = 0, seg8:0x909c = 0 (order 5), on_damage seg8:0x9642 = 1 | mover seg8:0x84db, 0x890f |
| +0x16 (+0x04) | DGROUP:0x5302 | orbit gain g | template seg10:0x6b3-0x725: 17, 13, 11, 9 for unit k/8 = 0, 1, 2, 3 | mover seg8:0x8a21, 0x8a57, 0x8a8a, 0x8abd |
| +0x18 (+0x06) | DGROUP:0x5304 | owner pool (0 icon, 14 ship) | launch seg8:0x950b = 0; capture seg13:0x1b8c = DGROUP:0x9324 | many (entry-refs.txt) |
| +0x1a (+0x08) | DGROUP:0x5306 | owner record | launch seg8:0x9512 = icon i; capture seg13:0x1b93 = ship | many |
| +0x1c (+0x0a) | DGROUP:0x5308 | target pool | launch = 0; seg8:0x90b6/0x90da; mover seg8:0x8704, 0x8f7c, 0x8faa (12); seg8:0x4cec, 0x4d30 (ship death); seg13:0x9aa6 | mover, seg8:0x911b, 0x913b (shot), seg8:0x9ae7, seg3:0x305e, seg4, seg13 |
| +0x1e (+0x0c) | DGROUP:0x530a | target record | launch = icon i; as above (mover seg8:0x8fb0 = 1) | as above |
| +0x20 (+0x0e) | DGROUP:0x530c | dword spin-until (now clock) | on_damage seg8:0x9659/0x965d = now + 350 | mover seg8:0x8459, 0x8461, 0x8984, 0x898e, 0x8d2d, 0x8d35, 0x8f25, 0x8fc8, 0x8fd2 |


- **The ship-death step picks the entries a dead ship owns,** not the entries aimed at it: it tests `cmp [bx+0x5304], DGROUP:0x9324` at seg8:0x4d0a and `cmp [bx+0x5306], ship` at seg8:0x4d13 on every k < DGROUP:0x940a (no `state` test on the record), sets their state 15, and writes the target only when DGROUP:0x943a = 0x1e (the shot slot's owner +0x7a/+0x7c of slot DGROUP:0x943c, seg8:0x4d26-0x4d38) or 6 (the missile's launcher DGROUP:0x66e8/0x66ea + 0x1c·DGROUP:0x943c, seg8:0x4cd8-0x4cf4); any other DGROUP:0x943a leaves the target as it was. The homing flag is not reset. [BYTES seg8:0x4cd1-0x4d3c]
- The words the entry holds that nothing reads: +0x04/+0x06, +0x0c, and (write-only) +0x08, +0x0e (100 or 50), +0x10; the sixteen bytes that follow the 0x24-byte stride are the next entry's. The oracle's dead word toggles between 0x32 and 0x64 every 0.3 to 0.4 s in every run [ORACLE ships-0006].

### 2.1 rand() in this track, in the order of a frame

- The generator: one rand() % 3 for DGROUP:0x932e when DGROUP:0x91f8 ≥ 1 (seg9:0x46fe), within the generator's own sequence (rng.md).
- The wave pass: none in the launch and the warning.
- The pool-2 mover, k ascending: for each entry in state 15 on a frame with DGROUP:0xb6a = 4 and DGROUP:0x9452 ≠ 0 whose target pool is 14, one rand() % 6 (seg8:0x8547), after its draw and shot.
- The burst draws none itself; its effect entry's 25 piece draws come at the entry's frame 1 (rng.md seg8:0x9694 line).

## 3. The mover seg8:0x8256

Cdecl, no arguments; seg7:0xce7 calls it in every wave frame.

### 3.1 Head (once per call) [BYTES seg8:0x8265-0x82f8]
```
gutter = pool2(0).gap (+0x24); cell = pool2(0).size (+0x22)          ; [bp-0x34], [bp-0x32]
DGROUP:0x9452 = 0
if dword DGROUP:0x186c < now:                                         ; `jae` skips
    t = (55 - DGROUP:0x91f8) << 2 (16-bit); if t < 110: t = 110       ; signed
    DGROUP:0x186c = now + sext(t); DGROUP:0x9452 = 1
DGROUP:0x1874 = (DGROUP:0x1874 >= 4) ? 0 : DGROUP:0x1874 + 1          ; signed `jl`
colour cycle DGROUP:0xb6a/0xb6c/0x579c (world.md "The colour offset"; already ported)
```
The colour cycle of the head is in [world.md](world.md) "The colour offset".

### 3.2 Loop head, every k < DGROUP:0x940a (re-read each pass) [BYTES seg8:0x8ec1-0x8f64]
```
if (E.owner == (14, DGROUP:0x9646)) or (DGROUP:0x6e54 == 2 and k == DGROUP:0x6e52):
    if now - 2000 > dword DGROUP:0x1870: DGROUP:0x1870 = now          ; unsigned; DEAD: no other reader
if pool2(k).on_screen != 0 and E.state != 15 and E.spin_until < now:  ; dword, unsigned
    pool2(k).heading = seg8:0x19b0(vx, vy)                            ; Pascal, vx first
if pool2(k).state != 0: next k
if E.state == 15: path H (3.4) else path O (3.3)
```
DGROUP:0x1870 has no reader outside this block, so it has no effect. [BYTES seg8:0x8ecb-0x8f03]

### 3.3 Path O: states 0, 5, 10 (seg8:0x86db-0x8ebe)
```
1. if owner object (pool E.owner_pool via DGROUP:0x1df8 + 4p, rec E.owner_rec).state != 0:
       E.state = 15; E.target = (12, 1)                                 ; seg8:0x86db-0x8704 (flag NOT reset;
                                                                        ;  the rest of path O still runs this pass)
2. if dword DGROUP:0x57a0 != 0 and DGROUP:0x57a0 < now:                ; one-shot, set by any defender hit
       ox32 = sext(E.ox); oy32 = sext(E.oy)
       rvx = (int16)(pool2(k).vx - owner.vx); rvy = (int16)(pool2(k).vy - owner.vy)
       c = rvy*ox32 - rvx*oy32                                          ; 32-bit (imul ecx; seg5:0x314)
       if c > 0: pool2(k).vx = -vx; pool2(k).vy = -vy                   ; seg8:0x870d-0x8801
3. x = owner.x + E.ox; y = owner.y + E.oy (16-bit); then each axis:
       if x < 0: x += DGROUP:0x5a0 << 3; if x > DGROUP:0x5a0 << 3: x -= DGROUP:0x5a0 << 3   ; signed
       (y with DGROUP:0x5a2)                                             ; seg8:0x8805-0x88b5
4. if on_screen: draw (3.5)                                              ; seg8:0x88b9-0x8941
5. DGROUP:0x5794 = vx + E.ox; DGROUP:0x5796 = vy + E.oy  (velocity before this frame's force)
6. if (DGROUP:0x1874 == 0 or on_screen != 0) and E.spin_until < now (dword unsigned):
       a = -E.ox; b = -E.oy  (sext to 32)
       r2 = a*a + b*b (32-bit); g = sext((int16)(lo16(labs(a)) + lo16(labs(b))))
       d = lo16(seg8:0x1290(r2, g))            ; = (r2/max(g,3) + max(g,3)) >> 1, 32-bit signed
       if on_screen == 0:  vx += lo16( (4*G*a) / sext(d) ); vy += lo16( (4*G*b) / sext(d) )
       else:               vx += lo16( (G*a) / sext(d) );   vy += lo16( (G*b) / sext(d) )
         ; G = sext(E.gain); products and divisions 32-bit signed (imul ecx; RTL seg5:0x110)
         ; the off-screen force applies one frame in five (DGROUP:0x1874 = 0)
       if d < 600 (signed) and on_screen != 0:                         ; seg8:0x8af4-0x8b02
           ox = sext(E.ox); oy = sext(E.oy)
           rvx = sext((int16)(vx - owner.vx)); rvy = sext((int16)(vy - owner.vy))  (new vx, vy)
           dot = rvx*ox + rvy*oy (32-bit, seg5:0x314)
           if dot < 0:
               rO = lo16(seg8:0x1290(oy*oy + ox*ox, sext(lo16(|oy|)+lo16(|ox|))))
               rV = lo16(seg8:0x1290(rvy*rvy + rvx*rvx, sext(lo16(|rvy|)+lo16(|rvx|))))
               if rV == 0: rV = 1;  if rO == 0: rO = 1
               q = (dot*100) / (sext(rO)*sext(rV))                    ; 32-bit imul, idiv
               if q < -70:                                             ; signed
                   vx = lo16((oy*100) / sext(rO)); vy = lo16((ox*-100) / sext(rO))   ; assign
       clamp vx, vy to [-120, 120]                                     ; seg8:0x8ccc-0x8d1a
   else if E.spin_until > now: heading += 1; if heading > 15: heading = 0   ; seg8:0x8d22-0x8d52
7. seg8:0x1b54(0x200 | k, 1)                                            ; integrate x += vx, y += vy, wrap
8. E+0x0e = ((E.ox < 0 and vx < 0) or (E.ox > 0 and vx > 0)) ? 100 : 50   ; dead word
9. if E.state >= 10:                                                     ; on or off screen
       if DGROUP:0xb6a == 4 and DGROUP:0x9452 != 0: seg8:0x90fa(k)         ; shot (3.7)
       if DGROUP:0xb6a == 4 and DGROUP:0x9452 != 0 and DGROUP:0x91f8 > 4 and E.target_pool == 14
          and ship(E.target_rec).goal (+0x32, +0x34) == E.owner and ship(E.target_rec)+0x38 == 1:
           E.state = 15; E+0x0e = 50                                     ; seg8:0x8dd1-0x8e18
10. if on_screen: contact site 2 (3.10; literal mass 55; T = (2, k))
11. E.ox = DGROUP:0x5794; E.oy = DGROUP:0x5796
```
[BYTES seg8:0x86db-0x8ebe seg9:0x88dc-0x8907 seg8:0x1290-0x12c4]
- seg9:0x88dc(long) is labs (cdecl) and the mover keeps its low word; seg8:0x1290 is Pascal (`retf 8`) with N the first push, g the last: g = max(g, 3) (signed 32), return (N / g + g) >> 1. The unreachable code after seg8:0x12c4 is not run. [BYTES seg8:0x129d-0x12c4 seg8:0x131c]
- So the orbit: each frame the position is pinned to owner + offset; the offset advances by the defender's velocity; the velocity takes a pull of magnitude about G (G·4 off screen, one frame in five) toward the owner; on screen and within 600 units an inward-moving defender (relative velocity at more than about 134° from the offset) is given the tangent velocity 100·(oy, −ox)/|o|, a fixed sense of rotation; |vx|, |vy| ≤ 120. Inner units orbit tighter (G 17) than outer ones (G 9).
- In wave state 0 nothing distinguishes 0, 5 and 10 except the brush row (state + DGROUP:0xb6a), the shot (state ≥ 10) and the escalation (state ≥ 10).
- [bp−0xa]/[bp−8] (ox + vx) are written at seg8:0x8ae6-0x8af1 and never read.
- **The order inside a pass.** The reversal (step 2) negates v before step 5 stores v + offset, so a reversing frame's offset advances by the reversed velocity; the pull reads the old E.ox/E.oy; the integration (step 7) uses the pulled velocity; the offset stored at step 11 is step 5's value, not the integrated position; contact site 2's response changes v and not the stored offset. [BYTES seg8:0x870d-0x8801 seg8:0x8943-0x8966 seg8:0x8d58-0x8d62 seg8:0x8e2d-0x8ebe]
- **The first pass after a launch.** Step 6 gives no force while DGROUP:0x1874 ≠ 0 and `on_screen` = 0, and the launch writes neither word: the visibility pass seg7:0xba2 runs between the launch (seg7:0x8ad) and the mover (seg7:0xce7) and sets the record's `on_screen` from its stale x/y (the launch writes no position), and DGROUP:0x1874 is a free-running 1, 2, 3, 4, 0 count of mover calls since start-up that no launch resets. So the first pass keeps the launch velocity (70, −130) only when the stale position is off screen and DGROUP:0x1874 ≠ 0 (four calls in five). [BYTES seg8:0x8969-0x8975 seg8:0x82b3-0x82ba seg7:0x8ad seg7:0xba2 seg7:0xce7]

### 3.4 Path H: state 15 (seg8:0x8f68-0x9000, seg8:0x8300-0x86cf)
The target fallbacks, the spin and the homing of this path are described with the commands in [pilots.md](pilots.md); the details are here:
- **Flag 0 computes and discards** [bp−6] = lo16(dx·(−100))/d and [bp−4] = lo16(dy·(−100))/d (16-bit idiv): no velocity change, no heading change [BYTES seg8:0x8386-0x83ab].
- After the steering or spin, in this order (the tail seg8:0x8484):
```
a. if on_screen: draw (3.5); then if DGROUP:0xb6a == 4 and DGROUP:0x9452 != 0: seg8:0x90fa(k)
b. if DGROUP:0xb6a == 4 and DGROUP:0x9452 != 0 and E.target_pool == 14:
       if rand() % 6 == 1 and E.owner_pool == 0 and owner icon.state == 0
          and not (ship(E.target_rec).goal (+0x32, +0x34) == E.owner):
           E.state = 10; E.ox = (int16)(pool2(k).x - icon.x); E.oy = (int16)(pool2(k).y - icon.y)
       ; rand() is drawn whenever the first three tests pass                 seg8:0x8526-0x85eb
c. if E.owner_pool == 14 (literal) and ship-object(E.owner_rec).state != 0 (DGROUP:0x1e30)
      and ship byte +0xec (DGROUP:0x717c) != 0: seg8:0x9028(k, 15, 12, 1)      seg8:0x85ef-0x8626
d. seg8:0x1b54(0x200 | k, 1)
e. if on_screen: contact site 1 (3.10; mass +0x44; T = (2, k))
```
- In c the owner is in state 15 already, so seg8:0x9028 returns at once (owner pool 14 and state 15): the call has no effect in the original. [BYTES seg8:0x9037-0x9043 seg8:0x8619-0x8623]
- No speed limit applies in flag-0 frames; the ±70 clamp follows a homing add only.
- **Both contact sites' burning-icon branches are dead in a normal wave:** seg8:0x50aa skips candidates of a lower pool than the caller (core.md "Who tests whom", seg8:0x52b3-0x52b6), so the pool-2 search never returns pool 0; icons meet defenders in the icon mover seg7:0x4a38 as T = icon, X = pool 2, which the capturable gate does not dispatch ([core.md](core.md#hit-dispatcher-seg80x5df2), "Gates on the dispatch flag").

### 3.5 The draw (both paths) [BYTES seg8:0x8495-0x8511 seg8:0x88c8-0x8941]
```
old = SelectObject(DGROUP:0x13dc, brush DGROUP:0x576c[E.state + DGROUP:0xb6a])   ; word table
pool2(k).src_x = heading*(gutter + cell) + gutter           ; 16-bit imul
pool2(k).src_y = E.row*(gutter + cell) + gutter
seg8:0xb76(0x200 | k, 3, DGROUP:0x39e8 (slot 0 DC), 1)     ; MERGECOPY, world.md "Sprites"
SelectObject(DGROUP:0x13dc, old)
```
gutter and cell are pool-2 record 0's `gap` and `size`, read once at the head. Brush rows (world.md "The brushes", seg10:0x4b2e): 0 … 4 greys to white, 5 … 9 grey and greens, 10 … 14 blues, 15 … 19 reds to orange; with DGROUP:0xb6a cycling 0 … 4 the defender pulses within its state's row. The burst takes its brush row from the same word (structs.md effect +0x0e).

### 3.6 The DEF sheet (image slot 0): seg10:0x464a and seg10:0x4672(slot 0, gap 3) [BYTES seg10:0x464a-0x4670 seg10:0x4672-0x49d3]
- seg10:0x464a: DGROUP:0x928a = seg10:0x6d38("DEF" DGROUP:0x769) (IGRAPHIC.DLL BITMAP DEF, 65 × 26, 1 bpp, colour table [ffffff, 000000]); seg10:0x4672(0, 3) (near cdecl: [bp+6] slot 0, [bp+8] gap 3).
- seg10:0x4672: GetObject(DEF) → w, h; s = w / 5 (13), rows R = h / s (2), N = 16. A temporary DC holds DEF (SelectPalette DGROUP:0x920e when set). When DC[0] = 0 it makes DC[0] = CreateCompatibleDC(DGROUP:0x13dc), BMP[0] = CreateCompatibleBitmap(DGROUP:0x13dc, (s + g)·N + g, (s + g)·R + g) = 259 × 35, OLD[0], PAL[0]. Then PatBlt(DC[0], 0, 0, 259, 35, BLACKNESS).
- For each row r < R (sy = r·s, dy = r·(s + g)) and i = 0 … 4:
  - BitBlt(DC[0], (s + g)·i + g, dy + g, s, s, tmp, s·i, sy, SRCCOPY) → heading i = frame i;
  - i = 0: seg10:0x9962(0, DC[0], 8(s+g) + g, dy + s + g − 1, s, −s, tmp, 0, sy, s, s, SRCCOPY) → heading 8 = frame 0 flipped vertically;
  - i = 1 … 3: heading 8 − i = frame i flipped vertically (x = (8−i)(s+g) + g, y = dy + s + g − 1, W = s, H = −s); heading 8 + i = frame i rotated 180° (x = (8+i)(s+g) + s + g − 1, y = dy + s + g − 1, W = H = −s); heading 16 − i = frame i mirrored (x = (16−i)(s+g) + s + g − 1, y = dy + g, W = −s, H = s);
  - i = 4: heading 12 = frame 4 mirrored (x = 12(s+g) + s + g − 1, y = dy + g, W = −s, H = s).
  - seg10:0x740c between rows (the message pump).
- Then restore and delete the temporary DC, DeleteObject(DEF), seg10:0x6308(0, −1, −1, −1) (the Size rescale, shell.md).
- So at Size 1 the cells are 13 px at a pitch of 16 starting at 3, and the mover copies 14 px from 16h + 2: one black pixel of border on the left and top of every cell. Row 1 is the damaged picture (dotted).
- Rebuild: seg10:0x9568 calls seg10:0x464a for slot 0 with the other slots ([shell.md](shell.md) "Image slots").

### 3.7 The shot seg8:0x90fa(k) (near; `retf 2`; callers seg8:0x8523, seg8:0x8dce) [BYTES seg8:0x90fa-0x929c]
```
if DGROUP:0x91f8 < 4 or DGROUP:0x9334 < 5 or E.target_pool == 12: return     ; signed
for j = DGROUP:0x594; j < DGROUP:0x594 + DGROUP:0x598; j++:                   ; slots 3,4 or 7,8
    if slot(j).age (+0x76, DGROUP:0x610e) != -1: continue
    for i = 0, 1: slot j words +0x30 + 2i = -800, +0x48 + 2i = -800; seg8:0x764(j, i)
    [bp-0x10]/[bp-0xe] = (ship(E.target_rec) byte +0xe8 (DGROUP:0x7178 + 0x15a·rec) != 0)
          ? ship words +0x14a/+0x14c (DGROUP:0x71da/0x71dc) : target object dword +4   ; never read
    d = seg8:0x285a(&dx, &dy, pool2(k) point, target object (E.target_pool, E.target_rec) dword +4)
    if d >= 280: continue                                                      ; signed
    if pool2(k).heading != seg8:0x19b0(dx, dy): continue
    slot j: +0x30 (head x) = x + 48; +0x48 = y + 48; +0x78 barrels = 1; +0x84 = 1; +0x86 = 0;
            +0x82 = 0; +0x7a/+0x7c owner = (2, k); +0x70 = 3*DGROUP:0x1050[2*heading];
            +0x72 = 3*DGROUP:0x1052[2*heading]; +0x76 age = 0; +0x74 lifetime = 40; +0x80 = 0
    seg10:0x754a(3, 2, k, 1); return
```
- **The shot measures to the target object's own point, whatever the cloak.** seg8:0x9186 pushes the dword +4 of the target object (es:bx = the far pointer DGROUP:0x1df8 + 4·E.target_pool, di = E.target_rec·0x70). The cloak test reads ship record E.target_rec's byte +0xe8 whatever the target pool and writes the ghost point or the target object into [bp−0x10]/[bp−0xe] (seg8:0x914f, seg8:0x9283-0x928e), which no instruction of seg8:0x90fa-0x929c reads, so the cloak has no effect on the range or the heading. Path H's steering does use its aim point (3.9). A record r > 7 still reads past the 8 ship records (DGROUP:0x7090 + 0x15a·r): an [ADR 0016](../decisions/0016-undefined-reads.md) read with no effect. [BYTES seg8:0x912e-0x914f seg8:0x9153-0x918b seg8:0x9270-0x9291]
- The trail writes and seg8:0x764 run for every free slot tried, before the range and heading tests, so a failed attempt still resets the free slots' trail points 0 and 1. The heading must point exactly at the target object (one of 16 directions). No ship velocity is added (the gun adds the shooter's, core.md line 554).
- The shot then lives in the gun's slot table and moves and hits through seg8:0x3aec / seg8:0x6f3c (core.md) with owner pool 2.

### 3.8 The step counters
- DGROUP:0x1874 goes 1, 2, 3, 4, 0 on successive mover calls, so the off-screen force of 3.3 step 6 runs on one call in five.
- DGROUP:0xb6a steps by DGROUP:0xb6c whenever now − 60 > dword DGROUP:0x579c (unsigned; DGROUP:0x579c = now then), and DGROUP:0xb6c is negated when DGROUP:0xb6a leaves 1 … 3: from 0 and +1 it runs 0, 1, 2, 3, 4, 3, 2, 1, 0, 1, … every 60 ms. The brush index state + DGROUP:0xb6a runs over state + 0 … 4, and the "DGROUP:0xb6a = 4 and DGROUP:0x9452 ≠ 0" tests of the shot, the escalation and the return to state 10 need a steering tick inside the one 60 ms step in eight (480 ms) where DGROUP:0xb6a is 4. [BYTES seg8:0x82b3-0x82f4]
- After the loop the mover sets dword DGROUP:0x57a0 = 0 when it is non-zero and below now. A hit on any defender therefore reverses, on the first mover call after 500 ms, every path-O defender whose cross product (3.3 step 2) is positive, not only the hit one, and a new hit within the 500 ms pushes the moment back (4.2). [BYTES seg8:0x9003-0x9016 seg8:0x9625-0x962f]
- The loop bound DGROUP:0x940a is re-read on every pass (seg8:0x8ec1); a record whose `state` ≠ 0 skips everything after the loop-head heading of 3.2 (seg8:0x8f52-0x8f57); [bp−0x24] is set to 1 on every pass, so the test at seg8:0x86d2 always enters path O.

### 3.9 Path H, the parts 3.4 does not list [BYTES seg8:0x8f68-0x9000 seg8:0x8300-0x8446 seg8:0x844e-0x847e]
- Target check first: target rec > the allocated count of the target pool (DGROUP:0x92ec + 2·pool; `cmp [0x92ec + 2p], rec; jge` passes rec = allocated) → DGROUP:0x9498 += 1 and target = (12, 1); the target object's `state` ≠ 0 → target = (12, 1). A target rec equal to the allocated count reads the record one past the pool's block. [BYTES seg8:0x8f68-0x8f7c]
- When DGROUP:0x9452 = 0, or dword 0x530c ≥ now: only the spin step (heading + 1, above 15 → 0, while 0x530c > now strictly), no steering.
- Otherwise the aim point is ship (target rec) words +0x14a/+0x14c when the target pool is 14 and ship byte +0xe8 ≠ 0, else the target object's (x, y). d = seg8:0x285a(&dx, &dy, defender, aim), dx and dy = aim − defender in cells (world >> 3, wrapped at half the world); d < 4 becomes 4 (the second seg8:0x285a call repeats the first for d ≥ 4).
- Homing flag 1: Δvx = (dx·8) / (d sar 2), Δvy = (dy·8) / (d sar 2) (16-bit `idiv`), vx += Δvx, vy += Δvy, heading = seg8:0x19b0(Δvx, Δvy), then vx and vy clamped to [−70, 70].
- After the draw, shot and rand of 3.4 steps a and b: seg8:0x1b54(0x200 | k, 1) for every state-15 entry, on or off screen, then contact site 1 only when `on_screen` ≠ 0. A state-15 entry is never pinned and its offset words are not updated, except by the return to state 10.
- The rand() of step b is drawn on a frame with DGROUP:0xb6a = 4 and DGROUP:0x9452 ≠ 0 whose target pool is 14, after the draw and the shot, also off screen. The test block lies outside the `on_screen` block. [BYTES seg8:0x8526-0x85eb]
- seg8:0x9028 in step c is called only for owner pool 14 with the owner ship's `state` ≠ 0 and ship byte +0xec (DGROUP:0x717c + 0x15a·rec) ≠ 0, and the entry is in state 15 there (the only state change before it, seg8:0x8593, needs owner pool 0), so it returns at once. [BYTES seg8:0x85ef-0x8623]

### 3.10 The contact sites [BYTES seg8:0x864b-0x86cf seg8:0x8e2d-0x8ea9]
Both set DGROUP:0x943a = 2 and DGROUP:0x943c = k, call seg8:0x50aa(0x200 | k), and on a pair r ≠ −1 call seg8:0x546c(r, &vx, &vy, `size` + 2, mass), Pascal, whose result is the amount. The preconditions are `on_screen` ≠ 0 (seg8:0x8642) and seg8:0x50aa ≠ −1. Site 1 passes the record's `mass` +0x44 and dispatches the amount for any pool, and for a burning icon (DGROUP:0x57aa + 0x23·rec ≠ 0) a second seg8:0x5df2(2, k, 0, rec, 180); site 2 passes the literal 55 (the template's value), dispatches the amount only for pool ≠ 0 and, for pool 0, only the 180 of a burning icon, and copies DGROUP:0x5794/0x5796 into the entry afterwards. The response gets word +0x22 + 2 (`size`, not `extent`): seg8:0x867a `mov dx, es:[di+0x22]; inc; inc`. By 3.4 the pool-0 branches are dead in a normal wave; another defender (pool 2, rec ≠ k) can pair, and nothing else of pools 0 to 2 can. The search skips every candidate whose pool byte DGROUP:0x507c[e] is below the caller's pool (seg8:0x52ab-0x52b6), so pools 0 and 1 never pair with pool 2; the other exits of seg8:0x530c are the kind-6 path (seg8:0x50e1-0x5224, a race wave, which has no defenders) and the DGROUP:0x9130 ≠ 0 path (seg8:0x5305-0x530f, the seg18 mode).


## 4. A defender hit and destroyed

### 4.1 Dispatch rules for pool 2 (the dispatcher is in [core.md](core.md))
- T = defender: a is negated (core.md "Gates on the dispatch flag") and not dispatched when its owner is X or X is pool 2; when dispatched, sound seg10:0x754a(7, 2, k, 1) (`hit_sound` 7) and `on_damage` seg8:0x95f2.
- X = defender (credit (2, k): its `owner_pool` is −1, rule 8): not dispatched on a capturable target; the defender block (core.md, credit bookkeeping, "Defenders") turns the defenders of a ship or icon T on (2, cr) when cr's owner ≠ T.
- **The dispatcher's defender block** runs for a T pool equal to DGROUP:0x9324 or 0, with DGROUP:0xb0c ≠ 0. It compares the credit pool cp with AX = DGROUP:0x9324 (loaded at seg8:0x6159 and unchanged through seg8:0x616a): cp = DGROUP:0x9324 goes on; cp = 2 goes on only when entry cr's owner ≠ (T pool, T rec); any other cp skips. The loop runs k < DGROUP:0x940a (re-read each pass), with no `state` test, and calls seg8:0x9028(k, 10, cp, cr) for every k owned by (T pool, T rec). [BYTES seg8:0x6159-0x61d4]
- The tail seg8:0x99ce is read in 5.2.
- **Contact sites in the defender mover dispatch the defender as T** (seg8:0x5df2(2, k, hit pool, hit rec, a), cdecl pushes at seg8:0x868a-0x86a5 and seg8:0x8e93-0x8ea4): the defender is damaged by what it hits; the other party is damaged only by its own mover's search if its pool is lower (pools 0 … 2 only; never a ship in a normal wave).

### 4.2 on_damage seg8:0x95f2(pool, rec, a) (cdecl) [BYTES seg8:0x95f2-0x9692]
```
if a > 0: a = max(a, 60)  else: a = -a            ; signed; from the dispatcher a is <= 0
pool2(rec).damage (+0x1e) += a
dword DGROUP:0x57a0 = now + 500                   ; the orbit reversal (3.3 step 2)
if damage > 80: E(rec).row = 1                     ; signed
E(rec).spin_until = now + 350
if damage > lo16((DGROUP:0x9334 + 26)*5): seg8:0x92a0(2, rec); return 1
return 0
```
- The dispatcher negates a pool-2 target's amount after its entry rule (a below −1 already negated), so a dispatched defender receives a ≤ 0. **The gun's hit test calls `on_damage` directly** with the positive DGROUP:0x9438 (`push [0x9438]; push rec; push pool; lcall es:[bx + si + 0x5e]`), so every gun hit on a defender takes max(a, 60). [BYTES seg8:0x768f-0x76ae]
- The score and rating go to the kill scorer seg8:0x7be8 for a player credit (core.md "Kill scorer"): P[2] = 1200 to score and rating on a kill, W[2] = 1 × amount to the rating on a hit (globals.md "Kill scorer", tables DGROUP:0xb0e and DGROUP:0xb38); seg8:0x92a0 adds 400 more to the score whoever the killer, so a defender the player kills is worth 1600 score.
- No message line is raised by a defender's hit, death, launch or warning (none of seg8:0x9464, 0x9564, 0x95f2, 0x92a0, 0x90fa calls seg3:0x6ec). The capture message 575 is core.md's.

### 4.3 The burst seg8:0x92a0(2, rec) (near cdecl) [BYTES seg8:0x92a0-0x9462]
The sound 0x16, the 400 to DGROUP:0x1e58 and the effect-entry fill are also in [world.md](world.md) "The creators". The whole routine:
```
pool2(rec).state = 1                                            ; seg8:0x92b6
seg10:0x754a(0x16, 2, rec, 1); dword DGROUP:0x1e58 += 400
PatBlt(DGROUP:0x13dc, scr_x - 1, scr_y - 1, size + 2, size + 2, 0x00000042)  ; BLACKNESS, even off screen
for e = 0 .. 3: if entry e frame (+0x00) == -1 or entry e type (+0x0a) <= 5: break
if e == 4: return                                               ; four piece effects running
if entry e frame != -1:                                         ; occupied by a type <= 5 entry: move it
    f = first of 4 .. 44 with frame == -1 (none: f = 45, no move; the occupied entry e is then overwritten without a move: seg8:0x930b `jge seg8:0x939c`)
    copy words +0x00 +0x02 +0x06 +0x08 +0x0a +0x0c +0x0e, dword +0x10, DGROUP:0x5170 + 4e and DGROUP:0x5224 + 4e into f
         (not word +0x04, which f keeps from before); DGROUP:0x9434 = max(DGROUP:0x9434, f)
entry e: dword +0x00 = 0x000e0001; dword +0x0a = 0x00020007 (type 7, side 2);
         DGROUP:0x9434 = max(DGROUP:0x9434, e); +0x0e = E(rec).state; DGROUP:0x9430 += 1;
         +0x04 = (e > DGROUP:0x9208) ? 2 : 1; +0x06 = 2; +0x08 = rec;
         DGROUP:0x5224/0x5226[e] = (x, y); dword DGROUP:0x5170[e] = dword +0x00 (scr_x, scr_y)
```
- The PatBlt pushes the rop as `push 0; push 0x42` (BLACKNESS, 0x00000042) and the one value `size` + 2 for both extents, at (+0x00 − 1, +0x02 − 1), the record's screen point. [BYTES seg8:0x92d6-0x92f7]
- No `on_destroy`, no explosion, no message line, no seg7:0x2080 (the in-use count stays; the launch reuses the record). The effect frame draws the 25 (or 9) pieces of type 7 (world.md, effect frame).

- The first test of the entry search is word +0 = −1, the second is `≤ −1` signed. [BYTES seg8:0x92fc-0x939c seg8:0x942b-0x9458]
- The burst raises DGROUP:0x9430 by 1 (seg8:0x93d0) and DGROUP:0x9434 to max(DGROUP:0x9434, e) (seg8:0x93b2-0x93bd). [BYTES seg8:0x939c-0x9429]
- seg8:0x92a0's pool argument is ignored (the pool-2 table DGROUP:0x1e00 is used); no `state` test guards it, so a record already destroyed would burst again (score included) if damaged again. [BYTES seg8:0x9661-0x9689]
- seg8:0x95f2's pool argument is ignored for the same reason. [BYTES seg8:0x95fd-0x9621]


## 5. Why a defender changes its mind

| Event | Effect | Where |
|---|---|---|
| launch | state 0, owner = target = (0, icon) | seg8:0x9464 |
| a hit on T (ship or icon) credited to a ship, or to a defender of another owner | every defender owned by T: seg8:0x9028(k, 10, cp, cr) (state ≥ 10, target the attacker) | dispatcher seg8:0x6159-0x61d4 (core.md 119) |
| the same hit, the tail seg8:0x99ce (any T pool, with the credit) | the first defender k (lowest index below DGROUP:0x940a) in play, owned by T, not owned by the attacker and not in state 15: seg8:0x9028(k, 15, cp, cr), when cp = 14 (literal), or cp = 2 with defender cr in state 15 and of another owner; at most one defender per call | seg8:0x99ce (5.2) |
| state 15 hunting a ship that is not going for the defender's icon, icon-owned, icon in play | rand() % 6 = 1 on a DGROUP:0xb6a = 4 tick frame: back to 10, orbit from the present displacement | mover seg8:0x8526-0x85eb |
| state 10 at wave > 4 whose target ship goes for the defender's owner with +0x38 = 1 | state 15 | mover seg8:0x8dd1-0x8e18 |
| owner object no longer in play (icon captured by nobody, melted, destroyed, gone through a gate; ship dead or gone) | state 15, target (12, 1): it flies to gate 0 and seg8:0x9ab8 removes it off screen within 170 cells | mover seg8:0x86db-0x8704 |
| target no longer in play (state 15) | target (12, 1): it leaves the wave the same way | mover seg8:0x8f85-0x8fb0 |
| capture of the owner icon by a ship | owner = (14, ship) for each in-play defender, state unchanged | seg13:0x1b5e-0x1b97 |
| owner ship dies | state 15 (flag kept), target = the shot's or missile's owner when DGROUP:0x943a = 0x1e or 6, else unchanged | seg8:0x4cd1-0x4d3c |
| ship-owned, every 1500 ms, not 15 | owner +0x38 = 1: seg8:0x9028(k, 10, goal); else state = 5 | seg8:0x9b4e ([pilots.md](pilots.md)) |
| Alt+A / seg13:0x9a18, Alt+H / seg13:0x9ae8, Alt+E, seg4:0x8346 | [pilots.md](pilots.md) | — |
| any defender hit | DGROUP:0x57a0 = now + 500: every orbiting defender whose relative motion has the wrong sense reverses once | seg8:0x95f2, mover 3.3 step 2 |

### 5.1 "Hunt you when their icon dies"
The manual's wording "hunt you when their icon dies" is only partly what the code does: defenders hunt (state 15) the ship that hits their icon (the tail seg8:0x99ce on each hit credited to a ship) and keep hunting after the icon dies; defenders still orbiting when the icon leaves play go to the exit gate and leave. A captured icon's defenders change owner instead.

### 5.2 seg8:0x99ce(T pool, T rec, cp, cr, result) (cdecl; callers seg8:0x687d, seg8:0x76e8, seg7:0x507f) [BYTES seg8:0x99ce-0x9ab6]
```
if T pool == 0 and cp in {9, 14 (literal)}: icon(T rec) byte +0x0a (DGROUP:0x57b2) = lo8(cp),
                                            byte +0x0b (DGROUP:0x57b3) = lo8(cr)
for k = 0; k < DGROUP:0x940a; k++:
    if pool2(k).state != 0: continue
    if cp != 14 and cp != 2: continue                       ; literal 14
    if cp == 2 and (E(cr).state != 15 or E(cr).owner == E(k).owner): continue
    if E(k).owner != (T pool, T rec): continue
    if E(k).owner == (cp, cr) or E(k).state == 15: continue
    seg8:0x9028(k, 15, cp, cr); return                      ; after the call execution falls into the epilogue
```
The fifth argument is not read. The loop stops at the first defender that changes (seg8:0x9aa9-0x9aaf): at most one defender changes per call.

### 5.3 What carries over
After a load no defender is in play and the in-use count restarts at 0, but pool-2 state survives in part: seg10:0x69a resets only the object `state` (1), the entry words 0x52fc, 0x52fe, 0x5300, 0x52f4, 0x52f6 and 0x5302, and only for k below the load's DGROUP:0x92f0. The offset, owner, target, the spin dword 0x530c, `damage`, velocity, position and heading keep their old bytes (GlobalReAlloc keeps them); the next launch rewrites all of these except 0x530c, x, y and the heading. The saved game holds no pool-2 data ([formats.md](formats.md): header, roster, directory records), so a player's defenders end with the wave; the capture message and score use DGROUP:0x9602 only at the capture. [BYTES seg10:0x6a8-0x72b seg9:0x24c0 seg9:0x24e3 seg9:0x264b seg9:0x5ee4]

### 5.4 The target change seg8:0x9028(k, s, tp, tr) [BYTES seg8:0x9033-0x90f1]
Callers: the hit dispatcher (seg8:0x61c3, state 10), seg8:0x99ce (seg8:0x9aa9, state 15), the defender mover (seg8:0x8623), seg8:0x9b4e (seg8:0x9bb1), the key handler seg11:0x70e6 and seg4:0x8346. In order: owner pool 14 and entry state 15 → return; owner pool 14, tp = 14 and owner rec = tr → return; owner = (tp, tr) → return; tp = 2 and entry tr's owner = entry k's owner → return. Then s = 5: row = 0, state = max(state, 5), target = (tp, tr). Any other s: state = max(state, s), target = (tp, tr), and s = 15 also sets the homing flag 0x52f6 = 0. The writers of the homing flag are seg10:0x6ea (load, 0), seg8:0x83a5 (1), seg8:0x90eb (0) and seg13:0x9ab1 (0, in seg13:0x9a18, the ship's command to its defenders: owner (14, ship), in play, not already state 15 on that target → state 15, target, flag 0, then sound seg10:0x754a(0x15, 2, last k, 1)).

### 5.5 The ship's own defenders every 1500 ms [BYTES seg8:0x9b63-0x9bb4]
Called in the 1500 ms block (caller seg7:0x1174): for each defender owned by a ship in play and not in state 15, the owner's word +0x38 = 1 calls seg8:0x9028(k, 10, ship +0x32, ship +0x34); otherwise the state becomes 5. The goal words go as one `push dword [bx + 0x70c2]`, which puts +0x32 at the lower address: tp = +0x32, tr = +0x34. [BYTES seg8:0x9ba6-0x9bb4]

### 5.6 The gate exit seg8:0x9ab8 [BYTES seg8:0x9ac7-0x9b42 seg7:0x107a]
Called in the 1500 ms block. For each k < DGROUP:0x940a in play with target pool 12 and `on_screen` = 0: d = seg8:0x285a(defender, pool-12 record (target rec / 2)), the halving `cwd; sub ax, dx; sar ax, 1` (toward zero) and pool 12 through DGROUP:0x1e28 [BYTES seg8:0x9b0a-0x9b1a]; d < 170 cells (`cmp 0xaa; jge` skips) → seg12:0x2288(2, k) (sound 0x27 at the defender; the code before it does nothing for pool 2 off screen and the code after it nothing for pool 2). With the usual target (12, 1) that is pool-12 record 0, while path H steers to record 1. [BYTES seg12:0x23b0-0x23f5]


## 6. How the rest of the game sees a defender

- **Radar:** seg11:0x3914, one pixel in 0x0000FFFF ([world.md](world.md) "Radar colours"); drawn while `mass` 55 > 0 and `state` 0.
- **Target display:** seg3:0xf4 for pool 2 puts seg3:0x1542's name, string 154 "Defender" less its code, into the buffer and lstrcats the LoadString of string 2210 (ENG_LANG.DLL holds no string 2210, so nothing is added); the second line DGROUP:0x960a is string 152 "Icon" cut by two with seg6:0xf1a's decimal owner record when the owner pool is 0, else lstrcpy of the design name DGROUP:0x9742 + 0xad·(owner ship's word +0x4e) ([world.md](world.md)). [BYTES seg3:0x2f0-0x393] The target picture seg13:0x5c22's case 2 takes slot 0, selects the brush DGROUP:0x576c[E.state + DGROUP:0xb6a] (the brush of 3.5) and blits with MERGECOPY (dword 0x00C000CA), in every `state` (pools other than 0 reach the draw at seg13:0x6070-0x6074), placed at off = (0x2b − a)/2 (toward zero) with a = `extent` >> 3, shifted right by the scale, and selects the old brush back: at Size 1 the 14 × 14 cell at 13 × 13 from (x + 15, y + 15). [BYTES seg13:0x5cb0-0x5cda seg13:0x6070-0x6074 seg13:0x6096-0x60b8 seg13:0x60e6-0x60f2]
- **Target validity:** seg3:0x0 accepts a defender in state 15 or owned by the player ([core.md](core.md)).
- **Watch window:** [shell.md](shell.md) "Watch windows" (title 2531 with the owner, text seg3:0x304c).
- **Briefing phase 7:** [shell.md](shell.md) "Briefing": the 13 × 13 stretch of the pool-2 cell from DC slot 0 with brush DGROUP:0x5780[n] = DGROUP:0x576c[10 + n], n = min(t, 49 − t)/5: the blue row 10 … 14 (0x800000, 0x8a2800, 0xa05000, 0xc4a000, 0xffc400). Each picture is SelectObject(DGROUP:0x13dc, DGROUP:0x5780[n]), SetStretchBltMode 2 and seg10:0x9962(0, DGROUP:0x13dc, DGROUP:0x6088/2 − 200, DGROUP:0x5002 + 50, 13, 13, slot 0, gap, gap, size, size, MERGECOPY) of pool-2 record 0's words, then the old brush back; t + 1 wraps to 0 after 49. The mode is left at 2. [BYTES seg17:0x19c3-0x1aca] The label is seg17:0x55e2(−1): CreateFont(15, 10, 0, …, quality 2, pitch and family 0x22, "Arial"), SetBkColor 0, SetBkMode 1, SetTextAlign 0, string 12530 through seg9:0x955c and seg11:0x3fd4(buf, 1) (another argument i takes the id word DGROUP:0x2f54 + 0x50i), SetTextColor 0x020080FF. [BYTES seg17:0x55e2-0x56ab] The page runs only with the help window or at DGROUP:0x91f8 = 1 (1.1).
- **Menu:** seg2:0x170e (which does nothing while DGROUP:0x90f6 = 0, seg2:0x171b) enables the Defenders submenu (position m + 2, m = 1 when `PlayMode` ≠ 0) only when the player owns at least one defender in [0, DGROUP:0x940a) (its loop stops at the first; the owner test uses the literal 14), through seg2:0x18b8(count): MF_BYPOSITION | MF_GRAYED (0x401) when the count is 0, in the demo (DGROUP:0x95bc = 0) or in screen states 0, 4 and 5, else MF_ENABLED (0x400) [BYTES seg2:0x17a8-0x17ee seg2:0x18b8-0x1908]. Called after a capture with defenders (core.md 332) and after an entry or vanish (world gate_exit, entry_effect). The same pass sets every item of submenu m + 1 (Ship Cmds) and items 1 and 2 of submenu m + 3 (Watch) by DGROUP:0x95fa, item 3 of submenu m + 3 by DGROUP:0x91fc (MENU 101 and 102's Watch has items 0 … 2 only, so that call changes nothing), items 0 and 3 of submenu 0 by seg2:0x18b8(1), and with DGROUP:0x95bc = 0 every item of submenu m by seg2:0x18b8(1), which greys them. [BYTES seg2:0x170e-0x1908]
- **Pilots:** the threat score of pool 2 ([pilots.md](pilots.md): 20 for a defender in state 15), a computer ship's own defenders (seg4:0x4d00), the help block's defender, seg13:0x7ba2's count of defenders attacking a ship, seg4:0x7e2a (seg4:0x8198-0x81b5, the defenders guarding the player).

## 7. Ownership and the Alt keys

- **Capture.** The capture of an icon by a ship sets owner = (14, ship) for each in-play defender of the icon and leaves state, offset and target as they are, so the handed-over defenders keep the icon-relative offset and the target (0, icon) and are next pinned to the ship at the old offset (seg13:0x1b5e-0x1b97; DGROUP:0x9602 counts them). When DGROUP:0x9602 ≥ 1 the capture then calls seg2:0x170e (the Defenders menu refresh, 6) and seg10:0x744c(0x69), and picks its own sound by whether the count is below 2. [BYTES seg13:0x1b66-0x1b97 seg13:0x1ba6-0x1bf0]
- **State 5 at the frame after the capture.** The touch writes now − 1 into the player's 1500 ms timer +0x156 (DGROUP:0x71e6 + 0x15a·DGROUP:0x9646) whichever ship captured, so the 1500 ms block, which runs when that dword ≤ now and DGROUP:0x951a = 0, runs on the next frame and seg8:0x9b4e (5.5) sets the handed-over defenders' state 5 (10 for an owner with +0x38 = 1). [BYTES seg13:0x17fb-0x1812 seg7:0xdaf-0xdca seg7:0xdce] In one oracle capture the entry kept state 0 for the 0.24 s until its record burst; why the block did not run in those frames is [OPEN]. [ORACLE ships-0006]
- **The commands** (Alt+A seg13:0x9a18, Alt+D, Alt+E seg11:0x70e6, Alt+H seg13:0x9ae8, Alt+W) are in [pilots.md](pilots.md) "Defenders" with their replies. In the oracle, with no defender owned, Alt+H, Alt+A, Alt+E, Alt+W and Alt+D, each 2.5 s apart, drew no panel line and changed no entry word. With one owned defender, Alt+H and Alt+A changed no entry word and drew no line; Alt+E made the entry's word +0 go 5 → 0x0f with the target words (+0x0a, +0x0c) = (12, 1) (the gate, record 1) and sounded slot 0x15, and the object left the wave at |v| 70 (distance to the player 1131 → 2190 → 3392 → 6994 world units over 3 s; `state` 1 at the gate). [ORACLE ships-0006]
- **The owned defender's orbit** about a resting player held a distance of 1039 … 1144 world units (the length of the entry's offset words, which are world units added to the owner's x/y at seg8:0x8821-0x8857) at |v| about 120 with a heading that turned about 100 degrees per 0.5 s. [ORACLE ships-0006] [BYTES seg8:0x8821-0x8857] The radius comes from the pull and the per-axis clamp of 3.3 step 6: the steady orbit lies outside d = 600, where the tangent rule never fires, so G·|o|/d and the clamp at 120 hold |v| between 120 and 170 and r about |v|²/G plus the truncation of the quotients: about 1100 world units at gain 17 (1081 … 1129 in a model of the listing on screen from the launch; gains 13, 11 and 9 give about 1426, 1663 and 2062). [BYTES seg8:0x8996-0x8d1a]
- **Hostile defenders and the player's weapons.** A ram of a hostile defender by the player scored +1600 (400 for the burst and the kill scorer's 1200) and a ram of an owned defender +400. [ORACLE ships-0006]

## 8. The oracle's readings

- The launch is on the first wave frame: DGROUP:0x940a goes 0 → 3 within 0.2 s of the wave start (3 icons, one record each); DGROUP:0x1e6c is set 10000 ms later at that moment and advances by 10000 (22.9, 32.9, 43.0, 53.0 s). Every 10 s one more defender per icon is launched while records last (24 records: DGROUP:0x940a = 3, 11, 19). A defender that burst comes back at the next tick (object `state` 1, then 0 0.7 s later). Sound 0x18 plays at the first frame when the icon is on screen. [ORACLE ships-0006]
- F9 (after DELETE) sets DGROUP:0x1048 = 0 within 1 ms; no record was launched afterwards, the defenders in play stayed in play and DGROUP:0x1e6c kept the value of the last launch, as the skipped block of 1.1 gives. [ORACLE ships-0006] [BYTES seg7:0x886-0x8b2]
- The warning (DGROUP:0x914e = 1 for 0.5 s) was seen once, 0.5 s before the tick that relaunched a burst defender. [ORACLE ships-0006]
- The hand-over to the player: the panel reads "GOOD ICON CAPTURE! 1 DEFENDER ACQUIRED." (the count is the defenders in play at that moment); the score rises by 5000 at the capture frame; sounds 0x26 at the frame, 0x37 0.4 s later; the entry's owner words become (14, 0) and word +0 = 5. A defender burst is +400. A computer ship's capture hands over to (14, ship). [ORACLE ships-0006]
- An icon hit by the player's missile: the defender's entry went to state 15 with the target (14, 0) 0.16 s before the icon's `state` became 1, and the defender flew on to the player. [ORACLE ships-0006]
- The velocity (−5, 50) sampled after a launch is the third off-screen pull, not a launch value: off screen the pull comes on the mover calls with DGROUP:0x1874 = 0, which give v = (70, −130), (51, −67), (25, −7), (−5, 50); the watch shows (25, −7) and then (−5, 50) 15 frames after the launch. A defender whose icon is on screen is pulled from its second pass on (3.3, "The first pass after a launch"). [ORACLE ships-0006] [BYTES seg8:0x8969-0x8975 seg8:0x8a13-0x8a74]
- Entry word +2 = 1 (the damaged row) and the dword at +0x0e (the spin deadline) appear when the player comes within about 800 world units of the icon and the defender takes a hit (slot 0x07, the hit sound). [ORACLE ships-0006]
- Not obtained: fights at an icon, hits on the player, gun kills, a 60 s orbit, Alt+A and Alt+D with a living defender, the wave end with owned defenders, a save and restore, the briefing page, the Ship Watch with a defender targeted. [OPEN]

## 9. Open
- Why one oracle capture kept the handed-over entry in state 0 (7).
- The shot's hit (seg8:0x6f3c with the slot owner (2, k)) and the callers of seg8:0x95f2 other than the dispatcher and the gun's hit test (seg11:0xa234 and others) are not read here. [OPEN]
