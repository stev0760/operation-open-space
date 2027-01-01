# Viruses and hazards (pools 9 and 8)

How a wave comes to hold viruses (pool 9) and hazards (the pool-8 records past the gate posts), their records, placement and movers, what hurts them, and how a virused icon and a virused ship behave. Addresses are `INSPACE.EXE` `segN:0xOFF` (DGROUP is seg19) unless a module is named. "Pool-8 entry k" is the 0x34-byte entry at DGROUP:0x3d50 + 0x34·k (fields named by their DGROUP address for k = 0: kind word DGROUP:0x3d6c, class word DGROUP:0x3d80, …); "object k" is the 0x70-byte pool-8 object record at far DGROUP:0x1e18 + 0x70·k; g is the gate count DGROUP:0x9318 (records 0 … 2g − 1 are gate posts, [world.md](world.md) "Gates"). The hit dispatcher, lightning and the icon effects are in [core.md](core.md), the pilots' dealings with hazards in [pilots.md](pilots.md), the defenders in [defenders.md](defenders.md). [DESIGN]

## 1. Which waves hold them: the generator's choice

### 1.1 Hazards

- **The kind word DGROUP:0x9320** decides most. The generator seg9:0x3202 seeds the hazard counts before its draw loop: kind 3 sets DGROUP:0x933e = 5 (seg9:0x3eca), kind 5 sets DGROUP:0x9342 = 5 (seg9:0x3ee4) (kind 2 sets the virus count DGROUP:0x9340 = 5). In the draw loop (seg9:0x3efa-0x4079) an accepted category c gains 1, and then: kind 1 or 4 with c = 0/1 +2; (kind 2, c = 3), (kind 3, c = 2), (kind 5, c = 4) +3; kind 4 any other c +1; **kind 0 takes the 1 back for c = 2, 3, 4** (seg9:0x3fe7-0x4020). So a kind-0 wave (every wave 1, and any wave the budget test of seg9:0x395d-0x3972 turns to 0) holds **no hazards at all**; kinds 1, 2, 4, −1, −2 hold hazards only from draws (and the thin pass seg9:0x407d removes a category with 0 < count < min(T/12, 5)); kind 3 holds at least 5 hazard blocks, kind 5 at least 5 gun-class hazards (5 is never below min(T/12, 5), so the thin pass keeps them).
  - The briefing's first sentence names the kind (seg9:0x91b0, shell.md "Generated text"): kind 3 → 1192 "HAZARD BLOCKS MAKE FLYING DANGEROUS!", kind 5 → 1193 "A VARIETY OF SPINNING HAZARDS AWAIT YOU.", kind 4 → 1191 "A VOLATILE COMBINATION OF HAZARDS AWAITS YOU.", kind 2 → 1190/1998 (viruses), kind 0 → 1189 "CONCENTRATE ON GETTING THE ICONS." [BYTES ENG_LANG.DLL STRING 75] ids 1189-1193.
- **Category 2 = DGROUP:0x933e = hazard blocks** (pool-8 kind word 1, "Hazard Block" 363, the FIRE BLOCK / SNOW BLOCK classes 1 and 2; weight 3). **Category 4 = DGROUP:0x9342 = the gun-class hazards** (pool-8 kind word 2, classes 5-12 GUN TURRET ... BATTERY LAUNCHER; weight 5).
- **The level DGROUP:0x9334** (rating below 26000 → 0, globals.md) gates the draws: c is rejected when DGROUP:0x9334 + 2 < w[c], and when DGROUP:0x9334 < w[c] a second `rand()` % 5 below 3 rejects it, **but DGROUP:0x9334 = 0 accepts every c again** (seg9:0x3f48 forces the accept flag to 1 after the two level tests, so those tests have no effect, but their `rand()` % 5 is still drawn on every draw, all costs being ≥ 1: 1, 1, 3, 5, 5 at seg9:0x3211-0x3225; the cap after them, DGROUP:0x933a + DGROUP:0x933c > 120 rejecting a category 0 or 1 draw, still applies at level 0) [BYTES seg9:0x3f0d-0x3f6d]. So at level 1 the guns (w 5) never come from draws, at level 2 neither, at level 3-4 with 2/5 chance, from level 5 always; blocks (w 3) need level ≥ 1 and the second draw at levels 1-2.
- **The teaching chain** (level 0, new directory, not the first wave; seg9:0x3654-0x37b6). The four words DGROUP:0x98a (1), DGROUP:0x98e (1), DGROUP:0x98c (1) and DGROUP:0x990 (2) (file values; seg9:0xc06 re-arms them on every state-1 path, a new game's or a restore's, seg9:0xcc8 seg9:0xcd7) each give one wave of a kind, tried in this order with a `rand()` % 2 = 1 coin before each of the first three:
  1. DGROUP:0x98a ≠ 0 and coin → kind 2 (viruses), T = `rand()` % 20 + 20, DGROUP:0x9338 = 1;
  2. DGROUP:0x98e ≠ 0 and coin → kind 4, T = `rand()` % 20 + 50, DGROUP:0x9338 = 0;
  3. DGROUP:0x98c ≠ 0 and coin → **kind 3** (blocks), DGROUP:0x9338 = `rand()` % 2 + 1, T = `rand()` % ((3 − DGROUP:0x9338)·10) + 20;
  4. DGROUP:0x990 ≠ 0 (no coin) → **kind 5** (guns), DGROUP:0x990 −= 1, same T and DGROUP:0x9338 draws as kind 3;
  5. DGROUP:0x98a ≠ 0 → kind 2 (T = `rand()` % 15 + 25); DGROUP:0x98e ≠ 0 → kind 4 (T = `rand()` % 40 + 40); otherwise DGROUP:0x9334 = 1 for this wave. The chosen word is cleared (DGROUP:0x990 counts down), so **the waves 2-6 of a new game played in new directories at level 0 are kinds 2, 3, 4, 5 and 5 in some order**: one kind-3 wave and two kind-5 waves are certain within five new-directory waves, unless the budget test turns a kind to 0 (seg9:0x3972: lo16(B << 2)/5 − 20 < DGROUP:0x992; DGROUP:0x992 rises with ship damage (+0x26 lamp), the Terminator warrant DGROUP:0x9346 ≠ −1 (+100) and computer ships, so keep the player undamaged and lawful). At wave 2 (DGROUP:0x91f8 = 1 while the generator runs): P(kind 2) = 1/2, P(kind 4) = 1/4, P(kind 3) = 1/8, P(kind 5) = 1/8.
  - **Which run counts.** The normal next wave (Navigation Enter with DGROUP:0x91f8 ≠ 0 and DGROUP:0x92e4 = 0) starts through the debriefing timer DGROUP:0x1e70 and runs the generator once, so one flag goes per wave as above (shell.md "State 2", world.md "Order" item 3). A state-1 request (wave 1 of a new game, or the first wave after a restore, DGROUP:0x92e4 ≠ 0) runs it twice (seg10:0xad, then seg9:0x5d3c), and seg9:0xc06 between the two runs **always** re-arms the four words (world.md "Order" item 2), so the counting second run sees fresh flags: **after every restore, the next wave in a new directory at level 0 is kind 3 with probability 1/8, kind 5 with 1/8, kind 4 with 1/4** — a runner can roll again by restoring.
  - With DGROUP:0x91f8 < 5 and kind still −1 (a level ≥ 1 wave) the generator forces kind 5 (seg9:0x37bc-0x37f1; DGROUP:0x990 −= 1, T = `rand()` % 15 + 30).
  - A revisited directory (DGROUP:0x94b0 = 0) outside a race sets kind −1 (seg9:0x37f5-0x3803) and copies its counts from the directory record (below).
- **Level ≥ 1, new directory** (seg9:0x3809-0x3943): one of five `rand()` % 5 recipes, then kind = `rand()` % 8 − 2 (−2 … 5, each 1/8), so kind 3 and kind 5 each come 1 wave in 8.
- **Which gun classes** (seg9:0x41eb-0x42e6, two picks k = 0, 1 over classes 1-12 whose byte +0 = 2, one `rand()` per such class per pick, 16 draws): score = `rand()` % 90 + 50; at level 0 +50 when the class was never picked before in this process (byte DGROUP:0x1822 + class, set to 1 when picked, BSS, never cleared) and −20·(byte +5) when byte +5 > 5; at level ≥ 1 −35·(byte +5 − level) when byte +5 > level; race: +1000 for the course's class; always +5·(byte +7); kind 4 and weapon byte +3 = 5 (FLAME THROWER): +35. The highest score wins (ties keep the earlier class). At level 0 in a fresh process: turret 130-219, missile launcher 125-214, flame thrower 135-224, snow blower 120-209, doughnut launcher 140-229, mine layer 20-109, fan 30-119, battery launcher −10-79: the first waves show the turret, missile launcher, flame thrower, snow blower and doughnut launcher; the mine layer, fan and battery launcher need a level of 5-7 (their byte +5 is 6, 6, 7) or the +50 of the others spent. Two equal picks merge (DGROUP:0x4ee0 += DGROUP:0x4ee2, DGROUP:0x4ed6 = 0, DGROUP:0x4ee2 = 0; seg9:0x42d1-0x42e6).
- **Counts per class.** DGROUP:0x9342 > 5: DGROUP:0x4ee0 = `rand()` % DGROUP:0x9342 + 1, DGROUP:0x4ee2 = the rest; else DGROUP:0x4ee0 = DGROUP:0x9342, DGROUP:0x4ee2 = 0 (seg9:0x41b7-0x41dd). Blocks likewise into DGROUP:0x4ee4/DGROUP:0x4ee6 (seg9:0x4311-0x4334) with classes DGROUP:0x4ee8/DGROUP:0x4eea from a pick over classes with byte +0 = 1: `rand()` % 50 + 40 − 20·(byte +5 − level) when byte +5 > level, +50 in kind 4 for a class with weapon byte +3 = 5 (FIRE BLOCK), and classes 3 and 4 forced to −1500 (never chosen outside a race; a race stores dword DGROUP:0x4ee8 = 0x00040003). FIRE BLOCK (level 3) usually beats SNOW BLOCK (level 4) at levels 0-2.
- **Detail and Complex.** T = lo16(lo16((`Detail` + 3)·T)·20)/100 (world.md "Target"), so Detail 2 gives T·1; Complex ≥ 3 doubles T further ((T·Complex)/2); the budget B (Complex 0: 130, halved on wave 1, full at wave 10) stops the loop early. "Gentle" (Complex 0) has fewer objects [MANUAL Game Settings]; the seeded 5 of kinds 3 and 5 do not depend on either.
- **Placement count.** Pool 8 holds DGROUP:0x933e + DGROUP:0x9342 + 2·DGROUP:0x9318 records, capped at 80 (world.md "Pool counts"); seg9:0x4896 (the special places, 3.9) can raise DGROUP:0x933e (seg9:0x523a) and re-allocate pool 8 (seg9:0x52eb).

### 1.2 The words that show a wave's hazards

| Word | Meaning |
|---|---|
| DGROUP:0x9320 | kind (3 blocks, 5 guns, 4 both, 0 none) |
| DGROUP:0x9334 | level of this wave |
| DGROUP:0x933e, DGROUP:0x9342 | block and gun-class counts |
| DGROUP:0x4ee4, DGROUP:0x4ee6 / DGROUP:0x4ee8, DGROUP:0x4eea | block counts / block classes (1 FIRE, 2 SNOW) |
| DGROUP:0x4ee0, DGROUP:0x4ee2 / DGROUP:0x4ed4, DGROUP:0x4ed6 | gun-class counts / classes (5-12) |
| DGROUP:0x9318, DGROUP:0x9416 | gates, pool-8 in-use count |
| DGROUP:0x9344, DGROUP:0x4f2c + 0x10·k | special places (formations) and their table |
| word DGROUP:0x3d6c + 0x34·r, word DGROUP:0x3d80 + 0x34·r | pool-8 entry r's kind (1 block, 2 gun class, 3 gate post) and class |
| byte DGROUP:0x1822 + class | class already picked in this process |
| DGROUP:0x4d90 + 0x14·class | the class table (filled at seg10:0x2ffa, 3.1) |

- **A saved directory brings its hazards back.** A revisited directory takes its counts (record bytes +0xa0-+0xa4), classes (+0xa7-+0xac), gate count (+0xad) and special places (+0x232-+0x264) from the directory record (seg9:0x44ff-0x4680), so a wave with the wanted classes, once saved, gives the same classes and counts on every revisit (positions: 3.2). A revisit is kind −1 (seg9:0x3803), so the briefing does not print 1192 or 1193 then. The class bytes +0xab/+0xac (formats.md "Directory records") name classes the level hardly gives (MINE LAYER, FAN, BATTERY LAUNCHER need level 5 to 7: a rating ≥ 120000, level 5, DGROUP:0x9bc). Race-course classes (COURSE FLAG 3, WALL 4) come only in kind-6 waves ([OPEN] for M6).
- **Teaching words go negative.** seg9:0x37d0 decrements DGROUP:0x990 without a floor; the kind-5 test at seg9:0x374f is "≠ 0", so after it passes 0 every later level-0 new-directory wave whose three coins fail takes kind 5 (and decrements again) until seg9:0xc06 re-arms. [BYTES seg9:0x374f-0x3760 seg9:0x37c3-0x37d0] The kind 5 that seg9:0x37bc sets (DGROUP:0x91f8 < 5, kind −1) never survives: kind −1 there means DGROUP:0x9334 ≠ 0, a revisit or the fall-back that set DGROUP:0x9334 = 1; its lasting effects are the unguarded decrement of DGROUP:0x990 and two draws (`rand()` % 15 + 30, DGROUP:0x9338 = `rand()` % 2 + 1). [BYTES seg9:0x37bc-0x37f1 seg9:0x37f5-0x3803 seg9:0x3809-0x3928] In normal play (Navigation Enter with DGROUP:0x91f8 ≠ 0 and DGROUP:0x92e4 = 0) a wave runs the generator once and so consumes one teaching word while one can be taken; with only DGROUP:0x98c left and its coin failing, the fall-back sets DGROUP:0x9334 = 1 and consumes none. DGROUP:0x986 is written only by the wave-1 path and DGROUP:0x988 has no reader. [BYTES seg6:0x368c-0x36b2 seg9:0xcc8 seg9:0xcd7 seg9:0x3672 seg9:0x37d0]
- **The level-0 "seen" bytes DGROUP:0x1822 + c are never cleared,** not by seg9:0xc06 either: only seg9:0x42b2 writes them (BSS, zero at start-up), so the +50 for an unseen class is lost for the rest of the session. [BYTES seg9:0x4287 seg9:0x42b2]
- **Directory record, save and restore.** A new directory writes the category counts to bytes +0xa0 … +0xa4, DGROUP:0x4ee0/0x4ee2 to +0xa7/+0xa8, DGROUP:0x4ee8/0x4eea to +0xa9/+0xaa, DGROUP:0x4ee4/0x4ee6 to +0xa5/+0xa6 and DGROUP:0x4ed4/0x4ed6 to +0xab/+0xac (low bytes) (seg9:0x43ef-0x4494). A revisit (DGROUP:0x94b0 = 0 and DGROUP:0x94e = 0) skips the draws and the picks and reads them back sign-extended (seg9:0x44ff-0x4585), restores the 10-entry place table (+0x232 start, +0x23c end, +0x246 radius as 80·signed byte, +0x250 word +6, +0x25a type, dword +0x26f + 4p centre, +0x265 rate) and DGROUP:0x9344 = +0x264, DGROUP:0x9318 = +0xad (seg9:0x4587-0x4680). seg9:0x4896 writes the table back with the radius / 80 (seg9:0x5ad8-0x5bc9), so a revisit's ring radius is quantised to a multiple of 80; places persist on revisits, and the formation mover, seg12:0x6ed8 and the placement's member `fixed` store apply there. The placement reads per record dword +4k (position), word +0xae + 2k (damage) and word +0xfe + 2k (entry +0x2e, the ring angle) on a revisit (seg9:0x1813-0x1829, seg9:0x1e12-0x1e4d).
- **Score words.** A new directory adds Σ cost·count over categories 0-3 and (class byte +5 + 3)·DGROUP:0x4ee0[k] per gun pick to DGROUP:0x992 (seg9:0x469b-0x46ed); the placement adds 2·(end − start + 5) per icon place (seg9:0x1ed8-0x1ee5).
- **Draw-loop restart.** After the loop, a category c ≠ 1 with 0 < count < min([bp−6]/12, 5) gets count 0 and cost 100 and the loop restarts (seg9:0x407d-0x40cd); at level 0 the forced accept makes a cost-100 category drawable again.
- **Race tables.** In a race the block counts also come from the race tables: DGROUP:0x4ee4 = DGROUP:0x9ea2, DGROUP:0x4ee6 = DGROUP:0x9ea4 (seg9:0x4303-0x430c), and the generator set DGROUP:0x933e = DGROUP:0x9ea2 + DGROUP:0x9ea4 and DGROUP:0x9342 = DGROUP:0x9ea6 (seg9:0x40fc-0x4149). The race test reads byte DGROUP:0x9f39 + DGROUP:0x94a8 + 2·DGROUP:0x9322. [BYTES seg9:0x43db-0x43e4]

### 1.3 Viruses

- **The pool-9 count** is the generator's category-3 count DGROUP:0x9340 (allocated count DGROUP:0x92fe and in-use count DGROUP:0x9418 both = DGROUP:0x9340, seg9:0x2530-0x2538). The counts are zeroed at seg9:0x3eaf, then **a kind-2 wave presets DGROUP:0x9340 = 5** (seg9:0x3ed0-0x3ed7: `cmp [0x9320],2; jne; mov [0x9340],5`), before the draw loop. Kind 3 presets DGROUP:0x933e = 5 and kind 5 DGROUP:0x9342 = 5 the same way (seg9:0x3ec3-0x3eca, seg9:0x3edd-0x3ee4). The draw loop adds 1 + 3 = 4 per accepted c = 3 draw in kind 2 (seg9:0x3f76-0x3f7b, seg9:0x3fa5-0x3fb7), and the c = 3 decrement (seg9:0x4000-0x4020) skips kinds 2 and −1. The thin pass never thins a count of 5 or more (seg9:0x4093-0x40a8: count < min(T/12, 5)).
  - So **every kind-2 wave has at least 5 viruses**. At rating level DGROUP:0x9334 = 1 or 2 it has exactly 5: w[3] = 5 > level + 2 rejects every c = 3 draw (seg9:0x3f0d-0x3f1b) and the level-0 re-accept (seg9:0x3f41-0x3f48) does not apply. At level 0 the re-accept lets c = 3 in (one draw in 5), so 5 + 4n.
  - Other kinds: at level 0 a c = 3 accept nets 0 (kinds 0, 1, 3, 5: +1 −1) or +1 (kind 4: +1 +1 −1), and the thin pass removes small counts; at levels 1 and 2 no c = 3 is ever accepted; at level ≥ 3 c = 3 passes 2 draws in 5. In practice: **look for kind 2**.
