# Races and duels

What the original does in a race (wave kind DGROUP:0x9320 = 6) and in a duel (kind 7). Addresses are INSPACE.EXE unless they name a module. ISPACE.DLL reads none of the race or duel words. [BYTES DGROUP:0x9320]

Related: the Navigation window's boxes and Enter ([nav.md](nav.md#race-and-duel-boxes)), the generator's frame ([world.md](world.md)), the crime of taking a race's icons ([law.md](law.md)), the record file's layout ([formats.md](formats.md#race-records)), the class table ([hazards.md](hazards.md)). The manual's view: [MANUAL Race Courses] [MANUAL Race Records] [MANUAL Duelling] [MANUAL Speed Demons].

## Notation
P = DGROUP:0x9646 (the player's ship), n = DGROUP:0x9316 (the last ship's number), i and j ships, c = DGROUP:0x9322 (course: 0 Lazy Loop, 1 SDi Speedway, 2 Grand Prix), L = DGROUP:0x9ea0 (laps of the race), F = DGROUP:0x9ea2 (flags per lap), B = byte DGROUP:0x9eb9 + c (flags plus separate wall posts; B − F is DGROUP:0x9ea4), G = DGROUP:0x9ea6 (course guns), Size = DGROUP:0x9156, s = 4 − Size (DGROUP:0x9150), frame# = dword DGROUP:0x1e68, now = dword DGROUP:0x1e50, W and H = DGROUP:0x90ea and DGROUP:0x90ec. A ship record is DGROUP:0x7090 + 0x15a·i; `state`, `fixed`, `race_status` (+0x51) and byte +0x52 are pool-14 object fields ([structs.md](structs.md)). mag(x, y) is seg8:0x35d0, never below 1. `/` is a signed division toward zero. [DESIGN]

### The three state bytes
| Byte | Values | Writers | Evidence |
|---|---|---|---|
| DGROUP:0x9eb5 | 0xff set up, course not shown; 0 the race runs; 1 the race is over | 0xff the generator (seg9:0x4137); 0 the line-up's end (seg11:0x4663) and the "not all finished" stores; 1 a finish and ESC | [BYTES seg9:0x4137 seg11:0x464d-0x4663 seg4:0x25b8-0x25d8 seg4:0x2db0-0x2dd5 seg11:0x6bbf] |
| DGROUP:0x9eb4 | 0 before the gun, 1 after it | 0 seg9:0x3b03 and seg9:0x3dee; 1 seg11:0x477e | [BYTES seg9:0x3b03 seg9:0x3dee seg11:0x477e] |
| `race_status` (pool 14 +0x51) | 0 racing, 1 the race ended before this ship finished, 2 finished | 0 the ship set-up; 2 a finish; 1 the race's end | [BYTES seg14:0x160d seg4:0x26b7 seg4:0x2744 seg4:0x2f72 seg4:0x2f8b seg11:0x6c2c] |

## How a wave becomes a race
Two routes end in DGROUP:0x94e ≠ 0: Navigation's Enter on a race row ([nav.md](nav.md#enter)) and the generator's draw in an ordinary directory. The generator then makes kind 6. The code is DGROUP:0x94e = 4c + competitors + 1, competitors 0 (Solo) to 3; the generator decodes n' = (DGROUP:0x94e − 1) mod 4 into DGROUP:0x9338 and c = (DGROUP:0x94e − 1)/4. [BYTES seg9:0x3dcb-0x3de6]

### The options
| Word | Meaning | Effects in a race | Evidence |
|---|---|---|---|
| DGROUP:0x94a8 | course difficulty 0 "Normal", 1 "Difficult", 2 "Dangerous!" (strings 2154–2156) | above 0 switches the course guns on and picks their class; 0 blacks the map's gun squares; adds to the bonus | [BYTES seg9:0x4120-0x412c seg9:0x420d-0x4221 seg9:0x601d seg11:0x48b6 seg4:0x2eb1 seg4:0x2ed4] [BYTES ENG_LANG.DLL STRING 135] |
| DGROUP:0x94aa | competitors' speed 0 "Fastest", 1 "Faster", 2 "Similar", 3 "Same Ships", 4 "Slower", 5 "Slowest" (strings 2160–2165) | picks the designs of the computer ships and enters the bonus; it changes no ship's flying | [BYTES seg14:0x2793 seg14:0x2879-0x2892 seg4:0x2ea9 seg4:0x2ee1] [BYTES ENG_LANG.DLL STRING 136] |
| L | 1, 5 or 10 laps, from the box, `DLaps` in a demo, or the generator | | [BYTES seg9:0x3ad9-0x3afd seg6:0x3283-0x32b9 seg6:0x3434-0x3444] |

- An INI `DDiff` under a DEMO or PLAY command line is stored unclamped. [BYTES seg6:0x3267]
- The recorded box shows the four lists with "2 Ships", "Normal", "5 Laps" and "Similar" for the INI values 1, 0, 1 and 2. [ORACLE race-0001]
- A name with spaces has no 8.3 form, so a directory on the drive cannot end in " - RACE" under Wine: such directories are listed by their short names and are ordinary. [ORACLE race-0001] What a file system that keeps such a name gives is [OPEN].

### The generator's race in an ordinary directory
- A new directory (DGROUP:0x94b0 ≠ 0) with fewer than 25 icons (DGROUP:0x94a6 < 25) and a drive path (byte DGROUP:0x38c9 = ':') is a candidate when DGROUP:0x91f8 − DGROUP:0x94ca > 4, DGROUP:0x91f8 as it stands before this wave's increment. The chance is `rand()` % 100 < 2·(DGROUP:0x91f8 − DGROUP:0x94ca − 3) + DGROUP:0x9334/2 with the player's ship words +0x26 and +0x2a both above 50. [BYTES seg9:0x39fd-0x3a8e]
- DGROUP:0x94ca is the wave number of the last race: the briefing entry stores DGROUP:0x91f8, after its increment, in every kind-6 wave, the test tracks included. A new game zeroes it and a saved game holds it. [BYTES seg9:0x5fbf-0x5fc8 seg9:0x6093-0x6096 seg9:0xc62 seg6:0x96af]
- A directory that ends with INI `Path` (seg16:0x5f0e) is a race without the wave gap, the ':' test or the draw. A revisited directory whose record byte +0xad is negative is a race again with course −(byte + 1). [BYTES seg9:0x3a0c-0x3a4c seg9:0x3a98-0x3ab4]
- Order of the draws: `rand()` % 100 (not for the program's own directory), `rand()` % 3 for the course (not on a revisit), `rand()` % 3 + 1 competitors, (`rand()` & 1) + 1 times 5 laps, with 10 laps `rand()` % 5 = 3 makes it 1 lap, then the strength and difficulty tree ([ships.md](ships.md)). [BYTES seg9:0x3a4e-0x3cba]
- The generator runs twice per wave. A race drawn in the first run stays a race: the second run takes the race branch whenever DGROUP:0x94e ≠ 0, and overwrites the code, laps, DGROUP:0x94aa and DGROUP:0x94a8 only when its own draw passes. Nothing else clears DGROUP:0x94e before the next Navigation window. [BYTES seg9:0x3b12 seg9:0x3db6-0x3dbd seg6:0x37e4]
- Recorded with the program's own directory forced: the generator draws in both of its runs (state 25124c6c after the first, df433bca after the set-up) and places the icons in their row. [ORACLE race-0001]
- The three test tracks have no icons; DGROUP:0x91fc ≠ 0 is what tells a directory race from a test track at the finish. [BYTES seg4:0x2db0-0x2dd5]

### The race branch and the counts
seg9:0x3db6 sets kind 6, DGROUP:0x932c = 0, the target T = 0, the opponents and course as above, calls seg10:0x320a for the course tables, sets DGROUP:0x9eb4 = 0 and DGROUP:0x9336 = 0 (no teammates). [BYTES seg9:0x3db6-0x3df3]

- The category loop still runs and draws with T = 0, and its counts are then cleared: flags F = signed byte DGROUP:0x9eb6 + c, posts B, guns G = signed byte DGROUP:0x9ebc + c only when DGROUP:0x9000 ≥ 2 and DGROUP:0x94a8 > 0 (else 0), DGROUP:0x933e = B, DGROUP:0x9342 = G, tanks signed byte DGROUP:0x9ebf + c. [BYTES seg9:0x3e8f-0x3ea2 seg9:0x40dc-0x41aa]
- With guns, both class picks draw `rand()` % 90 for each of the 8 gun classes, and the class signed byte DGROUP:0x9f39 + DGROUP:0x94a8 + 2c gets +1000, so both picks take it and merge. There is no draw for the block classes: they are COURSE FLAG (3) and WALL (4). [BYTES seg9:0x4206-0x4221 seg9:0x42d1-0x42e6 seg9:0x42fc-0x430c seg9:0x43db-0x43e4]
- The passage table is GlobalAlloc(0x42, ((L·F + 1)·(DGROUP:0x9338 + 1))·4): zeroed dwords (handle DGROUP:0x92e0, far pointer DGROUP:0x3d4c), sized at the generator and freed at the debriefing entry. [BYTES seg9:0x4174-0x41aa seg9:0x6cf9-0x6d1b]
- One gate. From wave 2 on the parity draw seg9:0x44a5 is still made. Pools 2 (defenders) and 3 (rocks) end empty. [BYTES seg9:0x449c-0x44a5 seg9:0x46fe seg9:0x22b4]
- The load sets DGROUP:0x9348, the computer pilots' base handicap: 1 when DGROUP:0x9000 = 2, or DGROUP:0x9000 = 1 with level DGROUP:0x9334 > 8; 2 when DGROUP:0x9000 = 0, or DGROUP:0x9000 = 1 below level 4; else 3. Written only in a kind-6 wave. [BYTES seg9:0x2599-0x25e3]
- The set-up makes the player's PlayMode DGROUP:0x9134 = 0 in a player game, and F12 is refused. [BYTES seg9:0x6086-0x608d seg11:0x6d7b]
- Every ship's `fuel` is set to its design tank at the placement and at the debriefing entry, and only in a race (seg9:0x6db0). [BYTES seg9:0x6901-0x6909 seg9:0x6cee-0x6cf6 seg9:0x6dc5-0x6de1]
- The music is track 3. [BYTES seg9:0x65b1-0x65de]

Recorded set-ups: 34 runs of the three tracks. Competitors change only the ships; difficulty adds 4, 4 and 5 hazard records (Lazy Loop class 11 or 10, Speedway 8, Grand Prix 12 at difficulty 2), length changes only DGROUP:0x9ea0, speed only the computer ship's design. [ORACLE race-0001]

## The course data
seg10:0x320a stores the three courses as constants, immediates into BSS (333 stores and three lstrcpy). There is no resource. [BYTES seg10:0x320a-0x37cf]

| DGROUP | Content | Lazy Loop / SDi Speedway / Grand Prix |
|---|---|---|
| 0x9ea8 + 4c, 0x9eaa + 4c | the finish line's upper and lower y | 3000, 6000 / 1000, 4000 / 11000, 14000 |
| 0x9eb6 + c | F | 8 / 10 / 14 |
| 0x9eb9 + c | B | 22 / 25 / 31 |
| 0x9ebc + c | guns at difficulty above 0 | 4 / 4 / 5 |
| 0x9ebf + c | tanks | 3 / 3 / 4 |
| 0x9ec2 + 40c + k | the link of entry k | below |
| 0x9f3a + 2c | the gun class at difficulty 1, 2 | 11, 10 / 5, 8 / 10, 12 |
| 0x9f40 + 160c + 4k | x, y words of entry k | below |
| 0xa120 + 4c | the gate's x, y | 13000, 7000 / 12000, 5000 / 10000, 15000 |
| 0xa12c + 9c | record-file names "LAZYLOOP", "SDISPEED", "GRANDPRI" | |

Entry k is a flag for k < F, a wall post for F ≤ k < B, then the guns, then the tanks. The link of a flag or post is the post its wall runs to; its own number means no wall. The link of a tank is the flag after whose passing a computer pilot may head for it. [BYTES seg10:0x320a-0x37cf seg9:0x40fc-0x412c seg9:0x2268-0x22a9 seg12:0x50c2-0x512a]

Lazy Loop: flags 0–7, walls 8–21, guns 22–25, tanks 26–28. As x,y>link:

```
0 19500,6000>8    1 19000,11000>13  2 19500,19000>3   3 14000,19000>10  4 11000,16500>18
5 6000,15000>6    6 6000,9000>7     7 9000,6000>0     8 16000,11000>9   9 16000,15000>2
10 13000,13000>5  11 22000,3000>12  12 22000,8000>1   13 21000,14000>14 14 22000,17000>15
15 22000,19000>16 16 19000,22000>17 17 12000,22000>4  18 5000,18000>19  19 3000,15000>20
20 3000,7000>21   21 7000,3000>11   22 21000,8000>1   23 14500,19500>2  24 19000,21500>3
25 5500,12000>6   26 18500,10000>1  27 12000,15000>4  28 7000,7000>7
```

SDi Speedway: flags 0–9, walls 10–24, guns 25–28, tanks 29–31. Posts 12 and 10 share one place.

```
0 21000,4000>10   1 20500,16000>16  2 21500,19000>2   3 18000,22000>11  4 15000,15000>5
5 12000,15000>20  6 11000,21000>7   7 3500,21000>14   8 4000,12000>23   9 3500,4000>0
10 18000,12000>11 11 18000,19000>2  12 18000,12000>13 13 8000,12000>6   14 7500,12000>9
15 24000,1000>16  16 24000,16000>17 17 24000,21000>18 18 21000,24000>21 19 15000,24000>20
20 15000,21000>4  21 1000,24000>22  22 1000,16000>8   23 1000,8000>24   24 1000,1000>15
25 18500,12500>1  26 13500,14700>5  27 3000,15000>8   28 4000,13600>8   29 15100,14400>5
30 21600,20500>3  31 4700,11000>9
```

Grand Prix: flags 0–13, walls 14–30, guns 31–35, tanks 36–39.

```
0 17000,11000>1   1 10000,9500>14   2 5000,9000>3     3 5000,5000>4     4 14000,5000>25
5 17000,6000>17   6 20000,5000>7    7 20000,14000>28  8 16000,17000>19  9 20000,20000>10
10 13000,20000>28 11 10000,19000>21 12 7000,20000>30  13 5000,14000>28  14 7250,11000>0
15 2000,11000>14  16 2000,2000>18   17 17000,2000>17  18 23000,2000>20  19 23000,17000>19
20 23000,23000>22 21 10000,23000>21 22 4000,23000>23  23 2000,19000>16  24 20000,9000>25
25 14000,8000>26  26 8000,7000>2    27 13000,16000>29 28 13000,14000>28 29 7000,16000>12
30 5000,16000>13  31 14000,10000>1  32 4000,3000>3    33 17000,14500>8  34 17000,19500>9
35 4500,19000>13  36 16000,5000>5   37 22000,16000>7  38 10000,17500>11 39 3000,14000>13
```

The recorded set-ups hold these posts and places. [ORACLE race-0001] [ORACLE race-0002]

## Placement
- **Gate:** width 1200, least width 80, at x = gate x − 760, y = gate y; no draw for the position and no overlap search. Objects of pools 0, 3, 4 and 9 that overlap it move down by 1600. [BYTES seg9:0x1266-0x1290 seg9:0x12d0]
- **Posts:** pool-8 records 2g + k (g = 1). seg9:0x225a(k) returns the table position and sets object byte +0x51 = link + 2g. [BYTES seg9:0x2268-0x22a9]
- **COURSE FLAG and WALL records** are placed at the table point without the −extent/2 that guns get; guns get `fixed` 1 whatever their class. Each record makes the three usual draws (`rand()` % 7, `rand()` % (200·(wave + 1)), `rand()` % 2). [BYTES seg9:0x1aba seg9:0x1d48-0x1d8c]
- **Icons** of a directory race stand in one row, `fixed`, at rest: x = gate x + (((m − 1)·64)/2 − 64k − 16)·8 for icon k of m, y = word DGROUP:0x9ea8 + 4c − 360. The row lies outside the outer wall. [BYTES seg9:0x1ef6-0x1f90]
- The directory record's byte +0xad becomes 0xff − c. [BYTES seg9:0x1fa4-0x1fbb]

### The turn of each flag and the walls' boxes (seg9:0x2012)
- For flag k, with the previous flag V (F − 1 for flag 0) and next N (0 for flag F − 1): the screen legs d1 = K − V and d2 = N − K give q = ((d2.y·d1.x − d2.x·d1.y) << 7) / (mag(d2)·mag(d1)); object byte +0x52 of K is 0 when q > 0 (a right turn of sine 1/128 or more), else 1. The points are projected with an origin of flag − (W << (s − 1)), 16-bit. Only differences are used, so the view's margin cancels; an odd W or H changes the rounding. [BYTES seg9:0x2084-0x213b seg9:0x2160-0x218a seg9:0x21b4-0x21d3]
- The turns from the tables, flags 0 upward: Lazy Loop 01001000, Speedway 0100110010, Grand Prix 11000100100100. [DESIGN]
- The box of wall i < B is the words DGROUP:0x67f8 + 8i: min x, min y, max x, max y of entry i and its link, from the raw table positions. [BYTES seg9:0x21d6-0x224f]

## Flags, walls and guns in the wave
- **Flag drawing** (seg12:0x390e): image slot 0x1e, cell |3·((frame# >> 3) & 1) − ((frame# >> 1) & 3)|, two frames each. The cell goes into `src_x` on screen or not; the blit runs only on screen. [BYTES seg12:0x3945-0x394c seg12:0x3b72-0x3bba seg12:0x3c4c-0x3c71]
- **A wall post is invisible:** it draws from image slot 0x1f, whose DC word DGROUP:0x3a26 no instruction sets. What the player sees of a wall is its line. [BYTES seg12:0x3960-0x3967 seg12:0x3c65-0x3c71]
- The flag image (seg10:0x49d4) is graphic 420 (IGRAPHIC.DLL 4000, 56 × 14) cut into four 14 × 14 cells with 4-pixel gaps in a black 76 × 22 bitmap, then rescaled for Size by seg10:0x6308(0x1e, −1, −1, −1). It is built at the load and at a rescale, both in kind 6 only. [BYTES seg10:0x49d4-0x4b24 seg9:0x2744 seg10:0x9668] [BYTES IGRAPHIC.DLL 4000 420]
- Both classes run off screen too, with no heat step. The damage sparks apply to them as to other blocks. An off-screen COURSE FLAG still tests collisions when `Detail` > 1, an off-screen WALL does not; on screen both test only while `collided` is 0. [BYTES seg12:0x391d-0x393e seg12:0x3a64-0x3b64 seg12:0x3d5f-0x3e8a]
- A destroyed post stops being drawn and hit, and its walls stay: the line pass reads the record's position without testing `state`. [BYTES seg12:0x406b-0x40bb]
- **The guns** aim only at the ship with the largest progress |laps|·F + f (seg4:0x8c80), and at none once that ship has `race_status` ≠ 0; so after the leader finishes they are idle while the others race. With DGROUP:0x9eb5 ≠ 0 the aimed shot's range is 0. A class 5 GUN TURRET's burst shot has no such test (target, distance below 200 cells, burst count, `rand()` % 3 < 2), so it can fire in the line-up and for a moment after the end. [BYTES seg12:0x6714-0x6747 seg4:0x8c80-0x8d2f seg12:0x5fd5-0x5fe1 seg12:0x6093-0x60a6 seg12:0x6223-0x6265]
- The guns turn, fire and collide off screen in a race, and their aim window is 3 frames instead of 8. [BYTES seg12:0x57c4 seg12:0x62c1 seg12:0x647c]
- **The guns' lead** (seg12:0x6902, cdecl gun, ship): beyond 400 cells the plain turn seg12:0x67e8 in mode 2; within them one heading step, the short way (a difference of 9 or more goes round), toward the direction of ship velocity + seg8:0x348e's shot velocity at the speed of the gun's weapon: 300 for weapon 1, 86 for 4 and 5, 42 for 10 and 16, 58 for 11, 90 for any other. The gun's velocity is the scratch for it and is 0 again after it. The guns of the courses carry the weapons 1, 4, 5, 16 and 14. [BYTES seg12:0x691f-0x6a55]
- **The guns' range** while the race runs is lo16(((v·d)/mag(d))·3/2) + 300 cells, d = gun − ship in 16 bits and v the ship's velocity; 0 before the course shows and after the end. [BYTES seg12:0x5fd5-0x608c]

## The wall pass (seg12:0x3e98)
The last mover of frame step 21. It is a far cdecl routine whose word argument no instruction reads; it returns at once unless kind 6. Each call first runs the tank pass seg12:0x4f4e. Record i + 2 is entry i. [BYTES seg12:0x3ec3-0x3ee5 seg12:0x3efc-0x3f53]

1. For each line i < B, counter word DGROUP:0x1bb8 + 2i −= 1; when it reaches 0 the line is erased with the black pen at its stored ends (DGROUP:0x1934 + 4i and DGROUP:0x19d4 + 4i). Then the routine returns unless DGROUP:0x9eb5 = 0: walls are drawn and tested only while the race runs. [BYTES seg12:0x3f03-0x3f53]
2. With speed v = ((|vx| + |vy|) << Size) >> 4 of the player, a drawn line lasts 1 frame when v > 5·(4 − `Detail`), else 2 when v > 10 − 3·`Detail`, else 3 when v > 0, else 4. A wall with a self link is never drawn. A wall whose box is farther from the player than half the view plus 1500 units gets counter −1 and is not drawn. [BYTES seg12:0x3fef-0x4044 seg12:0x4161-0x421d]
3. The pen is the white stock pen with INI `Bright`; else, while dword DGROUP:0x1bb4 > now, the four rope pens DGROUP:0x3b44 + 2·DGROUP:0x915a in turn; else the red pen DGROUP:0x3b44. [BYTES seg12:0x3f8d-0x3fe0]
4. The line runs between the records' centres. Each end on screen is ((end − player) >> 4 << Size) + the player's screen position + ((v >> 4) << Size) + (3 << Size): the ends are moved by the player's velocity. [BYTES seg12:0x3ec3-0x3ee1 seg12:0x4093-0x415d]

### Collision
For each wall without a self link, then pools 4, 6, 7, 9, 10, 11, 13 and 14, every record with `state` 0 and `fixed` 0 (the object's box must reach the wall's box: object position + extent + 300 beyond the smaller end, position − 300 below the larger, on both axes). [BYTES seg12:0x4238-0x4d76 seg12:0x4b2d-0x4b39 seg12:0x4bd4-0x4c7c seg12:0x4d27-0x4d47]

```
half = extent/2;  a, b = the wall records' x,y + 56;  u = b - a;  len = mag(u)
w = (object word +0x14 - a.x, word +0x16 - a.y)            // the centre at the last pass
sgn = u.x·w.y - u.y·w.x < 0 ? -1 : 1                        // on the line counts as +
e = (sgn·u.y·half / len, -sgn·u.x·half / len)               // the edge facing the wall
q = position + e - a + half;  cr = u.x·q.y - u.y·q.x;  t = (u·q) / len
hit iff cr·sgn < 0 and word DGROUP:0x9496 = 0 and 0 < t < len
```

[BYTES seg12:0x424a-0x42a7 seg12:0x42f2-0x4416 seg12:0x4cb0-0x4d1f]

On a hit:
- The object moves back along the normal by 8/7 of its penetration, depth = (|cr / len| << 3)/7, position −= e·depth/half. [BYTES seg12:0x441f-0x44aa]
- vn = (v·e)/half; for |vn| ≤ 3 it is +4 when v·e > 0, else −4; v −= ((e·vn·7)/half)/4. So 3/4 of the normal speed comes back. A velocity of (0, 0) becomes (2, 0). An object at rest whose edge is over the line is pushed back and sent at the wall at 7; the next pass throws it off. [BYTES seg12:0x4510-0x4529 seg12:0x44ae-0x4529 seg12:0x45b3-0x4643]
- A ship takes no damage; any other object gets its on_damage with (pool, record, 50). A hook on the object (owner word +0x32 ≠ −1) is broken with seg11:0x947a. Sound 7, positional. [BYTES seg12:0x4590-0x45ac seg12:0x4643-0x46a1 seg12:0x46b2-0x4704]
- A ship tumbles (byte +0xe2 = 1, object word +0x26 = 1); only an on-screen ship also gets the deadline now + 300 in +0x84 and DGROUP:0x1bb4. [BYTES seg12:0x46b2-0x46f1]
- **A computer ship is destroyed at its tenth wall hit with one flag index** (the ninth when DGROUP:0x1c08 + 2i holds that index already, as for flag 0 in a fresh process). DGROUP:0x1c10 + 2i counts hits with the index kept in DGROUP:0x1c08 + 2i, is zeroed whenever the ship's index differs, and above 8 calls seg16:0x8e4. The player is exempt in a player game, not in a demo. Nothing clears the two words at a wave start. [BYTES seg12:0x452e-0x458c seg12:0x4b98-0x4bad]
- **The wrong side** (computer ships, and the player's in a demo). With S the centre moved 200 units back along the normal and G the goal, when the line S → G crosses the wall's line at 2 to 49 percent of its length and 1 to 99 percent along the wall: a ship with goal pool 8 goes back one flag (0 goes to F − 1, laps unchanged), one with goal pool 4 gives up its tank (word DGROUP:0x8e34 + 2i = −1, goal (8, index + 2)). At goal pool 8 the goal record stays as it is until the pilot's next step. [BYTES seg12:0x46f5-0x4702 seg12:0x4707-0x4ac8]
- In the pass over the last wall, each object of the pools stores its centre in words +0x14 and +0x16 and DGROUP:0x9496 = 0. The briefing entry sets DGROUP:0x9496 = 1, so no hit counts until the first object is stored; a later object's words are whatever its record held until its own first store. [BYTES seg12:0x4acc-0x4b00 seg9:0x5dba]

Walls are the only obstacle the computer pilots do not dodge: the threat search seg13:0x1076 drops every pool-8 candidate while DGROUP:0x9eb5 = 0. [BYTES seg13:0x12a5-0x12b7]

## The tanks (seg12:0x4f4e)
A placed tank is idle (`state` 1). In every pass, for each tank t with `state` ≠ 0 and dword DGROUP:0x698c not at or above now: for each ship with `state` 0 whose 100·fuel/tank is below 40, the tank is put at entry B + guns + t (guns = byte DGROUP:0x9ebc + c, whether or not the course has them) less half the extent of pool-4 record 0, and returns if no ship 0 … n, whatever its `state`, is nearer than 60 cells. It returns with `state` 0, `fixed` 1, words +0x1e, +0x26 and bytes +0x51, +0x2f zero and screen position −1000. DGROUP:0x698c is pushed to now + 10000 in every pass in which all tanks are in place, and a tank taken or destroyed stores now + 10000 too, so the 10 seconds run from the last one. [BYTES seg13:0x1cde-0x1ce8 seg12:0x2787-0x279d seg12:0x4f78-0x4fba seg12:0x4fc5-0x5035 seg12:0x5061-0x50c0 seg12:0x50c2-0x512a seg12:0x513b-0x5151]

## The start
- Before the gun every ship waits off-world and enters at the gate as in any new wave (the first at once, then one per 5000 ms), and for each entry but the player's the Ship Watch opens or steps on (seg13:0x563c(0, 0)). [BYTES seg9:0x6429 seg7:0x1d0c seg7:0x1ecf-0x1eee]
- **The line-up** (seg13:0x545-0x614, in place of the turn while DGROUP:0x9eb4 = 0): a ship rises (vy = −20 when it is above −20) until its screen y is above 0 and below gateY − ((90 + 40·(n − i)) << Size); then vx = vy = 0, and on a frame with frame# % 5 = 0 and object byte +0x2e = 0 its heading goes up by 1 to 4 (with a redraw of the player's picture). [BYTES seg13:0x545-0x614] The port judges the arrival from the ship's position in the world and counts by the last ship in play ([ADR 0019](../decisions/0019-mended-faults.md) decision 5). [DESIGN]
- The screen y that the line-up reads is the stored one, which is −1000 for a ship out of the activity box (the view and 600 units): the visibility pass writes it in every frame before the ships move, and only the picture of a ship on the list renews it. Such a ship never arrives: it flies on past its place, and while it is the last one the gun does not come. Recorded with the player moved away from the gate. [BYTES seg13:0x56e-0x591 seg8:0x409-0x438 seg8:0x4ec6-0x4ef4 seg7:0xba2 seg8:0xc2d-0xc45] [ORACLE race-0001]
- Before the gun no ship thrusts or takes turn input, but the player's gun and weapon keys work, and a hit ship still tumbles. [BYTES seg11:0x5941-0x594d seg11:0x5aca-0x5ad6 seg11:0x4db0-0x4e00 seg13:0x100c]
- **The countdown** is a step of the race display seg11:0x41bc, whatever its show flag. Its counter DGROUP:0x186a rises once per call while DGROUP:0x13dc ≠ 0 and ship n's heading is 4, and is 0 in any other call before the start. The first counted call with DGROUP:0x9eb5 ≠ 0 plays sound 0x14, draws the course on the map (seg11:0x488c(1)) and sets DGROUP:0x9eb5 = 0. Calls come every 9th frame from the ship mover and from the left panel's repaint when DGROUP:0xa76 = 2. The start leaves the counter at 17. The countdown asks for ship n's heading alone, so a last ship destroyed before the gun stops it for good. [BYTES seg11:0x4630-0x4663 seg11:0x487c seg13:0x507-0x52e seg11:0x2453-0x2475]

| Count | Shown, right of the line | Sound |
|---|---|---|
| 5 | "3", red | 0x6e (stop all), then 0x75 from the left (x = −80) |
| 9 | "2", red | 0x6e, 0x75 from the right (W + 40) |
| 13 | "1", orange | 0x6e, 0x75 from the middle |
| 16 | 2204 "GO", green | 0x6e only |
| 17 | a black 50 × 30 patch over the text | 0x6e, music (4, 1), 0x1f; DGROUP:0x9eb4 = 1; DGROUP:0x9e60, 0x9e70, 0x9e80 + 4i = frame# and DGROUP:0x9e90 + 4i = 0 for every ship |

[BYTES seg11:0x4668-0x4871] [BYTES ENG_LANG.DLL STRING 138] id 2204

- A next race whose first call already finds ship n's heading at 4 would count from 18 and never start; a call with another heading clears the counter. [BYTES seg11:0x4639-0x487c]
- Recorded: the gun at frame 423 with two ships, 810 with four, 144 frames after DGROUP:0x9eb5 went to 0 (153 with a collision in the line-up); "3", "2", "1" at frames 315, 351, 387 in one run; keys do nothing before it. [ORACLE race-0001] [ORACLE race-0002]
- "GO" is drawn at count 16 for 9 frames with no further condition; the recording shows it, green, in video frames 637 to 649. [BYTES seg11:0x467d-0x4689 seg11:0x4709-0x4719 seg11:0x47f1-0x481f] [ORACLE race-0001]
- A change of `Size` leaves every ship but the player's with the screen point of the old scale until its next picture, which comes after the line-up has read it. [BYTES seg10:0x9a2a-0xa116 seg13:0x56e seg8:0xc45]

## Flags and laps
Ship byte +0x148 (`checkpoint`) is the flag f the ship flies to, 0 … F − 1; 0xfe means leave the course. The ship set-up writes 0xff, and the first flag routine turns a negative value into flag 0 and laps 0. Word +0xda (`laps`) ≥ 0 is the finished laps; −1 − l means the last flag of lap l + 1 is behind and the line is ahead. [BYTES seg14:0x15d8 seg4:0x2798-0x27a4 seg4:0x14fe-0x1508 seg4:0x2bfa-0x2c0c seg4:0x2187-0x21a7]

A pass of all F flags without crossing the line turns −1 − l back into l, and the course is due again. [BYTES seg4:0x2bfa-0x2c0c]

### The player (seg4:0x277a)
Runs for P with PlayMode 0 in every frame of a kind-6 wave, tumbling or not, from before the gun; returns at once with DGROUP:0x9eb5 = 1. [BYTES seg4:0x2789 seg13:0x20f seg13:0x4c9]
- The screen points of the ship S, its flag K, the next N and the previous V are differences scaled to Size 1: d = ((S − K)·2) >> Size, v = ((V − K)·2) >> Size, u = ((N − K)·2) >> Size; dist = mag(d), kept in word DGROUP:0x8e48 + 2i. [BYTES seg4:0x27d4-0x2924]
- **When dist ≥ 350 one `rand()` is drawn and the test runs only for a multiple of 5.** So a player away from his flag draws one number per frame. [BYTES seg4:0x2943-0x295a]
- The flag is passed when q1 = ((v·d) << 7)/(mag(v)·dist) < 0 and q2 = ((u·d) << 7)/(mag(u)·dist) > q1: no wall, side or distance is tested. [BYTES seg4:0x295e-0x2a6e seg4:0x2ac3-0x2acf]
- On a pass sound 2 always plays. Only with `race_status` 0: the passage table entry (L·i + l)·F + f + 1 = frame# (l = laps, or −1 − laps when negative), the gaps (below), and f advances; after flag F − 1, f = 0 and laps = −1 − laps. [BYTES seg4:0x2adb-0x2ae9 seg4:0x2b10-0x2c0c]

### A computer ship (inside seg4:0x144c)
The test differs: the ship's point is its centre and the flag's + (7 << Size); it is skipped while the ship heads for a tank (word DGROUP:0x8e34 + 2i ≠ −1); `rand()` % 5 as above (not drawn below 350); q1 must be below h − 2 (h = word DGROUP:0x8e3c + 2i) and q2 above q1 + speed/(−24) − 2. The sound is placed at the flag (seg10:0x754a(2, 8, 2 + f, 1)). The split, gap and handicap are stored only with `race_status` 0; **f and the goal advance whatever `race_status` is**. [BYTES seg4:0x1ded-0x1e01 seg4:0x1ef7-0x1f21 seg4:0x1f25-0x1f40 seg4:0x1f48-0x1f55 seg4:0x1d70-0x1d7a seg4:0x2157-0x21a7]

While a computer ship tumbles in a race seg4:0x144c(i, 0) still runs, so flags and the line count. [BYTES seg13:0x1f7-0x21c]

### The finish line
A ship with laps < 0 crosses when x + extent > X + 350, x < X + 2000 (X = pool-12 record 1's x), y + extent > word DGROUP:0x9ea8 + 4c, y < word DGROUP:0x9eaa + 4c, and vx > 0 unless laps = −1 − L. Then sound 0x72, and with `race_status` 0: DGROUP:0x9e80 = DGROUP:0x9e70, DGROUP:0x9e70 = frame#, and the best lap DGROUP:0x9e90 = the difference when it is 0 or larger (unsigned). laps = −laps. The player hears 0x4f ("Final lap.") when laps = L − 1, never in a one-lap race. laps ≥ L with DGROUP:0x9eb5 = 0 is the finish. [BYTES seg4:0x24a7-0x2594 seg4:0x2c5f-0x2d66]

**Its drawing** (seg12:0x4d8e, every frame of a race before the movers): x = ((X − P.x) >> 4 << Size) + P.scr_x + (22 << Size), with X the gate's middle (the table's gate x), so the line stands 352 units right of it and the crossing is tested from X + 350. It is 2 pixels wide, from y = ((line y − P.y + 50) >> 4 << Size) + P.scr_y of the upper end to that of the lower. The old line is blacked, then, while the race runs, the new one is drawn white, each only when it lies inside the play area by the strict tests 0 < x < W and y range meeting (0, H). After a white draw DGROUP:0x58a = 1 when the player's square reaches it. Nothing with DGROUP:0x9eb5 = 0xff; once it is 1 the line is blacked once. [BYTES seg12:0x4d9d-0x4f3e]

**A finished player** gets laps = −1 − L again in every frame once more than 600 frames have passed since his last counted crossing and the race still runs; his next crossing, from either side, makes laps = L + 1 and ends the race. The same rule is in seg4:0x144c for a player flown by the pilot, without the DGROUP:0x9eb5 test. A finished computer ship never gets it. [BYTES seg4:0x2462-0x24a3 seg4:0x2c18-0x2c5b seg4:0x2e04-0x2e1a] A recorded race closed so, with the other ships listed as not finished. [ORACLE race-0002]

## The computer pilots in a race
- The think seg4:0x78 returns at once while DGROUP:0x9eb5 = 0, so while the race runs a ship makes no plan, asks no help, takes no goal, and its gun, whose only callers are the think and the player's keys, is silent. It runs during the line-up (0xff) and after the race. [BYTES seg4:0x87-0x93 seg4:0xba6 seg11:0x4e00]
- In the line-up the think runs with the set-up's goal (8, 0) and activity 3, so no gun fires. A ship that is shot at can get a goal of activity 1 through seg4:0x5e8e and seg13:0x915c, neither of which asks for a race (seg4:0x5e8e returns for a duel and for Demon's Gate), and fire from then on. [BYTES seg4:0x87-0x93 seg4:0x388-0x3ac seg4:0xa7a-0xbab seg4:0x5f3b-0x5f42 seg4:0x66d0-0x66e3 seg14:0x15ac-0x15cc]
- The steer seg4:0xbde calls seg4:0x144c(i, full) while DGROUP:0x9eb5 = 0 or the goal pool is 0; full = 1 with `Detail` > 0 or an odd steer counter DGROUP:0x1cb8 + 2i. It then copies the goal into the estimate and runs the threat search seg4:0x4fc8 unless PlayMode = 2. The off-screen turn is not tripled in a race. [BYTES seg4:0xc13-0xc89 seg13:0x638-0x648]
- Teams play no part. [BYTES seg9:0x3df3 seg14:0xdd-0xf1]

### Geometry (seg4:0x144c)
T is the screen point of pool-4 record tank[i] when tank[i] = DGROUP:0x8e34 + 2i ≠ −1, else of flag record 2 + f, both + (7 << Size); d = ((P − T)·2) >> Size from the ship's centre P; dist = mag(d) in DGROUP:0x8e48 + 2i; speed = mag(v); den = speed·dist; cosT = −((v·d) << 7)/den (128 = straight at T); cross = ((v.y·d.x − v.x·d.y) << 7)/den. With a tank and full, the routine measures again to the flag (without the 7 << Size) and overwrites dist and DGROUP:0x8e48 + 2i; cosT and cross stay the tank's. 7 << Size pixels are 112 units, a flag's width, so the ship flies by the flag's far corner. When a tank is given up in the call, the flag test that follows works with the flag's own place. [BYTES seg4:0x1549-0x159c seg4:0x1670-0x1708 seg4:0x1be2-0x1c59 seg4:0x1c20-0x1caa]

### The line past the flag
Only with DGROUP:0x9eb4 ≠ 0 and full ≠ 0. z = cross for flag byte +0x52 = 0, else −cross. The result is a bias in byte +0x149 that turns the wanted heading by sixteenths away from the flag's side.
- **Wrong side** (z < 0): bias 2; z < −35 gives 3; dist < 400 with |cross| past dist/7 − 5 gives 4 and slows the ship in place, v = v·5/6. [BYTES seg4:0x1778-0x18d1]
- **Right side**: 1000/dist + 6h + 14 > z with dist < 800 gives 2; else 6h + 40 > z with dist < 1000 gives 1; then 6h + 52 < z with dist > 70 gives −1, and 6h + 65 < z with dist > 70 gives −2. [BYTES seg4:0x18d8-0x1b19]
- **Hard turn:** dist/4 − 7h + 80 < cosT, 140 − speed/2 > dist and no tank: approach word +0x3c = 3 (byte +0x52 ≠ 0) or 4, bias 0; else +0x3c = 2. [BYTES seg4:0x1b1e-0x1bdc]
- **Goal:** (4, tank) or (8, 2 + f), +0x38 = 2; +0x38 = 5 (drift) when speed/3 − 5h + 37 < cosT, +0x3c = 2, 15h + 130 > dist and no tank. A tank is dropped when its `state` ≠ 0, or when cosT < 0 and 100·fuel/capacity > 20. [BYTES seg4:0x1c5d-0x1d4f]

The steer then turns 3 and 4 into mode 2 with bias ∓2 or ±2 and the goal as the estimate (seg4:0xf3f); seg13:0xd6c aims (direction ± bias) & 15 for a pool-8 goal only, without the world wrap; after a drift the turn counter +0x16 is turn/3 for h < 2 and turn/2 for h < 4, so a low h (a ship behind) steers sooner. [BYTES seg4:0xf3f-0xffe seg13:0xdcf seg13:0xe54-0xeaa seg4:0x1126-0x116e]

### At a passed flag
- **OverThruster** seg11:0x5ab6(i, 2), in this order: distance to the new flag above 40h + 700; 100·fuel/capacity > `rand()` % 110 (drawn only when the first holds); `race_status` 0; fuel above 200; A < 7·(8 − h); B < 38 − 5h, with u the vector from the ship to the flag passed, e = mag(u), d the heading's direction pair (DGROUP:0x1050 + 4·heading): A = 10·(d·u)/(8e/5) and B = 10·(v·u)/(e·speed/10). e·speed below 10 divides by 0. The draw is compared with the low word of the percentage; the speed in B is the one before the call's brake, the velocity the one after it. [BYTES seg4:0x21ab-0x23a6]
- **Next tank:** tank[i] = −1; with 100·fuel/capacity < `rand()` % 27 + 20 (always drawn), the last tank j < DGROUP:0x9ebf + c that is in play and whose link byte DGROUP:0x9ec2 + 40c + B + guns + j equals the new flag. This draw is compared with all 32 bits of the percentage. [BYTES seg4:0x23ab-0x244c]

### Other draws and the burst
A steer of a racing ship draws, in order: `rand()` % 5 for the flag test, `rand()` % 110, `rand()` % 27, then in the steer's burst (approach 2, +0x36 = 2, `race_status` 0, fuel above 200, distance above 500, heading unchanged) `rand()` % 18 (unused in a race) and `rand()` & 7: 0, or a bias above 2, runs seg11:0x5ab6(i, 2). [BYTES seg4:0x11ba-0x12b7]

### The handicap h
Set after each passed flag of a racing ship, from the gap and DGROUP:0x9348 = b: 0 in the demo (DGROUP:0x95bc = 0); else b + 3 for a gap below −210, b + 2 below −90, b + 1 below −10, b up to 40, b − 1 above. The branch for b − 2 cannot be reached. A computer ship ahead of the player flies worse and one behind flies better. It has no other writer, so a ship keeps the last race's value until its first flag. [BYTES seg4:0x20c8-0x2153]

### Speed cap and the laps word
seg11:0x5ab6 sets no speed cap on a racing computer ship. **After its finish** it stores the cap in the same word +0xda (120 for design team 5, SPEED DEMONS, 90 otherwise, then the usual reductions), so the finished ship's lap count is overwritten; it stays above L, which is what the place, the leader and the race-over test read, and the leader test then ranks it far ahead. [BYTES seg11:0x5c81-0x5d1b seg11:0x5d6c-0x5e8e] A finished computer ship's word reads 67 to 90. [ORACLE race-0002]

## Which ships race
Each opponent slot is a new roster ship: seg14:0x3274 returns 0 with DGROUP:0x95b2 = −10000 in a race after one discarded `rand()` % (DGROUP:0x95aa − 1). [BYTES seg14:0x3283-0x32a7 seg14:0x75a-0x783] Per slot: seg14:0x2300(4, slot), with its own discarded draw, then one draw per scored design (none for "Same Ships"), then the two draws of a new record in seg14:0xdd6. [BYTES seg14:0x2310 seg14:0x106c seg14:0x1087]

Candidates are every design seg14:0x455c accepts whose team is not 7, the player's own team included; two slots may take one design. With s0, s1, s2 the signed bytes +0, +1, +2 of the 65-byte design record and the body b (word +0x21, 44 bytes): mass = (100 + s2/4)·(10·b[0x1b])/100 + 2·s0 (32-bit), acc = (10·s1 − b[0x1c])·10/mass (16-bit), top = max(1, 5·s1·345/b[0x1c]). acc0 and top0 are the player's design's (roster record DGROUP:0x931c). [BYTES seg14:0x25ec-0x2793]

| DGROUP:0x94aa | Score (the first highest wins, strictly, from −1000) |
|---|---|
| 0 | `rand()` % 100 + 10·acc + top/100 |
| 1 | acc0 and top0 × 5/4, then as 2 |
| 2 | `rand()` % 150 + 500 − \|(acc0 − acc)·500/acc0\| + 400 − \|(top0 − top)·400/top0\| |
| 3 | 900 for the player's design, else 0, no draw: every opponent flies the player's design |
| 4 | acc0 and top0 × 3/4, then as 2 |
| 5 | `rand()` % 100 + 10·(100 − acc) − top/100 |
| above 5 | 0 for every design |

[BYTES seg14:0x2799-0x2876 seg14:0x2879-0x2892 seg14:0x2bdc-0x2bec seg14:0x314f-0x315d]

The manual's faster SPEED DEMONS follow from the data: the best "Fastest" terms of the shipped designs are mostly of team 5. Under DEMO or PLAY, INI `Ship1` and `Ship2` name the designs of slots 0 and 1. [BYTES seg14:0x2339-0x239c seg14:0x2451-0x24df] In a recorded race of one seed the speed setting changed only the computer ship. [ORACLE race-0001]

## The place
DGROUP:0x9684 is counted by seg4:0x8b82 ([globals.md](globals.md#game-state-globals)), only from the race display and only with its show flag, and not once P has `race_status` ≠ 0. While a message or the frame rate holds the left panel the place stands still, and the finish reads the stale word. [BYTES seg4:0x8b99-0x8c50 seg11:0x41cc-0x41d0 seg11:0x4274]

## The finish and the end
### The player's finish (seg4:0x2da2)
- DGROUP:0x9eb5 = 1 unless some ship in `state` 0 has fewer than L laps (the laps word, finished computer ships' caps included); with icons left (DGROUP:0x91fc ≠ 0) the first finisher ends the race whatever the others have. A destroyed or departed ship does not count, and when the last unfinished ship is destroyed nothing ends the race until the player's second crossing. A crossing with laps of L or more runs the test again, a finished computer ship's too; in practice the thrust has that ship's laps word above 0 at the line. [BYTES seg4:0x2db0-0x2dd5 seg4:0x2e8c-0x2e93 seg4:0x25a8-0x2684 seg11:0x5cd7-0x5cf6]
- With laps − L = 1 (the second crossing) only the end runs. [BYTES seg4:0x2e0a-0x2e1a]
- Place 1: sound 0x74, and with icons left message 0xba (1930 "You Won The Race! The Icons Are All Yours.") and DGROUP:0x967c + 1. Otherwise sound 0x42, and with icons left message 0xbb (1932 "Sorry, You Lose. You'll Have To Leave The Wave Now."). DGROUP:0x9e60 + 4P becomes frame# minus itself, the race time. [BYTES seg4:0x2e1d-0x2e88 seg3:0x12dd-0x12ea seg3:0x1346-0x1351]
- The bonus ([globals.md](globals.md#scoring)) is added to score and rating, on the test tracks too. Recorded: 13500 for first of two, 20500 for first of four, none for second of two. [BYTES seg4:0x2e98-0x2efc] [ORACLE race-0002]
- `race_status` 2. A win by a player flown by the pilot goes through seg4:0x144c with sounds only: no message, no bonus, no count. [BYTES seg4:0x2614-0x2638]
- The cheat key '1' calls seg4:0x2da2 whatever the laps. [BYTES seg11:0x73b2-0x73b9]

### A computer ship's finish (seg4:0x25a8-0x2752)
A ship not P with laps = L: sounds 0x69 and a placed 0x42, DGROUP:0x9e60 + 4i = frame# minus itself, `race_status` 2. With icons left: flag index 0xfe, goal (0, 0), words +0x38 = +0x3c = 2, DGROUP:0x9eb5 = 1. The winner collects the icons one after another: at flag index 0xfe seg4:0x144c moves a pool-0 goal whose record is gone to the first icon in play, and with none to (12, 0). [BYTES seg4:0x2684-0x26aa seg4:0x2704-0x2716 seg4:0x1460-0x1508]

### The race's end
Sound 0x14, seg11:0x488c(0) (the map's walls go), B calls of seg12:0x3e98 that only count the line counters down (every line on screen is erased), and for every ship: flag index 0xfe, goal (12, 0), +0x38 = +0x3c = 2, and `race_status` 0 becomes 1. The player's copy covers every ship; a computer ship's skips a finisher whose goal pool is 0. [BYTES seg4:0x26c5-0x2752 seg4:0x2f07-0x2f80 seg12:0x3efc-0x3f53]

**ESC** (key up, only on a test track: byte DGROUP:0x38c9 ≠ ':', after the gun, while the race runs; 'R' in the demo) runs a third copy that writes words +0x36 and +0x3a instead of +0x38 and +0x3c and stores `race_status` 1 over finished ships' 2 as well. No time is turned into a duration. [BYTES seg11:0x6b72-0x6c31] Recorded: the first ESC closes the race with no dialog, the second asks to leave the game. [ORACLE race-0002]

The race's end does not end the wave: the player leaves by the gate, which works during the race too. With DGROUP:0x9eb5 = 1 the think runs again and the computer ships leave through the gate. [BYTES seg4:0x575-0x587] By the course tables the walls close the gate off from the course on all three tracks, so that no ship on the course gets to it while the race runs. [OPEN]

### Taking icons
- The winner is seg4:0x8d3a ([law.md](law.md)). Any capture of an icon in a kind-6 wave by another ship charges the capturer with crime 8; with no finished ship the routine returns a stale stack word. [BYTES seg13:0x1863-0x187e seg4:0x8d3a]
- At the wave's end every ship but P whose goal pool is 0 is credited with each pool-0 record in `state` 0 (resources, captures, seg7:0x5ae8), with no test of the ship's `state`; only the computer winner has that goal. [BYTES seg9:0x6be3-0x6c59]

## The race display (seg11:0x41bc)
cdecl (hdc, full, show). The ship mover calls it for P every 9th frame in kind 6 (seg11:0x4108, show = DGROUP:0xa76 = 2); the left panel's repaint calls it with full = show = 1 when DGROUP:0x94e ≠ 0 and DGROUP:0xa76 = 2. With show = 0 nothing is drawn and the place is not counted, but the countdown goes on. [BYTES seg13:0x507-0x52e seg11:0x416e-0x4181 seg11:0x2453-0x2475]

All TextOut at x = 1; background opaque without full, transparent with it; lines are not cleared.

| y | When | Text | Colour |
|---|---|---|---|
| 0 | full | L + 2194 " LAP RACE - " + DGROUP:0x38c8 | the current |
| 18 | show | the place line | yellow 0x0000ffff |
| 32 | started, best lap ≠ 0 | 2198 "BEST LAP: " + time(DGROUP:0x9e90) | green 0x0000ff00 |
| 46 | not started | 2203 "PREPARE TO RACE" | green |
| 46 | started, `race_status` 0 | 2201 "RACE TIME: " + time(frame# − DGROUP:0x9e60) | green |
| 46 | started, `race_status` ≠ 0 | 2202 "FINAL TIME: " + time(DGROUP:0x9e60) | green |
| 60 | started | 2199 "LAP " + m + 2200 "  TIME: " + time(t) | green |

[BYTES seg11:0x4268-0x462b] [BYTES ENG_LANG.DLL STRING 138]

- After the line at y = 0 is built, DGROUP:0x38c8 is cut in place one character before its last '-' (nothing at an index of 2 or below), so the cut shows from the next full paint. [BYTES seg11:0x4223-0x4249]
- The place line is the ordinal (seg17:0x7ba6) + 2195 " PLACE", then, with laps left k = L + 1 − (laps < 0 ? −laps : laps + 1) ≠ 0 and `race_status` 0, a blank and 2196 " LAST LAP" (k = 1) or k + 2197 " LAPS TO GO   ". It is compared with DGROUP:0x9628; when it differs, at most 30 characters are copied there and a black 270 × 14 box clears the line. [BYTES seg11:0x4279-0x4380]
- The lap line shows the last lap (DGROUP:0x9e70 − DGROUP:0x9e80) for 140 frames after a crossing with a best lap, and after the finish (then m = L, else the lap is one less than the running one); otherwise the running lap and frame# − DGROUP:0x9e70. [BYTES seg11:0x4422-0x44d3]
- After a race ended without the player, DGROUP:0x9e60 + 4P still holds the gun's frame and FINAL TIME prints it as a time (00:22:51 for frame 810). [BYTES seg11:0x45d1-0x45f4] [ORACLE race-0002]

**Time format** (seg11:0x4928, cdecl mode, dword ticks, buffer): ms = ticks·278/10, unsigned. Zero ticks give "---:---:---  " in mode 0, "---.---  " otherwise. Mode 0 is MM:SS:CC and two blanks; mode 1 S.CC + " " + string 12511 "SECONDS"; mode 2 S.CC. Hundredths are cut. [BYTES seg11:0x4935-0x4af4]

The panel has no zoom scrollbar and the right box is moved 14 pixels ([world.md](world.md#layout)); the radar shows the whole course ([world.md](world.md#radar)).

**The skid** (seg11:0x6730-0x6846), after a thrust's step (mode not 1) in a race that runs, with dword DGROUP:0x1c3e below now: q = (dv.y·vx − dv.x·vy)/mag(v), with dv what the step added and v the velocity before it; f = q·mass, a third of it when the thrust multiplier (2 more for approach 5) is above 2. For |f| > 2950 and |5q| < mag(v) one `rand()` is drawn, sound 0x28 is heard at the ship when `rand()` % 1000 + 3100 < |f|, and DGROUP:0x1c3e becomes now + 1500 either way. [BYTES seg11:0x6730-0x6846]

## The map and the course page
- seg10:0x8b1c draws the walls as lines from entry k to its link (skipping self links) when its fifth argument is −1 or its third is not 0, in the red pen DGROUP:0x3b44 with third ≠ 0 and in BLACK_PEN otherwise. Points are (v/8 − D/2)·size/D + size/2 with D = DGROUP:0x5a0 and DGROUP:0x5a2. [BYTES seg10:0x8b92-0x8bac seg10:0x928c-0x9412]
- seg11:0x488c(lined) is called with 1 when the line-up ends and with 0 at the race's end; with DGROUP:0x94a8 = 0 it also blacks the gun squares, then copies DC DGROUP:0x93d0 to DGROUP:0x93ce. So the radar shows the walls only while the race runs. A destroyed course gun is blacked through seg8:0x66f0 and seg8:0x7988. [BYTES seg11:0x465c-0x465f seg4:0x26cd-0x26cf seg4:0x2f0f-0x2f11 seg11:0x48b6-0x491b seg8:0x66f0 seg8:0x7988]
- The course page (seg17:0x76f4) shows 1600 + 2c and 1601 + 2c always; when DGROUP:0x94e ≠ 0 and the page's course is the race's, the sentences 2084 + L + 2085 and one of 2086 (1 lap), 2087 (5), 2088 (10), each followed by ". ", and 3026 when DGROUP:0x4ee0 ≠ 0. The class index for 3026 is a local that nothing writes outside the help window's record pages (ADR 0016 site; the meant value is 0, word DGROUP:0x4ed4). [BYTES seg17:0x76f4-0x772a seg17:0x7a07-0x7b31]
- Recorded briefing: 5000 103 "WELCOME TO INNER SPACE RACING! ..." in the lower pane, the course page in the upper. [ORACLE race-0001]

## Ship Watch texts
For a ship not of team 7 in a kind-6 wave, after the served ship's texts (seg3:0x1ec2). The prefix is 1082 "You Are " for P in a player game with DGROUP:0x9460 = 0, else 1083 "I'm ". Line 2 is empty. [BYTES seg3:0x1d77-0x1dd0 seg3:0x1ec2-0x20ba seg3:0x2ff8-0x3004]

| Test, in order | Text |
|---|---|
| DGROUP:0x9eb4 = 0 | prefix + 1086 "Awaiting The Start Gun." |
| DGROUP:0x9eb5 ≠ 0 | prefix + 1088 "Leaving The Course." |
| `race_status` ≠ 0 | prefix + 1087 "Practicing Until Other Racers Finish." |
| the ship is P | prefix + 1089 "Racing Around Flag " + byte +0x148 (from 0) |
| gap 1000000 / −50000 / 50000 | 1079 "Off And Running." / 1080 "I Passed You." / 1081 "You Passed Me." (the whole line) |
| gap < 0 | 1083 "I'm " + time1(−gap) + 1084 " Ahead Of You" |
| otherwise | 1083 "I'm " + 1085 "Trailing You By " + time1(gap) |

[BYTES seg3:0x1f6d-0x2086] [BYTES ENG_LANG.DLL STRING 68] [BYTES ENG_LANG.DLL STRING 69] Recorded on the watch in that order of a race; the numbers change only at flags. [ORACLE race-0002]

### The gaps
Dword DGROUP:0x8e08 + 4i = ship i's split minus the player's at the same flag and lap: positive, it is behind. Markers 1000000 (ship set-up), −50000, 50000. Written at each flag of a ship with `race_status` 0: when a computer ship passes, gap[i] = its split − P's if P has one, else a positive gap becomes −50000; when P passes, every other ship in play with a split gets split − P's, and every other negative gap (P, dead ships and those not there yet) becomes 50000. [BYTES seg14:0x155b seg4:0x204f-0x20bf seg4:0x2b3d-0x2bdd seg4:0x1fab-0x204c]

## Race records
The file and record layout is in [formats.md](formats.md#race-records). seg6:0x8cb2(course, ship, time, category, slot) appends a record for an unknown design name; time 0 only finds or creates. Category 0 is the best lap, 1 the 5-lap time, 2 the 10-lap time; slot 0 the player's, slot 1 any ship's; the word is replaced when 0 or above the time (unsigned), and one holder per category is written for both slots: P's name in a player game, else "----". [BYTES seg6:0x8cb2-0x8df3]

- **Posting** (the debriefing seg9:0x75a0, and the wave end seg9:0x2828 only with QuickIntro ≠ 0 or in the demo, in a kind-6 wave with DGROUP:0x91f8 ≠ 0; the debriefing covers ships 0 … (DGROUP:0x94e − 1) mod 4, the wave end ships 0 … n): every ship with `race_status` ≠ 0 posts the 5- or 10-lap time DGROUP:0x9e60 (L = 5 or 10 only) and its best lap DGROUP:0x9e90, each cut to 64000, in slot 1, and P also in slot 0. The wave end posts without making a record for the player's ship first, which the debriefing makes in any case. [BYTES seg9:0x2872-0x29c5 seg9:0x75a0-0x7698 seg9:0x2893-0x28d1 seg9:0x720e-0x7226]
- **A ship the race's end stopped (`race_status` 1) posts the gun's frame number as its time.** In a 5- or 10-lap race that beats every real time. Recorded: ESC left 810 frames (00:22:51) as the 5-lap record, the player's slot included. A ship that had finished keeps its true time. [BYTES seg11:0x6bfe-0x6c31 seg4:0x2726-0x2744 seg4:0x2f68-0x2f72 seg9:0x75b5-0x75ea] [ORACLE race-0002] The port posts a course time only for a ship that finished ([ADR 0019](../decisions/0019-mended-faults.md) decision 1). [DESIGN]
- The category local of both posting routines is written only for L = 1, 5 and 10. An INI `DLaps` above 3 leaves L as it is (0 before the first race), and the category is then a stack word (ADR 0016 site). [BYTES seg9:0x71f4-0x723e seg9:0x289d-0x28ca seg6:0x3283-0x32b9]
- The file is read and written around each posting and by the help window's record pages; a missing file gives no records and the write creates it. No routine of the race itself touches it. [BYTES seg6:0x8b90-0x8ea9 seg9:0x2897 seg9:0x29bf seg9:0x71ee seg9:0x7daa seg17:0x6be2 seg17:0x7738 seg17:0x79f9]
- The help's record list (help topic 7, even pages) sorts by best lap (word +0x34), leaving out best laps of 1 or of 60000 and more, and its page text reads the file again and writes it back with a record for the player's ship. [BYTES seg17:0x6b8b-0x6f15 seg17:0x772e-0x7752 seg17:0x79ef-0x79ff] It is reached by F1 in a race, not from the Navigation window. [ORACLE race-0002]
- There is no announcement of a record during a race. [ORACLE race-0002]

## The debriefing's race block (seg9:0x71d3-0x7db5)
It ends the page; the icon counts do not stand on a race's page. [BYTES seg9:0x70c5-0x70d3] The title is "RACE TRACK" on a test track, "DIRECTORY" for a path with ':' as its second character. [BYTES seg9:0x7035-0x706b]

1. Times of ships 0 … (DGROUP:0x94e − 1) mod 4: DGROUP:0x9e60 for `race_status` 2, else frame# of the wave's end minus it; sorted ascending, unsigned, ties in ship order. [BYTES seg9:0x7226-0x72f4]
2. A row per place: time in mode 0, "- ", the ordinal + 2249 " PLACE  " or 2250 " DID NOT FINISH  ", the ship's name, 2214 " (YOU)" for P, a tab at 350 and 2198 with the best lap in mode 1. An Enforcer's row is skipped by testing ship number = the list position, not the ship listed. [BYTES seg9:0x72fe-0x7473]
3. The old records, read before this race's times: 2256 "OLD RECORDS ...", the course lines (2255 "OVERALL" + 2252, only for 5 or 10 laps) and lap lines (2253), any ship and human. Then the posting. [BYTES seg9:0x747e-0x75a0]
4. With opponents and the player's `race_status` 2: first place gives 3008 "YOU WON THE RACE, %s!  %<THE %s WAS %s BEHIND YOU. %>" (the clause only when the second ship finished), else 3009 "THE %s WON THE RACE AND FINISHED %s AHEAD OF YOU. ", gaps in mode 1. [BYTES seg9:0x794e-0x7a6c]
5. The player finished: the new bests are found with time ≤ best on the tables after the posting: 3015 "YOU SET A NEW %d LAP COURSE RECORD FOR %<HUMANS FLYING %>%s" with name 2263 "ANY SHIP! " or the ship's + "S!  ", then 3016 "YOU %<ALSO %> SET A NEW LAP RECORD ..." . A time above 64000 never counts. [BYTES seg9:0x7a81-0x7d2a]
6. With `race_status` 0 only, 2267 "YOU DID NOT FINISH. ". With 1 nothing is added. [BYTES seg9:0x7a6f-0x7a7d seg9:0x7d92-0x7da2]

Recorded: the page's rows and the 3008, 3009 and record sentences; a ship set to DID NOT FINISH by ESC after finishing shows the leaving frame minus its time. [ORACLE race-0002]

## How a wave becomes a duel
Navigation's Enter stores DGROUP:0x950 = opponents + 2 for any directory whose path without its last backslash ends in string 736 " - DUEL" (case-sensitive), when DGROUP:0x950 was 0 and DGROUP:0xe32 = 0, or DGROUP:0x90f8 ≠ 0 with DemoType 522. DGROUP:0xe32 is set by a demo's race or duel entry and cleared only by an entry that is neither, so a player's first duel entry after a demo that ended in one is taken as an ordinary directory. The entry is dropped when seg6:0x3f4c returns 3 (locked). [BYTES seg6:0x3163-0x324d seg16:0x5f0e-0x5f6f]
- Only a stripped name ending in 750 "Dodge City" replaces DGROUP:0x38c8 and DGROUP:0x6990; a disk duel directory keeps its path, so it loads its icons, can have defenders, and is titled "DIRECTORY". [BYTES seg6:0x35be-0x365f seg9:0x704d-0x705b]
- The codes are cleared each time the Navigation window is made. [BYTES seg6:0x37e2-0x37e7]
- INI `Duelers` outside 0 … 2 leaves the list with no selection, index −1: zero opponents. INI `DuelOpp` outside 0 … 5 gives DGROUP:0x94aa = −1. Under DEMO the code is 2, DuelOpp 2. [BYTES seg6:0x2851-0x285e seg6:0x34b5-0x35bb] The port takes a race or duel value outside its list as the box's default ([ADR 0019](../decisions/0019-mended-faults.md) decision 3). [DESIGN]
- The recorded box: DUEL, three lists (1–3 opponents, three difficulties, six strengths), defaults 1, "Normal", "Similar"; no invitation, and Enter goes to the briefing. [ORACLE duel-0001]

### The generator
After the ordinary draws seg9:0x3df9-0x3e20 makes kind 7, opponents (DGROUP:0x950 − 1) mod 4, no teammates, and the gate's width words DGROUP:0x6682 = 1200 and DGROUP:0x6686 = 80. [BYTES seg9:0x3df9-0x3e20]
- The test for kind 7 at seg9:0x3d5f runs before the only store of 7 (seg9:0x3e00), so it never holds: a duel arena has hazards as any wave. [BYTES seg9:0x3d5f-0x3d78 seg9:0x3e00] [ORACLE duel-0001]
- One gate on a first visit (a parity draw is still made from wave 2 on); the opponents are not fitted to the budget, and its two draws are skipped. Hazards are drawn on a first visit only. [BYTES seg9:0x4496-0x44c1 seg9:0x3eea-0x3ef6 seg9:0x4784-0x4843]
- Tanks: `rand()` % ((opponents + 1)·4), at least 3; with `Detail` above 1, `rand()` % 25 = 4 gives 17. [BYTES seg9:0x3e26-0x3e80]
- Defenders are drawn as in any wave and zeroed by the briefing entry when no icon is in play, so Dodge City has none. [BYTES seg9:0x5e64-0x5ea1]
- **A disk duel directory can be drawn as a race first** (a first visit that passes the race draw): DGROUP:0x94e stays, so the opponents follow the race's speed setting, the briefing is the race's text (103), the music is track 3, and a revisit draws hazards again. [BYTES seg9:0x39fd-0x3b12 seg9:0x3db6 seg9:0x5f1c seg9:0x65b1]

### Briefing, music, ships
- Briefing text 5000 104 "THIS IS THE INNER SPACE DUEL ARENA. ..." (after Demon's Gate's and the race's). Music track 7 (track 3 when DGROUP:0x94e is set), no adaptive music. PlayMode is not touched. [BYTES seg9:0x5ee7-0x5f44 seg9:0x65b1-0x65de seg7:0xd3f-0xd44] Recorded text and title "DUEL: Dodge City". [ORACLE duel-0001]
- No Enforcer (DGROUP:0x932c = 0, DGROUP:0x9346 = −1 as in a race) and no resident of the directory seated by the roster. [BYTES seg14:0xdd-0xf1 seg14:0x495-0x4a3]
- The wave start draws no chance event and sets gate 0's speed DGROUP:0x668a = 0 and DGROUP:0x93b6 = −1. [BYTES seg9:0x6141-0x6156 seg9:0x6501-0x6508 seg9:0x65ab]
- All ships enter through the gate, the player first, then one every 5000 ms, and each entry of another ship opens or steps the Ship Watch. In a revisited directory a known opponent, which the roster has just put in the residents list, starts in the world at a random place instead. [BYTES seg9:0x62aa-0x6433 seg14:0x1121-0x1153 seg7:0x1ecf-0x1eee] Opponents appear at frames 202, 402 and 602. [ORACLE duel-0001]

## The duel's opponents
Each opponent: seg14:0x2300(4, slot) (one discarded `rand()` % (DGROUP:0x95aa − 1), then one per scored design in record order), seg14:0x3274(4, slot) (one discarded draw and one `rand()` % 40 per scored known ship), and seg14:0xdd6 (two draws for a new record). [BYTES seg14:0x742-0x795 seg14:0x2310 seg14:0x3283 seg14:0x3d59 seg14:0x106c seg14:0x1087]

seg14:0x2300 scores every named, accepted design whose team is not 7 (the player's own team included) for any slot but the player's, in the block seg14:0x28b9, whatever the kind of the call (a duel makes none of kind 2). [BYTES seg14:0x2524-0x2588 seg14:0x2894-0x28b4] With the design bytes F = +0, T = +1, A = +2 and the body's B = +0x1b, C = +0x1c: m = (10·B)·(A/4 + 100)/100 (32-bit), a = max(1, 10·(10·T − C)/(lo16(m) + 2·F)) (16-bit), t = max(1, lo16(345·5·T/C)) (32-bit), d = max(1, m·A/360) (32-bit). ap, tp, dp are the player's. [BYTES seg14:0x2894-0x2ad2]

| DGROUP:0x94aa | Box | Score (16-bit sum) |
|---|---|---|
| 0 | Toughest | 10·(lo16(d) + a) + `rand()` % 230 + t/100 |
| 1 | Tougher | as 2 with ap, tp, dp × 6/4 |
| 2 | Similar | `rand()` % 150 + 300 − \|(ap − a)·300/ap\| + 200 − \|(tp − t)·200/tp\| + 700 − \|(dp − d)·700/dp\| |
| 3 | Same Ships | 900 for the player's design, else 0, no draw |
| 4 | Weaker | as 2 with ap, tp, dp × 2/3 |
| 5 | Weakest | `rand()` % 200 + 10·(100 − lo16(d) − a) − t/100 |
| else | | 0 for every design, no draw |

[BYTES seg14:0x2adc-0x2c5a]

- The first strictly highest score above −1000 wins, else record 1. When DGROUP:0x992 + 30 > DGROUP:0x932a and the best is below 1000, DGROUP:0x95b4 = −1: with the budget spent a duel takes a known ship whatever the box says. [BYTES seg14:0x2325 seg14:0x314f-0x31bb]
- A known ship is taken unless DGROUP:0x95b4 > DGROUP:0x95b2; known ships are scored by the ordinary rules (not the player's team, not 7), and each opponent adds 40 to DGROUP:0x992. [BYTES seg14:0x3842-0x3868]
- The ship asking for a meeting (roster record DGROUP:0x93b6) takes 30000 for slot 1 once it passes the exclusions. [BYTES seg14:0x32d0-0x3308 seg14:0x35e7-0x3607]
- Under DEMO or PLAY, slot 1 takes INI `Ship2` with 20000. [BYTES seg14:0x24a0-0x24df]
- The shipped designs have a 4 … 28, t 958 … 5175, d 5 … 77; a custom design can make a player rating 0 and divide by zero in the "similar" terms. [BYTES seg14:0x2b74 seg14:0x2ba0 seg14:0x2bca]
- Recorded opponents for one forced seed: MIG 29 (one), two SKY TALONs (two), CANADIAN, SKY TALON and VIPER (three), each with the player's team among them possible, each holding the order 4 on the player. [ORACLE duel-0001]

## The opponents' orders
The ship set-up seg14:0x1430 gives every ship but the player of a player game (DGROUP:0x95bc ≠ 0) in kind 7: +0x52 = 4, +0x54 = 14, +0x56 = P (1 for P himself), +0x58 = its number, and target words +0x3e/+0x40 = (14, +0x56). [BYTES seg14:0x166b-0x16bd seg3:0x102-0x111]

**Order block, every think** (seg4:0x24f-0x382): a ship with order 4 and a goal in pool 14, or a goal in pool 4 whose object is in `state` 0, is left alone. Otherwise +0x52 = 4, and (but for P with its order object in `state` 1) goal = (+0x54, +0x56), +0x38 = 1, +0x3c = 2. The branch for P looks for another ship in play (`state` ≠ 1, +0xec ≠ 0) and with none gets order 0, goal (12, 0) and +0x38 = 2, after message 0xb7; it is reached in the demo, and in a player game while a virus has the ship. [BYTES seg4:0x269-0x382 seg13:0x1917-0x1947]

So an opponent given another order gets 4 back at its next think, against that order's object. [BYTES seg4:0x269-0x2b0]

**Re-plan retarget** (seg4:0x44a-0x49e): with the goal gone, +0x52 not 0 or 7, +0x54 ≠ −1 and the order object out of play (`state` ≠ 0), and the goal object in `state` 1, the first other ship with `state` ≠ 1 goes into +0x56 (+0x54 unwritten, +0xec not tested); with none, order 0. So once the player is gone the opponents turn on each other. [BYTES seg4:0x3ec-0x49e]

- The executor does not test the strength ratio for order 4, so an opponent never refuses; it drops order 4 to 6 when the target is in `state` 1 or +0xec = 0. [BYTES seg13:0x6c02-0x6da6]
- In the re-plan orders 3 and 4 run the needs routine seg4:0x4d00: below a tenth of its tank (with fuel ≠ 0, `rand()` % fuel above 150 returns without change) the ship takes the nearest tank in play as goal (4, k), +0x36 = +0x3a = 2, +0x94 = now + 4000 and order 0. It never leaves the wave for want of money. [BYTES seg4:0x3cb-0x3e8 seg4:0x648-0x67c seg4:0x4e1a-0x4fb6 seg4:0x4f27-0x4f2c]
- A pool-11 pod is scored as the pilot's own. With fuel 50 or less a weak thruster does not pause. [BYTES seg4:0x38c5 seg11:0x5b5b]

## The duel's rules
- No crime, no attitude change, no hit or threat reaction, no revenge slot, no ambulance, no call-in at all, no timed call-ins. The cheat '2' opens the gate. F12 is not refused. [BYTES seg13:0x2722 seg13:0x7bcd seg13:0xae83 seg13:0xb705 seg16:0xb8b seg4:0x5f42 seg4:0x7071 seg4:0x77db seg4:0x7e8a seg11:0x73d0]
- The contact routine seg4:0x7636 still writes the other ship into a computer ship's goal and sends its messages behind the skipped revenge slot. [BYTES seg4:0x77b7-0x799d]
- Ctrl+F's order does not clear the four hit counters. [BYTES seg13:0x96f9]
- The two ships' fight balance bytes and the wave end's relation memory still change. [BYTES seg4:0x7d36]
- **Gate:** open (gap 1200) and at rest at the start. The entry after which no ship with +0xec ≠ 0 is in `state` 100 sets it closing; each post moves 8 units a frame and it stops below a gap of 80 (72 units shut). It passes nothing while at rest below 100; while moving, and before closing, ships pass: the player from 300 ms after his entry, computer ships from 3000 ms after theirs. So the player can leave before it shuts, which counts as a win. [BYTES seg7:0x1e85-0x1ec9 seg12:0x1776-0x1852 seg12:0x1f89-0x206c seg12:0x2269-0x2278]
- It opens (speed −1, stopping above 1200) at a death that leaves no ship but the player with +0xec ≠ 0 and `state` 0, or when the player dies; and when a computer ship leaves through it with no other opponent left. Each post moves 8 units and the bounds are asked after each of the two steps, so the gate rests at 72 and at 1208. Every later store of −1 opens it by 8 more, without an end: a further death, a passage, the player's own included, and each press of the cheat '2'. [BYTES seg16:0xa42-0xa9b seg12:0x24ea-0x2546 seg12:0x17dc-0x1852 seg12:0x1ed6-0x1f6a seg11:0x73d0-0x73d7]
- **The gate's speed outlives the duel.** Nothing clears DGROUP:0x668a in another wave kind, so a duel left while gate 0 still opens leaves −1; in later ordinary waves the mover reverses it at the bounds instead of stopping. [BYTES seg12:0x1835-0x184c seg9:0x14e9 seg9:0x1500] Recorded: after a duel left at a gap of 840 the speed word is still −1 at the debriefing and at the next briefing, and the gate of the two ordinary waves that follow slides between gaps of 80 and 1200, 71 frames each way; after a duel left with the gate at rest it stands at 1200. [ORACLE duel-0002] The port sets the speed to 0 at every wave's set-up ([ADR 0019](../decisions/0019-mended-faults.md) decision 4). [DESIGN]
- Recorded: the posts stand together 1.8 s after the last entry with no message; Escape gives the ordinary Save & Exit box; H answers that the ambulance is busy; Ctrl+H is answered by the opponent itself; no further ship comes. [ORACLE duel-0001]

### The fuel tank that comes back (seg12:0x515e)
Once per 1500 ms tick. For the first ship 0 … n in `state` 0 with 100·fuel/tank below 40, while fewer than two pool-4 records are in `state` 0: the first record below DGROUP:0x92f4 with `state` ≠ 0 and byte +0x51 = 0 gets x = (`rand()` % DGROUP:0x5a0) << 3, y = (`rand()` % DGROUP:0x5a2) << 3; these are written even when refused. If any ship 0 … n is nearer than 60 cells, the next low ship draws again. A returned tank has screen words −1000, `state` 0, byte +0x54 = 1, damage 0, +0x26 = 0, bytes +0x2f and +0x51 = 0, then seg7:0x2080(4, −1); one per call. [BYTES seg7:0xe71-0xe78 seg12:0x5175-0x532a] Recorded returns agree with fewer than two in play. [ORACLE duel-0001]

## The duel's end
- A win ends only when the player passes the gate; the wave end seg9:0x6bc2 has no branch for kind 7: no bonus, no count of duels. A loss ends as any death in a player game: no debriefing, the high-score table, GAME OVER. [BYTES seg9:0x6bc2-0x6c60] [ORACLE duel-0001]
- The counters: words DGROUP:0x9680 (the player's hits), DGROUP:0x9682 (hits on him), dwords DGROUP:0x8e00, DGROUP:0x8e04 (damage), by seg4:0x7d36, only while one of the two ships has the other as its goal in pool 14, cleared at each briefing entry. [BYTES seg4:0x7d44-0x7ddc seg9:0x5e43-0x5e53]
- A save during a duel does not keep the wave: nothing of kind, code, opponents or counters is saved, and a restore stands at Navigation. [ORACLE duel-0001]

### The debriefing's duel block (seg9:0x7e0e-0x7fa0)
Title 2146 "DUEL" for a path without ':' as its second character, else "DIRECTORY" with its icon lines; 3010 takes 1997 "YOU FOUGHT FOR" with the minutes when at least 60 s. Then 3011 ". IF YOU ARE READING THIS, YOU HAVE WON THE DUEL. ", 3018 "YOU CONNECTED WITH %# FOR %l POINTS OF DAMAGE. YOUR ENEMY HAD %# FOR %l POINTS OF DAMAGE. " (2512 "SHOT", 2513 "HIT"), the verdict, and one remark. No lines about ships or teams and no meeting line. [BYTES seg9:0x704d-0x70d6 seg9:0x7db8-0x7e50]

The verdict takes q = DGROUP:0x8e00 / DGROUP:0x9316 and B = DGROUP:0x8e04 (signed 32-bit), first match; the first of each pair is for one opponent:

| Test | Strings | f |
|---|---|---|
| q < 3B/4 | 1995 | 0 |
| q > 6B | 1987 / 1988 | 1 |
| q > 3B | 1985 / 1986 | 1 |
| q > 3B/2 | 1983 / 1984 | 1 |
| else | 1996 | 0 |

The remark is 1606 + f when the player's Engine (ship word +0x26) is below 40, 1608 + f below 70, else 1610 + f. [BYTES seg9:0x7e53-0x7fa0] A duel of no opponents divides by zero in q. [BYTES seg9:0x7e5e]

Recorded: 21 hits for 344 against 7 for 25 gave 1987 and 1611; 76 for 1044 against 28 for 54 with three opponents gave 1988. [ORACLE duel-0001] The page says won when the player leaves before the gate shuts, with opponents alive: nothing tests them. [BYTES seg9:0x7e0e]

## The meeting in Dodge City
Nothing is asked and nothing is accepted. Word DGROUP:0x93b6 is a roster index:
- Set in seg12:0x2308-0x236a when a ship goes through a gate while it fights on its own account (+0x52 in 2 … 4, +0x58 = itself, +0x54 = 14): for the player leaving, the target's +0xd6 when that ship's object is in `state` 0; for a computer ship leaving whose target is P, its own +0xd6. −1 stores nothing; a later ship overwrites. [BYTES seg12:0x2308-0x236a]
- Shown at the end of an ordinary debriefing: the ship's name + 629 " WOULD LIKE TO MEET YOU IN DODGE CITY."; race and duel pages return before it. [BYTES seg9:0x87da-0x8829]
- Used by the next wave's roster if that wave is a duel; every wave start sets it to −1, so one other wave in between loses it. Neither a new game nor a restore writes it. [BYTES seg9:0x65ab seg14:0x35f4]

The request record DGROUP:0x964e of a computer ship's challenge is another thing ([pilots.md](pilots.md)).

## Every reader of the wave kind
### Kind 7
| Site | Effect |
|---|---|
| seg3:0x21a4, 0x22a4 | activity text: the give-up takes the next ship; taunt texts of orders 2 … 4 |
| seg4:0x24f, 0x44a, 0x65b | the order block, the retarget, the needs |
| seg4:0x38c5, 0x4f27 | pods as own; no leaving |
| seg4:0x5f42, 0x7071, 0x77db, 0x7e8a | no reaction, revenge recall, revenge slot, timed call-in |
| seg7:0x721, 0xe71, 0x1ec2 | the demo's 120 s order 10 off; the tank; the gate closes |
| seg9:0x3d5f, 0x44bc, 0x4784 | never true; one gate; no budget fitting |
| seg9:0x6141, 0x6501 | no chance; gate at rest |
| seg9:0x7054, 0x7ded, 0x7e0e | the debriefing |
| seg11:0x5b5b, 0x73d0, 0xaee3 | thrust; cheat '2'; no perspective shift |
| seg12:0x1841, 0x1f89, 0x24ea | the gate |
| seg13:0x2722, 0x7bcd, 0x96f9, 0xae83, 0xb705 | attitude, reactions, counters, call-in, law |
| seg14:0x1e, 0xa6, 0xe4, 0x29b, 0x49c, 0x5fe, 0x62d, 0x705 | the roster: counts not raised or trimmed, no residents, teammates or avengers |
| seg14:0x166b, 0x2340, 0x245e, 0x24ad, 0x251b, 0x2894, 0x35e7 | orders, `Ship1`/`Ship2`, scores, the meeting |
| seg16:0xa42, 0xb8b | the gate at a death; no ambulance |

[BYTES seg3:0x21a4 seg9:0x3e00] Tests of DGROUP:0x950 instead: seg7:0xd3f, seg7:0x1ed6, seg9:0x5f31, seg9:0x65cd. [BYTES seg7:0xd3f seg7:0x1ed6 seg9:0x5f31 seg9:0x65cd]

### Kind 6 (rules not named above)
| Site | Effect |
|---|---|
| seg13:0x42b | every ship thinks every frame |
| seg13:0x638 | off-screen ships turn at the plain rate |
| seg8:0x409, 0x2a55, 0x2b00, seg13:0xdcf, 0xe0c | one activity box of view ± 600 units and no world wrap while DGROUP:0x9eb5 ≠ 1 |
| seg8:0x4875 | damage a ship deals a ship (DGROUP:0x943a = 14) is halved after the cut to 3/4 |
| seg8:0x66f0, 0x7988 | a destroyed course gun leaves the map |
| seg11:0x1dbf | each refill step adds 3 instead of 2 |
| seg11:0x5b54, 0x5bfc | the weak-thruster rule only above 50 fuel; no thrust 400 ms after a tumble |
| seg12:0x57c4, 0x62c1, seg8:0x50e1, seg7:0x43b5 | off-screen objects move and are tested |
| seg13:0x2100 | a hazard's shot lives 0x24 instead of 0x14 |
| seg13:0x12a5 | pool 8 is no target while DGROUP:0x9eb5 = 0 |
| seg11:0x53cb, 0x563d, seg13:0x2107, seg8:0x3c60 | gun shots bounce off the walls ([core.md](core.md)) |
| seg11:0xaedc, seg13:0xae7c, seg16:0xb84, seg4:0x7e83 | no perspective shift, no call-in (but kind 0x15 with DGROUP:0xa163 = 8), no ambulance, no timed call-ins |
| seg13:0x3302 | no rival claims |
| seg11:0xc19, 0xc51, 0xca2, 0x3430, 0x38ee | panel layout, no scrollbar, the radar ([world.md](world.md)) |

[BYTES seg13:0x42b seg8:0x4875 seg11:0x1dbf seg13:0x2100]

**The ricochet** (seg11:0x5626) finds the first wall that a gun's shot will meet and the velocity mirrored at it, only in kind 6 with DGROUP:0x9eb5 = 0. With (vx, vy) the shot's velocity per sub-step, 1 for a 0, A = post i − shot + 56 and U = post link − post i + 56 (16-bit; the 56 in U puts the wall's end 56 units right of and below the drawn one), s = ((((A.y·vx − A.x·vy)/20)·mag(U))/(U.x·vy − U.y·vx))·20 has to lie in 0 … mag(U); t = (s·U.y/mag(U) + A.y)/vy when |vy| ≥ |vx|, else the same in x. The wall with the least t in 0 … 49999 gives +0x88 = vx − 2k·U.y/mag(U) and +0x8a = vy + 2k·U.x/mag(U), with k = (U.y·vx − U.x·vy)/mag(U), and dword +0x90 = t + dword DGROUP:0x5cc. The walls are the course table's, so a destroyed post's walls still turn a shot. [BYTES seg11:0x5635-0x591c]

The pair finder's path for an off-screen object is in [core.md](core.md) (**Race-track path**).

## Open questions
- Ship numbers above 3 in a race: a crime-8 Interceptor is a fifth ship, and the four-entry race arrays (DGROUP:0x9e60 … 0x9e90, DGROUP:0x8e34, DGROUP:0x1c08, DGROUP:0x1c10) run into their neighbours. [OPEN]
- What the computer ships do to a race's icons and the law in a recorded run (the test tracks have no icons). [OPEN]
- The source of the score's +1000 steps in a duel with no key pressed. [OPEN]
- Duels at strengths other than "Similar", and a duel won without a rig holding the opponent. [OPEN]