- **The virused icons** come with kind 2: the briefing's seg9:0x94ba calls the overlay seg7:0x2512(k, 0) for all 8 icon slots when DGROUP:0x9334 = 0, and for each slot with `rand()` % 3 = 0 otherwise (core.md "At the briefing"). The overlay sets the icon's `capturable` +0x53 = 2 and directory byte +0x1c8 + k = 1.
- **Wave kind 2.** DGROUP:0x9320 = 2 is the virus wave. It is set in two ways:
  1. **The introduction chain** (seg9:0x3654-0x37b6). It runs only when the rating level DGROUP:0x9334 = 0 (rating below 26000, the first entry of DGROUP:0x9bc), the directory is new (DGROUP:0x94b0 ≠ 0) and DGROUP:0x91f8 ≠ 0 (not the game's first wave; DGROUP:0x91f8 is 0 while wave 1 is set up). In order, each test drawing only when its flag is non-zero:
     - DGROUP:0x98a ≠ 0 and `rand()` % 2 = 1 → **kind 2** (`mov [0x9320], cx` with cx = 2 left by the `idiv`), DGROUP:0x98a = 0, target T = `rand()` % 20 + 20, DGROUP:0x9338 = 1 (seg9:0x3691-0x36c6);
     - else DGROUP:0x98e ≠ 0 and `rand()` % 2 = 1 → kind 4, DGROUP:0x98e = 0, T = `rand()` % 20 + 50, DGROUP:0x9338 = 0 (seg9:0x36c9-0x3701);
     - else DGROUP:0x98c ≠ 0 and `rand()` % 2 = 1 → kind 3, DGROUP:0x98c = 0, DGROUP:0x9338 = `rand()` % 2 + 1, T = `rand()` % ((3 − DGROUP:0x9338)·10) + 20 (seg9:0x3704-0x374d);
     - else DGROUP:0x990 ≠ 0 → kind 5, DGROUP:0x990 −= 1, then the kind-3 draws (seg9:0x374f-0x3760);
     - else DGROUP:0x98a ≠ 0 → **kind 2** without a coin, DGROUP:0x98a = 0, T = `rand()` % 15 + 25, DGROUP:0x9338 = `rand()` % 2 + 1 (seg9:0x3762-0x3796);
     - else DGROUP:0x98e ≠ 0 → kind 4, T = `rand()` % 40 + 40, DGROUP:0x9338 = 1 (seg9:0x3798-0x37b3); else DGROUP:0x9334 = 1 (seg9:0x37b6).
     The flags are 1, 1, 1 and 2 (DGROUP:0x98a, 0x98c, 0x98e, 0x990) in the DGROUP image, and seg9:0xc06 sets DGROUP:0x986 … 0x98e to 1 and DGROUP:0x990 to 2 on every state-1 start (seg9:0xcbe-0xcd7; a new game, and the first wave after a Restore while DGROUP:0x92e4 ≠ 0).
  2. **The random kind** (seg9:0x3809-0x3928): in a new directory with DGROUP:0x9334 ≠ 0, kind = `rand()` % 8 − 2 (−2 … 5), so kind 2 one time in 8.
  - **A revisited directory** (DGROUP:0x94b0 = 0) gets kind −1 (seg9:0x37f5-0x3803) and copies its counts, the virus count included, from directory bytes +0xa0 … +0xa4 (world.md "Categories"); the wave end wrote byte +0xa3 = the number of live pool-9 records (core.md seg9:0x2828 "Directory counts"; also seg6:0x9d3d-0x9d64 in the Save & Exit roster update). So **a directory left with viruses alive brings them back on every revisit**: "viruses lurk in some directories" [MANUAL Hazards]. Its virused icons come back through directory bytes +0x1c8 + k = 1.
  - **The demotion.** After the kind choice, kind becomes 0 when lo16(B·4)/5 − 20 < DGROUP:0x992 (seg9:0x395d-0x3972), B = the budget DGROUP:0x932a (INI `Complex` 0…4 → 130, 220, 310, 420, 2000, halved and ramped below wave 10, world.md "Easy first waves"). The introduction flag is already spent then. INI `Complex=3` or `4` makes the demotion practically impossible in early waves (B at wave 2: 231 or 1100; threshold 164 or 860).
  - **Generator runs.** A wave entered through a state-1 request (a new game's wave 1, the first wave after a Restore) runs the generator twice, but the reset seg9:0xc06 runs **between** the two runs (seg2:0x1dbd → seg2:0x1ac8 → seg10:0x0 → seg10:0xad is run 1; then seg2:0x1dc5 → seg2:0x1b96 → seg2:0x1bd5 seg9:0xc06 while DGROUP:0x90f4 = 1 → seg9:0xd5f seg9:0x5cca → seg9:0x5d3c is run 2), so run 2, the one that counts, starts from fresh flags 1, 1, 1, 2 and DGROUP:0x992 = 0. The first run's clears of DGROUP:0x98a, 0x98c, 0x98e and the decrement of DGROUP:0x990 do not reach the second run (seg9:0xc06 resets all four and DGROUP:0x992 between the runs on every state-1 start: seg2:0x1bce-0x1bd5, seg9:0xcbe-0xcd7, seg9:0xd5f); the other persistent writes ([world.md](world.md) "Generator runs": DGROUP:0x9334, the bytes DGROUP:0x1822 + k, the directory bytes) are not touched by seg9:0xc06's tail and may still carry over. A wave entered from the Navigation window in a running game (the debriefing timer) runs the generator once and does not reset the flags.

- **Memory to watch.** DGROUP:0x9320 (kind 2), DGROUP:0x9340 (virus count ≥ 5), DGROUP:0x92fe (pool-9 allocated), DGROUP:0x9418 (pool-9 in use), DGROUP:0x9334, DGROUP:0x94b0, DGROUP:0x91f8, DGROUP:0x98a/0x98c/0x98e/0x990, DGROUP:0x932a, DGROUP:0x992. The pool-9 records are at far DGROUP:0x1e1c (0x70 bytes each): `x` +0x04, `y` +0x06, `vx` +0x0c, `vy` +0x0e, `src_x` +0x10, `state` +0x18 (0 alive), `on_screen` +0x1a, `collided` +0x1c, `damage` +0x1e (dies above 80), word +0x26 (spin angle 0 … 899), `frame` +0x28 (0 … 8), `charge` byte +0x50 (signed, 0 … 100); the recharge timer is dword DGROUP:0x1c2e (one for all viruses). Icons (pool 0): byte +0x53 = 2 for a virused icon. The virused player: `PlayMode` DGROUP:0x9134, DGROUP:0x95bc (0 while virused), dword DGROUP:0x8690 (capture + 7500), the player's ship record DGROUP:0x7090 + 0x15a·DGROUP:0x9646: dword +0x94 (DGROUP:0x7124, capture + 15000), goal words +0x32/+0x34 (DGROUP:0x70c2/0x70c4), +0x26 Engine (DGROUP:0x70b6).
- **The briefing** shows 1998 "THE ICONS HAVE BEEN INFECTED BY VIRUSES!" (kind 2 with icon record 0 virused) or 1190 "THIS DIRECTORY HAS FALLEN ILL WITH VIRUSES!" (kind 2 otherwise) ([shell.md](shell.md) "Generated text"); its pages include the virus page (phase 6, seg17:0x1b3e(0, 9), #5000 304) whenever pool 9 has records (DGROUP:0x92fe ≠ 0). Virused icons carry the green overlay of graphic 360 cell 0 on the icon strip and in the icon column. [ORACLE ships-0005] [ORACLE hazards-0001]

## 2. Viruses (pool 9)

### 2.1 The template and the placement

#### The template (seg10:0xb94, the pool-9 block seg10:0x11ec-0x12a7)
For every allocated record i < DGROUP:0x92fe [BYTES seg10:0x11e4-0x12b2]:

| Field | Offset | Width | Value | Evidence |
|---|---|---|---|---|
| `size` | +0x22 | word | (38 << Size) >> 1, Size = byte DGROUP:0x9156, signed `sar` | seg10:0x11ec-0x11ff |
| `extent` | +0x20 | word | 296 (0x128), not scaled | seg10:0x1207 |
| `gap` | +0x24 | word | (4 << Size) >> 1 | seg10:0x1211-0x121c |
| `mass` | +0x44 | word | 360 (0x168; the listing's "SmWnd" annotation is wrong, it is an immediate) | seg10:0x1224 |
| `state` | +0x18 | word | 1 (the placement sets 0) | seg10:0x122e |
| `hit_sound` | +0x42 | word | 0x12 (CRACK.WAV) | seg10:0x1238 |
| `radar_brush` | +0x46 | word | 6 | seg10:0x1242 |
| `max_damage` | +0x2c | word | 80 | seg10:0x124c |
| `blast_size` | +0x48 | word | 4 | seg10:0x1256 |
| `radar_draw` | +0x62 | far | seg11:0x39d8 (box) | seg10:0x1260-0x1266 |
| `on_damage` | +0x5e | far | seg7:0x2652 (generic) | seg10:0x1270-0x1276 |
| `on_destroy` | +0x66 | far | seg12:0x274a (generic) | seg10:0x1280-0x1286 |
| `capturable` | +0x53 | byte | 0 | seg10:0x1290 |
| `fixed` | +0x54 | byte | 0 | seg10:0x1299 |
| byte +0x2f | +0x2f | byte | 7 (no reader in the virus code) | seg10:0x12a2 |

- **No charge.** Neither the template nor the placement writes byte +0x50 (`charge`), dword +0x4c (`radar_color`), word +0x26 aside from the placement's draw, or `damage` +0x1e. The pool blocks are zero-filled at start-up (GlobalAlloc 0x42, [structs.md](structs.md) "Allocation") and grown with GlobalReAlloc(…, 0x42), so a record's +0x50 and +0x1e are 0 the first time its index is used in the process and otherwise keep what the last wave left there; no other site resets them: every store to object byte +0x50 (14 sites: seg8:0x2296, seg9:0xf43, seg10:0x880, seg11:0x1cfa, seg11:0x8010, seg11:0xa429, seg11:0xa45a, seg11:0xa48c, seg11:0xa497, seg11:0xae87, seg12:0x217, seg12:0x227, seg12:0xe1f, seg12:0x54f8) and to object word +0x1e in seg9 and seg10 is a different pool or the virus recharge, and none runs between waves for pool 9 [BYTES seg12:0x54f8 seg11:0xa429 seg10:0x11ec-0x12a7 seg10:0xa26-0xb93]. The first virus pass of a wave recharges every live virus at once, because the deadline dword DGROUP:0x1c2e (written only at seg12:0x5626/0x5629) holds 0 or an earlier time (strict unsigned `<`); the next passes follow 1000 ms apart [BYTES seg12:0x54dc-0x54f8 seg12:0x5612-0x5629] [ORACLE hazards-0001] (all nine viruses read charge 2 at 1.64 s after the state-1 store, 3 at about 2.07 s, then +1 every 1.03 s). [BYTES seg10:0x11ec-0x12a7 seg10:0xa26-0xb93 seg6:0x1bb1 seg9:0x2619]
  - The `damage` word is the same: a virus record index reused from an earlier wave starts with the damage its predecessor had when the wave ended (the live ones at most 80, a destroyed one above 80 but its `state` is reset to 0 by the placement). A dead predecessor's `damage` > 80 makes the next hit destroy the new virus at once (seg7:0x2652 skips its "already past" test for pool 9, core.md line 964). [BYTES seg7:0x2678-0x2686 seg10:0xae5]

#### The placement seg10:0xa26(i) (cdecl, `retf`, i at [bp+6]) [BYTES seg10:0xa26-0xb93]
Do, in this order, with R = pool-9 record i (far DGROUP:0x1e1c + 0x70·i):
1. `rand()` → x = (r % (DGROUP:0x5a0 − 150) + 150) << 3 (16-bit signed `idiv`; DGROUP:0x5a0 = 3200, so r % 3050 + 150), R.x = x [BYTES seg10:0xa3a-0xa59].
2. `rand()` → R.y the same with DGROUP:0x5a2 [BYTES seg10:0xa5d-0xa78].
3. R.+0x08 = −1000, R.+0x00 = R.+0x08; R.+0x0a = −1000, R.+0x02 = R.+0x0a [BYTES seg10:0xa7c-0xaad].
4. `rand()` → R.vx = −(r % 50 − 25) [BYTES seg10:0xab1-0xac5].
5. `rand()` → R.vy = −(r % 50 − 25) [BYTES seg10:0xac9-0xadd].
6. R.state = 0; byte R.+0x2e = CH, where CX = 0x32 from step 5, so 0 [BYTES seg10:0xae1-0xaef].
7. `rand()` → R.+0x26 = r % 900 [BYTES seg10:0xaf3-0xb02].
8. SetRect(&rc, (1600 − W/2) << s, (1600 − H/2) << s, (1600 + W/2) << s, (1600 + H/2) << s), with W = DGROUP:0x90ea, H = DGROUP:0x90ec, 1600 = DGROUP:0x5a0/2, every /2 a signed halving and s = byte DGROUP:0x9150; while PtInRect(&rc, (R.x, R.y)) ≠ 0 go back to step 1 (a full redraw of all five draws) [BYTES seg10:0xb06-0xb88].

- Unlike the rocks (seg10:0x864) there is no |v| < 10 boost and no +0x2f, +0x6a writes. It is called for i < DGROUP:0x9418 from the placement seg9:0x6822.

### 2.2 The mover seg12:0x532c (far, no arguments, `retf`) [BYTES seg12:0x532c-0x5635]
Called once per wave frame from seg7:0xcdd, after the rock mover (world.md update loop). Locals: [bp−4] i (virus), [bp−8] p (target pool), [bp−0xe] r (target record), [bp−6] the pair result, [bp−0x10] the distance, [bp−0x12] the spin step. Notation: V = pool-9 record i; key = sext8(i) | 0x900 (`mov al, [bp−4]; cbw; or ah, 9`, so pool·256 + rec for i < 128); now = dword DGROUP:0x1e50; T = record r of pool p through DGROUP:0x1df8 + 4p.

```
for i = 0; i < DGROUP:0x9418 (signed); i++:                       // 0x533b, 0x54be-0x54c4
    if V.state != 0: continue                                     // 0x54d5-0x54da
    // recharge: strict 32-bit unsigned "timer < now"
    if dword DGROUP:0x1c2e < now and sbyte V.charge < 100:        // 0x54dc-0x54f6
        V.charge += 1                                             // 0x54f8 (8-bit inc)
    if V.on_screen != 0 or seg13:0x59e8(9, i) != 0:               // 0x5500-0x551a
        V.frame = V.+0x26 / 100            (16-bit signed idiv)   // 0x552a-0x5538
        c = sbyte V.charge
        step = (c >= 12) ? c : 12          (signed byte compare)  // 0x5540-0x554c
        if c < 0: step = -step             (so -12)               // 0x5550-0x5556
        V.+0x26 += step                                           // 0x555d
        if V.+0x26 > 899 (signed): V.+0x26 = 0                    // 0x5565-0x556d
        if V.+0x26 < 0:            V.+0x26 = 899                  // 0x557b-0x5582
    if V.on_screen == 0:                                          // 0x5590-0x5597
        if DGROUP:0x9142 % 3 == 0 (16-bit signed idiv):           // 0x5417-0x5422
            seg8:0x1d54(key, 30); seg8:0x1b54(key, 3)             // 0x5424-0x5438
    else:
        seg8:0x1d54(key, 30); seg8:0x1b54(key, 1)                 // 0x559a-0x55ae
        V.src_x = (V.size + V.gap) * V.frame + V.gap  (16-bit)    // 0x55bf-0x55cf
        V.src_y = V.gap                                           // 0x55d9-0x55dd
        seg8:0xb76(key, 1, DGROUP:0x3a14, 0)                      // 0x55e1-0x55ec
        if sbyte V.charge > 20:                                   // 0x55f1-0x55fa
            for p = 0; p <= DGROUP:0x9324 (signed); p++:          // 0x55ff, 0x5404-0x540d
                for r = 0; r < DGROUP:0x9406 + 2p (signed); r++:  // 0x540f, 0x5343-0x5354
                    if T.state != 0 or p == 9 or T.mass == 0: continue      // 0x5366-0x5378
                    if p == 0 and T.capturable == 2: continue               // 0x537a-0x538b
                    d = lo16 seg8:0x285a(T, V)  (pushes &[bp-0xa], &[bp-0xc], V.y, V.x, T.y, T.x) // 0x538d-0x53c2
                    if d >= 200 (signed): continue                          // 0x53c5-0x53ca
                    if p != 6 and p != 0:
                        if sext8(V.charge) <= rand() % 100: break  // next p // 0x53cd-0x53ef
                    seg11:0xa234(9, i, p, r)  (cdecl)                       // 0x53f1-0x5401
                    break                                    // next p     // 0x5404
    // the pair test, on screen only
    if V.on_screen != 0 and V.collided == 0:                      // 0x543d-0x5457
        DGROUP:0x943a = 9; DGROUP:0x943c = i                       // 0x5459-0x5462
        h = seg8:0x50aa(key)                                       // 0x5466-0x5476
        if h != 0xffff:                                            // 0x5479-0x547a
            a = seg8:0x546c(h, &V.vx, &V.vy, V.extent + 2, V.mass) // Pascal, first push h; 0x547c-0x549e
            seg8:0x5df2(9, i, h >> 8, h & 0xff, a)  (cdecl)        // 0x54a3-0x54b8
// after the loop, with AX still DGROUP:0x9418
if DGROUP:0x9418 != 0 and dword DGROUP:0x1c2e < now:              // 0x5607-0x561e
    dword DGROUP:0x1c2e = now + 1000                              // 0x5620-0x5629
```

- **Movement.** A virus drifts: no steering, no thrust, only the placement velocity (|vx|, |vy| ≤ 25) cut by the speed limit seg8:0x1d54 (|vx| + |vy| ≥ 30 moves each non-zero axis one unit toward 0, world.md "Speed limit") and the bounces of its collisions. On screen it moves one integrator step per frame; off screen three steps every third frame (DGROUP:0x9142 % 3 = 0), as the rocks. [BYTES seg12:0x5417-0x5438 seg12:0x559a-0x55ae]
- **Animation.** Nine cells (the source is image slot 0x16, DC DGROUP:0x3a14, IGRAPHIC #340, ship-contact.md), cell = +0x26 / 100, taken **before** the step, so the drawn cell is the previous angle's. The angle runs 0 … 899 and advances by max(charge, 12) per spin, backwards by 12 for a negative charge; past 899 it restarts at 0 and below 0 at 899 (the overshoot is dropped). At charge 100 the cell changes every frame; at charge ≤ 12 every 100/12 frames, so the electricity "moves" faster as the charge rises [MANUAL Hazards]. The angle advances only while the virus is on screen or seg13:0x59e8(9, i) ≠ 0 (shown in a target display, below); otherwise `frame` and +0x26 stay. [BYTES seg12:0x5500-0x5582]
- **Draw.** On screen only, seg8:0xb76(key, 1, DGROUP:0x3a14, 0): draw kind 1 with the masked flag 0, as the cold rocks (world.md "Sprites seg8:0xb76" has what kind 1 and the flag do), after the move. Erasing is the sprite draw's own (world.md "Sprites seg8:0xb76"). [BYTES seg12:0x55e1-0x55ec]
- **Recharge.** One timer for all: while dword DGROUP:0x1c2e < now (32-bit unsigned, strict), every live virus (on or off screen) gains 1 charge up to 100 in that pass, and the pass's end sets DGROUP:0x1c2e = now + 1000 when pool 9 has an in-use count. So each live virus gains 1 per 1000 ms (one pass later than 1000 ms, by the strict compare). DGROUP:0x1c2e is BSS (0 at start), written only at seg12:0x5626/0x5629 and never reset at a wave start, so the first virus pass of the process recharges at once. [BYTES seg12:0x54dc-0x54f8 seg12:0x5607-0x5629]
- **The strike decision.** Only an on-screen virus with charge > 20 searches, after its draw. Per pool p = 0 … DGROUP:0x9324 it looks at records in index order and **stops at the first one that qualifies** (in play, not pool 9, `mass` ≠ 0, not an icon already virused, distance < 200 cells = 1600 world units): pools 0 (icons) and 6 (missiles) are struck always, any other only when sext8(charge) > `rand()` % 100, and either way the search goes on with the next pool. The target need not be on screen; the ship pool, the ambulance (pool 7, `mass` 800 while in play), gate posts (pool 8) and fragments (pool 1) are candidates. The charge is re-read per pool, so a strike in a low pool lowers the chance in later pools, but a pool-0 or pool-6 target is struck at any charge once the search started. seg11:0xa234 refuses while a bolt is up (DGROUP:0x1016 ≠ 0), so at most one strike draws per frame; the later pools still draw their `rand()` % 100. [BYTES seg12:0x5343-0x5414 seg12:0x55f1-0x5604 seg11:0xa243-0xa248]
  - [core.md](core.md) "Who strikes without the search" states the rule; the stop at the first qualifying record per pool, the per-pool `rand()` taken also when the strike is refused and the move to the next pool after a failed draw are as above.
- **The strike itself** is core.md's seg11:0xa234 with a pool-9 source: BOLT.WAV 0x22 at the virus, a green bolt (CreatePen 0x0000ff00) from the virus's centre (x + extent/2, y + extent/2) to the target's centre, A = r % sext8(c/2) + sext8(c/3), the dispatch seg8:0x5df2(tpool, trec, 9, i, A/2 + 2000), the target's charge (outside the ship pool) = lo8(3A/5), and the virus's charge −= lo8(A) (8-bit). At c = 100: A ∈ 33 … 82, the virus ends at 18 … 67 and needs 0 … 3 s to pass 20 again; at c = 21: A ∈ 7 … 16 (c/2 = 10). [BYTES seg11:0xa37d-0xa3c7 seg11:0xa409-0xa45a]
  - **The divide fault.** A virus reaches seg11:0xa234 from the mover only with charge > 20, so the mover never hits the charge −1 … 1 fault; the fault needs the visibility discharge (core.md) or a struck virus (below). [BYTES seg12:0x55f5-0x55fa seg11:0xa3a3]
- **Sounds.** The mover itself plays none: BOLT.WAV comes from seg11:0xa234, CRACK.WAV 0x12 from the dispatcher's hit sound, KABOOM 0x45 from the destroy. [BYTES seg12:0x532c-0x5635]
- **The pair test** is the rock mover's shape with the virus as caller (2.3). It runs for an on-screen virus not yet `collided`, on or after a strike in the same pass. [BYTES seg12:0x543d-0x54b8]

#### seg13:0x59e8(pool, rec): "shown in a target display" (cdecl, returns 0 or 1) [BYTES seg13:0x59e8-0x5a69]
- Returns 1 when pool = 0 and word DGROUP:0x9458 ≠ 0 (the icon column is up), or when pool = DGROUP:0x9324 and DGROUP:0x95fe ≠ 0. [BYTES seg13:0x59f5-0x5a14]
- Otherwise for k = 0, 1, 2: display k is open when (k = 0 and DGROUP:0xa76 = 2), (k = 1 and DGROUP:0xa76 = 3), or (k = 2 and DGROUP:0x95fc ≠ 0); an open display whose words DGROUP:0x6e54 + 0x1e·k = pool and DGROUP:0x6e52 + 0x1e·k = rec returns 1. Otherwise 0. [BYTES seg13:0x5a16-0x5a61]
- DGROUP:0x6e54/0x6e52 are the player's target pool and record (seg3:0xf4, structs.md +0x3e); DGROUP:0xa76 is the IS_INFO mode (2 and 3 the two target views, world.md "M"). So an off-screen virus keeps spinning while it is the player's target in a target view.

### 2.3 A virus hit and destroyed

#### What hurts it and its strength
- A virus takes damage only through its `on_damage` seg7:0x2652 (generic): `damage` += a, and above `max_damage` 80 (signed) it calls `on_destroy` seg12:0x274a and returns 1; for pool 9 the "already past" early return is skipped, so every later hit on a record past 80 calls the destroy again (core.md line 964). The generic destroy blanks its square, starts the blast effect with `blast_size` 4 and plays 0x45 KABOOM (structs.md "Generic destroy handler", sound.md catalogue). [BYTES seg7:0x2652-0x26b8 seg12:0x274a seg10:0x124c seg10:0x1256]
- **Hit sound.** Each dispatched hit outside the ship pool plays the target's `hit_sound`: 0x12 CRACK.WAV at the virus (seg10:0x754a(0x12, 9, i, 1)). [BYTES seg8:0x6432-0x6459 seg10:0x1238]
- Nothing in the virus code reads its `charge` on damage: a weak (discharged) virus is as strong as a charged one.

#### Who finds the pair (core.md "Who tests whom")
seg8:0x50aa skips candidates of a lower pool, so:
- **A ship (14), a hook (10), a pod (11), a gate centre (12) or another virus** touching a virus is found by the virus mover (the caller is the virus). Response seg8:0x546c(h, &vx, &vy, 298, 360): on a bounce (result 1) the other party is dispatched inside it with the virus as attacker, seg8:0x5df2(h pool, h rec, 9, i, its damage); then the mover dispatches the virus, seg8:0x5df2(9, i, h pool, h rec, a). [BYTES seg12:0x547c-0x54b8 seg8:0x5867 seg8:0x5a9d]
- **An icon (0), a fragment (1), a defender (2), a rock (3), a tank (4), a shot (5), a missile (6), the ambulance (7) or a gate post (8)** touching a virus is found by that object's mover, which dispatches itself, and the virus is dispatched inside seg8:0x546c as the hit party. Their rules are in core.md (rock mover, icon mover seg7:0x4a38 → seg7:0x4c54, pool-5 and pool-6 movers). [BYTES seg8:0x52ae-0x52c2]
- **Contact does not virus anything.** No routine on the contact path writes `capturable` = 2 or directory byte +0x1c8: only seg7:0x2512 does, and its callers are the freeze, the briefing and the strike (core.md "Icon effects"). [BYTES seg7:0x4c3c seg9:0x94ef seg9:0x9540 seg11:0xa3db]

#### A ship touching a virus
- **The ship's side** (inside seg8:0x546c): seg8:0x5df2(14, ship, 9, i, damage). X = the virus: its `owner_pool` is −1 (seg9:0x6624 step 6 sets +0x32 = −1 for pools 0 … 14), so the credit falls to X itself, (9, i). The dispatch then runs its credit bookkeeping for cp = 9 (only the DGROUP:0x9432 += a/2 for a ship T; the defender block skips cp 9), the ship's `on_damage` seg8:0x45e0 (its own hit sound, the lamps), no kill scorer, and the collision tumble: lock-out max(12a, 600) ms. [BYTES seg8:0x606c-0x60b1 seg8:0x62a0-0x62ad seg8:0x6890-0x690f]
- **The virus's side**: seg8:0x5df2(9, i, 14, ship, a). X = the ship, credit = the ship (its object `owner_pool` is −1, so rule 8 makes X the credit). The OverThruster ram rule (core.md rule 3) applies with the player as X: message 0xd and crime 9. With the player as credit, the kill scorer adds W[9]·a = 3a to the rating for a hit that does not kill and, on the kill, P[9] = 500 to score and rating, plus the dispatcher's own 1000 to the score and message 0x5b (below). [BYTES seg8:0x5ea4-0x5eeb seg8:0x6486-0x64ae seg8:0x6790-0x67c3] [BYTES DGROUP:0xb0e DGROUP:0xb38]
- A computer ship ramming a virus to death gets the credit too (cp = 14, cr = the ship): the escort messages 0x75 (below) and the goal stamps apply, no score.

#### A shot (the gun's slots)
- The gun's slot hit test seg8:0x6f3c calls the virus's `on_damage` with DGROUP:0x9438 directly, not through the dispatcher (core.md "Shot hit test"), so the hit plays the hit test's own sound (0x11 for a pool-9 target, core.md "Sound") and no CRACK.WAV, since the generic `on_damage` seg7:0x2652 plays nothing, and a kill gives the player only the kill scorer's P[9] = 500, **not** the dispatcher's 1000. Its message 0x5b goes to the shooter o whenever o is a ship and the escort flag [bp−0x20] is 0 (shown only when o is the player) (ship-contact.md "The gun on a computer ship", step 14). [BYTES seg8:0x7a40-0x7a87]
- **Missiles, bolts, blasts and contact** reach the virus through seg8:0x5df2: a player-credited kill adds 1000 to the score dword DGROUP:0x1e58 and, when the kill flag [bp−0x1c] = 0, seg3:0x6ec(player, 7, 0, 0x5b); the kill scorer adds P[9] = 500 to score and rating on top. [BYTES seg8:0x6790-0x67c3 seg8:0x7c11-0x7c3b]
- **Message 0x5b** (case 90) is 687 "You Destroyed A Virus! %R %s!!" with one `rand()` % 4 for %R (688–691) and the pilot name (core.md "Messages 0x5b and 0x5e").
- **The escort messages.** A credited ship c with order +0x52 in 2 … 4, +0x58 ≠ c and +0x54 = 9 (a command "attack this virus") that destroys a virus sends seg3:0x6ec(c, DGROUP:0x9324, +0x58, 0x75) (1409 "Not Bad! Lets Get Every Last Virus!", sound 0x3b) and seg13:0x2714(+0x58, c, 15, 40, 0, 6) from the dispatcher (which also needs DGROUP:0xb0c ≠ 0), or seg13:0x2714(+0x58, c, 15, 45, 0, 6) from the gun's hit test; the order +0x52 then clears under the PlayMode rule and [bp−0x1c]/[bp−0x20] = 1 suppresses 0x5b. (core.md "Messages 0x75 and 0x76", ship-contact.md step 8.) [BYTES seg8:0x6593-0x65c1 seg8:0x77ce-0x7820]

#### A missile
- The pool-6 mover finds the virus (6 < 9) and runs its own collision rules (core.md "Pool-6 mover"); and a virus within 200 cells **always strikes a missile** it finds first in pool 6 (no `rand()` test): the bolt dispatches A/2 to the missile through seg8:0x5df2(6, m, 9, i, A/2 + 2000), whose `on_damage` seg7:0x2652 (missile template) usually destroys it, and sets its charge to lo8(3A/5). So viruses shoot down missiles that come near. [BYTES seg12:0x53cd-0x53d7 seg10:0x10b6 seg11:0xa3e3-0xa45a]

#### A bolt on a ship (the virus strikes a ship)
- seg8:0x5df2(14, ship, 9, i, A/2 + 2000): the 2000-range rule makes a = A/2 with the flag [bp−8] = 1 (a team-7 X rule does not apply, X is pool 9), the credit is the virus (9, i), DGROUP:0x9432 += a/2, the ship's `on_damage` seg8:0x45e0 takes a (× 7/8, and for the player × (DGROUP:0x9000 + 6)/8, then the lamps as in core.md "Damage to a ship"), and the tumble locks the controls: for a ship T with the dispatch flag ≠ 0 and `alive` ≠ 0, ship byte +0xe2 = 1, object word +0x26 = 1 when 0, and with [bp−8] ≠ 0 the ship dword +0x84 (DGROUP:0x7114) = now + max(lo16(25a), 900) ms (seg8:0x68cb-0x68e9; seg8:0x68fa-0x6901 is the pool-8 post's 6a with a floor of 300). A = `rand()` % sext8(c/2) + sext8(c/3) lies in 7 … 82 for c > 20, so A/2 + 2000 is always inside the 2000 range and the flag is always set; at charge 100, a = 16 … 41: a lock-out of 900 … 1025 ms. [BYTES seg8:0x5e5f-0x5e8e seg8:0x6885-0x68e9]
- The ship's own `charge` is not written (the transfer skips the ship pool), and nothing makes the ship virused: only a virused capture does. [BYTES seg11:0xa409-0xa420]

#### A bolt on an icon
- Before the dispatch seg7:0x2512(icon, 0) greens the strip cell, writes directory byte +0x1c8 + icon = 1 and sets `capturable` = 2, unless the icon's effect word DGROUP:0x57a8 + 0x23·icon ≠ 0 (melting or burning); then the dispatch seg8:0x5df2(0, icon, 9, i, A/2 + 2000) cracks it through seg7:0x233c (3a, at most 211) and the icon's charge becomes lo8(3A/5). (core.md "Lightning" step 8, "Icon effects".)

#### A virus struck by someone else's bolt
- A player bolt (weapon 3) or a discharging rock that picks a virus dispatches into it and sets its charge to lo8(3A/5); a virus struck with A = 2 is left at charge 1, and its next visibility discharge with a candidate within 4 cells divides by zero at seg11:0xa3a3 ([core.md](core.md)). [BYTES seg11:0xa409-0xa420 seg11:0xa3a3]

- **Kill points.** The kill scorer seg8:0x7be8 adds P[9] = 500 (DGROUP:0xb0e + 18, [BYTES DGROUP:0xb20]) to the score and the rating for a destroyed virus credited to the player, both from the dispatcher (seg8:0x64ae) and from the gun's hit test (seg8:0x7a5e). A player kill through seg8:0x5df2 therefore scores 1500 in all, a gun kill 500. [ORACLE hazards-0001] saw +1500 and the message "YOU DESTROYED A VIRUS! THAT'S THE TICKET, <PILOT>!!" from the Ambulance for a kill with the gun held and a missile-free approach.
- **The bolt amount and its other effects.** For a pool-9 source A ([bp−0x18]) is `rand()` % sext8(c idiv 2) + sext8(c idiv 3), c the virus's signed byte +0x50, both divisions 8-bit signed `idiv` (seg11:0xa37d-0xa3af); the `rand()` is drawn after the bolt's own draws in seg11:0xa4a6 ([rng.md](rng.md)). Any other source uses A = sext8(+0x50) (seg11:0xa3b4-0xa3c7). seg11:0xa234 does nothing when DGROUP:0x1016 ≠ 0 (seg11:0xa243); a source record at or above its pool's in-use count only bumps DGROUP:0x9498 (seg11:0xa26d-0xa277); otherwise it plays seg10:0x754a(0x22, source pool, source rec, 1) (seg11:0xa27a-0xa28b), draws the bolt seg11:0xa4a6 and, for a virus striking an icon (target pool 0), calls seg7:0x2512(icon rec, 0) before the dispatch (seg11:0xa3ca-0xa3e0): that is how a virus viruses an icon. After the dispatch a non-ship target's byte +0x50 = lo8(3A/5) (seg11:0xa409-0xa429) and the source's byte +0x50 −= lo8(A) (seg11:0xa449-0xa45a; A/3 first only for the player as source). [BYTES seg11:0xa377-0xa3c7]
- **Damage and death (seg7:0x2652).** The generic `on_damage` returns 0 at once for pool 15; for any other pool whose `damage` already exceeds `max_damage` it returns 0 without adding, except pool 9, which still adds the amount and, while `damage` > `max_damage`, calls `on_destroy` again and returns 1 (seg7:0x267c-0x2686, seg7:0x2699-0x26b8). So a virus that was already destroyed is destroyed again by every hit; a record whose predecessor ended a wave destroyed (`damage` > 80) dies at the first hit of the next virus wave and starts it with the charge it last had [OPEN] (not settled by an oracle run with two virus waves in one process). [ORACLE hazards-0001] has the charge of every virus at 2 to 4 in the first sample and +1 every 1.01 s (median of 862 steps) to the cap 100; whether a record starts at 0 is [OPEN] (the first sample's time after the wave start is not recorded).


### 2.4 The virused icon through a wave

What differs from a good icon (`capturable` 1), with the rule that tests the value:
1. **Made** by seg7:0x2512(k, 0): at the briefing (kind 2, all eight or one in three by `rand()`; or directory byte +0x1c8 + k = 1 from an earlier visit) or by a virus bolt in the wave. [BYTES seg9:0x94cd-0x9545 seg11:0xa3ca-0xa3e0]
2. **Not struck again**: the virus mover skips a pool-0 target with `capturable` 2. [BYTES seg12:0x537a-0x538b]
3. **The target line** appends 2208 " (VIRUSED)" (world.md line 865). [BYTES seg3:0x27f seg3:0x28d]
4. **The icon column** shows the green overlay because it draws the strip cell (core.md "Icon column"; seg7:0x2512 ends with seg7:0x65aa(0, i)). [BYTES seg7:0x263c-0x2642]
5. **Contact**: the capture pass-through of seg8:0x546c (`capturable` ≠ 0) and the dispatcher's capturable gate treat 2 like 1. [BYTES seg8:0x5719-0x572a seg8:0x6311-0x637d]
6. **Capture**: steps 1–6 of the capture run as for a good icon (state 1, the dissolve, seg7:0x5ae8(rec, 1): it counts as CAPTURED in directory word +0x150 and DGROUP:0x945c), then the virused branch (core.md step 7) and no score, no resources gained, no defenders handed over. [BYTES seg13:0x1842-0x18c3 seg13:0x18d7-0x1ad6]
7. **Destroying it is legal**: all three sites of crime 1 (law.md table, row 1: the dispatcher's kill seg8:0x653b, the gun's kill seg8:0x7761, the FIREBALL burn seg7:0x4b95) need the icon's `capturable` = 1. [BYTES seg8:0x6500-0x6540 seg8:0x772b-0x7766 seg7:0x4b95]
8. **The aggression measure** DGROUP:0x9432 gains a/3 only for `capturable` 1 (dispatcher) and DGROUP:0x9438/3 only for `capturable` 1 (gun), so hitting a virused icon is not counted against the player. [BYTES seg8:0x62ef-0x62ff seg8:0x7603-0x7662]
9. **The kill**: 3000 to the score with message 0x5e (692 "That Was A Nasty Icon. %R %s!!") for a player credit, through the dispatcher and through the gun; the kill scorer's P[0] = 1000 also applies. [BYTES seg8:0x675d-0x678b seg8:0x792f-0x7977]
10. **The pilots**: the goal choice scores "capture" only for `capturable` 1 (pilots.md "The five regions of the goal choice", the +0x53 test at seg4:0x37c1), so computer ships do not seek virused icons for capture; a virused icon can still be an "attack an object" goal. [BYTES seg4:0x37c1 seg4:0x3977-0x398a]
11. **The wave end**: seg9:0x2828 packs the remaining icons with directory byte +0x1c8 + s = 1 for `capturable` 2 ([core.md](core.md) "Remaining icons"; the packing does not clear the byte for a plain icon, so a good icon moved into a slot that held a virused one comes back virused at the next visit). The wave-end rule does not test icons at all: leaving the wave needs no icon captured or destroyed (core.md "Leaving through the gate"). [BYTES seg9:0x2f82-0x3077]
12. **The next visit** calls seg7:0x2512(k, byte − 1) for every non-zero byte +0x1c8 + k, so a virused icon comes back green and `capturable` 2. [BYTES seg9:0x94cd-0x94f4]

### 2.5 The virused ship

#### The capture ([core.md](core.md) "Capturing an icon" step 7)
For any capturing ship s with the icon's `capturable` = 2 [BYTES seg13:0x18d7-0x1ad6]:
1. s.`resources` (+0xce) −= 100, floored at 0; seg3:0x6ec(s, 7, 0, 0x48): sound 0x67 (ordinal 9 alternates 0x49 SLICK and 0x2e WHAT) and 652 "You're In Trouble! You Captured A Virused Icon!", shown only for the player. [BYTES seg13:0x18e0-0x18fd seg3:0xfdd-0xfea]
2. Only when s is the player and `PlayMode` < 2 (signed) (a player already virused, `PlayMode` ≥ 2, who captures a second virused icon gets no new `PlayMode` and no 1700/1701 text, but the new deadlines of step 3 and the new goal of step 4): [BYTES seg13:0x1905-0x1914]
   - DGROUP:0x95bc ≠ 0 and `PlayMode` = 0 → DGROUP:0x95bc = 0, `PlayMode` = 2; [BYTES seg13:0x1917-0x1931]
   - else DGROUP:0x95bc ≠ 0 (`PlayMode` = 1) → DGROUP:0x95bc = 0, `PlayMode` = 3; [BYTES seg13:0x1933-0x194d]
   - else `PlayMode` = 1 with DGROUP:0x95bc = 0 (the demo) → `PlayMode` = 4 with DGROUP:0x95bc unchanged; `PlayMode` = 0 with DGROUP:0x95bc = 0 changes nothing; [BYTES seg13:0x194f-0x195d]
   - then, when `PlayMode` > 2 (Command mode or the demo, not Action mode), LoadString 1700 "Out Of Control. That" + 1701 "Icon Didn't Taste So Good!" into the command line DGROUP:0x8630 with DGROUP:0x58c = 1 and DGROUP:0x5c0 = now + 1200 (the line holds 1200 ms). [BYTES seg13:0x1963-0x19bc]
3. For every s: dword s.+0x94 = now + 15000 (the re-plan deadline) and dword DGROUP:0x8690 = now + 7500 (one global, written for any s). [BYTES seg13:0x19c0-0x19e4]
4. The nearest in-play record of pools 3, 8 (only records with DGROUP:0x3d6c + 0x34·rec = 2, the hazards) and 9, by seg8:0x285a from s's (x, y) with a start bound of 20000, becomes s's estimate and goal: +0x06 = +0x32 = pool, +0x08 = +0x34 = rec, and 2 into +0x36, +0x38, +0x3a and +0x3c (capture/pick up, head for it). With none found it takes the exit at seg13:0x1aa4 → seg13:0x1fb8 and the goal words stay. [BYTES seg13:0x19e8-0x1ad6]

#### Who flies the player's ship, and how
- `PlayMode` ≠ 0 makes the ship mover treat the player like any computer ship: seg13:0x0 runs the pilot's calls (the think seg4:0x78 at its cadence, seg11:0x5ab6(i, 3), the steer seg4:0xbde) for every ship that is not "the player with `PlayMode` = 0" (pilots.md "The pilot"). So the computer pilot flies the player's ship toward the goal of step 4, a rock, a hazard post or a virus, with approach 2 (straight at it). [BYTES seg13:0x224-0x68d]
- **The ram.** The steer's capture approach (estimate +0x3a = 2 and +0x36 = 2, which the virused capture writes) ends, on the paths that fire no weapon, with a thrust burst seg11:0x5ab6(i, 2) while `PlayMode` = 2 and the aim distance d < 100 cells (seg4:0x1386-0x1398). So the player's ship accelerates into the hazard over its last 100 cells. The gate is narrower: seg4:0x1386 is reached only from seg4:0x12c4 (d ≥ 400, where d < 100 fails) and seg4:0x12d5 (d ≤ 80, or `Detail` ≤ 1); the burst fires on the capture approach (+0x3a = 2 and +0x36 = 2) when `PlayMode` = 2 and either d ≤ 80 or 80 < d < 100 with `Detail` ≤ 1, and with `Detail` > 1 and 80 < d < 400 the path goes to seg4:0x12d8 instead; d = [bp−4] = seg8:0x285a(aim point, own position) (seg4:0xe0d-0xe12); seg11:0x5ab6 is Pascal, so the call is seg11:0x5ab6(i, 2); seg4:0x1393 is also the target of seg4:0x1203 (the close burst of [pilots.md](pilots.md) think step 10a), which has no `PlayMode` test. [BYTES seg4:0x11ba-0x11cd seg4:0x1386-0x1398 seg4:0x12c4 seg4:0x12d5]
- **No dodging while `PlayMode` = 2.** The think's hazard step seg4:0x4fc8 (step 5) and the steer's call of it are skipped while the global `PlayMode` = 2 (pilots.md think step 5, "The steer, in detail"), so the ship flies into the hazard: "fly out of control and bash into things" [MANUAL Icons]. While `PlayMode` = 2 this holds for every ship of the wave, not only the player. [BYTES seg4:0x848-0x85c seg4:0xbed-0xc89]
- **The keys.** DGROUP:0x95bc = 0 makes the key paths the demo's: WM_KEYDOWN passes only VK_ADD, VK_SUBTRACT, 'W', VK_OEM_MINUS and VK_OEM_PLUS (zoom and the watch panel); the WM_KEYUP decode does nothing (no F12, no Z/Enter weapon, no cheat keys, no Ctrl commands); the turn input, the keyed brake, the keyed thrust (VK_UP or the joystick flag, both behind `cmp [0x9134], 0` at seg11:0x5fc5) and the gun are off because `PlayMode` ≠ 0 (world.md "Key messages", "Router guards", "Brake or thrust", "Fire"). [BYTES seg11:0x5f86-0x5f8b seg11:0x5fc5-0x5fca] **WM_KEYUP ESC or 'R'** (outside a race) sets DGROUP:0x13de = 1, DGROUP:0x968e = 0 and calls seg9:0xd6c: the game ends to the title with no exit dialog, as in the demo. [BYTES seg11:0x6b72-0x6b8c seg11:0x6c33-0x6c67 seg11:0x6e19-0x6e3e] In full, seg11:0x6b72-0x6c67 is entered for WM_KEYUP of ESC, or of 'R' with DGROUP:0x95bc = 0; the race's end takes ESC in a kind-6 wave with byte DGROUP:0x9eb5 = 0, byte DGROUP:0x9eb4 ≠ 0 and byte DGROUP:0x38c9 ≠ ':'; with DGROUP:0x95bc ≠ 0, ESC sends message 0x991 when DGROUP:0x934e > 2 and does nothing otherwise; every other case stores DGROUP:0x13de = 1 and DGROUP:0x968e = 0 before it calls seg9:0xd6c, so seg9:0xd6c finds the title request pending. Every branch then falls to seg11:0x6c6c, the rest of the key-up decode. [BYTES seg11:0x6c5b seg11:0x6c61 seg11:0x6c67 seg11:0x6c6c]
- **Hand-back.** The think's re-plan (step 4, when dword +0x94 < now or the goal object's `state` ≠ 0) runs, for the player with `PlayMode` ≥ 2, before anything else of the re-plan's choice (seg4:0x4a4-0x4e3): [BYTES seg4:0x3c1-0x3e8 seg4:0x4a4-0x4e8 seg4:0x5d2-0x5e4]
  - `PlayMode` 2 → 0 and DGROUP:0x95bc = 1 (back to Action mode in a player game);
  - `PlayMode` 3 → 1 and DGROUP:0x95bc = 1 (back to Command mode);
  - `PlayMode` 4 → 1, DGROUP:0x95bc unchanged (the demo stays the demo);
  - any `PlayMode` ≥ 2 then gets dword DGROUP:0x8690 = 0 and seg3:0x6ec(player, 7, 0, 0xa4): sound 0x30 CAUTION.WAV ("Use caution.") and 1427 "Are You Alright? You Seem To Have Lost Your Mind!" (case 163, mode 2). [BYTES seg3:0x1299-0x12a6]
- **When.** The re-plan comes at the earliest of: (a) 15000 ms after the capture (+0x94); (b) the goal object leaving play (the rock broken, the virus destroyed, the post gone); (c) the think's clean-up (step 2): with `PlayMode` ≥ 2, i the player, DGROUP:0x8690 < now (7500 ms passed, 32-bit unsigned) and the player's Engine word +0x26 < 40 (signed) it zeroes +0x94, so a ship whose engine has been battered below 40 gets control back from 7.5 s on. Each of these is seen only on a think frame of the player (pilots.md cadence: every 4th frame on screen with `Detail` 3). [BYTES seg4:0x107-0x136 seg4:0x3c1-0x3e8]
  - The manual's "while your auto-repair system purges the virus" [MANUAL Icons] is this timer; no repair routine reads the virus state. Auto-repair raises the systems words meanwhile as usual (core.md "Repair").
  - Other writers of +0x94 during the time: the think's other clean-ups (a dead goal ship; a hunted ship served by the ambulance) and seg3:0x1d0a (zeroes +0x94 "not for the player while DGROUP:0x95bc ≠ 0", so while virused it can zero the player's) can bring the re-plan forward (pilots.md "More callers of the think"). [BYTES seg4:0xfe seg4:0x16b seg3:0x2226]
- **The wave end while virused.** The gate (seg12:0x1776 → DGROUP:0x1e80 = now + 1000) or the player's death sets DGROUP:0x1e80 (the generic destroy writes DGROUP:0x1e84 = now + 1500 for the player only while DGROUP:0x95bc ≠ 0, and otherwise clears DGROUP:0x1e84 and sets DGROUP:0x1e80, seg12:0x2aad-0x2ad5); when it expires with DGROUP:0x95bc = 0 the tick takes the **demo** path (seg7:0x62b-0x694): with the directory complete (+0x1d0 = 2) and DGROUP:0xd26 ≠ 0 it deletes demogame.sav; with DGROUP:0x93a4 ≠ 0 the Hall (state 8); otherwise seg9:0x2828, seg6:0x885c(0, 0) when the player is alive and DGROUP:0x9516 = 0 (which writes **demogame.sav**, because seg6:0x885c(0, ·) names the file by DGROUP:0x95bc, formats.md), seg9:0xd6c (the watch windows and the HUD closed, state 4, the client black; no GAME OVER text, because seg9:0x6a12 returns while DGROUP:0x95bc = 0) and DGROUP:0x13de = 1 (the title) in the same pass. So a player who leaves a wave or dies while virused loses the game. [BYTES seg7:0x610-0x6a9 seg9:0xd79 seg9:0xd9b seg9:0xddd seg9:0x6a20-0x6a25] With DGROUP:0x5b4 ≠ 0 and due (a self-playing demo ran earlier in the process) each pass also sets the player's +0x52 = 10 (leave) and byte +0xed = 1 while DGROUP:0x95bc = 0 (seg7:0x707-0x734), so the virused ship heads for the exit. [BYTES seg7:0x707-0x734]
  - LASTGAME.SAV keeps the save of the last debriefed wave. A death writes no save, no `.ded` file and no champions' entry: those belong to DGROUP:0x1e84's path. [BYTES seg6:0x8973 seg7:0x66f-0x687 seg12:0x2aca-0x2ae2 seg6:0x5e2d-0x5e39]
  - The death of a virused player beside a living teammate shifts the perspective: seg16:0xb1d-0xb2b calls seg11:0xaece, which stores `PlayMode` 1 and leaves DGROUP:0x95bc = 0. Nothing sets it again before the title (seg4:0x4ac needs `PlayMode` ≥ 2, seg8:0x12d-0x184 sets it for 2 and 3), so the wave goes on with the demo's keys and ends in the title. [BYTES seg16:0xb1d-0xb2b seg11:0xb045-0xb050 seg4:0x4ac-0x4cc seg8:0x12d-0x184 seg11:0x6c33-0x6c67 seg11:0x6d19 seg11:0x6e19]
- **Other DGROUP:0x95bc = 0 effects** for the virus time: the player's damage costs rating at −4000 instead of −9000 ([globals.md](globals.md)), the HUD and messages treat the player as the demo's ([pilots.md](pilots.md) tests it), and the ambulance and death timers use DGROUP:0x1e80 instead of DGROUP:0x1e84. [BYTES seg8:0x46bf-0x46c1 seg12:0x2ac1 seg16:0xacd]
- **The lines shown**, in order: 652 with sound 0x67 at the capture; in Command mode 1700 + 1701 on the command line for 1200 ms; 1427 with sound 0x30 at the hand-back.

#### A computer ship
Steps 1, 3 and 4 run (no `PlayMode` change, message 0x48 not shown); its think re-plans when +0x94 (15 s) passes or the goal leaves play, with no step-back and no message; its hazard step still runs while `PlayMode` ≠ 2, so its dodge can steer it around the hazard it was sent at. DGROUP:0x8690 is written but only read for the player. [BYTES seg13:0x19c0-0x1ad6 seg4:0x107-0x136 seg4:0x848-0x85c]

- The capture also takes the ship's `resources` +0xce (DGROUP:0x715e) −= 100 with a floor of 0 and sends seg3:0x6ec(ship, 7, 0, 0x48) before the `PlayMode` block (step 1); after the goal search the function leaves through seg13:0x1fb8, skipping the normal capture's resource and score steps (seg13:0x1ad9 onward is the non-virused branch). [BYTES seg13:0x18e0-0x1902]
- The DGROUP:0x5b4 block of the tick (seg7:0x707-0x734: dword DGROUP:0x5b4 ≠ 0, DGROUP:0x95bc = 0, DGROUP:0x5b4 ≤ DGROUP:0x1e50 unsigned, DGROUP:0x9320 ≠ 7 → the player's +0x52 = 10 and byte +0xed = 1) is reached only when neither the DGROUP:0x1e80 block nor an expired DGROUP:0x1e84 (seg7:0x6ac-0x6da) took the tick; DGROUP:0x5b4 is written only at seg15:0x5a81 (the demo start). [BYTES seg7:0x707-0x734]
- The wave end of a virused player: with DGROUP:0x1e80 ≠ 0 and ≤ now (unsigned) and DGROUP:0x95bc = 0 the tick takes the demo path: seg6:0x92b8 when the directory record byte +0x1d0 = 2 and DGROUP:0xd26 ≠ 0; with DGROUP:0x93a4 ≠ 0 DGROUP:0x90f4 = 8, DGROUP:0x929c = 0 and the Hall (seg7:0x1b7); with DGROUP:0x93a4 = 0 seg9:0x2828, seg6:0x885c(0, 0) when the player's `alive` ≠ 0 and DGROUP:0x9516 = 0, seg9:0xd6c, DGROUP:0x13de = 1, DGROUP:0x968e = 0 (seg7:0x69a) and DGROUP:0x1e80 = 0 (seg7:0x6a0). [BYTES seg7:0x610-0x6a9]


### 2.6 "All ships oppose viruses" [MANUAL Hazards]

The rules, with the pages that hold them:
- **The avoidance**: the hazard step's nearest on-screen virus within 250 cells, not the goal, becomes the estimate with activity 3 and the veer approach 3/4 ([pilots.md](pilots.md) "The threat search"). [BYTES seg4:0x5189-0x531f]
- **The goal choice** lists pool 9 among the object pools 0, 3, 4, 8, 9, 11 for "attack an object" with the base cost sext(seg8:0x285a(object, i) + 300) and no pool-9 term; a virus is never a "capture" goal (`capturable` 0) ([pilots.md](pilots.md) "seg4:0x2f98"). [BYTES seg4:0x36c7-0x3cab]
- **The near step**: a virus estimate within 180 that is also the attack goal brakes (seg11:0x5ab6(i, 5)) instead of thrusting (pilots.md think step "Near"). [BYTES seg4:0xe10-0xeb9]
- **The player's inferred goal**: seg4:0x8626 scores a virus sc = 20 (pilots.md), and the 1500 ms tick stamps DGROUP:0x8714 = frame# while the player's goal is pool 9 with +0x38 = 1 (world.md item 9). [BYTES seg7:0xf35-0xf4b]
- **The virus ask** (the reactions, step 12): with DGROUP:0x9418 > 1, goal pool ≠ 14, one `rand()` % 3 = 0 and +0x9c < now, a computer ship targets the first in-play virus and calls seg13:0x9970 (Ctrl-A's body, "attack my target"), whose virus gates (DGROUP:0x8710 + 1500, DGROUP:0x8714 + 600 frames, a ship hunting the player, the player's Engine < 40) are in pilots.md seg13:0x8570 step 3; a taken request gives seg13:0x4eec(j, −10), seg13:0x4eec(c, −13) and DGROUP:0x8710 = DGROUP:0x1e68 for c ≠ P (pilots.md line 968). The asked ship's reply for a virus is 1402 "Sure Thing, I've Got Just The Cure For Him!" or 1403 "I'll Do It And Put Aside My Differences For Now." by seg13:0x2688(sender, player) > −50 (seg3:0x8a5), and the request line 3019 "Can you help me attack this Virus?". [BYTES seg13:0x8151-0x81b5 seg13:0x8623-0x86b1]
- **A command against a virus** (P's +0x54 = 9): the bidding ship's seg13:0x2714(c, P, 10, 0x16, 0, 6) ([pilots.md](pilots.md)), and the kill's 0x75 line (2.3).
- **The watch panel's reason line** (seg3:0x1d0a, shell.md lines 1192–1194): an attack goal on an icon with `capturable` 2 gives 1110 ".It's Been Virused.", an attack goal in pool 9 gives 1112 "Before It Infects Anything.".
- **Lines 1409–1411**: 1409 is message 0x75 (a commanded ship killed a virus); 1410 (0x76) and 1411 (0x77) are the generic kill lines, sent for a virus only when the 0x75 test fails (core.md lines 135–137).
- **Not found**: no rule makes enemies help the player specially against a virus beyond the ask and the goal choice above; "even your enemies might help" [MANUAL Hazards] comes from the ask going to any ship (seg13:0x8570's candidate loop over all j) and the goal choice's object terms, which ignore relations.

### 2.7 The briefing's virus page, the radar and the target display

- **The page**: phase 6 of the briefing, seg17:0x1b3e(init, 9) when DGROUP:0x92fe (pool 9's allocated count) ≠ 0, text #5000 304 (seven lines), the slide-in of image slot 0x16 (DGROUP:0x3a14) with the kind-9 constants of shell.md "Slide-ins". [BYTES seg17:0x2ac seg17:0x1b3e] [ORACLE ships-0005] [ORACLE hazards-0001] Kind 9's constants are slot 0x16, 0x66 frames, 9 cells and base 0x26; the source cell is pool-9 record 0's `size` +0x22 and the gutter its `gap` +0x24, and each frame stretches (mode 3, SRCCOPY) the window at x = gutter + (gutter + cell)·(DGROUP:0x18c0 / 2), y = gutter, cell × cell: 38 and 4 at Size 1. [BYTES seg17:0x1bd3-0x1be2 seg17:0x1c1e-0x1c58 seg17:0x1c98-0x1cde]
- **The cells**: seg10:0x58ce(arg) builds slot 0x16. It returns at once when DGROUP:0x3a14 ≠ 0 and DGROUP:0x9130 = 0, or DGROUP:0x9656 ≠ 0 and DGROUP:0x9130 ≠ 0; otherwise, with the cell 37 and the gap 5, it loads IGRAPHIC #340 through seg10:0x6c02(0x154, 3 when DGROUP:0x8fe8 ≠ 0 else 0, −1), makes a 383 × 47 compatible bitmap in the DC DGROUP:0x3a14, blackens it (PatBlt rop 0x42) and copies the nine 37 × 37 cells to ((5 + 37)k + 5, 5) from (37k, 0) with SRCCOPY; for arg ≠ 0 it ends with the rescale seg10:0x6308(0x16, −1, −1, −1). The `les bx, [0x1e1c]` at its head loads nothing it reads. Its callers are the load (seg9:0x2710, when DGROUP:0x9418 ≠ 0, so the briefing's page finds the cells), the rescale (seg10:0x959d), seg15:0x7b6f (the credits' logo) and seg18:0xab6; the DGROUP:0x9130 ≠ 0 branch (seg10:0x5a23-0x5ae7) is the seg18 mode's (M6). [BYTES seg10:0x58db-0x58f7 seg10:0x58fb-0x5928 seg10:0x5968-0x5a21 seg10:0x5b17-0x5b26 seg9:0x2707-0x2710]
- **The lower pane's lead line** in a kind-2 wave: 1998 or 1190 ([shell.md](shell.md) "Generated text"). [BYTES seg9:0x91b0-0x94b8]
- **The radar**: seg11:0x39d8 box with brush 6, RGB(128, 160, 255) ([world.md](world.md) "Radar colours"). [BYTES seg10:0x1242 seg10:0x1260]
- **The target display**: the name 170 "Virus" (10170 "Viruses" in mode 7) from seg3:0x1542 (core.md "Names"); the picture is the object's last drawn cell (seg13:0x5a6a, world.md "Object pictures"), which keeps animating off screen through seg13:0x59e8 (section 2). [BYTES seg3:0x16e6 seg13:0x59e8] seg13:0x5c22's case 9 takes slot 0x16 with SRCCOPY, in every `state` (pools other than 0 reach the draw at seg13:0x6070-0x6074), placed at off = (0x2b − a)/2 (toward zero) with a = `extent` >> 3, shifted right by the scale: at Size 1 the 38 × 38 cell at 37 × 37 from (x + 3, y + 3). [BYTES seg13:0x5cfd seg13:0x6070-0x6074 seg13:0x6096-0x60b8]
## 3. Hazards (pool 8)

### 3.1 The class table DGROUP:0x4d90

**Writer.** seg10:0x2ffa (near, called only from seg10:0xb4) stores every field below as immediates. seg10:0xb4 lies in seg10:0x0's state-1 branch right after the load seg9:0x22b4 at seg10:0xad, so on every state-1 request the table is (re)written after the first generator run and before the counting second run (seg9:0x5d3c); the very first generator run of a process sees an all-zero table (no pick draws, no class) [BYTES seg10:0xa7-0xb4]. Bytes +8/+9 are written later by the image builder seg10:0x18b0 (seg10:0x1dc1 seg10:0x1dc8). The table is BSS (zero at the title; filled in the probe's wave dump) [BYTES seg10:0x2ffa-0x3208 seg10:0x1dc1 seg10:0x1dc8] [ORACLE probe-0001].

Fields (offset from DGROUP:0x4d90 + 0x14·c; every reader listed with its address):

| Off | Width | Meaning | Readers |
|---|---|---|---|
| +0x00 | byte | category: 1 block class (pool-8 kind 1, picked into DGROUP:0x4ee8/0x4eea), 2 gun class (kind 2, picked into DGROUP:0x4ed4/0x4ed6) | seg9:0x4263 seg9:0x4355 |
| +0x01 | byte | copied sign-extended into entry +0x2a (DGROUP:0x3d7a), the 3rd argument of seg10:0x18b0: part of its cache key and the colour selector (1 → byte 9, 4 → 15, else 12 passed to seg10:0x6ee6; 3.10) | seg9:0x1a88 seg10:0x1e10 |
| +0x02 | byte | 1 STATIONARY (2072), 0 MOVING (2073): copied into object byte +0x54 (`fixed`) outside races; seg9:0x4896 counts only stationary classes (and moving ones with `rand()` % 3 < 2) into its place budget | seg9:0x1acf seg9:0x48b9 seg9:0x48e3 seg17:0x76c3 |
| +0x03 | byte | weapon w (signed): copied into entry +0x0a (DGROUP:0x3d5a); 0xff = none (the FAN); 5 FIREBALLS gets the kind-4 bonus | seg9:0x1915 seg9:0x192c seg9:0x1a91 seg9:0x1b54 seg9:0x4233 seg9:0x4391 seg10:0x9e8e seg8:0x7524 seg17:0x7684 |
| +0x04 | byte | burst flag (turret only = 1): copied into entry +0x18 (DGROUP:0x3d68); enables the gun-shot bursts of seg12:0x5636 | seg9:0x1a9a |
| +0x05 | byte | level needed (compared with DGROUP:0x9334 in the picks; +3 is the class's weight in DGROUP:0x992) | seg9:0x3307 seg9:0x41ef seg9:0x4294 seg9:0x429f seg9:0x436f seg9:0x46d6 |
| +0x06 | byte | 1 for rows 1 and 2, 0 for rows 3 and 4; write-only: no instruction reads it (stores at seg10:0x30e6, 0x30ec, 0x3115, 0x311e; no indexed, word or dword operand covers it) [BYTES seg10:0x30e1-0x311e] | — |
| +0x07 | byte | pick weight (score += 5·byte) | seg9:0x422c |
| +0x08 | byte | cell side in px at Size 1 (written by seg10:0x18b0) | seg9:0x1c82 seg9:0x1c9e seg10:0x9ee8 seg17:0x1c08 |
| +0x09 | byte | cell gap in px (written by seg10:0x18b0) | seg9:0x1c5e seg10:0x9eca |
| +0x0a | word | `mass` +0x44 of the object; also the briefing's difficulty (> 1200 VERY HARD, > 700 HARD, else NOT TOO HARD) | seg9:0x1aa3 seg17:0x763d seg17:0x7656 |
| +0x0c | word | `max_damage` +0x2c of the object | seg9:0x1af7 |
| +0x0e | word | graphic id A → entry +0x20 (DGROUP:0x3d70), 2nd argument of seg10:0x18b0 | seg9:0x1a74 seg10:0x1e0a |
| +0x10 | word | graphic id B → entry +0x22 (DGROUP:0x3d72), 1st argument of seg10:0x18b0 (−1 none) | seg9:0x1a80 seg10:0x1e00 |
| +0x12 | word | name string id (plural id + 10000) | seg3:0x1831 seg17:0x69bd seg17:0x74e3 seg17:0x74f1 seg17:0x7677 seg17:0x7afd seg17:0x7b13 seg17:0x8c20 |

Rows (stores at seg10:0x3007-0x31fc; the probe's wave dump holds the same bytes):

| c | Name (+0x12) | +0 | +1 | +2 | +3 weapon | +4 | +5 lvl | +6 | +7 | +0x0a mass | +0x0c max | +0x0e | +0x10 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 2170 FIRE BLOCK | 1 | 0 | 0 | 5 FIREBALLS | 0 | 3 | 1 | 8 | 0 | 0 | 0 | 0 |
| 2 | 2171 SNOW BLOCK | 1 | 0 | 0 | 4 SNOWBALLS | 0 | 4 | 1 | 8 | 0 | 0 | 0 | 0 |
| 3 | 2172 COURSE FLAG | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 0 |
| 4 | 2173 WALL | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 0 |
| 5 | 2174 GUN TURRET | 2 | 3 | 1 | 1 RING OF DEATH | 1 | 4 | 0 | 6 | 900 | 200 | 620 | 610 |
| 6 | 2175 MINE LAYER | 2 | 3 | 0 | 10 REAR-DEPLOYED MINES | 0 | 6 | 0 | 8 | 600 | 60 | 640 | 610 |
| 7 | 2176 MISSILE LAUNCHER | 2 | 2 | 1 | 11 DUMB MISSILES | 0 | 5 | 0 | 5 | 1000 | 100 | 640 | 610 |
| 8 | 2177 FLAME THROWER | 2 | 2 | 0 | 5 FIREBALLS | 0 | 2 | 0 | 7 | 250 | 100 | 640 | 630 |
| 9 | 2179 FAN | 2 | 3 | 1 | 0xff (none) | 0 | 6 | 0 | 10 | 8000 | 60 | 850 | −1 |
| 10 | 2178 SNOW BLOWER | 2 | 1 | 0 | 4 SNOWBALLS | 0 | 3 | 0 | 4 | 400 | 100 | 640 | 700 |
| 11 | 2180 DOUGHNUT LAUNCHER | 2 | 4 | 0 | 16 DOUGHNUTS | 0 | 4 | 0 | 8 | 150 | 100 | 640 | 610 |
| 12 | 2181 BATTERY LAUNCHER | 2 | 2 | 1 | 14 BATTERIES | 0 | 7 | 0 | 6 | 1300 | 50 | 640 | 700 |

- Rows 9 and 10 hold the names in the order FAN 2179, SNOW BLOWER 2178 (shell.md's probe line states the same). Rows 0 and 13-15 are zero.
- Rows 1-4 (block classes) take their sizes, mass and damage from fixed templates (3.2), not from +0x08-+0x0c. "Hazard Block" (363) is the name the target display gives a kind-1 record, not a class.
- Weapon names: string 186 + w (186 NO WEAPON … 202 DOUGHNUTS) [BYTES ENG_LANG.DLL STRING 12] [BYTES ENG_LANG.DLL STRING 13]. The turret's weapon 1 is never used by seg12:0x5636 (it skips weapon 1 at seg12:0x6102); the turret fires gun shots seg13:0x1fc2 instead (section 4).

### 3.2 The placement (seg9:0x10d4, hazard part seg9:0x1655-0x1e54)

The gate part (records 0 … 2g − 1, g = DGROUP:0x9318) is landed (world.md "Gates"). The hazard part runs for k = 2g … DGROUP:0x9416 − 1 (pool-8 in-use count) [BYTES seg9:0x1667-0x166f seg9:0x1dc6-0x1dcc].

**Before the loop.** seg9:0x4896 (special places, 3.9) runs when DGROUP:0x94b0 ≠ 0 and DGROUP:0x9320 ≠ 6 [BYTES seg9:0x1655-0x1664]. seg9:0x6624 (the placement's caller) is latched by DGROUP:0x93b0 (tested at seg9:0x6633, set at seg9:0x663c, cleared only at seg9:0x5d24 in seg9:0x5cca), so in state 3 the placement runs once per briefing entry: the calls at the inits of the briefing's phases 8 and 9 (seg17:0x4c7, seg17:0x507) and the other seg17 callers return at once [BYTES seg9:0x6633-0x663c seg9:0x5d24 seg9:0x5e5d seg17:0x4c3-0x4cc].

**Per record k, in order** [BYTES seg9:0x1dd0-0x1e51 seg9:0x1672-0x1dc3]:
1. object +0x08 = +0x00 = −1000, +0x0a = +0x02 = −1000.
2. New directory (DGROUP:0x94b0 ≠ 0): `damage` +0x1e = 0. Revisit: +0x1e = directory word +0xae + 2k and entry +0x2e (DGROUP:0x3d7e) = directory word +0xfe + 2k (record at far DGROUP:0x69f4 + 0x297·DGROUP:0x94a2).
3. Position. New directory or race: for each special place p < DGROUP:0x9344 with first ≤ k < end (DGROUP:0x4f2c/0x4f2e + 16p): entry +0x32 (DGROUP:0x3d82) = p, object `fixed` +0x54 = 1, position = the object's own x/y (set by seg9:0x4896). Otherwise +0x32 = −1 and (race: seg9:0x225a(k − 2g), M6) the draw loop:
   ```
   do { x = (rand() % DGROUP:0x5a0) << 3;  y = (rand() % DGROUP:0x5a2) << 3;  ok = 1
        for p < g:          if seg8:0x285a(pool12[2p].x,y ; x,y) < 150 → ok = 0
        for p < 0x9344:     if seg8:0x285a(place p centre ; x,y) < (radius_p >> 3) + 200 → ok = 0
        for j < k:          if seg8:0x285a(pool8[j].x,y ; x,y) < 80 → ok = 0
   } while (!ok)                     // 16-bit signed compares, sar for >> 3
   ```
   The redraw runs only outside a race: in a race (kind 6) a non-member takes its position from seg9:0x225a(k − 2g) and draws nothing. "Each earlier pool-8 record" includes the gate posts 0 … 2g − 1, and the place test is (word DGROUP:0x4f30 + 16p sar 3) + 200 > d → retry. [BYTES seg9:0x16f5-0x17e3 seg9:0x16ec seg9:0x17e9-0x17f8]. Revisit outside a race: (x, y) = the directory dword +4k (seg9:0x1813), +0x32 = the place containing k or −1 [BYTES seg9:0x1813-0x1866].
4. object x +0x04, y +0x06 = (x, y); `state` = 0; `gap` +0x24 = (5 << Size) >> 1 (overwritten below); `fixed` +0x54 = 1 [BYTES seg9:0x1868-0x189f].
5. **k < 2g + DGROUP:0x933e: a block (kind 1)** [BYTES seg9:0x18a4-0x1a3f]: `mass` 0xdac (3500), `hit_sound` 8, `radar_brush` 4, `radar_draw` seg11:0x39d8, `on_damage` seg7:0x2652, `on_destroy` seg12:0x274a; class = DGROUP:0x4ee8 when k < 2g + DGROUP:0x4ee4, else DGROUP:0x4eea, into entry +0x30 (DGROUP:0x3d80); entry +0x0a = sext(class byte +3). Sizes: class 3: gap (4 << S) >> 1, size (14 << S) >> 1, extent 112, max_damage 12000, blast 0; class 4: (4, 20, 152), max 120, blast 8; others: (6, 34, 272), max 120, blast 8. Kind word (DGROUP:0x3d6c) = 1. Byte +0x2f (heat) = 2 unless entry +0x0a = 4 (the SNOW BLOCK's +0x2f is not written by the placement: see the ADR 0016 note in "Later stages").
6. **Otherwise a gun class (kind 2)** [BYTES seg9:0x1a42-0x1cb3]: kind word = 2; i = 0 when k < 2g + DGROUP:0x933e + DGROUP:0x4ee0, else 1; c = DGROUP:0x4ed4[i]. entry +0x20 = word +0x0e, +0x22 = word +0x10, +0x2a = sext byte +1, +0x0a = sext byte +3, +0x18 = sext byte +4; object `mass` = word +0x0a; `fixed` = 1 in a race, else byte +2; `blast_size` 9; `max_damage` = word +0x0c; when max_damage < |damage| (seg9:0x88ba) `state` = 1 (a revisit keeps the dead dead); byte +0x2f = 5 unless weapon 4. FAN (weapon −1): in a new directory `rand()` even → weapon −3; on a revisit a negative stored damage → damage = −damage, weapon −3 (the spin direction rides on the damage word's sign). class into entry +0x30; `hit_sound` 6, `radar_brush` 4, `radar_draw` seg11:0x39d8, `on_damage` seg7:0x2652, `on_destroy` **seg7:0x2e02**; entry +0x1e (DGROUP:0x3d6e) = seg10:0x18b0(+0x22, +0x20, +0x2a, mirror, c) with mirror = (byte +3 = 0xff); seg10:0x533a(w) when w > 0 and W(w)+0x0a ≠ 0; `gap` = (sext byte +9 << S) sar 1, `size` = (sext byte +8 << S) sar 1, `extent` = sext byte +8 << 3 (unscaled; pitfalls.md's rescale note).
7. **Common tail** [BYTES seg9:0x1cb7-0x1dc3]: entry +0x10 (DGROUP:0x3d60) = (`rand()` % 7)·500 + 600 when weapon = 1, else (`rand()` % 7)·500 + 1200; dword entry +0x00 = 0; entry +0x0e (DGROUP:0x3d5e) = `rand()` % ((DGROUP:0x91f8 + 1)·200) + 20; entry +0x0c (DGROUP:0x3d5c) = min((DGROUP:0x91f8 + 5)·3, 22); entry +0x08 (DGROUP:0x3d58) = `rand()` % 2; classes other than 3 and 4: x −= extent/2, y −= extent/2 (signed halving toward zero); a record inside a place's range gets `fixed` = 1 again.

**rand() order per hazard record (new directory, outside a race and a place):** the position pairs (x then y) until accepted; for a FAN one parity draw; `% 7`; `% ((wave + 1)·200)`; `% 2`. A revisit or a place member skips the position and FAN draws but keeps the last three [BYTES seg9:0x16fa seg9:0x170a seg9:0x1b7b seg9:0x1cc4 seg9:0x1cdc seg9:0x1d05 seg9:0x1d35]. seg10:0x18b0 and seg10:0x533a draw none (their call lists hold no seg5:0xdc).

**After the loop** [BYTES seg9:0x1e54-0x1ff9]: seg10:0x1dd8() (the image cache's eviction, 3.10); for each place p (skipping one whose centre x or y equals place p − 1's: the second ring of a two-ring place, whose entry repeats the centre, seg9:0x4f06) icon number n (counting up from 0, the pool-0 record DGROUP:0x1df8 + n) gets `fixed` 1, vx = vy = 0, x = centre x − 128, y = centre y − 128, and DGROUP:0x992 += (end − first + 5)·2 — **the special places put an icon in the middle of a ring of hazards**; race: icons in a row (M6); directory byte +0xad = g (race 0xff − race variant); **directory dword +4k = (x, y) for every k < DGROUP:0x9416** (not only k < 40, so a pool 8 above 40 records overwrites the record's bytes +0xa0 on: "Later stages"); race: seg9:0x2012 (M6).

Other placement fields: every hazard gets object +0x18 = 0, +0x1e = 0 (new directory), +0x24 = (5 << Size) >> 1 before the class template, +0x54 = 1, words +0 and +8 = −1000, +2 and +0xa = −1000 and entry +0x32 = place or −1 (seg9:0x167a, seg9:0x1876-0x189f, seg9:0x1dd8-0x1e05, seg9:0x16c5, seg9:0x16e1). Guns get entry +0x1e = seg10:0x18b0(entry +0x22, +0x20, +0x2a, FAN flag, class) and seg10:0x533a(weapon) when weapon > 0 and W+0x0a ≠ 0, object +0x24 = (byte +9 << Size) >> 1, +0x22 = (byte +8 << Size) >> 1, +0x20 = byte +8 << 3 unscaled, and `state` = 1 when max_damage < seg9:0x88ba(damage), so a revisited gun past its maximum starts destroyed (seg9:0x1b03-0x1b2c, seg9:0x1c18-0x1cb3). Every record whose class is not 3 or 4 (blocks 1-2 and all guns) moves x and y by −(extent/2) (signed, halved toward 0) after its draws, also on a revisit (seg9:0x1d48-0x1d8c); because a revisit reads (x, y) back from directory dword +4k, which the tail loop stores after the shift, **every revisit moves each non-race hazard by −extent/2 on both axes** (3.9, "The corner shift") [BYTES seg9:0x1d48-0x1d8c seg9:0x1fc7-0x1ff9] [ORACLE hazards-0002]. A new-ring member's own x/y (seg9:0x4896) is kept (seg9:0x16d9 → seg9:0x1801) and shifted too, until the formation mover's first call rewrites it from the centre. The place members' `fixed` is 1 (the stores at seg9:0x16d0 and seg9:0x189f, the gun's class byte +2 at seg9:0x1abe/0x1adb, and the member loop at seg9:0x1da2-0x1dbe: the last store wins). The directory save writes dword +4k for every k < DGROUP:0x9416, so a pool 8 above 40 records overwrites the record's bytes +0xa0 on (races and revisits of an older record; ADR 0016 site). [BYTES seg9:0x16d0 seg9:0x189f seg9:0x1ab3-0x1adb seg9:0x1da2-0x1dbe seg9:0x1fc7-0x1ff9]

A SNOW BLOCK (weapon 4) and a SNOW BLOWER keep whatever byte +0x2f the pool-8 block held (GlobalReAlloc keeps old bytes), so a reused record can carry the previous wave's heat into a snow block, which then draws hot or steams (ADR 0016 site). [BYTES seg9:0x1a29-0x1a3a seg9:0x1b36-0x1b45]


### 3.3 The 0x34-byte pool-8 entry (DGROUP:0x3d50 + 0x34·k)

| Off | Address (k = 0) | Width | Meaning | Writers / readers |
|---|---|---|---|---|
| +0x00 | DGROUP:0x3d50 | dword | kind 1: next fire time (now + `rand()` % +0x0e + +0x10) | seg9:0x1cfa (0); seg12:0x3d16 / seg12:0x3c9e |
| +0x04 | DGROUP:0x3d54 | dword | "held until" time: kind 2 neither aims nor fires before it | seg8:0x6977 seg8:0x7b18 seg11:0x9e98 / seg12:0x5869 |
| +0x08 | DGROUP:0x3d58 | word | `rand()` % 2; read only at seg12:0x3d1e into a dead value | seg9:0x1d44 |
| +0x0a | DGROUP:0x3d5a | word | weapon (−1/−3 FAN spin direction) | seg9:0x191e seg9:0x1a96 seg9:0x1b84 / movers, seg8:0x654d (law), seg10:0x9f17 |
| +0x0c | DGROUP:0x3d5c | word | kind 1: the balls' life argument, min((wave + 5)·3, 22) | seg9:0x1d26 / seg12:0x3d53 |
| +0x0e | DGROUP:0x3d5e | word | kind 1: random part of the fire interval | seg9:0x1d19 / seg12:0x3cf8 |
| +0x10 | DGROUP:0x3d60 | word | kind 1: fixed part of the fire interval | seg9:0x1cd6 / seg12:0x3cfc |
| +0x18 | DGROUP:0x3d68 | word | burst flag (class byte +4) | seg9:0x1a9f / seg12:0x5757 seg12:0x60ad |
| +0x1a | DGROUP:0x3d6a | word | burst count | seg12:0x577d seg12:0x5787 seg12:0x6265 |
| +0x1c | DGROUP:0x3d6c | word | kind: 1 block, 2 gun class, 3 gate post | placement / seg12:0x63a5 ... |
| +0x1e | DGROUP:0x3d6e | word | image slot (result of seg10:0x18b0); written for gun records only, read for every pool-8 record by the target display (3.10) | seg9:0x1cb3 seg10:0x9f33 / seg12:0x6296 seg17:0x1bf2 seg13:0x5d52 seg7:0x2e66 |
| +0x20 | DGROUP:0x3d70 | word | graphic A (class +0x0e) | seg9:0x1a7c |
| +0x22 | DGROUP:0x3d72 | word | graphic B (class +0x10) | seg9:0x1a84 |
| +0x26 | DGROUP:0x3d76 | word | target pool (−1 none) | seg12:0x56e1 seg12:0x5747 |
| +0x28 | DGROUP:0x3d78 | word | target record | seg12:0x56e8 |
| +0x2a | DGROUP:0x3d7a | word | class byte +1 (image key and colour selector) | seg9:0x1a8d |
| +0x2c | DGROUP:0x3d7c | word | distance to the target in cells (20000 none) | seg12:0x573d seg12:0x574d seg12:0x621d |
| +0x2e | DGROUP:0x3d7e | word | the place member's angle (seg9:0x4896, seg12:0x7006); saved at directory +0xfe + 2k | seg9:0x535c … seg12:0x707d … |
| +0x30 | DGROUP:0x3d80 | word | class (gate posts −1) | seg9:0x193c seg9:0x1bc8 |
| +0x32 | DGROUP:0x3d82 | word | special place index, −1 none | seg9:0x16c5 seg9:0x16e1 / seg12:0x6eeb |
| +0x12 … +0x17, +0x24, +0x25 | — | — | never read or written (BSS, 0); a port may leave them out [BYTES seg9:0x1cfa seg15:0x1c70 seg15:0x1c88] | — |

- Entry +0x08 has no effect: its only reader, seg12:0x3d1e, computes x − 64 into a register that the following pushes never use. [BYTES seg12:0x3d1e-0x3d5c]


### 3.4 The formation mover seg12:0x7006 (special places in the frame)

The pool-8 mover seg12:0x633e calls seg12:0x7006() when the 0/1 toggle DGROUP:0x1c32 is 0 before its increment, so every second frame (world.md "Gates" step 1) [BYTES seg12:0x6359-0x636f]. For every place p < DGROUP:0x9344 and member k = first … end − 1 (DGROUP:0x4f2c/0x4f2e + 16p) [BYTES seg12:0x7006-0x7255]:
```
a8 = entry[k].+0x2e + rate_p            // rate_p = DGROUP:0x4f3a + 16p, signed; a8 in 1/8 degree
if a8 < 0: a8 += 2880 ; if a8 > 2880: a8 -= 2880          // 0xb40
d = a8 >> 3 (sar);  f = a8 % 8 (idiv, 16-bit)
s = sin128(d) + (f·(sin128(d+1) − sin128(d)))/8           // 32-bit, toward zero (seg5:0x314/0x110)
c = cos128(d) + (f·(cos128(d+1) − cos128(d)))/8
obj.x = (c·R_p)/128 + cx_p ;  obj.y = (s·R_p)/128 + cy_p  // R_p = DGROUP:0x4f30 + 16p, (cx,cy) = +0xa/+0xc
obj.vx = lo16(((R_p·rate_p)·s) / −82000) ; obj.vy = lo16(((c·R_p)·rate_p) / 82000)  // R·rate a 16×16→32 imul
wrap obj.x, obj.y into 0 … 8·DGROUP:0x5a0 / 8·DGROUP:0x5a2 (one add or subtract)
```
The formation turns about its centre by rate_p/8 degrees every second frame; the members do not call the integrator for position (their `fixed` byte is 1, 3.7), so x/y come only from here and the velocity words only feed the collision response and the radar. seg6:0x71b2 and seg6:0x720c are sin128 and cos128.

The angles run 0 … 2880 inclusive and every member moves whatever its `state` (seg12:0x7076-0x709a). [BYTES seg12:0x7076-0x709a]

Further facts of the mover [BYTES seg12:0x7006-0x7255]:
- The radius is entry word +4 (DGROUP:0x4f30 + 16p): the unshrunk R for a 3- or 5-member first ring with a second ring, so those members jump from 3R/4 (or max(3R/5, 1200)) to R at the first call [BYTES seg12:0x713e seg12:0x719c seg9:0x4a00 seg9:0x4b06 seg9:0x4b86].
- The loop runs k = first … end − 1 (`cmp [end], k; jg`) of every entry p < DGROUP:0x9344 with no test against DGROUP:0x9416 and none of the record's state: after the cap a range may reach records past the in-use count, which the mover still writes; a class-1 entry (first = end, 3.9) moves nothing [BYTES seg12:0x7064-0x7076 seg12:0x7235-0x724a].
- The wrap tests y first (seg12:0x7218-0x722f, then seg12:0x701d-0x702e) and then x (seg12:0x7032-0x705d); 8H and 8W themselves stay unwrapped (`jle`, `jge`).
- The angle step `add [si + 0x3d7e], ax` sets the sign flag that `jns` tests, so a8 < 0 gets +2880 and then a8 > 2880 gets −2880. The sine term is sext(sin128(d)) + seg5:0x110(seg5:0x314(f, sin128(d + 1) − sin128(d)), 8), the cosine likewise; vx = seg5:0x110((R·rate)·s, −82000) and vy = seg5:0x110((c·R)·rate, 82000), the constants pushed as `push −2; push 0xbfb0` and `push 1; push 0x4050` [BYTES seg12:0x707d-0x709a seg12:0x71bb-0x71bd seg12:0x71e4-0x71e6].
- Oracle: hazards-0001 `h4` place 0 (records 2-6, five members, entry +0x2e 72° apart) fits a circle of radius about 1924 about (22991, 6826), and the velocity words (−4, 3) at 232.7° and (1, −5) at 17.4° match the formula with rate −2 and R = 1920 or 1928 [ORACLE hazards-0001]; hazards-0002 measured the formation in motion: the place entry does not change while the ring turns, members stay between R − 14 and R + 44, the position changes every 41 ms (101 ms at rate −2), the turn is 2.5 degrees per second per rate unit and the angle word changes by 20 units per second per rate unit modulo 2880 (`m3` member 2 from 2640 to 384 in 5.21 s at rate 6), positions are exact integers at every 40 ms [ORACLE hazards-0002].


### 3.5 The fire permission seg12:0x6ed8(r)

[BYTES seg12:0x6ed8-0x7005]
```
p = entry[r].+0x32 ; if p == -1: return 1
icon = DGROUP:0x4f32 + 16p ; alive = (0 <= icon < 8 and pool0[icon].state == 0)
(sx, sy) = seg8:0x29ea(place centre) ; d = (sx - obj.scr_x, sy - obj.scr_y)       // screen px
type = DGROUP:0x4f34 + 16p
if type == 0 and !alive: if (DGROUP:0x9334/3 + Detail + 2) > rand() % 25: return 1   // one rand()
dot = lo16(hx[f]·d.x) + lo16(hy[f]·d.y)       // f = obj.frame, (hx,hy) = DGROUP:0x1050 + 4f
if (type == 1 or type == 0) and dot < 0 and alive: return 0
if type == 2: return dot > 0 ? 0 : 1
if !alive: return 1
return dot > 0 ? 0 : 1
```
So outside a place a hazard always may fire; in a type-0/1 place around a live icon only a
member whose heading is exactly perpendicular to the centre (dot = 0) fires; once the icon is
gone (captured or destroyed) every member fires; a type-2 member never fires towards the centre.

The "dot product" is lo16(hx·vx) + lo16(hy·vy) in 16 bits (`imul` keeps ax only), hx and hy the words DGROUP:0x1050/0x1052 + 4·frame and v = screen(centre) − the object's words +0/+2; "alive" is: place word +6 (DGROUP:0x4f32) in 0 … 7 and pool-0 record `state` 0. [BYTES seg12:0x6ef5-0x6f2b seg12:0x6f9c-0x6ffb]

Further facts [BYTES seg12:0x6ed8-0x7005]:
- The `rand()` % 25 of a type-0 place whose icon is not alive never changes the result: when t = L/3 + Detail + 2 > r it returns 1, otherwise it falls through to the dot test, which returns 1 for a dead icon whatever the type (seg12:0x6fef-0x6ff3). The draw only advances the stream, once per call of a type-0 member after its icon is gone [BYTES seg12:0x6f6a-0x6f97 seg12:0x6fe2-0x6ff3].
- So types 0 and 1 behave alike (they differ only by that draw): with a live icon a member fires only when dot = 0 exactly; with the icon gone it always fires. Type 2 refuses dot > 0 (heading towards the centre) whatever the icon and allows dot ≤ 0. A type other than 0 … 2 (stale or restored bytes) behaves like type 1 without the dot < 0 test.
- A record whose entry +0x32 is −1 returns 1 with no draw. "Alive" tests entry word +6 (= the place index q) as a pool-0 record, not the icon the placement moved (they agree unless two consecutive places share a centre coordinate, 3.9). (sx, sy) = seg8:0x29ea(cx, cy) is the centre on screen; d = (sx, sy) − the member's words +0/+2; hx, hy are DGROUP:0x1050/0x1052 + 4·(record word +0x28) [BYTES seg12:0x6ee7-0x6f24 seg12:0x6f2b-0x6f67 seg12:0x6f9c-0x6fbd].


### 3.6 The pool-8 mover and the blocks (seg12:0x633e, seg12:0x390e)

The pool-8 mover seg12:0x633e dispatches kind 1 to seg12:0x390e and kind 2 to seg12:0x5636 for records in `state` 0, sets object +0x1c = 0 for every live record and sends kind 3 to seg12:0x1776(k/2), stepping k by 2. Its head sets DGROUP:0x94a0 = (DGROUP:0x9208 + 1)/2 + 2 dust marks and moves the oscillator DGROUP:0xd08 += DGROUP:0xd06, the step reversed after the add when the value is > 4 or < 2, so it runs 1 … 5 (the block brush index); when no FAN ran (DGROUP:0x949e still 1) it PatBlts BLACKNESS over every mark with 0 ≠ age < life (seg12:0x634b-0x6458); its tail sets DGROUP:0x6988 = now + 1000 after any re-target in the pass (seg12:0x645a-0x6471) and DGROUP:0x666c = frame# + 8 (+3 in a race) after an aim pass (seg12:0x6475-0x649f). [BYTES seg12:0x63a1-0x6406 seg12:0x634b-0x649f]

**Blocks: seg12:0x390e(r)** (Pascal `retf 2`, kind 1) [BYTES seg12:0x390e-0x3e95]
1. **Off screen** (`on_screen` +0x1a = 0) a class-1/2 block does nothing at all; classes 3/4 (race) go on [BYTES seg12:0x391d-0x393e].
2. **Picture.** Class 3: slot 0x1e; class 4: slot 0x1f; masked 0, no brush. Class 1/2: heat h = signed byte +0x2f. h > 2: slot 2 (the gate posts' hot sheet), masked 1, brush DGROUP:0x3b74[n] with n = h − DGROUP:0xd08 for h > 4, else h + DGROUP:0xd08 − 2, at least 1; when dword +0x6a < now (unsigned) h −= 1 and +0x6a = now + 3000. h ≤ 2: slot 1 (the posts' cold sheet), masked 0; when h < 0: `rand()` % 7 = 2 → seg7:0x5b68(8, r, 0) (steam), then h += 1 [BYTES seg12:0x3941-0x3a5f]. DGROUP:0xd08 runs 1 … 5 in the pool-8 mover's head: the step reverses after the add when the value is above 4 or below 2, so 5 and 1 hold for one pass each (2, 3, 4, 5, 4, 3, 2, 1, 2, …) [BYTES seg12:0x6375-0x638e].
3. **Smoke.** p = min(lo16(100·damage)/(max_damage/2), 100), 0 when damage > max_damage; p > 30 and `rand()` % 200 < p and `rand()` % 25 < 2 → q = `rand()` % 4, seg7:0x5d6a(x', y', 1, 2·hx[4q], 2·hy[4q]) with x' = x + (((size/2)·hx[4q])/14 − 5)·8 + extent/2, y' likewise (16-bit, toward zero) [BYTES seg12:0x3a64-0x3b64].
4. **Cell.** Class 3: src_x = (size + gap)·|3·((frame# >> 3) & 1) − ((frame# >> 1) & 3)| + gap (frame# = DGROUP:0x1e68, `abs` seg9:0x88ba); class 4: src_x = (size + gap)·frame + gap, src_y = (size + gap)·sext(byte +0x52) + gap; class 1/2: src_x = 2·size + 3·gap (cell 2 of the post sheet), + size + gap (cell 3) once damage > max_damage [BYTES seg12:0x3b67-0x3c48].
5. **Draw** when on screen: seg8:0xb76(r | 0x800, 3, DGROUP:0x39e8[slot], masked); the old brush goes back [BYTES seg12:0x3c4c-0x3c83].
6. **Fire.** When dword entry +0x00 < now (unsigned), weapon ≠ 0 and damage < max_damage: frame +0x28 = (`rand()` % 4)·4 (up, right, down or left); if seg12:0x6ed8(r) ≠ 0: entry +0x00 = now + sext(`rand()` % entry +0x0e) + sext(entry +0x10) and seg12:0x2db6(8, r, frame, entry +0x0c, weapon): a FIREBALL (5) or SNOWBALL (4) ball with life min(+0x0c, 24) (core.md "The other creator"); a refused shot keeps the timer and draws `% 4` again next frame [BYTES seg12:0x3c88-0x3d5c].
7. **Collision** when (on screen and `collided` = 0) or (class 3 and `Detail` > 1 … also on screen with `collided` set): DGROUP:0x943a = 8, DGROUP:0x943c = r, h = seg8:0x50aa(r | 0x800); a pool-DGROUP:0x9328 hit would heat (mass 0x78: h = min(h + 1, 9), +0x6a = now + 3000) or quench (mass 0xc8 with h > 0: h = −5h), but the search never returns a lower pool, so the heating of blocks comes from the pool-5 mover (core.md, the mass-0xdac branch); then seg8:0x5df2(8, r, pool, rec, seg8:0x546c(h, &vx, &vy, extent + 2, mass)) [BYTES seg12:0x3d5f-0x3e8a].
- Sounds: none of its own (the balls' 0x19 comes from seg12:0x2db6).

Block details: the frame draw happens before seg12:0x6ed8, so a refused block draws `rand()` % 4 every frame and keeps its expired timer; a negative heat draws `rand()` % 7 each frame and calls seg7:0x5b68(8, r, 0) on 2; the block's sparks use pct = min(100·damage/(max/2), 100), 0 when damage > max; classes 3 and 4 (race posts) take src_x from the frame counter or the frame word (seg12:0x3b67-0x3c0f); on screen with object +0x1c = 0 (or class 3 off screen with DGROUP:0x9208 > 1) the collision step is seg8:0x50aa(r | 0x800), a pool-DGROUP:0x9328 partner of mass 120 raising heat by 1 (max 9, cool timer now + 3000), one of mass 200 turning positive heat h into byte −5h, then seg8:0x546c and seg8:0x5df2(8, r, pool, rec, result). [BYTES seg12:0x3b67-0x3c48 seg12:0x3d5f-0x3e8a]


### 3.7 Gun classes: seg12:0x5636(r)

Pascal `retf 2`, kind 2. [BYTES seg12:0x5636-0x6339]
1. **Counter.** DGROUP:0xd16 += 1, back to 0 above 4 (shared by all kind-2 records, every call).
2. **Target refresh** when the dword DGROUP:0x6988 < now (unsigned), or when the current target (pool +0x26 ≠ −1) has `state` ≠ 0; a hazard with no target (−1) waits for the timer and skips the burst draw below: DGROUP:0x949a = 1; t = seg12:0x6706(8, r); entry +0x26 = t >> 8, +0x28 = t & 0xff; t ≠ −1: +0x2c = seg8:0x285a(target, hazard) distance in cells; t = −1: +0x26 = −1, +0x2c = 20000. Then burst flag +0x18 ≠ 0: `rand()` % 3 = 0 → +0x1a = `rand()` % 4 + 3; flag 0: +0x1a = 0 [BYTES seg12:0x5685-0x5787]. The pool-8 mover sets DGROUP:0x6988 = now + 1000 after any refresh in its pass [BYTES seg12:0x645a-0x6471], so all kind-2 hazards re-target together once a second.
3. **seg12:0x6706(pool, rec)** (Pascal `retf 4`): outside a race the nearest ship j = 0 … DGROUP:0x9316 in `state` 0 (strictly nearer replaces; any team, the player included, cloak not tested) by seg8:0x285a; returns (DGROUP:0x9324 << 8) | j when that distance < 700 cells (5600 units), else −1. A race asks seg4:0x8c80, the race's leader ([races.md](races.md#flags-walls-and-guns-in-the-wave)) [BYTES seg12:0x6706-0x67e4].
4. **Move** when `fixed` +0x54 = 0: seg8:0x1d54(r | 0x800, 0x1e) then seg8:0x1b54(r | 0x800, 1) (the drag/limit and the integrator; Pascal) [BYTES seg12:0x578d-0x57b0].
5. **Off screen** outside a race: straight to the collision step 11 (so an off-screen hazard neither turns, fires, blows nor draws) [BYTES seg12:0x57b5-0x57cb].
6. **Smoke**: p = min(lo16(100·damage)/(max_damage/2), 100), with no zero for damage past max_damage (the blocks' clause is absent); p > 60 and `rand()` % 200 < p and `rand()` % 20 = 3 and on screen → seg7:0x5b68(8, r, 1) [BYTES seg12:0x57ce-0x5838].
7. **Branch** [BYTES seg12:0x583b-0x587d]: damage ≤ max_damage/2, now ≥ dword entry +0x04 and weapon ∉ {−1, −3} → the aim step 9; otherwise the spin step 8.
8. **Spin** [BYTES seg12:0x5880-0x58f8]: s = weapon + 2 for the FAN (+1 for −1, −1 for −3), else 1; frame += s, wrapping 0 … 15. A non-FAN goes on to the draw (step 10): **a hazard damaged past half its max_damage, or held by entry +0x04, spins one heading per frame and never fires.** A FAN blows (3.8) and then draws.
9. **Aim and fire** [BYTES seg12:0x5f01-0x6265]:
   - No target (+0x26 ≤ −1) or frame# DGROUP:0x1e68 ≤ dword DGROUP:0x666c: the burst step below. Otherwise DGROUP:0x949c = 1 and the pool-8 mover sets DGROUP:0x666c = frame# + 8 (race + 3) after its pass, a fire window shared by all kind-2 hazards [BYTES seg12:0x6475-0x649f].
   - mode m = 5 when distance +0x2c > 250 and the hazard moves (`fixed` = 0), else 2; frame = seg12:0x67e8(hy, hx, ty, tx, m, frame) (Pascal `retf 0xc`): one heading step towards the target's bearing seg8:0x19b0(dx, dy) for m = 2, or towards the opposite bearing seg8:0x19b0(−dx, −dy) for m = 5 (dx, dy = target − hazard in world units, wrapped across the world's half size); the shorter way, wrapping 0 … 15; a bearing outside 0 … 15 keeps the frame [BYTES seg12:0x67e8-0x68ff].
   - range R = 200 cells outside a race (a race: a closing term + 300, [races.md](races.md#flags-walls-and-guns-in-the-wave)). Fire only when distance < R or m = 5.
   - burst flag (+0x18) = 0: one `rand()`; odd with weapon = 1 → seg13:0x1fc2(8, r), done (no class of the table has weapon 1 with flag 0, so this shot is dead in the game's data); burst flag ≠ 0 skips that draw [BYTES seg12:0x60ad-0x60d0].
   - then `rand()` & 3 = 0, or (burst flag ≠ 0, burst count ≠ 0 and `rand()` % 3 < 2), and weapon ≠ 1 (seg12:0x60fe): m = 5: seg12:0x6dea(w, 8, r, 16), then vx −= (lo8(hx[f]) << 8)/mass, vy −= (lo8(hy[f]) << 8)/mass (a recoil that pushes a mover backwards, towards its target); m = 2: only when seg12:0x6ed8(r) ≠ 0: seg12:0x6dea(w, 8, r, R/16), then vx −= (hx[f] << 7)/mass, vy −= (hy[f] << 7)/mass (16-bit `idiv`, toward zero).
   - every fifth call (DGROUP:0xd16 = 0) after the aim: +0x2c = seg8:0x285a(target, hazard).
   - **Burst step** (no aim this frame): target ≥ 0, distance < 200, burst count ≠ 0, `rand()` % 3 < 2 and seg12:0x6ed8(r) ≠ 0 → seg13:0x1fc2(8, r) and count −= 1.
   - **So the GUN TURRET** (weapon 1, burst flag 1) never shoots in an aim frame (it only turns and draws `rand()` & 3, and `rand()` % 3 when its count ≠ 0); all its shots are gun shots of the burst step in the frames between fire windows, 3-6 per re-target with chance 1/3. The other gun classes draw two `rand()` per aim frame in range and fire with chance 1/4.
10. **Draw**: src_x = frame·(size + gap) + gap; seg8:0xb76(r | 0x800, 3, DGROUP:0x39e8[entry +0x1e], 0) [BYTES seg12:0x6269-0x62a2].
11. **Collision** as for blocks (on screen with `collided` = 0, or any race record), no heat [BYTES seg12:0x62a7-0x632e].

**seg12:0x6dea(w, pool, rec, life)** (cdecl) [BYTES seg12:0x6dea-0x6ed6]: W(w)+0x0a ≠ 0 → seg11:0x7c12(w, pool, rec) (the launcher: MINE LAYER 10 REAR-DEPLOYED MINES, MISSILE LAUNCHER 11 DUMB MISSILES, BATTERY LAUNCHER 14 BATTERIES, DOUGHNUT LAUNCHER 16 DOUGHNUTS); w = 5 → seg12:0x2db6(pool, rec, frame, life, 5) (FLAME THROWER); w = 4 → (…, 4) (SNOW BLOWER); w = 1 → seg11:0x8a42(pool, rec); 2 and 15 → seg11:0x947a(pool, rec, w); 3 → seg11:0x9fdc; 23 → seg11:0x9daa; 13 → seg11:0x9078; others nothing. Of these, the class table reaches only 4, 5, 10, 11, 14 and 16 (1 is filtered out at seg12:0x6102).

Further gun-mover facts. Every fifth call (DGROUP:0xd16 = 0) after the aim recomputes entry +0x2c = seg8:0x285a(target, hazard) (seg12:0x5645-0x5656, seg12:0x61d0-0x621d); seg12:0x6706 reads records 0 … DGROUP:0x9316 inclusive and returns DGROUP:0x9324 << 8 | cbw(lo8 j), and in a race returns seg4:0x8c80()'s ship when its pool-14 byte +0x51 is 0 (no distance test); the gun's smoke is pct > 60 → `rand()` % 200 < pct → `rand()` % 20 = 3 and on screen → seg7:0x5b68(8, r, 1) (seg12:0x57ce-0x5838); the burst roll at a re-target happens for every flagged hazard (no on-screen test) and an unflagged hazard gets count 0; the burst step runs only in frames without an aim pass. In a race the aim goes through seg12:0x6902(r, target rec) when DGROUP:0x9eb5 = 0 and the fire range is lo16(((vx·dx + vy·dy)/|d|)·3/2) + 300 with the target read through the literal pool-14 pointer DGROUP:0x1e30 (0 when DGROUP:0x9eb5 ≠ 0) (seg12:0x5f50-0x608c). [BYTES seg12:0x5753-0x5787 seg12:0x6223-0x6265 seg12:0x6714-0x67da]


### 3.8 The FAN (weapon −1 blows, −3 sucks)

With s = ±1 from step 8, every frame the FAN is on screen and healthy:
- **Objects**: for every visibility-list entry k < DGROUP:0x9146 (pool byte DGROUP:0x507c + k, record byte DGROUP:0x50e0 + k) whose `fixed` = 0: d = seg8:0x285a(fan; obj, &dx, &dy) (cells; dx, dy = obj − fan); d < 400: d = max(d, 70); f = (s·2500/d)/((mass + 100)/100); s < 0: f = (2f)/3; obj vx += lo16((dx·f)/d), vy += lo16((dy·f)/d) (all 32-bit seg5:0x314/0x110, toward zero). This reaches ships, rocks, icons, tanks and the other pools in the list.
- **Gun shots**: for slots j < DGROUP:0x598 + DGROUP:0x594 with +0x76 > 0 and +0x74 > +0x76 (DGROUP:0x610e/0x610c + 0x94j), head (+0x30, +0x48 = DGROUP:0x60c8/0x60e0): d as above (min 40, max 399); f = (s·(max(150·DGROUP:0x9334, 3000) + 1500)/d)/2; slot +0x70 += lo16((dx·f)/d), +0x72 += lo16((dy·f)/d), +0x82 = 1 (DGROUP:0x6108/0x610a/0x611a + 0x94j).
- **Dust**: the marks DGROUP:0x6938 + 16k, k < DGROUP:0x94a0 = (Detail + 1)/2 + 2: +0 x, +2 y, +4/+6 screen x/y, +8 vx, +0xa vy, +0xc age, +0xe life. A mark with age ≤ 0 or ≥ life is reborn: age 1, screen (`rand()` % W, `rand()` % H) (W, H = DGROUP:0x90ea/0x90ec), life = `rand()` % 30 + 90 (+ `rand()` % 100 + 20 when `rand()` % 10 = 2), world point = seg8:0x2bbe(screen), vx = `rand()` % 12 − 6, vy = `rand()` % 12 − 6. Otherwise, d < 1000: d = max(d, 40), f = ((1000 − d)²/((12 − min(level, 10))·50000) + 1)·s, vx += (dx·f)/d, vy += (dy·f)/d; then only on the first FAN of the frame (DGROUP:0x949e ≠ 0): age += 1, x += vx, y += vy (wrapped), PatBlt BLACKNESS (2 << S) >> 1 square at the old screen point, new screen point = seg8:0x29ea(x, y), off screen → age 0, else age < life → SelectObject(brush DGROUP:0x3b60[age % 5]) and PatBlt 0x00F00021 (PATCOPY) of the square, brush back. After the marks DGROUP:0x949e = 0, so the pool-8 mover's step 3 (world.md) erases the marks only when no FAN ran.
- The FAN never fires (its weapon is −1/−3).
- **Dust marks, the full pass** (the count DGROUP:0x94a0 = (Detail + 1)/2 + 2 is set by the pool-8 mover's head every pass: 2, 3, 3, 4 for Detail 0 … 3 [BYTES seg12:0x634b-0x6356]): the marks are made only by seg12:0x5636 for an on-screen FAN (or in a race) and are never reset between waves. A reseed (age ≤ 0 or ≥ life) writes the world point +0/+2, age 1, life, vx, vy (six or seven `rand()` in that order: `% W`, `% H`, `% 30`, `% 10`, [`% 100`], then `% 12`, `% 12`) but **not** the screen words +4/+6, which keep the last drawn point, so the next erase blacks that old point. Otherwise the force, and only for the first FAN of the pass (DGROUP:0x949e ≠ 0): age += 1; x += vx, wrapping to 0 above 8·DGROUP:0x5a0 and to 8·DGROUP:0x5a0 below 0 (signed, strict), y likewise with DGROUP:0x5a2; (sx, sy) = seg8:0x29ea(x, y); q = (2 << Size) sar 1 (1, 2, 4 px); PatBlt BLACKNESS q × q at the old +4/+6, then +4/+6 = (sx, sy); off screen (sx < 0, sx > DGROUP:0x90ea, sy < 0 or sy > DGROUP:0x90ec, inclusive) → age 0, else age < life (signed) → brush DGROUP:0x3b60 + 2·(age % 5) (five cyan shades, 00ffff 00d7e6 00afcd 0082a0 006482 at `Bright` 0) PatBlt PATCOPY q × q. After the loop DGROUP:0x949e = 0. The pool-8 mover's erase pass runs only when no FAN ran in the pass and blacks every mark with age ≠ 0 and age < life (signed): it runs in every wave (pool 8 always holds the gate posts), so marks left with 0 < age < life by a FAN wave black their last squares every pass of every later wave until a FAN runs again, q × q black holes at fixed screen points over whatever is drawn there. [BYTES seg12:0x5c0c-0x5cef seg12:0x5cf2-0x5d94 seg12:0x5ed8-0x5ef5 seg12:0x5bbc-0x5c08 seg12:0x5ec4-0x5ef8 seg12:0x6408-0x6458]
- The FAN's frame turns one cell per wave frame only while on screen (or in a race; seg12:0x57bd-0x57cb skip the step and the draw otherwise), by weapon + 2 (+1 blowing, −1 sucking), regardless of damage or hold (3.7 step 8, 3.10). [BYTES seg12:0x5884-0x58e0 seg12:0x57bd-0x57cb]

The FAN's effects (objects, shots, marks) run only for an on-screen FAN or in a race, and the object loop has no `state` test; only the first FAN of a pass (DGROUP:0x949e ≠ 0) ages, moves and wraps the marks at 8W/8H, erases the old square with BLACKNESS, draws marks with age < life in brush DGROUP:0x3b60 + 2·(age % 5) (PATCOPY), sets age 0 for a mark off screen and clears DGROUP:0x949e (seg12:0x5bbc-0x5c8a, seg12:0x5ec4-0x5ef8). The only readers of the marks besides seg12:0x5636 are the pool-8 mover's erase pass (seg12:0x6416-0x644a). A mark within 1000 cells of a FAN gets v += (d⃗·F)/d with d⃗ = mark − FAN (seg8:0x285a's first point is the mark, as in the object push), d = max(d, 40) and F = s·((1000 − d)²/(50000·(12 − min(L, 10))) + 1) (seg12:0x5dc3-0x5ec0). [BYTES seg12:0x5bbc-0x5ef8]


### 3.9 The special places, seg9:0x4896

seg9:0x4896 is near (`push cs; call`) from seg9:0x1664 only, inside the placement seg9:0x10d4 after the gate posts and before the hazard records; it runs when DGROUP:0x94b0 ≠ 0 and DGROUP:0x9320 ≠ 6 [BYTES seg9:0x1655-0x1664]. It takes no arguments, keeps a 0x188-byte frame and ends with `retf` at seg9:0x5bdd [BYTES seg9:0x48a0 seg9:0x5bdd]. The generator zeroes DGROUP:0x9344 at its start (seg9:0x3231), so the routine starts with DGROUP:0x9344 = 0 [BYTES seg9:0x3231]. A process's first wave always reads a filled class table, because every state-1 request refills it at seg10:0xb4 after the first load and seg9:0x4896 runs only in the placement after the counting load (seg9:0x5d3c, seg9:0x5e5d) [BYTES seg10:0xa7-0xb4 seg9:0x5d3c seg9:0x5e5d]. [OPEN] seg9:0x6624 has five callers in seg17 (seg17:0x4c7, 0x507 in seg17:0x3b2; seg17:0x651, 0xa80 in seg17:0x600; seg17:0x226c in seg17:0x20fa) that were not traced to a process's first placement; if one of them ran it, the first run's class picks would have come from the empty table and DGROUP:0x4ed4/0x4ed6 could be −1.

Notation: L = DGROUP:0x9334 (the level after the generator's changes), g = DGROUP:0x9318, Detail = DGROUP:0x9208, Complex = DGROUP:0x8ff8, 8W = DGROUP:0x5a0 << 3 and 8H = DGROUP:0x5a2 << 3 (16-bit; 25600 each). `/` truncates toward zero (16-bit `idiv`, or seg5:0x110 for 32-bit), `%` is the signed remainder (16-bit `idiv`, or seg5:0x1aa for 32-bit), `sar` is arithmetic, lo16() drops a high word. "Entry p" is the 16-byte place entry DGROUP:0x4f2c + 16p (7.3 of this section, below); "record k" the 0x70-byte pool-8 object; "pool-8 entry k" the 0x34-byte entry. The routine's `rand()` calls are the 15 far calls of seg5:0xdc at seg9:0x48c0, 0x496a, 0x4989, 0x49ab, 0x49ba, 0x4a06, 0x4a29, 0x4a6e, 0x4a84, 0x4b11, 0x4baa, 0x4c65, 0x4caf, 0x560d and 0x5824; its other callees (seg5:0x110 the 32-bit signed divide, seg5:0x1aa the 32-bit signed remainder, seg5:0x346 the 32-bit `sar` by cl, sin128 seg6:0x71b2, cos128 seg6:0x720c, the distance seg8:0x285a, GlobalUnlock, GlobalReAlloc, GlobalLock) draw none [BYTES seg9:0x4896-0x5bdd].

**The draws in order** (H = head, P = per place, C = per centre try, T = per gun second ring in the copy loop):

| Draw | Site | Modulus | When |
|---|---|---|---|
| H1 | seg9:0x48c0 | 3 | DGROUP:0x4ee0 ≠ 0 and class DGROUP:0x4ed4 moving (byte +2 = 0) |
| P1 | seg9:0x496a | 6 | every place (m = P1 + 3) |
| P2 | seg9:0x4989 | 20 | remaining budget > 15 (0 → m = 16) |
| P3 | seg9:0x49ab | 16 | every place (phase) |
| P4 | seg9:0x49ba | 75 | every place (radius) |
| P5 | seg9:0x4a06 | 2(L + 7) | every place (rate) |
| P6 | seg9:0x4a29 | 3 | L > 2 |
| P7 | seg9:0x4a6e | 3 | second-ring tests passed and m = 4 |
| P8 | seg9:0x4a84 | 2 | P7 < 2 |
| P9 | seg9:0x4b11 | raw, `test al, 1` | second-ring tests passed and m = 3 |
| P10 | seg9:0x4baa | 4 | m2 > 0 (the rate sign) |
| C1, C2 | seg9:0x4c65, 0x4caf | 32-bit span, x then y | every centre try |
| T1, T2 | seg9:0x560d, 0x5824 | L | a gun second ring, L ≥ 8 |

After the centre draws (C) the only later draws are T. [BYTES seg9:0x48c0 seg9:0x496a seg9:0x4989 seg9:0x49ab seg9:0x49ba seg9:0x4a06 seg9:0x4a29 seg9:0x4a6e seg9:0x4a84 seg9:0x4b11 seg9:0x4baa seg9:0x4c65 seg9:0x4caf seg9:0x560d seg9:0x5824]

#### The budget (seg9:0x48a6-0x4966)

```
int16 n = W933e;                                         // blocks
if (W4ee0 != 0) {
    if (classbyte(W4ed4, +2) != 0) n += W4ee0;           // stationary: no draw
    else if (rand() % 3 < 2)      n += W4ee0;            // draw H1, a moving class 0 only
}
if (W4ee2 != 0 && classbyte(W4ed6, +2) != 0) n += W4ee2; // never a draw; a moving class 1 never adds
for (p = 0; p < 10; ++p) place[p].first = place[p].end = 0;   // +4 ... +0xe are NOT cleared
pe = 0;                                                  // the entry counter
int16 f = L / 2 + 5;  if (f > 9) f = 9;                  // L/2: cwd; sub ax,dx; sar 1
n = lo16(f * n) / 9;                                     // 16-bit imul, CWD drops the high word, idiv 9
if (n == 0) goto trim;                                   // seg9:0x589b, no place
remaining = n;  for (q = 0; q < 5; ++q) m1[q] = m2[q] = 0;
W9344 = 0;  j = 0;
```
[BYTES seg9:0x48a6-0x4966]

#### One place per loop (seg9:0x496a-0x5047)

```
do {
    m = rand() % 6 + 3;                                  // P1
    m2 = 0;
    if (remaining > 15) if (rand() % 20 == 0) m = 16;    // P2, signed compare
    if (m == 7) m = 4;                                   // before the radius
    phase = rand() % 16;                                 // P3
    int16 t = ((rand() % 75) + 18*m + 120) << 3;         // P4; max (74 + 288 + 120)·8 = 3856
    int32 R1 = t, R2 = 0;  Rstar[q] = R1;  q = W9344;
    place[pe].radius = t;                                // entry +4: the UNSHRUNK R
    place[pe].rate = rand() % (2*(L + 7)) - L - 7;       // P5; 16-bit idiv
    if (L > 2) {                                         // signed compare
        r = rand() % 3;                                  // P6, only when L > 2
        if (r < 2 && remaining - m > 2 && Detail > 0
            && (Detail >= 2 || m < 3)                    // the 3 is P6's divisor left in cx: Detail >= 2 decides
            && Complex > 1) {
            if (m == 4) {
                if (rand() % 3 < 2) { m2 = 4; phase2 = phase + 2*(rand() % 2); R2 = (R1*14)/10; }   // P7, P8
                else                { m2 = 8; R2 = (R1*185)/100; phase2 = phase + 1; }
            }
            if (m == 3) { R1 = (R1*3)/4; m2 = 3; phase2 = (rand() & 1) ? phase : phase + 8; R2 = R1 + R1; }   // P9
            if (m == 5) { m2 = 5; phase2 = phase + 8; R1 = (R1*3)/5; if (R1 < 1200) R1 = 1200; R2 = (R1*223)/100; }
            if (m2 > 0) {
                place[pe+1].rate = (rand() % 4 == 1) ? -place[pe].rate : place[pe].rate;   // P10
                place[pe+1].radius = lo16(R2);
            }
        }
    }
    m1[q] = m;  m2[q] = m2;
    Rstar[q] = (R2 < R1) ? R1 : R2;                      // signed 32-bit, R1 after any shrink
    ... the centre, the members (below) ...
    remaining -= m2 + m;  ++W9344;
} while (W9344 < 5 && remaining > 2);
```
The first place is unconditional. All products are 32-bit (`imul ecx` / `idiv ecx`, signed). [BYTES seg9:0x496a-0x4c35 seg9:0x502f-0x5047]

- R lies in 8·(18m + 120) … 8·(18m + 194): 3 members 1392-1984, 4: 1536-2128, 5: 1680-2272, 6: 1824-2416, 8: 2112-2704, 16: 3264-3856; the rate lies in −L − 7 … L + 6 (1/8 degree per second frame). [BYTES seg9:0x49ba-0x4a1e]
- A second ring needs L > 2, P6 < 2, remaining − m > 2, **Detail ≥ 2** (at Detail 1 the code compares m with cx, which still holds P6's divisor 3, and m ≥ 3 always), Complex > 1 and m ∈ {3, 4, 5}; any other m passes the tests and gets none [BYTES seg9:0x4a2e seg9:0x4a50-0x4a64 seg9:0x4a67 seg9:0x4ae6 seg9:0x4b38 seg9:0x4ba3]. A level ≥ 3 wave draws P6 for every place whether or not a ring follows.
- The radii: m = 4 gives 4 inner and 4 outer at 1.4R, or 4 + 8 at 1.85R; m = 3 gives 3 at 3R/4 and 3 at 2·(3R/4); m = 5 gives 5 at R' = max(3R/5, 1200) and 5 at 2.23R'. Entry +4 of the first ring keeps the unshrunk R for m = 3 and 5 while its members are placed at the shrunk R1 [BYTES seg9:0x4a00 seg9:0x4b06 seg9:0x4b86 seg9:0x4be1 seg9:0x4e57].
- The index `pe` is the table entry index, not the place number: a place with a second ring takes two entries, the second with the same centre [BYTES seg9:0x4ef4 seg9:0x4f0e].

#### The centre (seg9:0x4c39-0x4db7)

```
do {
    int32 span = (int32)(int16)(W5a0 << 3) - 2*Rstar[q];
    cx = lo16((int32)rand() % span) + lo16(Rstar[q]);    // C1, seg5:0x1aa
    DG_240c = (int32)cx;                                 // dword
    span = (int32)(int16)(W5a2 << 3) - 2*Rstar[q];
    cy = lo16((int32)rand() % span) + lo16(Rstar[q]);    // C2
    DG_2410 = (int32)cy;
    ok = 1;
    for (i = 0; i < g; ++i)                              // the gates' odd pool-12 records 2i + 1
        if ((int32)dist(centre, rec12[2i+1].xy) < (Rstar[q] sar 3) + 200) ok = 0;
    for (i = 0; i < q; ++i)                              // earlier places
        if ((int32)dist(centre, centre[i]) < ((Rstar[i] + Rstar[q]) sar 3) + 200) ok = 0;
} while (!ok);                                           // no bound on the tries
```
dist = seg8:0x285a in 1/8-unit cells; both compares are signed 32-bit (a try fails when d < limit); both loops run to the end. The centre lies in [R*, 25600 − R*) on each axis. The gate test reads record 2i + 1 (`es:[bx + 0xe0·i + 0x74]`), the hazard placement's gate test the even record 2i. Each try overwrites the dwords DGROUP:0x240c/0x2410 (the view origin's sign-extended copies that seg8:0x29ea reads and seg8:0x0 rewrites every wave frame), so after the routine they hold the last place's centre. Nothing projects between seg9:0x4896 and the wave start (seg8:0x29ea's callers in seg9 are in seg9:0x2012, which runs only in a race, while seg9:0x4896 runs only outside one; seg14 and seg17 have no call; seg10:0x754a projects only for modes 1 … 3 and the briefing plays mode 4 or the unpositioned seg10:0x744c), and seg9:0x60bc calls seg8:0x0 at seg9:0x633a for the player before any reader, so that centre is a dead value in a normal wave: a port keeps the copies as the view's own ([world.md](world.md#view)). At the briefing (`B0`) the copies hold the centre try of the placement ([ORACLE setup-0001]). [BYTES seg9:0x4c39-0x4db7 seg9:0x4c80-0x4c85 seg9:0x4cca-0x4ccf seg9:0x4d0e-0x4d18 seg9:0x172f-0x1738 seg5:0x1aa seg5:0x346]

#### The members (seg9:0x4dbb-0x5047)

```
for (i = 0; i < m; ++i) put(i, m, phase, R1);
place[pe].cx = cx; place[pe].cy = cy; ++pe;
if (m2 > 0) { place[pe].cx = cx; place[pe].cy = cy; ++pe; }
for (i = 0; i < m2; ++i) put(i, m2, phase2, R2);
put(i, mm, ph, int32 RR):
    int16 a = lo16((int32)(360*i) / (int32)mm) + 22*ph;  // a < 866
    int16 s = sin128(a), c = cos128(a);                  // table DGROUP:0xf00; a may exceed 360
    int16 y = lo16(((int32)s * RR) / 128) + cy;
    int16 x = lo16(((int32)c * RR) / 128) + cx;
    ang[j] = a % 360;
    if (y > 8H) y -= 8H; else if (y < 0) y += 8H;        // y first, one step; 8H itself stays
    if (x > 8W) x -= 8W; else if (x < 0) x += 8W;
    memx[j] = x; memy[j] = y; ++j;                       // j counts over all places, never reset
```
The immediates 0x168 at seg9:0x4e23, 0x4eb4, 0x4f7a, 0x500b are 360 (not the string "SmWnd" the listing annotates). [BYTES seg9:0x4dbb-0x5047]

#### Which source fills which ring (seg9:0x504b-0x5204)

```
state = 1; c = 0; takenB = 0; takenG[0] = takenG[1] = 0;
for (q = 0; q < 5; ++q) src1[q] = src2[q] = 10;          // 10 = none
if (W933e != 0) {                                        // blocks first
    do {
        src1[c] = 0; state = 2; takenB += m1[c];
        if (takenB < W933e) { if (m2[c] > 0) { takenB += m2[c]; src2[c] = 0; } ++c; state = 1; }
    } while (takenB < W933e && c < W9344);
}
if (takenB < W933e) takenB = W933e;
for (k = 0; k < 2; ++k) {                                // gun classes W4ee0[k]; the stationary byte is not looked at
    if (W4ee0[k] == 0) continue;
    if (state == 2) { if (m2[c] > 0) { takenG[k] = m2[c]; src2[c] = k + 1; } ++c; state = 1; }   // the pending second ring
    while (takenG[k] < W4ee0[k] && c < W9344) {
        state = 2; src1[c] = k + 1; takenG[k] += m1[c];
        if (takenG[k] >= W4ee0[k]) break;
        if (m2[c] > 0) { takenG[k] += m2[c]; src2[c] = k + 1; }
        state = 1; ++c;
    }
    if (takenG[k] < W4ee0[k]) takenG[k] = W4ee0[k];
}
```
A source always takes a whole ring; the excess raises the count. A second ring can be left without a source (src2 = 10) only when the last source ran out on the first ring of the last place and no later source has a count. [BYTES seg9:0x504b-0x5204 seg9:0x50a9-0x50d0 seg9:0x5199-0x51c2]

#### Raises and the pool's growth (seg9:0x5206-0x52fc)

```
total = 2g + takenG[1] + takenG[0] + takenB;             // 16-bit
if (takenB > W933e) { dir[+0xa2] = lo8(takenB); W933e = takenB; dir[+0xa5] = lo8(takenB); }   // W4ee4 is NOT changed
for (k = 0; k < 2; ++k)
    if (takenG[k] > W4ee0[k]) {
        W4ee0[k] = takenG[k];  dir[+0xa7 + k] = lo8(takenG[k]);
        dir[+0xa4] = lo8(takenG[1]) + lo8(takenG[0]);    // 8-bit add
        W9342 = (int8)dir[+0xa4];                        // CBW
    }
if (total > W92fc) {                                     // signed
    W9416 = W92fc = total;  GlobalUnlock(W9110);
    W9110 = GlobalReAlloc(W9110, (int32)max(total, 1) * 0x70, 0x42);    // MOVEABLE | ZEROINIT
    DG_1e18 = GlobalLock(W9110);
}
```
dir[] is the current directory record at far DGROUP:0x69f4 + 0x297·DGROUP:0x94a2. Old records keep every byte, new records are zero. Because DGROUP:0x4ee4 stays, the placement's split gives the raised blocks class DGROUP:0x4eea (3.2 step 5); a revisit restores DGROUP:0x4ee4 from directory byte +0xa5, the raised count, so all blocks then take DGROUP:0x4ee8. [BYTES seg9:0x5206-0x52fc seg9:0x4456-0x446f seg9:0x1902-0x1939]

#### Copying the members and filling the entries (seg9:0x5300-0x5866)

```
j = 0; rb = 0; r0 = 0; r1 = 0; pe = 0;
for (q = 0; q < W9344; ++q) {
    if (src1[q] == 0) ring(BLOCK, m1[q], type = 0);
    if (src2[q] == 0) ring(BLOCK, m2[q], type = 2);
    if (src1[q] == 1) ring(G0, m1[q], type = gunFirst(q));
    if (src2[q] == 1) ring(G0, m2[q], type = gunSecond());      // seg9:0x560d
    if (src1[q] == 2) ring(G1, m1[q], type = gunFirst(q));
    if (src2[q] == 2) ring(G1, m2[q], type = gunSecond());      // seg9:0x5824
}
ring(src, mm, type):
    base = src == BLOCK ? 2g + rb : src == G0 ? 2g + r0 + W933e : 2g + r1 + W933e + W4ee0;
    place[pe].first = base;
    for (i = 0; i < mm; ++i) {
        k = the base re-read with the cursor;
        rec8[k].x (+4) = memx[j];  rec8[k].y (+6) = memy[j];  ent8[k].+0x2e = ang[j] << 3;  ++j;
        if (src == BLOCK) ++rb; else ++r0;               // class 1 increments r0, never r1
    }
    place[pe].end = base recomputed;                     // class 1: = first
    place[pe].type = type;  place[pe].icon (+6) = q;  ++pe;
gunFirst(q): (m2[q] != 0 && L < 7) ? 1 : (L < 2 ? 2 : 0);
gunSecond(): L >= 8 ? (rand() % L < 4 ? 2 : 0) : 2;     // T1/T2, 16-bit idiv by DGROUP:0x9334
```
- **The class-1 cursor never advances.** Both class-1 loops read [bp−0x174] for the record but increment [bp−0x176] (seg9:0x56d7, 0x57e9). A class-1 ring's entry has first = end = 2g + DGROUP:0x933e + DGROUP:0x4ee0 (an empty range) and every member writes x, y and +0x2e of that one record (the last member wins). The formation mover moves nobody for that entry; the placement finds no member in it and gives the class-1 records random positions (avoiding the place's circle); the entry's centre still gets an icon (below) and enters the score word as 2·(0 + 5). The extra r0 increments are harmless: no class-0 ring is copied after a class-1 ring. A moving class 1 that never entered the budget still takes rings. [BYTES seg9:0x565f seg9:0x56d7 seg9:0x56ef seg9:0x57e9 seg9:0x5801 seg9:0x16ae-0x16b8]
- Members keep the generation order (place by place, first ring then second ring); a ring without a source is always the very last, so j never skips. Nothing else is written to a member (no `fixed`, no velocity: the placement sets `fixed`, the formation mover the velocity). An entry gets +0 first, +2 end, +4 radius, +6 = q, +8 type, +0xa/+0xc centre, +0xe rate. The generation-time numbering of +4, +0xa, +0xc, +0xe and the copy-time numbering of +0, +2, +6, +8 agree because unassigned rings exist only after every count is met. [BYTES seg9:0x5300-0x5314 seg9:0x5390 seg9:0x5442 seg9:0x5504-0x553d seg9:0x5606-0x5632 seg9:0x570b-0x5744 seg9:0x581d-0x5849 seg9:0x5396 seg9:0x5448 seg9:0x5543 seg9:0x5638 seg9:0x574a seg9:0x584f]
- Types: blocks 0 (first ring) and 2 (second ring) at every level; a gun first ring 1 when its place has a second ring (m2 ≠ 0, L ≥ 3) and L < 7, else 2 when L < 2, else 0; a gun second ring 2 below level 8 and from level 8 one draw: `rand()` % L < 4 → 2, else 0.

#### The trim and the cap (seg9:0x589b-0x5ad5)

```
trim:                                                    // also the n == 0 path
for (;;) {
    t = 2g;  for (q = 0; q < W9344; ++q) t += m2[q] + m1[q];
    if (t <= 40) break;
    N = W9344;  --pe;                                    // the first ring's entry
    switch (src1[N-1]) { 0: dir[+0xa2] -= lo8(m1), dir[+0xa5] -= lo8(m1);
                         1, 2: dir[+0xa4] -= lo8(m1), and dir[+0xa7] (1) or dir[+0xa8] (2) -= lo8(m1); }
    if (m2[N-1] != 0) { --pe; same switch on src2[N-1] (10: nothing) }      // also when src2 == 10: no entry was made
    --W9344;
}
if (W92fc > 40) {                                        // the cap
    ex = W92fc - 40;
    if (ex < W9342) {
        W9342 -= ex;  dir[+0xa4] = lo8(W9342);
        if (ex < W4ee2) { W4ee2 -= ex; dir[+0xa8] = lo8(W4ee2); }
        else            { W4ee0 -= ex; dir[+0xa7] = lo8(W4ee0); }        // can go negative
    } else {
        W4ee4 -= ex;  dir[+0xa5] = lo8(W4ee4);           // can go negative
        W933e -= ex;  dir[+0xa2] = lo8(W933e);           // can go negative
    }
    W9416 = W92fc = 40;                                  // no GlobalReAlloc
}
```
- The trim changes only directory bytes and the entry count: the dropped places' records keep their ring positions in memory and the placement treats them as free hazards (+0x32 = −1, a random position, redrawn until at least 150 cells from every gate's even pool-12 record, (entry +4 sar 3) + 200 cells from every counted centre and 80 cells from every earlier record). On a revisit the directory holds fewer records of that source, so later records shift down onto other records' saved positions, damage and angles.
- A dropped place whose second ring had no source still takes two entries off: the previous place loses its last entry from the count; the placement then gives that entry's records +0x32 = −1, the mover skips them and the icon loop counts one place fewer.
- The cap reads the allocated count DGROUP:0x92fc (equal to DGROUP:0x9416 here). When 0 < DGROUP:0x4ee2 ≤ ex the guns branch takes the whole excess from DGROUP:0x4ee0, which goes negative when ex > DGROUP:0x4ee0; the blocks branch (ex ≥ DGROUP:0x9342, e.g. 2g = 8, 35 blocks, 35 guns) can make DGROUP:0x4ee4 and DGROUP:0x933e negative. The phase gates of the briefing test ≠ 0, so a negative count still shows a page.
- **After seg9:0x4896 pool 8 holds at most 40 records in every new-directory wave outside a race**, on the n = 0 path too: the load's cap of 80 (seg9:0x2571) matters only for races and revisits. Place ranges can end past 40 after the cap; the formation mover still writes those records (3.4). hazards-0002's largest pool 8 was 36 (`rv4`, with 4 gate posts) [ORACLE hazards-0002].
[BYTES seg9:0x589b-0x5ad5 seg9:0x58d4 seg9:0x5984 seg9:0x5875 seg9:0x16f5-0x17e7 seg9:0x1655-0x1664 seg9:0x493a seg9:0x2571]

#### The save (seg9:0x5ad8-0x5bd2)

For all 10 entries p (not only the counted ones): dir[+0x232 + p] = lo8(first), [+0x23c + p] = lo8(end), [+0x246 + p] = lo8(radius / 80) (16-bit signed idiv by 0x50), [+0x250 + p] = lo8(+6), [+0x25a + p] = lo8(type), words [+0x26f + 4p] = cx and [+0x271 + 4p] = cy, [+0x265 + p] = lo8(rate). Then dir[+0x264] = lo8(pe) and DGROUP:0x9344 = pe, the entry count after the trim [BYTES seg9:0x5ad8-0x5bd2]. The head clears only +0/+2 of the entries, so entries ≥ pe keep +4 … +0xe from an earlier wave (or a revisit's restore of another directory) and the save writes them into the directory bytes +0x246 … +0x26e. The radius loses precision on a round trip: 80·(R/80) toward zero [BYTES seg9:0x48f1-0x4911 seg9:0x4607-0x4611].

#### The revisit (seg9:0x44ff-0x4680, in the generator; seg9:0x4896 does not run)

The restore runs when DGROUP:0x94b0 = 0 and DGROUP:0x94e = 0 (seg9:0x3ef6).
- Counts: DGROUP:0x933a + 2c = sext8(+0xa0 + c), c < 5; for k < 2: DGROUP:0x4ee0[k] = sext8(+0xa7 + k), DGROUP:0x4ee8[k] = sext8(+0xa9 + k), DGROUP:0x4ee4[k] = sext8(+0xa5 + k), DGROUP:0x4ed4[k] = sext8(+0xab + k) [BYTES seg9:0x44ff-0x4585].
- **The stale-count guard.** For each p < 10, when the zero-extended byte +0x232 + p is greater than DGROUP:0x92fc (a signed compare), the bytes +0x23c + p and then +0x232 + p become 0 in the record, for good (the record is saved with the game). DGROUP:0x92fc is written by the load at seg9:0x252c-0x257e, after the generator (seg9:0x2495), so the guard sees the previous load's pool-8 count: after a wave whose pool 8 was smaller than a place's first index (any hazard-free wave has 2g records), a revisit empties that place. Before the first load of a process the count word is 0 (BSS; the start-up allocation seg6:0x1b62 locks ten-record blocks but its writers are only seg9:0x24d3-0x257e, seg14:0xa33, seg12:0x2e28, seg7:0x52c7, seg7:0x575c, seg13:0x48 and seg9:0x4896), so a game restored right after start-up whose first wave revisits a directory empties every place of that directory (all first bytes are ≥ 2g ≥ 2 > 0). Only the first byte is tested; the end byte is not. [BYTES seg9:0x45a3-0x45ce seg9:0x2495 seg9:0x2520-0x257e seg6:0x1b62-0x1bc8 seg9:0x24d3-0x257e]
- Entries: first = sext8(+0x232 + p), end = sext8(+0x23c + p), radius = 80·sext8(+0x246 + p) (`mov al, 0x50; imul byte`), +6 = sext8(+0x250 + p), +8 = sext8(+0x25a + p), the centre dword = +0x26f + 4p, rate = sext8(+0x265 + p); DGROUP:0x9344 = sext8(+0x264), DGROUP:0x9318 = sext8(+0xad) [BYTES seg9:0x45d3-0x4680]. A revisit's radii are R rounded down to a multiple of 80, the rates and types are kept and the entry count is the trimmed one. [ORACLE hazards-0002] (`rv1` 1856 → 1840 and 2120 → 2080, `rv4` 2536 → 2480; unchanged on the next revisit).
- The placement then takes per record k: damage = word +0xae + 2k, entry +0x2e = word +0xfe + 2k, (x, y) = dword +4k, entry +0x32 = the last p with first ≤ k < end, else −1; no position or FAN draws; the three tail draws stay (3.2) [BYTES seg9:0x1813-0x1866 seg9:0x1e12-0x1e4d]. Words +0xae + 2k (the damage, negated for weapon −3) and +0xfe + 2k (entry +0x2e, the member's angle at that moment) are written for every k < DGROUP:0x9416 by the wave end seg9:0x2828 (only when DGROUP:0x91f8 > 0) and by seg6:0x99b6 (caller seg10:0x863d), so the rings resume at the angles they had then; neither writes dword +4k [BYTES seg9:0x314c-0x31c8 seg6:0x9dd3-0x9e4f seg9:0x2b14-0x2b19].
- **The corner shift.** The only writer of directory dword +4k is the placement's tail loop seg9:0x1fc7-0x1ff9, which stores record k's current x and y after the per-record loop for k < DGROUP:0x9416 (a scan of every `imul …, 0x297` site with a `shl …, 2` index and an `es:` store finds only it and the place-centre stores of seg9:0x5b7b). The per-record loop shifts x and y by −(extent/2) (`cwd; and dx, 1; add; sar 1`, toward zero) for every record whose class word (entry +0x30) is not 3 or 4, with no new-directory test (seg9:0x1d48-0x1d8c), and a revisit reads (x, y) back from dword +4k, so the shift applies to the already shifted value: **every revisit moves each non-race hazard by −extent/2 on both axes** (−136 units for extent 272, −104 for a gun turret's 208), with no wrap. A moving gun class restarts from its last placement point, not from where it was when the player left. Place members are moved back onto their ring by the formation mover at its first call, but the placement's shift moves them first (their own +4/+6 are kept at seg9:0x16d9 → seg9:0x1801 and then shifted). [BYTES seg9:0x1813-0x1829 seg9:0x1868-0x187a seg9:0x1d48-0x1d8c seg9:0x1fc7-0x1ff9 seg9:0x16d9 seg9:0x1801-0x1811] [ORACLE hazards-0002] (`rv1`: 26 of 30 records dx = dy = −136 against B0, the 4 others gate posts; `rv2` 21 of 23; `rv4` 31 of 36 with a gun turret at (−104, −104); again −136 from the first to the second revisit; the directory's position dwords carry the same).
- **A restore in a fresh start** keeps the counts, class picks and kinds but the places' `first` and `end` words come back 0 and no member moves (0 of 23 records moved between the wave's first frame and 5 s later in `rs2`, 13 of 23 in `sv_1`, the same wave before the save) [ORACLE hazards-0002]. A same-session revisit keeps `first` and `end` (the table was not cleared) and its ring turns. This is the stale-count guard at work: DGROUP:0x92fc is 0 before the first load of a process, so every first byte of the directory (all ≥ 2g > 0) is zeroed together with its end byte; the three entries' words 2, 6, 9 and 15 became 0 in `rs2` [ORACLE hazards-0002].
- **The icons.** The placement's loop seg9:0x1e59-0x1ef2 moves icon n to (cx − 128, cy − 128), `fixed` 1, vx = vy = 0, and adds 2·(end − first + 5) to DGROUP:0x992, for entry 0 always and for entry e > 0 only when its centre x and y both differ from the previous entry's (so a ring pair counts once); a class-1 ring (first = end) adds 10. The fire permission (3.5) tests the icon numbered by entry +6 = q; the two agree unless two consecutive places share a centre coordinate (then a place gets no icon and the later ones shift by one). [BYTES seg9:0x1e59-0x1ef2 seg12:0x6f01 seg9:0x1ed5-0x1ee5]

#### The level (as far as it changes the places)

DGROUP:0x9334 is as the generator leaves it (seg9:0x484c from the rating, globals.md; for a level ≥ 1 new directory one of five recipes `rand()` % 5 at seg9:0x3821: 0 none, 1 L −= 1 or L = max(L − 2, 1) when T > 35, 2 L −= 1 on an even draw, 3 L += 6, 4 L += 1, then the opponent steps seg9:0x3cff and seg9:0x3d1d can add 1 each; the level-0 fall-back sets L = 1) [BYTES seg9:0x37b6 seg9:0x3821-0x3847 seg9:0x384a-0x388b seg9:0x38c2-0x38fc seg9:0x399f-0x39b6 seg9:0x39be-0x39f1 seg9:0x3cff seg9:0x3d1d]. Through L the places change in four ways: the budget factor min(L/2 + 5, 9)/9, the rate range, second rings from L ≥ 3 and the gun types (thresholds 2, 7, 8 and the T draws from L ≥ 8). Nothing in seg9:0x4896 reads DGROUP:0x990 or the seen bytes DGROUP:0x1822 + c; they act through the generator's picks (1.1).

#### Faults of the routine that a port keeps or decides (ADR 0016)

- **The members' stack room.** Members j ≥ 40 overrun the frame: x/y slots [bp + 4j − 0x110] for j = 40 … 44 are the centres of places 0 … 4 (member 44 is place 4's own centre, so later members of that place use the overwritten centre); the angle slots [bp + 2j − 0x5c] for j = 41, 42 are the sin/cos temporaries, 43 and 44 unknown locals, j = 45 the saved DS (popped at seg9:0x5bda as a selector), 46 the saved BP, 47 and 48 the far return address; x/y reach them at j ≥ 67. Reachable when the places hold 41 or more members (a budget around 38 and more, with Complex 4 and many blocks, or 16-member rings); the trim to 40 comes after the damage. [BYTES seg9:0x4e83 seg9:0x4eac seg9:0x4ec0 seg9:0x4fda seg9:0x5003 seg9:0x5017 seg9:0x4c76 seg9:0x4cc0 seg9:0x5bd7-0x5bdd]
- **The unbounded centre retry.** Five places with large R* (m = 16 or 8-member outer rings, R* up to 3936) can leave no centre that clears every gate and every earlier place, and the loop never ends. [BYTES seg9:0x4c3f-0x4db7]
- **Side-table entries past 80.** The copy loops store entry +0x2e at DGROUP:0x3d7e + 0x34k; k ≥ 80 writes into the class table DGROUP:0x4d90 (k = 80 → row 2, bytes +6/+7). Reachable only after the stack fault (about 72 members). [BYTES seg9:0x535c seg9:0x540e seg9:0x54cc seg9:0x55ce seg9:0x56cf seg9:0x57e1]
- **Ranges past the in-use count.** After the cap the mover writes x, y, vx, vy of records ≥ 40, which lie inside the unshrunk block; nothing else reads them. [BYTES seg12:0x7064-0x7076 seg9:0x5a32-0x5ad5]
- **A saved entry count above 10** (only a damaged saved game): the placement, the mover and the fire permission read entries past DGROUP:0x4fcb (DGROUP:0x4fcc is the briefing's resource pointer). [BYTES seg9:0x4671-0x4677]
- **GlobalReAlloc failure** (seg9:0x52eb) makes every later pool-8 access fault. [BYTES seg9:0x52eb]
- **The oracle.** hazards-0002 dumped 39 first waves (34 with hazards): 1 place in 21 waves, 2 in 9, 3 in 3; the place entries' types 0 and 2, R 1408 … 2632, rates −7 … 6 (never 0), members 3, 4, 5, 6 and 8 (0 in 3 entries); every wave read L = 0, so a second ring (L > 2) and the classes 6, 9 and 12 (level bytes 6, 6, 7, out of reach of the pick score at level 0) were not met [ORACLE hazards-0002] [OPEN]. The ring fits of hazards-0001 (`h4` place 0: 5 members 576 apart, radius about 1924; place 1: 6 members 480 apart, about 2250; `h5` 8 members 360 apart, about 2290; `h1` 4 blocks 720 apart, `h2` 8 blocks 360 apart) lie in the ranges above [ORACLE hazards-0001]. The members' distance from the centre stays between R − 14 and R + 44 during the motion, the position changes every 41 ms (101 ms at rate −2), the turn is 2.5 degrees per second per rate unit and the angle word +0x2e changes by 20 units per second per rate unit modulo 2880 [ORACLE hazards-0002] (consistent with 3.4).

Dumps taken after the generator and the placement have run (the snapshot `B0`, 0.2 s after the last draw of DGROUP:0x144c, equal to `B1`) are the ones to compare with; the snapshot `P`, taken while the placement still draws, is not. [ORACLE hazards-0002]

#### The place entry DGROUP:0x4f2c + 16p: every word with its writers and readers

| Off | Address | Meaning | Writers | Readers |
|---|---|---|---|---|
| +0 | DGROUP:0x4f2c | first record | seg9:0x4904 (clear), 0x53c1, 0x5477, 0x5579, 0x5672, 0x5784, 0x588e; revisit seg9:0x45f6 | placement seg9:0x16ae, 0x1847, 0x1dab, 0x1edc; mover seg12:0x7243; save seg9:0x5ae5 |
| +2 | DGROUP:0x4f2e | one past the last record | seg9:0x4900 (clear), 0x538c, 0x543e, 0x5500, 0x5602, 0x5707, 0x5819; revisit seg9:0x4603 | seg9:0x16b4, 0x184d, 0x1db1, 0x1ed8; seg12:0x706d; seg9:0x5b04 |
| +4 | DGROUP:0x4f30 | radius R (units) | seg9:0x4a00 (first ring, unshrunk), seg9:0x4be1 (as DGROUP:0x4f40 + 16p: R2); revisit seg9:0x4611 (80·byte) | placement exclusion seg9:0x1781; pilots seg11:0x5db9; mover seg12:0x713e, 0x719c, 0x71c6, 0x71f0; save seg9:0x5b20 |
| +6 | DGROUP:0x4f32 | place index q (the icon to test) | seg9:0x539a, 0x544c, 0x554e, 0x5643, 0x5755, 0x585a; revisit seg9:0x461e | fire permission seg12:0x6f01; save seg9:0x5b3e |
| +8 | DGROUP:0x4f34 | type 0, 1, 2 | seg9:0x5390, 0x5442, 0x5518, 0x552e, 0x553d, 0x5623, 0x5632, 0x571f, 0x5735, 0x5744, 0x583a, 0x5849; revisit seg9:0x462b | seg12:0x6f6a, 0x6fc6, 0x6fcd, 0x6fe8; save seg9:0x5b57 |
| +0xa | DGROUP:0x4f36 | centre x | seg9:0x4eec, 0x4f06; revisit seg9:0x4641 (dword) | placement seg9:0x1772 (dword), icon loop seg9:0x1e70 (and 0x1e74 as DGROUP:0x4f26 + 16p, the previous entry's), 0x1eb9; pilots seg11:0x5daa (dword); seg12:0x6f35, 0x7181; save seg9:0x5b70 |
| +0xc | DGROUP:0x4f38 | centre y | seg9:0x4ef0, 0x4f0a; revisit seg9:0x4641 | seg9:0x1e7a (and 0x1e7e), 0x1ec5; seg12:0x6f31, 0x71af; save seg9:0x5b74 |
| +0xe | DGROUP:0x4f3a | rate (1/8 degree per second frame) | seg9:0x4a1e, seg9:0x4bd2 (as DGROUP:0x4f4a + 16p: ±rate of the second ring); revisit seg9:0x4654 | mover seg12:0x7079, 0x71ca, 0x71e9; save seg9:0x5b93; seg9:0x4bbf/0x4bce (copy) |

The table is 10 entries × 16 bytes = 0xa0, DGROUP:0x4f2c … DGROUP:0x4fcb; the pool-8 side table DGROUP:0x3d50 + 0x34·k (k < 80) ends at DGROUP:0x4d8f just below the class table DGROUP:0x4d90. [BYTES seg9:0x4904 seg9:0x4900 seg9:0x4a00 seg9:0x4be1]


### 3.10 The images: seg10:0x18b0 and its cache

seg10:0x18b0(B, A, sel, fan, cls) is far cdecl (`retf`, callers `add sp, 0xa`): B = [bp+6] (entry +0x22, DGROUP:0x3d72, the base graphic, −1 none), A = [bp+8] (entry +0x20, DGROUP:0x3d70, the turning graphic), sel = [bp+0xa] (entry +0x2a, class byte +1 sign-extended), fan = [bp+0xc] (1 when class byte +3 = 0xff), cls = [bp+0xe] (entry +0x30). Both callers push in this order: the placement at seg9:0x1c18-0x1c27 and the rescale at seg10:0x9ea5-0x9eb4. The result goes to entry +0x1e (DGROUP:0x3d6e) at seg9:0x1cb3 and seg10:0x9f33, the only two writers of that word; the readers are seg7:0x2e66, seg12:0x6296, seg13:0x5d52 and seg17:0x1bf2. It draws no `rand()`, plays no sound and reads no Size word (DGROUP:0x9156): **the build is always at the Size-1 geometry**, and seg10:0x6308(slot, 1, 1, 1) at the end scales the finished sheet to the current Size. At Size 2 a hazard is therefore the doubled 1x picture, unlike a ship, which renders at 2x. [BYTES seg10:0x18b0-0x1dd7 seg9:0x1c18-0x1c32 seg10:0x9ea5-0x9ebf seg9:0x1cb3 seg10:0x9f33 seg9:0x1b4a-0x1b62 seg10:0x9e89-0x9e9c]

#### The graphics and the classes

IGRAPHIC.DLL type #4000, all single-frame square 4-bpp DIBs with a 16-entry colour table (index 15 = 000000 in each): 610 17 × 17 (grey ball B), 620 13 × 13 (turret barrel A), 630 22 × 22 (orange ball B), 640 17 × 17 (cone/nozzle pointing up A), 700 22 × 22 (blue ball B, the shape of 630 in a blue table; 5 of the 280 bytes of pixel data differ from 630), 850 31 × 31 (the FAN, three arms, A). [BYTES IGRAPHIC.DLL 4000 610] [BYTES IGRAPHIC.DLL 4000 620] [BYTES IGRAPHIC.DLL 4000 630] [BYTES IGRAPHIC.DLL 4000 640] [BYTES IGRAPHIC.DLL 4000 700] [BYTES IGRAPHIC.DLL 4000 850]

| Class | Name | A | B | sel | scheme | fan | wA | wB | side | build gap | sheet W × H | stored +8/+9 | extent |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 5 | GUN TURRET | 620 | 610 | 3 | 12 | 0 | 13 | 17 | 25 | 5 | 485 × 35 | 26/4 | 208 |
| 6 | MINE LAYER | 640 | 610 | 3 | 12 | 0 | 17 | 17 | 33 | 5 | 613 × 43 | 34/4 | 272 |
| 7 | MISSILE LAUNCHER | 640 | 610 | 2 | 12 | 0 | 17 | 17 | 33 | 5 | 613 × 43 | 34/4 | 272 |
| 8 | FLAME THROWER | 640 | 630 | 2 | 12 | 0 | 17 | 22 | 33 | 5 | 613 × 43 | 34/4 | 272 |
| 9 | FAN | 850 | −1 | 3 | 12 | 1 | 31 | 0 | 31 | 5 | 581 × 41 | 32/4 | 256 |
| 10 | SNOW BLOWER | 640 | 700 | 1 | 9 | 0 | 17 | 22 | 33 | 5 | 613 × 43 | 34/4 | 272 |
| 11 | DOUGHNUT LAUNCHER | 640 | 610 | 4 | 15 | 0 | 17 | 17 | 33 | 5 | 613 × 43 | 34/4 | 272 |
| 12 | BATTERY LAUNCHER | 640 | 700 | 2 | 12 | 0 | 17 | 22 | 33 | 5 | 613 × 43 | 34/4 | 272 |

The eight keys (A, B, sel) are all different, so each class has its own slot. wA and wB are ISPACE ordinal 5 (the height of the last ordinal-1 bitmap) after the loads. The extent is the placement's value sext(byte +8) << 3 (unscaled); the oracle reads 272 for the snow blower and doughnut launcher records [ORACLE hazards-0001]. Only the FAN has no B; the B loop is not gated by the fan flag. Scheme 9 and 15 recolour A's 4-bpp table through ISPACE.DLL seg5:0x26a2 (the ship renderer's rows; the port's `scheme_ramp_id` gives ramp 0 for 9 and 3 for 15); 12 keeps A's own colours and classes them with seg5:0x66ea. The oracle's snow blower shows a blue A [ORACLE hazards-0001]; the doughnut launcher's scheme-15 colours were not compared with a port picture [OPEN]. [BYTES seg10:0x2ffa-0x3208 seg10:0x19cd-0x19e5 seg10:0x301f seg10:0x3053-0x305c seg10:0x3079 seg10:0x3090 seg10:0x30c4-0x30ca seg10:0x3186-0x31c8]

#### The cache

```
free = 0
for s = 0x17 .. 0x1b:                                   // 16-bit signed compares
    if DC[s] == 0: free = s                             // the LAST free slot wins
    if key_B[s] == B and key_A[s] == A and key_sel[s] == sel: return s   // even when DC[s] == 0
if free == 0 or free >= 0x1c: return 1                  // no free slot: slot 1, no keys, no build
key_B[free] = B ; key_A[free] = A ; key_sel[free] = sel
```
key_A[s] = DGROUP:0x381a + 6s, key_B[s] = DGROUP:0x381c + 6s, key_sel[s] = DGROUP:0x381e + 6s (s = 0x17 … 0x1b are DGROUP:0x38a4 … 0x38c1); DC[s] = DGROUP:0x39e8 + 2s, BMP[s] = DGROUP:0x3ad0 + 2s, OLD[s] = DGROUP:0x3974 + 2s, PAL[s] = DGROUP:0x3a5c + 2s. A hit skips everything below, including the class-byte stores. The first build of a placement takes slot 0x1b, the next 0x1a. The scratch slot 0x1c (DC DGROUP:0x3a20, BMP DGROUP:0x3b08, OLD DGROUP:0x39ac, PAL DGROUP:0x3a94) is named by no other code. [BYTES seg10:0x18bf-0x193a seg10:0x1a12-0x1a30 seg10:0x1d05 seg10:0x1d4e seg10:0x18cb-0x1908]

#### The build (cache miss, free slot s)

Every value is a signed 16-bit word; `/2` is `cwd; sub ax, dx; sar ax, 1` (toward zero); GDI calls are Pascal.
```
S1  [seg10:0x193e-0x1987]  if B != -1: hB = seg10:0x6c02(B, 3, -1) (ordinal 1, a plain load at depth >= 8);
        GetObject (result never read); dcB = CreateCompatibleDC(DGROUP:0x13dc); SelectObject(dcB, hB);
        wB = seg10:0x86ca()  (ordinal 5)       else wB = 0, dcB = 0
S3  [seg10:0x1997-0x19e5]  selector = 1 if (DGROUP:0x90f4 == 1 and dword DGROUP:0x1e68 != 0 and DGROUP:0x931e == 1)
                                        or DGROUP:0x931e == 2, else 0;   scheme = 9 if sel == 1, 15 if sel == 4, else 12
S4  [seg10:0x19e9-0x1a0f]  seg10:0x6ee6(0x1c, A, far DGROUP:0x700 (""), 1, 100, sel, sel, 1, -1, scheme, scheme, 0, selector)
        (seg10:0x6ee6 frees slot 0x1c first if its DC is live; w2 = 100 >= 100 becomes 0 and no seg10:0x6308 follows;
         w6 = -1 becomes 0; ordinal 2 renders A as a 16-heading sheet, gap 0, N = 4 directions filled to 16 by quarter
         turns, cell d at (d*wA, 0), wA x wA; selector 1 takes ISPACE.DLL seg6:0x78ba -> ordinal 17, the quick sheet [OPEN]
         for the port)
S5  [seg10:0x1a12-0x1a4e]  deselect slot 0x1c; hM = seg10:0x6ec6(DGROUP:0x3b08) (ordinal 6: 1-bpp mask, 1 where the A pixel is
        RGB(0,0,0)); reselect; dcM = CreateCompatibleDC; SelectObject(dcM, hM)
S6  [seg10:0x1a51-0x1a7f]  hAr = seg10:0x6c02(A, 0, -1); wA = seg10:0x86ca(); DeleteObject(hAr)
S7  [seg10:0x1a80-0x1ad6]  side = 2*wA - 1 if 2*wA > wB and fan == 0; wA if wA > wB and fan != 0; else wB
S8  [seg10:0x1a94-0x1ab2]  s = the last slot of 0x17 .. 0x1b with DC == 0 (the render touched only slot 0x1c)
S9  [seg10:0x1ab4-0x1ad8]  g = 5 if side odd else 6
S10 [seg10:0x1add-0x1b56]  W = (side << 4) + 17*g; H = 2*g + side; DC[s] = CreateCompatibleDC(DGROUP:0x13dc);
        BMP[s] = CreateCompatibleBitmap(DGROUP:0x13dc, W, H); OLD[s] = SelectObject(DC[s], BMP[s]);
        when DGROUP:0x920e != 0: SelectPalette(dcB, ...) and PAL[s] = SelectPalette(DC[s], ...)
S11 [seg10:0x1b5a-0x1b81]  PatBlt(DC[s], 0, 0, W, H, BLACKNESS)
S12 [seg10:0x1b86-0x1c13]  B != -1: o = (side - wB)/2; for i = 0..15: BitBlt(DC[s], o + (g + side)*i + g, o + g, wB, wB, dcB, 0, 0, SRCCOPY);
        then release dcB and hB
S13 half = wA/2
S14 [seg10:0x1c2f-0x1d17]  fan == 0:  a = 270; for i = 0..15:
        ox = trunc(lo16(cos128(a)*half)/128) + half;  oy = half - trunc(lo16(sin128(a)*half)/128)
        X = (g + side)*i + side/2 - ox + g;  Y = side/2 - oy + g
        BitBlt(DC[s], X, Y, wA, wA, dcM, i*wA, 0, SRCAND 0x008800C6)          // A's mask
        BitBlt(DC[s], X, Y, wA, wA, DGROUP:0x3a20, i*wA, 0, SRCPAINT 0x00EE0086)   // A's colours
        a -= ((i + 1) % 2) + 22
S14' [seg10:0x1d1a-0x1d6c]  fan != 0:  o = (side - wA)/2; for i: BitBlt(DC[s], (g + side)*i + o + g, o + g, wA, wA, DGROUP:0x3a20, i*wA, 0, SRCCOPY)
S15 [seg10:0x1d6e-0x1d8f]  seg10:0x552(0x1c, 0) (slot 0x1c is not on its keep list); release dcM and hM
S16 [seg10:0x1d94-0x1da2]  seg10:0x6308(s, 1, 1, 1): returns at once at Size 1; at Size 0 and 2 replaces BMP[s] by a
        ((W << Size) sar 1) x ((H << Size) sar 1) copy through seg10:0x9962 (StretchBlt COLORONCOLOR; ISPACE ordinal 36
        for a doubling at 2 .. 8 bpp)
S17 [seg10:0x1da5-0x1dcc]  odd side: g = 4, side += 1; else g = 6; byte DGROUP:0x4d98 + 0x14*cls = lo8(side);
        byte DGROUP:0x4d99 + 0x14*cls = lo8(g); return s
```
**A is pasted over B** (B is copied into every cell with SRCCOPY, A's 16 headings come from the ordinal-2 render in slot 0x1c and are pasted with A's mask and colour, so A's black is transparent); A's centre is offset from the cell centre by half·(−cos a, sin a)/128 so the barrel or cone sticks out of the base in the heading's direction (heading 0 up, 4 right, 8 down, 12 left: clockwise). The FAN copies A's 16 rotations with SRCCOPY. The stored cell is the built cell plus one black column on its left and one black row on top. [BYTES seg10:0x193e-0x1dcc]

Constants of the pasting (the table of sin128/cos128 at DGROUP:0xf00 is not symmetric, cos(112) = −49 but cos(247) = −51: copy it, do not compute):

| i | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| a | 270 | 247 | 225 | 202 | 180 | 157 | 135 | 112 | 90 | 67 | 45 | 22 | 0 | −23 | −45 | −68 |
| cos128 | 0 | −51 | −92 | −119 | −128 | −119 | −92 | −49 | 0 | 51 | 92 | 119 | 128 | 119 | 92 | 49 |
| sin128 | −128 | −119 | −92 | −49 | 0 | 51 | 92 | 119 | 128 | 119 | 92 | 49 | 0 | −51 | −92 | −119 |
| A top-left, side 25 / wA 13 | 6,0 | 8,1 | 10,2 | 11,4 | 12,6 | 11,8 | 10,10 | 8,11 | 6,12 | 4,11 | 2,10 | 1,8 | 0,6 | 1,4 | 2,2 | 4,1 |
| A top-left, side 33 / wA 17 | 8,0 | 11,1 | 13,3 | 15,5 | 16,8 | 15,11 | 13,13 | 11,15 | 8,16 | 5,15 | 3,13 | 1,11 | 0,8 | 1,5 | 3,3 | 5,1 |

(A's top-left inside the built cell, (X − cell_left, Y − g) with cell_left = g + (g + side)·i; add 1 to both for the stored cell.) B sits at ((side − wB)/2, (side − wB)/2): (4, 4) for the turret, (8, 8) for 610 under side 33, (5, 5) for 630 and 700. [BYTES seg10:0x1c56-0x1cfe seg10:0x1b9d-0x1bbe seg6:0x720c seg6:0x71b2 DGROUP:0xf00]

#### The slot at each Size

| | Size 0 | Size 1 | Size 2 |
|---|---|---|---|
| turret sheet | 242 × 17 | 485 × 35 | 970 × 70 |
| side-33 sheet | 306 × 21 | 613 × 43 | 1226 × 86 |
| FAN sheet | 290 × 20 | 581 × 41 | 1162 × 82 |
| object `size` +0x22 = (byte +8 << S) sar 1 | 13 / 17 / 16 | 26 / 34 / 32 | 52 / 68 / 64 |
| object `gap` +0x24 = (4 << S) sar 1 | 2 | 4 | 8 |
| src_x of frame f = f·(size + gap) + gap | 15f + 2 / 19f + 2 / 18f + 2 | 30f + 4 / 38f + 4 / 36f + 4 | 60f + 8 / 76f + 8 / 72f + 8 |

The cells of the scaled sheet land on the scaled grid exactly at Size 2 and within the halving's rounding at Size 0. [BYTES seg9:0x1c55-0x1caa seg10:0x63c5-0x641f]

#### The eviction seg10:0x1dd8 and the life of the cache

seg10:0x1dd8() (far, no arguments; its only caller is the placement at seg9:0x1e54, after the hazard loop, so the wave's own builds run while the previous slots are still live) frees every live slot 0x17 … 0x1b whose key matches neither of the wave's two gun classes DGROUP:0x4ed4[0 … 1]: for each live slot s and class q the keep test is key_B[s] = word DGROUP:0x4da0 + 0x14q (class word +0x10), key_A[s] = word DGROUP:0x4d9e + 0x14q (+0x0e) and key_sel[s] = sext(byte DGROUP:0x4d91 + 0x14q). A freed slot: SelectPalette(DC, PAL, 0) when PAL ≠ 0, SelectObject(DC, OLD), DeleteDC, DC = 0, key_B = key_A = **0**, DeleteObject(BMP), BMP = 0; key_sel and PAL are left. It draws no `rand()`. [BYTES seg10:0x1dd8-0x1eb5 seg9:0x1e54 seg10:0x1dee-0x1e27 seg10:0x1e2f-0x1e45 seg10:0x1e67-0x1e75 seg10:0x1e79-0x1e88]

| Site | Frees | Keys | When |
|---|---|---|---|
| seg10:0x1dd8 | slots whose key is not one of DGROUP:0x4ed4[0 … 1] | A, B := 0 | after every placement |
| seg10:0x522(f) | all slots 0 … 0x39 through seg10:0x552(k, f); 0x17 … 0x1c are not on seg10:0x552's force-0 keep list (4, 5, 6, 7, 0xa … 0xc, 1, 2, 0x16, 8, 9, 0x22) | none | the state-1 entry seg10:0x0 (seg10:0x47, f = 0), the load seg9:0x22b4 when DGROUP:0x92e2 ≠ 0 (seg9:0x240d, f = 1), the teardown seg10:0x136 (seg10:0x15b) |
| seg10:0x22e, k = 0 … 5 | (its seg10:0x136 call frees) | A, B := 0xffff for slots 0x17 … 0x1c (the sixth entry, slot 0x1c, is read by nobody); sel untouched | the game-over entry seg9:0xd6c (seg9:0xda9), the state teardown seg10:0x1fe when the state being left is 1, the exit (seg6:0x19e4) |
| the rescale seg10:0x9e46 | slots 0x17 … 0x1b through seg10:0x552(k, 1) | all three := 0xffff | the pool-8 block of seg10:0x9a2a |
| seg10:0x61a | every live slot 0 … 0x39, no keep list | none | the shutdown path only (seg10:0x330 at seg10:0x4b2, from seg6:0x1a28) |
| seg10:0xa856 / seg10:0xa90c | deletes the DC of every live slot except the player's ship slot, 0xa, 0xc, 0x22, 7, 6, 9, 8 and keeps the bitmap (marks DGROUP:0x3b9c + 2k); the second recreates the DCs | none | the visit seg16:0xcfe (seg16:0xd77 / seg16:0x1be6, seg16:0x1c2f) and seg18 (seg18:0x39d / seg18:0xfa, seg18:0x638); between the two a slot 0x17 … 0x1b has DC 0 and its keys still match |

[BYTES seg10:0x522-0x550 seg10:0x56c-0x5bb seg10:0x47 seg9:0x240b-0x2412 seg10:0x15b seg10:0x2ae-0x2c9 seg9:0xda9 seg10:0x20b-0x222 seg6:0x19e4 seg10:0x9e46-0x9e72 seg10:0x628-0x68f seg10:0xa864-0xa900 seg10:0xa91a-0xa961]

- **The cache spans the waves of a game.** A wave whose gun class was already built in the previous wave and kept by seg10:0x1dd8 reuses the slot and its class bytes +8/+9 with no build. The debriefing → briefing path (DGROUP:0x1e70 → seg9:0x5cca) frees nothing; only the first wave of a game passes seg10:0x0's seg10:0x522(0).
- **At most four slots are live at a build** (seg10:0x1dd8 leaves at most the two classes of the last placement, a placement builds at most two new keys, the rescale frees all five first), so the no-free-slot return 1 is not reached in the game's flow, and the case "five live hazard slots and a new key leave a never-built class with extent 0" cannot occur.
- **A hit on a freed slot.** The key test ignores DC[s]. seg10:0x522 frees the DCs but keeps the keys; only seg10:0x22e resets them, and seg10:0x1fe calls it only when the state being left is 1. Two paths leave keys whose DC is 0: a new game or restore entered from a state other than 1 after a wave with gun hazards, and the load's seg10:0x522(1) when DGROUP:0x92e2 ≠ 0 (an INI Size change while slot 0x28 had no DC, or a saved game's header read). The next placement whose class equals a key kept by the last eviction then gets that slot back with DC 0: its gun hazards draw nothing (seg8:0xb76 blits from DC 0), the briefing and target display show nothing, the break-up has no source. Whether the game's menus reach these paths is [OPEN]; the bytes' behaviour is defined, so a port that keeps the keys across these frees reproduces it. [BYTES seg9:0x23e4-0x2412 seg10:0x7fb8-0x7fbd seg10:0x803c seg6:0x95ed seg10:0x18d4-0x1908]
- seg10:0x2ae-0x2c9 runs k = 0 … 5 (`jle 5`), so it also writes DGROUP:0x38c2 and DGROUP:0x38c4; no instruction reads them.

#### The rescale of the hazard slots (shell.md "Rescale" has the pass)

1. The images step (every rescale in state 1): seg10:0x6308(k, −1, −1, −2) for k = 0 … 0x39 except 0x20, at the temporary Size delta + 1; live hazard slots are doubled or halved in place (their DC and bitmap words change, the keys do not); slot 0x1c has DC 0 and returns 0. [BYTES seg10:0x9ae7-0x9b26]
2. The object words: the pool loop scales `size`/`gap` of every pool-8 record (+0x12 = +0x24), not `extent`. After 1 → 0 (or 2 → 1 without the reload) the scaled sheets stay, the class bytes +8/+9 keep the Size-1 values and the cells line up: (byte << S) sar 1 equals the scaled words. [BYTES seg10:0x9ba0-0x9cb5]
3. The pool-8 block (reload flag, or new Size 2 with `Enhance`; the pass stored the new Size at seg10:0x9b82 and cleared `Quick` DGROUP:0x931e at seg10:0x9a56, so every rebuild takes selector 0): for k = 0x17 … 0x1b seg10:0x552(k, 1) and all three keys := 0xffff; then for each pool-8 entry j < DGROUP:0x9416 (dead records included) with kind word 2 and class ≥ 5 seg10:0x18b0(+0x22, +0x20, +0x2a, fan, class): the first record of a class builds at the Size-1 geometry and seg10:0x6308(s, 1, 1, 1) scales it to the new Size, later records of the class hit the cache; then +0x24 = (byte +9 << Size) sar 1, +0x22 = (byte +8 << Size) sar 1, +0x20 = +0x22 << 3, seg10:0x533a(w) when w > 0 and W(w)+0x0a ≠ 0, entry +0x1e = the slot. Classes 3 and 4 keep their images; a kind-2 record of class ≤ 2 becomes kind 1 (shell.md [OPEN]). After the five frees the first class built takes slot 0x1b, the second 0x1a. seg10:0x1dd8 is not called by the rescale. [BYTES seg10:0x9e46-0x9f5c seg10:0x9a50-0x9a56 seg10:0x9b82 seg10:0x9eba]
4. Which transition rebuilds what: 1 → 2 with `Enhance`: freed and rebuilt at 1x, then doubled by S16 (the image step's doubling is thrown away); 2 → 1 at depth < 8 with `Enhance`, and 0 → 1: the reload path, rebuilt at 1x (S16 returns at once); 1 → 0 and 2 → 1 otherwise: only the image step's halving. After 1 → 2 → 1 the extent stays at the doubled 8·side (the hazard block does not run on the way back), so the target display's a = 68 at Size 1.

#### seg10:0x533a for a hazard's weapon

The launched weapon's image slot (slots 0x30 … 0x38 into W(w)−4; structs.md "Weapon records", core.md) is called by the placement (seg9:0x1c4f) and the rescale (seg10:0x9f28) once per gun record, not per class, when entry +0x0a (weapon) > 0 and W(w)+0x0a (DGROUP:0x2f5e + 0x50w) ≠ 0, that is for the MINE LAYER (10), MISSILE LAUNCHER (11), BATTERY LAUNCHER (14) and DOUGHNUT LAUNCHER (16); the FLAME THROWER (5), SNOW BLOWER (4), GUN TURRET (1) and the FAN never call it. Repeated calls find the weapon's graphic already in a live slot and only re-point W(w)−4. The selector inside is the same test as S3 (seg10:0x53b3-0x53de): at the placement (state 3) `Quick` = 2, in the rescale 0. A new slot writes pool-6 record 0's +0x22 = W(w)−8 and +0x24 = W(w)−6; weapons 10 and 16 (W+0x06 = 4) take the animation-4 sheet seg10:0x4412(k, 6, W−2, W+0x26), the others seg10:0x6ee6(k, W−2, "", 2, 0x63, W+0x1a, W+0x1c, 1, 0, 12, 12, 0, sel). With all nine slots live and no match it assigns nothing and W(w)−4 keeps its old value. [BYTES seg10:0x533a-0x546b seg9:0x1c38-0x1c54 seg10:0x9f10-0x9f2b seg10:0x5357-0x538d seg10:0x5431-0x5445]

#### The gun mover's draw and the target display

- **The draw.** seg12:0x5636 latches `size` = +0x22 and `gap` = +0x24 at its entry (seg12:0x5662-0x566d) and at the draw sets +0x10 = lo16(+0x28·(size + gap)) + gap, then seg8:0xb76(cbw(lo8 r) | 0x800, 3, DC[word DGROUP:0x3d6e + 0x34r], 0); +0x12 is the gap (seg9:0x6624; the rescale's +0x12 = +0x24), so the cell is (f·(size + gap) + gap, gap, size, size) of the slot. seg8:0xb76 tests its kind only against 4, 5, 6 and 7, so kind 3 takes the generic sprite path (world.md "Sprites"): the erase and a SRCCOPY of the size × size cell with no brush; a hazard's picture is opaque black around its ball. Only `state` 0 records are dispatched; a gun record off screen outside a race goes to the collision step without drawing; a destroyed record (`state` 1) is no longer drawn. [BYTES seg12:0x5662-0x566d seg12:0x6269-0x62a2 seg8:0xbb4 seg8:0xbba seg8:0xc85 seg8:0xc8d seg8:0xd6d seg8:0xdb5]
- **The turning.** The step block (seg12:0x5884-0x58e0): weapon −1 or −3 → step = weapon + 2, otherwise 1; frame +0x28 += step; < 0 → 15, > 15 → 0. It is reached unconditionally only for weapons −1/−3, and by any other gun when strength/2 (+0x2c sar 1) < damage +0x1e or when the entry dword +0x04 is above the clock DGROUP:0x1e50 (unsigned); a non-fan gun then turns +1 per call and jumps to the draw (seg12:0x58f8) without firing. seg12:0x57bd-0x57cb skip the step and the draw (to seg12:0x62a7) when `on_screen` (+0x1a) = 0 and DGROUP:0x9320 ≠ 6, so a FAN turns one cell (22.5°) per wave frame, clockwise when blowing, anticlockwise when sucking, only on screen or in a race. [BYTES seg12:0x5847-0x58f8 seg12:0x57bd-0x57cb seg12:0x62a7] [ORACLE hazards-0003] (a launcher near the player changes its frame word by one heading per 8 frames, 222 ms at 36 frames per second: the shared 8-frame window of 3.5)
- **The target display** (seg13:0x5c22 case 8): a = +0x20 sar 3, size = +0x22, gap = +0x24, sy = +0x12, sx = lo16(+0x28·(gap + size)) + gap; slot = word DGROUP:0x3d6e + 0x34·rec for every pool-8 record; seg13:0x371c returns 0 outside pool 12, so a dead record is drawn too; off = (43 − a)/2; StretchBlt(hdc, (off + x) sar s, (off + y) sar s, a sar s, a sar s, DC[slot], sx, sy, size, size, SRCCOPY) after SetStretchBltMode(hdc, 3). a = extent/8 = the Size-1 side whatever Size is after a placement (the extent is unscaled), so the target display stretches the scaled cell back to 26/34/32 px: 2x at Size 0, 1:1 at Size 1, halved at Size 2; after a live rescale that rebuilt hazards a = the scaled side·8/8, at Size 2 68, off = −12, and the picture spills 12 px past each side of the 45-px cell. [BYTES seg13:0x5c30-0x5c90 seg13:0x5d4e-0x5d59 seg13:0x5dcf-0x5ddc seg13:0x5f1e-0x5f46 seg13:0x6070-0x60e1] [ORACLE hazards-0001] (the snow blower's cell 1:1, B 700 matching 336 of 396 pixels, A blue at heading 0)
- **Blocks and gate posts as the target.** Entry +0x1e is written only for gun records (seg9:0x1cb3, seg10:0x9f33), but case 8 reads it for every pool-8 record: no target key selects a pool-8 record of kind 1 or 3, because seg3:0x0 rejects a pool-8 record unless its kind is 2 and its weapon word is above 0 and seg13:0x2206 and seg3:0x65e take only records that it accepts [BYTES seg3:0xbe-0xe9 seg3:0x668-0x679 seg13:0x2361 seg13:0x238d seg13:0x242f]. A record of those kinds that a mark names by another way would show DC[stale word]: 0 at process start, which is slot 0, the DEF sheet (a 34 × 34 cut at (f·40 + 6, 6) of the 259 × 35 sheet, partly outside it), or a hazard slot index left by an earlier wave's gun record at the same entry index, whose DC may be 0. Y takes only kind-2 records with weapon > 0. [BYTES seg13:0x5d4e-0x5d59 seg9:0x1cb3 seg10:0x9f33]
- **The oracle.** The snow blower records of hazards-0001's `h2` read size 34, gap 4, src_y 4, src_x = 38·frame + 4 for every frame 0 … 15, extent 272, slot 27 = 0x1b, A 640, B 700, sel 1 at Size 1 [ORACLE hazards-0001]. In hazards-0002 the cells cut from the play area show, at Size 1, missile launcher 16 of 16 headings, flame thrower 16, doughnut launcher 16, snow blower 7, gun turret 5, the four block frame words 0, 4, 8, 12 of each block class showing one picture; at Size 0 the gun turret 16 of 16, the flame thrower 17 cells (16 headings and one state-1 cell), the fire block four frames; at Size 2 a gun turret about 36 px across beside the 55-px ship (no cells cut) [ORACLE hazards-0002]. The Size cannot be set through the INI: the saved game's header byte +0x171 sets it (formats.md) [ORACLE hazards-0002]. Looks: gun turret a grey ball with a barrel, missile launcher a grey ball with an orange pointer, doughnut launcher a grey ball with a funnel, flame thrower an orange glowing ball with a yellow cone, snow blower a blue glowing ball with a cone, fire block a red-orange block with studs, snow block a pale pink-grey block with studs. Cells at Size 2, the missing turret and snow-blower headings and the blocks hot, steaming and as rubble were not obtained [OPEN].

#### Faults of the builder (ADR 0016)

- seg10:0x18b0's [bp−0x26] (dcB's saved palette) is written only when DGROUP:0x920e ≠ 0 and tested on every B ≠ −1 path, so with no palette SelectPalette(dcB, residue, 0) runs just before DeleteDC: no visible effect. [BYTES seg10:0x1b22-0x1b3d seg10:0x1bea-0x1bf8]
- PAL[s] is written only when DGROUP:0x920e ≠ 0; seg10:0x552 and seg10:0x1dd8 test it before SelectPalette and never clear it, so with no palette a slot frees with the previous occupant's word. [BYTES seg10:0x1b56 seg10:0x5c2-0x5d3 seg10:0x1e34-0x1e45]
- seg10:0x1dd8 indexes the class table by DGROUP:0x4ed4[k] with no range test: a class of −1 (left by a process's first generator run that picked no class, or restored from a directory byte 0xff) reads words DGROUP:0x4d8c and DGROUP:0x4d8a and byte DGROUP:0x4d7d, outside the table; only whether a live slot is kept depends on it. [BYTES seg10:0x1dfb-0x1e15]
- The target display's stale slot word for blocks and posts, and the briefing's kind 8 with no record of the class (shell.md "Phases 8 and 9"), read entries of the 80-entry table past the in-use count.
- The no-free-slot return 1 and a cache hit on a DC-0 slot are defined behaviour of the bytes (above). Draws from DC 0 draw nothing.


### 3.11 A hazard hit and destroyed

- **Dispatch** (core.md "Hit dispatcher", all landed): a pool-8 target gets the hold dword entry +0x04 = now + 140a (200a with [bp−8]) on every dispatch [BYTES seg8:0x6952-0x697b], so a hit gun-class hazard spins (3.7 step 8) for 140 ms per point of the hit; the gun's kill path seg8:0x7b18 writes it too. The OverThruster ram on pool 8 sends message 0xd (string 350 "Be More Careful, %s. Avoid Dangerous Hazards.") and crime 9 (core.md, law.md). A sucking FAN (−3) tumbles a ship for max(6a, 300) ms instead of max(12a, 600) (core.md).
- **Damage**: `on_damage` seg7:0x2652 (generic): damage += a, destroyed once damage > `max_damage` (blocks 120, gun classes word +0x0c: turret 200, mine layer 60, missile launcher 100, flame thrower 100, fan 60, snow blower 100, doughnut launcher 100, battery launcher 50). "VERY HARD / HARD / NOT TOO HARD TO DESTROY" in the briefing is the class **mass** (> 1200, > 700), not the damage limit [BYTES seg17:0x763d seg17:0x7656].
- **Destroyed block** (`on_destroy` seg12:0x274a): the effect entries and sound 0x45 as for any object, but a kind-1 record skips both the blank and the `state` = 1 store [BYTES seg12:0x27a7 seg12:0x2a78-0x2a87]: **the block stays in play as rubble**, drawn from cell 3, still an obstacle, never firing again (3.6 step 6 needs damage < max_damage) and taking no more damage (seg7:0x2652 returns 0 past `max_damage`).
- **Destroyed gun class** (`on_destroy` seg7:0x2e02): the break-up into 25 pieces cut from its image slot DGROUP:0x39e8[entry +0x1e], sound 0x1a FLANGE (core.md "The break-up"); `state` 1.
- **Score** (seg8:0x7be8, globals.md): P[8] = 3400 to score and rating for the kill, + 3400 more rating for a `fixed` record (every place member and every stationary class); per hit W[8] = 4 × amount, ×3 for `mass` > 2000 (blocks, FAN).
- **Law**: destroying a DOUGHNUT LAUNCHER (entry +0x0a = 16) while it is the credited ship's attack goal is crime 6 (law.md table row 6) [BYTES seg8:0x6543-0x655e].
- **Oracle** [ORACLE hazards-0003]: a missile launcher (max_damage 100) hit by the held gun rose in steps of +3 (the first four +2) at 0.12-0.3 s intervals, 34 steps to state 1 at damage 103 in 7.2 s, its frame word changing at every step (the hold spin of 3.7 step 8); the score rose by exactly +3400 in the sample of the state change for three gun kills and for the ram kill of a doughnut launcher record (P[8] above); three sounds fired within 0.1 s of a death (selectors 0557, 056f, 064f; the slots are not resolved [OPEN]); a launcher died at damage 120 and 138 when its last step overshot. A fire block's and a snow block's heat byte +0x2f rose by 1-3 within 20-80 ms of a damage step and fell by 1 every 3.0 s (3.6 step 2); a block past max_damage 120 stayed at damage 142 with `state` 0 for 170 s (rubble, no more damage). The doughnut launchers of one wave collided with each other (damage steps +6, +36, +36) and died with no score step. The in-use count DGROUP:0x9416 read 29 at a wave's start, 28 after the first flame thrower died and 27 after launcher 23 and stayed 27 after two more deaths: which deaths shrink the count is [OPEN]. A score step of +1000 with no player action (seven times in 12 minutes, four of them with a damage step of 22 on a launcher and a pool-6 record for 0.1 s) has no known origin [OPEN]. A launcher fired rarely (seven bursts of one or two missiles in about 150 s of holds at 650-1300 units), a launcher above half its max_damage only spins, and no doughnut was seen to fire in 7 minutes. [ORACLE hazards-0003]
- **Revisit**: the damage words are saved at directory +0xae + 2k (seg6:0x9e2c, the save/leave path) and restored; a gun class past `max_damage` is placed dead (`state` 1, seg9:0x1b28), a block past it is rubble.

### 3.12 How the rest of the game sees a hazard

- **Radar** (world.md "Radar fields", landed): kind 1 and 2 brush 4 (grey) through seg11:0x39d8; posts brush 1.
- **Target display / names** (shell.md "%# and %D", landed): kind 1 → 363 "Hazard Block", kind 2 → the class name word +0x12 (+10000 plural), kind 3 → 362 "Gate Block". Y (target code 3, seg3:0x65e) selects only kind-2 records with weapon > 0 (world.md "Suit test"), so the FAN, the blocks and the posts are not Y targets.
- **Pilots** (pilots.md, landed): the goal costs read the hazard entry with the pool number 8 as the index (a landed original fault); the hazard step treats a pool-8 obstacle with weapon −3 as app 5. The 16-byte table DGROUP:0x4f30 of [pilots.md](pilots.md) is the special places table DGROUP:0x4f2c + 16k seen from +4: word +0 there is the ring radius R (DGROUP:0x4f30) and the dword +6 the centre (DGROUP:0x4f36/0x4f38); seg11:0x5ab6's cap ×7/3 applies to a ship flying within ±40 cells of a formation's ring, ×2/3 elsewhere inside R/8 + 100 cells [BYTES seg9:0x4a00 seg9:0x4eec seg11:0x5d7e-0x5db9].
- **Target name.** seg3:0xf4 names a pool-8 target only when its entry word +0x1c is 2 and word +0x0a is positive: seg3:0x1542(0, 8, rec, buf, 0), the class name word DGROUP:0x4da2 + 0x14·class with its caret pair cut, into DGROUP:0x8718; DGROUP:0x960a and DGROUP:0x9628 keep the empty strings of DGROUP:0x13c0/DGROUP:0x13c1; seg3:0x0 refuses every other pool-8 record before the text path, so the buffer copy of the failing path is dead [BYTES seg3:0x3e3-0x3f9 seg3:0x40b-0x428 seg3:0x1b1-0x1c6 seg3:0xbe-0xd4 seg3:0x12c-0x14d]. A pool-9 or pool-11 target takes seg3:0x1542(0, pool, rec, buf, 0) the same way [BYTES seg3:0x3d7-0x3e1].
- **Briefing** (the pages of phases 8 and 9, their slide-in and init are in shell.md "Phases 8 and 9") seg17:0x7614(i) [BYTES seg17:0x7614-0x76e3]: q = DGROUP:0x4ed4[i]; it formats 3025 with (10000 + name, byte +2 → %? 2073 MOVING / 2072 STATIONARY, w ≤ 0 → "POSE NO THREAT", w > 0 → "SHOOT %? AT NEARBY SHIPS" with %? = (w = 1) → index 1 2077 THEIR GUNS, else index 0 the weapon name 186 + w, 10000 + name, difficulty). A store of 2089 "ILLEGAL" for q = 11 (DOUGHNUT LAUNCHER) at seg17:0x762e is always overwritten by the difficulty (dead). The briefing's categories 2, 4 and 5 ([shell.md](shell.md)): category 2 (DGROUP:0x933e) names pool-8 record 2g, the first hazard block (kind 1 → "Hazard Blocks"); category 4 (DGROUP:0x4ee0) names record 2g + DGROUP:0x933e, the first record of gun class DGROUP:0x4ed4; category 5 (DGROUP:0x4ee2) names record 2g + DGROUP:0x4ee6 + DGROUP:0x4ee4 + DGROUP:0x4ee0, the first record of class DGROUP:0x4ed6 — the same index as 2g + DGROUP:0x933e + DGROUP:0x4ee0 unless seg9:0x4896 raised DGROUP:0x933e (3.9) [BYTES seg9:0x18a4-0x18b0 seg9:0x1a4c-0x1a65 seg9:0x41b7-0x41dd seg9:0x4311-0x4334].
### 3.13 Further details of the placement, the movers and the pictures

- **The picks' seen byte for no class.** seg9:0x42b2 stores 1 in DGROUP:0x1822 + idx also for idx = −1, which is DGROUP:0x1821, the high byte of DGROUP:0x1820. The only references to DGROUP:0x1820 and 0x1821 are the store at seg15:0x507d and the load at seg15:0x51c7, in a block of seg15:0x4c76 entered only at seg15:0x5067 and at seg15:0x5098 inside it, so the store comes before every load and the stray byte is never read. [BYTES seg9:0x42b2 seg15:0x5067 seg15:0x507d seg15:0x5098 seg15:0x51c7]
- **seg6:0x72d8 draws no `rand()`.** The particle blocks' allocator called at seg9:0x4687 calls seg6:0x7266 (GlobalUnlock and GlobalFree only), then GlobalAlloc and GlobalLock twice. [BYTES seg6:0x72d8 seg6:0x7266 seg9:0x4687]
- **A gun shot's hit sound reads the kind first.** In the hit branch of seg8:0x6f3c, seg8:0x7514-0x752f tests the hit pool-8 record's kind word DGROUP:0x3d6c + 0x34·r = 2 before it reads the class row's weapon byte DGROUP:0x4d93 + 0x14·class and compares it with 5 and 4. [BYTES seg8:0x7514-0x752f]
- **The member scan of a new directory stops at the first match; the revisit's keeps the last.** After a match seg9:0x16ba-0x16d0 sets [bp−0x42] = 1, entry +0x32 = p and record +0x54 = 1 and falls into the post-loop test at seg9:0x16d5; the revisit's scan seg9:0x183e-0x1866 has no exit, so a record inside two places' ranges takes the later place. [BYTES seg9:0x16ba-0x16d5 seg9:0x183e-0x1866]
- **seg12:0x7006 stores x before y.** It writes record +4 at seg12:0x718d and +6 at seg12:0x71b7, then vx and vy, then wraps y and x; the order has no effect. [BYTES seg12:0x718d seg12:0x71b7]
- **The trim with no place.** With DGROUP:0x9344 = 0 and 2g > 40 seg9:0x589b-0x5a2e would index its source table at −1 and not end; g ≤ 4 makes 2g > 40 unreachable. [BYTES seg9:0x589b-0x5a2e]
- **A block's collision pushes what a gate post's does.** seg12:0x3e40-0x3e85 hands seg8:0x546c the hit word, &vx, &vy, extent + 2 and mass, as the gate post's seg12:0x1d79-0x1dc3 does. [BYTES seg12:0x3e40-0x3e85 seg12:0x1d79-0x1dc3]
- **A block's dead product.** On the cold path seg12:0x3a11-0x3a21 computes 2·(size + gap) into AX and replaces it before any read. [BYTES seg12:0x3a11-0x3a21]
- **A block's draw tests the screen twice.** seg12:0x3c4c-0x3c59 tests `on_screen` again before seg8:0xb76, and seg12:0x3c76 selects the old brush back only when its saved handle is not 0. [BYTES seg12:0x3c4c-0x3c59 seg12:0x3c76]
- **A block's fire timer is 32-bit.** seg12:0x3cf2-0x3d12 adds the sign-extended `rand()` % entry +0x0e and the sign-extended entry +0x10 to the clock with `cwd` and `adc`, so a negative +0x10 would set the timer before now. [BYTES seg12:0x3cf2-0x3d12]
- **A revisited gun past its maximum.** seg9:0x1b0d-0x1b2c compares signed: `state` = 1 when `max_damage` < seg9:0x88ba(damage) (`cmp +0x2c, ax; jge`). [BYTES seg9:0x1b0d-0x1b2c]
- **A gun with no target keeps +0x28 = 0xff.** The re-target stores both bytes of −1 zero-extended (entry +0x26 = 0x00ff, +0x28 = 0x00ff) at seg12:0x56d9-0x56e8; seg12:0x5747 then writes −1 to +0x26 and seg12:0x574d 20000 to +0x2c, and nothing rewrites +0x28. [BYTES seg12:0x56d9-0x56e8 seg12:0x5747 seg12:0x574d]
- **The burst roll keeps the count.** A flagged gun whose `rand()` % 3 is not 0 jumps past the store and keeps its burst count; only 0 draws `rand()` % 4 + 3. [BYTES seg12:0x576b-0x576d]
- **The turn's wrap.** seg12:0x67e8 compares |dx| in world units with (DGROUP:0x5a0 & 0xfffe) << 2 (12800) and for dx ≥ 0 takes the far way −(8·W − tx) − hx. [BYTES seg12:0x6805-0x682f]
- **The bearing's push order.** seg12:0x687b and 0x687e push dx, then dy (negated for mode 5 at seg12:0x6889-0x6894) to seg8:0x19b0. [BYTES seg12:0x687b-0x6894]
- **The mode-5 recoil.** `mov ah, byte [0x1050 + 4f]; sub al, al` makes lo8(hx) << 8, and the frame word is read again after seg12:0x6dea for each axis. [BYTES seg12:0x6132 seg12:0x613b-0x613f seg12:0x6150]
- **The FAN's shot loop.** The bound DGROUP:0x598 + DGROUP:0x594 is read again on every turn, and the live test (+0x76 > 0, +0x74 > +0x76) is signed. [BYTES seg12:0x5ba5-0x5baf seg12:0x5a97-0x5aa6]
- **A gun class's name.** seg3:0x1542 tests the pool [bp+8] = 8 and the kind word DGROUP:0x3d6c + 0x34·rec = 2 at seg3:0x1817-0x1826 and loads string word DGROUP:0x4da2 + 0x14·class + [bp−0x3c] (10000 in mode 7, else 0) into a 0x28-byte buffer at seg3:0x1828-0x183f. [BYTES seg3:0x1817-0x183f]
- **The target display's raster operation for pool 8** is SRCCOPY, 0x00CC0020, from the stores at seg13:0x5c9d-0x5ca5. [BYTES seg13:0x5c9d-0x5ca5]

## 4. The oracle's readings

Every wave of these runs was wave 3 of the game (DGROUP:0x91f8 = 2) at level 0. [ORACLE hazards-0001]

- **Virus waves** came from the Navigation row `tools`: three of nine entries were kind 2 (13, 9 and 17 viruses for DGROUP:0x9340 = 13, 9 and 17; `Complex=4` gave the budget 1200 and 17 viruses), the others kinds 3, 4, 5 or −1. The briefing text and the virus page match 1.3 and 2.7. [ORACLE hazards-0001]
- **Hazard waves.** Dodge City (duel) gave kind 7 with hazards in all four entries, always with an opponent that attacks at once. `tools` gave kind 3 (17 and 21 blocks), kind 4 (16) and kind 5 (19 records: 8 gun turrets, weapon word 1, and 11 doughnut launchers, weapon word 16). The kinds agree with 1.1. [ORACLE hazards-0001]
- **Pool-8 table.** The first 2g records are gate posts: records 0 and 1 have table word DGROUP:0x3d5a = 0 and DGROUP:0x3d6c = 3, stand still and lie 1472 units apart. The words DGROUP:0x3d5a + 0x34·rec / DGROUP:0x3d6c + 0x34·rec read 5 / 1 for FIRE BLOCKs, 4 / 2 for SNOW BLOWERs and 16 / 2 for DOUGHNUT LAUNCHERs. The Y key named a record "SNOW BLOWER"; in a wave whose hazards are all kind 1 it reached "Exit Gate", so the blocks are not Y targets. [ORACLE hazards-0001]
- **Briefing pages.** Gun turret: "GUN TURRETS ARE STATIONARY HAZARDS IN THIS WAVE THAT SHOOT THEIR GUNS AT NEARBY SHIPS. GUN TURRETS ARE HARD TO DESTROY."; flame thrower: "… MOVING HAZARDS … SHOOT FIREBALLS AT NEARBY SHIPS … NOT TOO HARD TO DESTROY."; missile launcher: "… STATIONARY … SHOOT DUMB MISSILES … HARD TO DESTROY."; the virus page; the duel text of the lower pane. The pages of fire block, snow block, snow blower, mine layer, fan, battery launcher and doughnut launcher were not seen. [ORACLE hazards-0001]
- **Hazard records.** Word +0x20 of a pool-8 record reads 272 for every class met; `damage` rises in steps and `state` became 1 at 103 (a class with weapon 4, max_damage 100) and 113 (weapon 16, max_damage 100), as 3.11 gives. The blocks of a place move at (±9, 0) or (0, ±9) per axis (the formation mover's velocity words); the doughnut launchers stood still. [ORACLE hazards-0001]
- **Viruses.** The velocity words stay constant between 0 and 34 per axis. The charge reads 2 to 4 in the first sample, +1 every 1.01 s (median of 862 steps), cap 100. The frame period follows the charge: median 202 ms at charge 0-9, 162 ms at 10-19, 101 ms at 20-29, 81 ms at 30-39, 60 ms at 40-49, 40 ms at 50-79 and 20 ms from 90 (a lower bound there), the manual's "how fast the electricity moves inside the virus" [MANUAL Hazards]; the spin of 2.2 gives the same ordering. A strike lowers the charge in one to three steps within 0.1 to 0.3 s (47 → 24 → 9, 100 → 32 → 21 → 14, …): the first step 30 to 70 % of the charge, later steps 7 to 25 points; a virus struck at any object near it, and many drops came with no change in the player's lamps while the ship was 3000 to 5500 units away. A strike of 68 points (100 → 32) lowered three lamps by −4, −5 and −4; strikes of 5 to 16 points cost −1 per lamp, 30 to 36 points −2: about one lamp point per 15 charge points. [ORACLE hazards-0001]
- **Death.** Computer ships shot at the viruses from the first seconds; `damage` rose in steps of 4 to 20 and `state` became 1 at damage 82, 83, 84, 90 and 96 (the limit is 80); eight of nine viruses were dead 170 s after the start. The player's kill: `state` 1 and the score +1500 in one sample, the Ambulance's "YOU DESTROYED A VIRUS! THAT'S THE TICKET, <PILOT>!!" still up 3.5 s later; before it the target panel read "CURRENT TARGET (MANUAL)", the virus picture and "Virus". A virused icon targeted reads "Icon 1 (VIRUSED)" with the green overlay in the icon column. [ORACLE hazards-0001]
- **Computer ships did most of the damage** in every hazard run (blue plasma balls, "DANGER: ENGINE TROUBLE", the player's `state` 1 after 81 s in one run), so these runs do not isolate a hazard's own damage, or what a fire block, snow block or fan does to velocity and heat. [ORACLE hazards-0001]
- **Not obtained:** two undisturbed minutes of one virus; the bolt striking an icon and the overlay's frames; a controlled approach with god mode off and on; a virused icon captured (the ship out of control, its goal, the end line); a virused icon destroyed with a Patrolman present; every hazard-effect measurement; what each class fires, how often and from how far; the gun hits needed per class; death frames, pods and scores of hazards; a doughnut launcher destroyed with a Patrolman present. [OPEN]

### Stage 6 runs

hazards-0002 dumped 39 first waves of the original as bytes (counts, class picks, place table, pool-8 table and objects, directory record) at the Navigation window, the briefing (`B0`, 0.2 s after the last draw), the wave's first frame and 1 s and 5 s later, and the debriefing; hazards-0003 flew Dodge City waves in god mode. [ORACLE hazards-0002] [ORACLE hazards-0003]
- **Waves.** Kinds met: 3 (blocks) 4 waves, 4 (mixed) 5, 5 (guns) 1, 7 (duel) 22, 2 (viruses) 6, −1 (a revisit) 1; 34 waves had hazards. Classes met: fire block 30 waves, snow block 9, gun turret 11, missile launcher 4, flame thrower 13, snow blower 5, doughnut launcher 13. Never met in 39 waves: mine layer, fan, battery launcher (their level bytes 6, 6, 7 put their pick scores at 20 … 109, 30 … 119 and −10 … 79 against 120 … 229 for the others at level 0, so no level-0 wave can pick them); every wave read L = 0, so no second ring occurred. [ORACLE hazards-0002] [OPEN]
- **Places.** 1 place in 21 waves, 2 in 9, 3 in 3, none in 6; entry types 0 and 2; rates never 0; members between `first` and `end` lie on the ring (3.9). The class table is identical in every dump except the word at +8 of rows 5, 7, 8, 10 and 11 (0 or a handle that appears once the class has a built picture, 0x41a / 0x422). [ORACLE hazards-0002]
- **The replay.** The first wave after a restore runs `srand(low word of GetCurrentTime)` at the Enter click; the first generator run on the zero class table follows at once, the load screen's 2 s busy wait after it, then the counting run and the placement; 41 of 47 seeds were seen as writes in a 5 ms log, the rest by stepping the LCG back to a state below 0x10000 and agreeing with the tick to 5 … 6 ms. A second `srand`, the briefing's repaint, follows the placement (2040 … 2085 ms after the first seed in the first round, 18 … 42 ms in later rounds). Draws from the seed to the end of the set-up: 132 … 821 (132 for the restored wave). A normal next wave entered from the Navigation window draws from the seed of the repaint routine seg11:0xafe that the Navigation window's close runs before the briefing entry. The seeds and their order are in [rng.md](rng.md#seeds). [ORACLE hazards-0002]
- **Revisits** (`rv1`, `rv2`, `rv4`, a saved wave `sv_1` restored in a fresh start as `rs2`): counts, class picks, kinds, classes and places are equal; the radius R of every place floors to a multiple of 80 on the first revisit and stays; every non-gate record moves by (−136, −136) per visit (a gun turret by (−104, −104)); damage words come back (directory +0xae + 2k); the angle words resume (3.9). After a restore in a fresh start the places' `first` and `end` words are 0 and no member moves. [ORACLE hazards-0002]
- **Briefing.** One page per gun class in the order of the picks (DGROUP:0x4ed4 first), texts as in shell.md "Phases 8 and 9"; the icons page comes first in a tools wave and the virus page next in a kind-2 wave; ship pages and the "REALITY CHECK" page come after the hazard pages. Typing takes 1.2 … 2.4 s, the picture stays 5.3 … 8.2 s, the text clears 1.0 … 1.3 s after the picture goes and the next page's picture starts 8.2 … 8.7 s after the previous page's. There is no page for the fire block and the snow block; the lower pane's first sentence names the kind. The Y key named only gun-class records and the gate; the target display's picture turns with the record's heading. [ORACLE hazards-0002]
- **Gate posts.** In `b05` and `rv1` (two gates) records 2 and 3, the second gate's posts, moved by +528 and −528 (`b05`) and +512 and −512 (`rv1`) units in x in 5 s; records 0 and 1 did not. [ORACLE hazards-0002]
- **Waves above level 0** (hazards-0004: the saved game with its rating dword raised, 18 waves at levels 5 … 14, some with a gun class's pick weight raised to 127). The mine layer, the fan and the battery launcher appear, with their briefing pages and cells; `pb_1` and `pfb_1r2` have six place entries each, two of them second rings round the centre of the entry before (3.9). Each wave's kind, counts and class picks follow from its Enter seed by the rules of section 1 with no draw between the seed and the first run, and its place table and pool-8 table from the draw at which the placement seg9:0x10d4 starts by the rules of 3.2 and 3.9; the draws between the counting run and the placement (the icon fill, the rocks, pools 9 and 4) depend on the directory's files. The 14 gun picks of the seven unforced waves fall on classes 6, 9 and 11 only, and each wave's picks are what the rule of 1.1 gives from its seed. [ORACLE hazards-0004]
- **Route to a hazard wave.** The Navigation window is not open when a restored game shows the desk; clicks on its list before it opens do nothing and the wave is a kind −1 `E:\GAMES\` wave. After **Escape** the window opens (rows e:\, deep, demon's gate, dodge city - duel, empty, games, grand prix - race, lazy loop - race, sdi speedway - race, tools); Dodge City gave kind 7 with hazards and one opponent in four of four entries. God mode (DELETE, F8) works only while the player is alive. [ORACLE hazards-0003]

### Stage 7 runs: the firing classes in a wave with no computer ship
[ORACLE hazards-0005] (the route is hazards-0004's with `isword.exe` writing 0 into DGROUP:0x9316 so that no loop visits a ship; the ship placed at rest 1600 … 100 units from a record, then god mode off). What it settles:
- **What a shot is as an object.** The mine layer, missile launcher, battery launcher and doughnut launcher make pool-6 objects (launcher seg11:0x7c12 for weapons 10, 11, 14, 16; the count rises by one per shot and falls when the object ends; the doughnut launcher reached 10 at once at 600 units); the flame thrower and snow blower make pool-5 balls (seg12:0x2db6 for weapons 5 and 4); the gun turret makes no pool object: its shots are gun shots of the player's kind in the slots of 3.7 step 10 (seg13:0x1fc2; 36 slot starts in one run, the age word DGROUP:0x610e + 0x94·j going 0xffff to 0). The pool-5 rises of the doughnut run of hazards-0004 belong to the wave's fire and snow blocks. [ORACLE hazards-0005] [ORACLE hazards-0004]
- **Range and gaps agree with 3.7.** Shots with an on-screen record within 250 cells: gun turret 123 … 189 cells (silent at 1600, 1000 and 700 units, shooting at 1400 and 1200), missile launcher 87 … 187, battery launcher 80 … 187, mine layer 187 … 188, doughnut launcher 43 … 248, snow blower 75 … 249, flame thrower 65 … 213. The stationary classes fire inside 200 cells (largest 189); the moving classes show distances up to 213 … 249 as m = 5 allows. The gaps between shots have a minimum of 221 … 223 ms for every launcher and flame class, which is the 8-frame fire window at 36 frames per second (DGROUP:0x666c = frame# + 8); the turret fires in bursts of 120 … 182 ms gaps and rests 1717 … 9677 ms; the snow blower's 80 ms gap is not attributed. No distance below which firing stops was seen; the chance per aim frame (1/4) and the burst count were not told apart. [ORACLE hazards-0005] [OPEN]
- **What each does to the player, god mode off** (damage word +0x1e of the pool-14 record, 0.15 s after the rise): the gun turret +2 per gun-shot hit (systems words down by 6 … 10, fuel unchanged, a knock of about (−15, +5)); the flame thrower 0 → 24 and 20 → 26 with knocks to (28, 5) and (38, −25), systems down 3, fuel −4; the snow blower 0 → 20 with a knock (1, 32), fuel −8; the missile launcher 0 → 76 in one sample with a knock to (19, 19), systems down 9 … 10, fuel −4; the doughnut launcher 0 → 10 with a knock (−6, −14), fuel −4; the mine layer and the battery launcher no damage in 60 s (nine knocks beside the battery in the 600-unit step with no damage change). The hit dispatcher is [core.md](core.md); these rows are the material for the port's hit tests, not a comparison. A mine or battery that reaches a ship in motion was not caught. [ORACLE hazards-0005] [OPEN]
- **Who damages the targets and knocks the ship, with no key pressed and no computer ship:** the computer ships are not the cause of either. The targets' damage words rose in six of eight runs (7 rises of 1 … 23 at the turret, 4 of 10 … 22 at the mine layer, 6 of 9 … 22 at the missile launcher, 6 of 9 … 52 at the snow blower, 5 of 5 … 31 at the doughnut launcher, 5 of 8 … 26 at the battery launcher) and 13 of the 33 rises coincide with a fall of the pool-6 count (a mine, missile, battery or doughnut ending on a record of the class) or of pool 5, so a weapon of the class ends on a record of the class; the turret's seven rises have no count fall (its gun-shot slots are the candidate). The ship's knocks (2 … 22 per run) follow pool-6 falls by 0.09 … 0.28 s, rises of the defender pool (the defenders released) or of the rock pool (a rock splitting on the ship), or no count change (a rock or other object bouncing on it). Who hit the seven turret targets and which object touched the ship in the knocks with no count change are not read. [ORACLE hazards-0005] [OPEN]
- **The small velocity change with no fan on screen is the drag.** In `tf_3` 311 of 1420 samples with no acting fan change the velocity, and of their 347 axis changes 303 oppose the velocity, 13 start from 0 and 31 go along it; the fraction of samples with a change rises with the speed (0.04 at 20 … 40 units, 0.23 at 80, 0.37 at 120), as a truncating division by seg5:0x110 in the drag ([world.md](world.md#drift-and-drag)) gives; the formula was not run against the series. [ORACLE hazards-0005] [OPEN]
- **The fan's force replay table.** `work/oracle/hazards-0004/tf_3/replay.tsv` has 3331 rows, one per 20 ms sample at which the player's x, y, vx or vy changes, with the placement number, the player's words, the change and, for the blowing fan (record 14) and the sucking fan (record 16), the fan's position, weapon word (−1 blows, −3 sucks), `state`, `on_screen`, frame, the wrapped cell differences, the integer distance and the bearing; the port's `fan_push_objects` can be replayed row by row. The first placement (the blowing fan, 380 units, 49 cells, bearing 358) gives dvx 4, 4, 5, 5, 5, 5, 6, 7, 7, 5, 5, 3, 2, 3 and dvy 0. All 16 frame words of the fan appear (blowing fan 102 … 451 rows per value, sucking 50 … 1321) and the fan's cells are a grey propeller of three blades, 27 px across, turning (frames 3 and 4, 7 and 8, 9 and 10, 11 and 12, 14 and 15 hash alike). The mine layer's headings as whole cells are still not had (the crop is 19 px against the class cell's 34). [ORACLE hazards-0005] [OPEN]
- **Not made:** a duel directory left through the gate and entered again, a fire block in a snow blower's line of fire (the block's heat byte going negative), a 30 s god-off turret run at 1200 … 1600 units, and a mine or battery reaching a ship in motion (a user-flown run: fly a mine layer wave with god mode off, keep 100 … 300 units behind the layer for 60 s, record at 60 fps). [ORACLE hazards-0005] [OPEN]

## 5. Open
- The first wave of a process: whether a seg17 caller of seg9:0x6624 can run the placement before the first counting load (3.9). [OPEN]
- The hazards' pictures at Size 2 (cells), the missing headings of the gun turret (11 of 16), the snow blower (9 of 16) and the mine layer (9 of 16), a steaming block, a revisit of a duel directory: not obtained (the fan's frame words 0, 8 and 11 are had: "Stage 7 runs"). [OPEN]
- A fire or snow block's effect on the player's heat and velocity, what a mine or battery does on contact with a ship in motion, the chance per aim frame and the burst count of the guns (what each class fires, how often and from how far are under "Stage 7 runs"), and the unexplained +1000 score steps and the pool-8 in-use count falling after deaths (3.11). [OPEN]
- The sound slots of a hazard's death (selectors 0557, 056f, 064f) and the selector-to-slot map. [OPEN]
- Whether the game's menus reach a state-1 entry from a state other than 1 or a load with DGROUP:0x92e2 ≠ 0 after a wave with gun hazards, which leaves the image cache's keys with freed DCs (3.10). [OPEN]
- No recording shows what the race classes COURSE FLAG and WALL do when hit; the bytes are in [races.md](races.md#flags-walls-and-guns-in-the-wave). [OPEN]
- ISPACE.DLL's quick sheet (selector 1) and the pixel rules of the sheet renderer for graphics 620 and 640 (ispace.md).
