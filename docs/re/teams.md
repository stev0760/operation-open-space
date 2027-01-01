# Teams and attitudes: the team table, the attitude bytes, the relation code, Pirates and Knights

This page holds what the computer ships' teams do and how the attitude bytes reach the pilot. The relation value, the attitude change and the pilot's goal choice are in [pilots.md](pilots.md); the Enforcers (team 7) are in [law.md](law.md); the design's attitudes as roster and SHP bytes are in [formats.md](formats.md) and [ships.md](ships.md). The test counts, string ids and byte facts are pinned in `re/tests/test_re_facts_m5s7.py`.

## Notation
- team(i) is the design word +0x38 of ship i (DGROUP:0x970a + 0xad·n, n = ship word +0x4e), a copy of the roster byte +0x64 or of SHP +0x03 ([ships.md](ships.md#the-design-team-word)). Ship word +N is DGROUP:0x7090 + 0x15a·i + N. `T(x, y)` is the word DGROUP:0x3824 + 2·(8x + y). `A(a, b)` is ship a's word +0x62 + 2b. `sbyte` is a sign-extended byte; all arithmetic is 16-bit signed and every division truncates toward zero unless said otherwise.
- The teams are 0 AVENGERS, 1 PREDATORS, 2 FUZZY ONES, 3 PIRATES, 4 KNIGHTS, 5 SPEED DEMONS, 6 RENEGADES, 7 ENFORCERS. [BYTES seg13:0x26a1-0x26cf] [MANUAL Avengers]

## The team table T (ISPACE.DLL #5600 135)
- seg10:0x38e0 copies the 64 words row by row into DGROUP:0x3824; seg13:0x2688(a, b) reads T(team a, team b) as the first term of the relation ([pilots.md](pilots.md)). Row x is team x's attitude toward column y. [BYTES seg13:0x26a1-0x26cf] [BYTES ISPACE.DLL 5600 135]
- The resource bytes (128 bytes, little-endian signed words; first row `fa 00 64 00 c8 00 38 ff 96 00 38 ff 38 ff 00 00`): [BYTES ISPACE.DLL 5600 135]

  | x \ y | AVG | PRD | FUZ | PIR | KNI | SPD | REN | ENF |
  |---|---|---|---|---|---|---|---|---|
  | 0 AVENGERS | 250 | 100 | 200 | -200 | 150 | -200 | -200 | 0 |
  | 1 PREDATORS | 100 | 250 | -200 | -50 | 50 | 200 | -200 | 0 |
  | 2 FUZZY ONES | 200 | -200 | 250 | -50 | 200 | 0 | -200 | 0 |
  | 3 PIRATES | -200 | -50 | -50 | 250 | -200 | 100 | 200 | -200 |
  | 4 KNIGHTS | 150 | 50 | 200 | -200 | 250 | 0 | -200 | 200 |
  | 5 SPEED DEMONS | -200 | 200 | 0 | 100 | 0 | 250 | 200 | -200 |
  | 6 RENEGADES | -200 | -200 | -200 | 200 | -250 | 200 | 250 | -250 |
  | 7 ENFORCERS | 0 | 0 | 0 | -200 | 200 | -200 | -250 | 250 |

- The table is symmetric except T(4, 6) = −200 (KNIGHTS toward RENEGADES) against T(6, 4) = −250. No other rule or table sets a starting relation: A(a, b) starts at 0 except the call-ins' ±300 and the relation memory seg14:0x1430 restores ([ships.md](ships.md#the-relation-memory-seg140x421c)). Row 7 is the Enforcers' lawfulness ([law.md](law.md)). [BYTES seg13:0x2688-0x26cf]
- The table is saved at header +0x36 and a team-against-team change (seg13:0x2714) moves it during a game. [BYTES seg6:0x91dd]
- Team names: seg13:0x218a(n, dest) calls GetPrivateProfileString with the section string 175 "Teams", the key "Team" + (n + 1) and the **default** DGROUP:0x1354, an empty string, so a missing key gives an empty name (TEAM-09). [BYTES seg13:0x2197-0x21fa DGROUP:0x1354] [BYTES ENG_LANG.DLL STRING 11] id 175
- The team-relations help pages are M8: 320 "TEAM RELATIONS" (seg17:0x8c5b in seg17:0x8a92), 898 "TEAM OVERVIEW" (seg17:0x45fe in seg17:0x458e, which reads team(P) at seg17:0x46e1) and the team pages seg17:0x1174 (#5000 305 + DGROUP:0x9468, hold 4500). 789 "RELATIONS WITH OTHER TEAMS HAVE NOT CHANGED." is the debriefing's relations paragraph ([core.md](core.md#the-debriefing)). [BYTES seg17:0x8c5b seg17:0x45fe seg17:0x11cf-0x11de seg9:0x87d2]

## The attitude bytes
- **Sources.** SHP +0x04 is the attitude to friends (Ship Factory combo 108: 0 LOYAL, 1 HELPFUL, 2 FRIENDLY, 3 DISINTERESTED) and +0x05 the attitude to enemies (combo 109: 0 PSYCHOPATHIC, 1 HOSTILE, 2 UNFRIENDLY, 3 DISINTERESTED); for team 7 +0x05 is the class ([law.md](law.md)). [BYTES ENG_LANG.DLL STRING 16] ids 246-253
- seg14:0x1b84 copies the two bytes to design bytes +0xa4/+0xa5 (DGROUP:0x9776 + 0xad·n + k, k = 0, 1) and seg14:0x1430 then copies those into ship bytes +0x5d (allies, friends) and +0x5e (enemies). Other writers: seg9:0x60bc sets both of the player's bytes to 2 in waves ≤ 1 ([structs.md](structs.md)); the saved-game reader puts header +0x26/+0x28 into ship 0; seg14:0x0 writes +0x5e = 0, 0, 3, 1 into the Enforcer slots it adds. [BYTES seg14:0x2032-0x2053 seg14:0x14e5 seg14:0x1589-0x15aa seg9:0x64e3 seg6:0x962d seg14:0x7f0 seg14:0x82b seg14:0x87a seg14:0x8ab]
- **Readers.** Four ways reach the pilot: the relation read seg13:0x2688 (every liking and hostility shifts by ±20 per step away from DISINTERESTED), the attitude change seg13:0x2714 (±10 % per step), the goal choice and the command answers (costs, refusals, order lengths) and the flee and repair thresholds of seg13:0x7ba2. [BYTES seg13:0x26d6 seg13:0x26ef seg13:0x2876 seg13:0x2881]

  | Site | Routine | Effect |
  |---|---|---|
  | seg13:0x26d6, 0x26ef | seg13:0x2688 | v = A(a, b) + T(ta, tb); v > 0: v += 20·(3 − allies); else v += 20·(enemies − 3) |
  | seg13:0x2876, 0x2881 | seg13:0x2714 | ds += lo16(lo16((3 − c)·ds)·10)/100: a PSYCHOPATHIC victim's grudge and a LOYAL beneficiary's gratitude ×1.3 |
  | seg4:0x33ce, 0x345a | seg4:0x2f98 liked test and cost | liked when 50·(allies − 1) < rel; help cost seg5:0x110(cost·sext(3·allies + 4), 6): LOYAL pays 4/6, DISINTERESTED 13/6 |
  | seg4:0x34b5, 0x369c | seg4:0x2f98 attack cost | ·2(e + 2)/6 and a[j] −= e: PSYCHOPATHIC attacks cheapest and most often |
  | seg4:0x3a51, 0x3b6f, 0x3bb9, 0x4248, 0x3d31, 0x3d62, 0x3f1a, 0x4156, 0x43b6, 0x43d3, 0x45a6, 0x45d5 | seg4:0x2f98 | claimants max(rel + cost + 300, 800)·sext(2(6 − allies)); attack object ·2(e + 2)/6 and (e + 6)·5 > Engine; help block (allies + 3)·10 > Engine, money < −50 with enemies > 0 and Engine < 65; defender test allies << 5 < seg4:0x5d9c(i, defender); attack pick Engine > 10·(e + 2) and money > −50; capture pick enemies < 1 (team 4) enters the `rand()` % 600 test; attack-object pick `rand()` % (e + 2) < 2 (not team 6) |
  | seg4:0x5419, 0x589c, 0x6233, 0x6317, 0x64fa-0x6645, 0x6b65 | seg4:0x4fc8, 0x584c, 0x5e8e, 0x6a78 | missile dodge Engine < 15·e + 40; weapon wait +0xca = lo8(4·e + W+0x28); reaction strength exit for +0x5e > 1, hit weight +3 for +0x5e = 3; patience lim = 4 + cnt − allies (rel > 0) or e + cnt + 1 (rel ≤ 0); weapon level −= e |
  | seg4:0x714d-0x71c9 | seg4:0x702e taunt | names 668 "Butt Head" (e 0), 669 "JokeBoy" (e < 3), 670 "You" (e 3), 671 "Thank You" (a 0), 672 "Dude" (a < 2), 673 "Guy" (a 3) |
  | seg13:0x6c2f, 0x6d10, 0x6d39, 0x7473 | seg13:0x6900 | orders 2-4: +0x5e < 2 enters, fight byte < e − 7, 20·allies + 15 > strength; order 0x0d: 4·e + 30 > Engine or +0x2a < 29 |
  | seg13:0x7920-0x79b8 | seg13:0x78b8 | (3 − allies_j)·4 into l8; la += allies_i·la/−5 |
  | seg13:0x7d6c, 0x7dc0, 0x7e36 | seg13:0x7ba2 | flee trigger 6·n·e + 15 > Engine; flee 15·e + 20 > Engine; repair 8·e + 35 > Engine |
  | seg13:0x82e3, 0x8d09, 0x95df, 0x969d, 0xa147 | seg13:0x81c2, 0x8570, 0x915c, 0xa01c | dword +0xa4 = now − 2000·sbyte + 8000 (the help reads +0x5d, the others +0x5e) |
  | seg13:0x83ba | seg13:0x81c2 candidate score | seg13:0x2688(caller, j) + AL·sbyte allies with AL = 0x9c (−100·allies), −100 more when Engine < 40 |
  | seg13:0x8805-0x8990, 0x9054, 0x9254-0x9374, 0x9fa7, 0xa0a6 | seg13:0x8570, 0x8e98, 0x915c, 0x9f3e, 0xa01c | refusals 0x9a, 0x8f, 0x9c; defend and challenge scores; message 0x31 (allies > 1), 0x35 |
  | seg13:0x8c3d-0x8c65 | seg13:0x8570 obey | allies ≥ 2 → +0x52 = 2, else 3; the +0x52 = 4 store for allies = 0 is unreachable (`cmp +0x5d, 2; jl`, then `cmp +0x5d, 1; jg`) |
  | seg4:0x4a73-0x4a7a, 0x4af0, 0x4bc6-0x4bcf | seg4:0x485c | n += 1 when allies + enemies < 3; l8 += 4·allies; the shield branch needs j.+0x5e > 0 and j.+0x5d < 3 |
  | seg8:0x2d50, seg14:0x1370, 0x1461, seg4:0x77ee, 0x78af, seg17:0x8e9d | the Enforcer SHP index | +0x5e indexes DGROUP:0x4ed8 ([ships.md](ships.md)) |
  | seg3:0x2c01, seg3:0x23a8-0x2687 | seg3:0x1d0a | relation > 40·allies + 50 → 499; the duel commentary |
  | seg17:0x3f79-0x3fe7 | seg17:0x3ba6 | the briefing's lower-left lines 246 + allies and 250 + enemies when > 2 |
  | seg6:0x8f43, 0x8f52 | seg6:0x8eea save | header +0x26/+0x28 |
  | seg9:0x6538 | seg9:0x60bc | the snapshot DGROUP:0x9374, never read ([law.md](law.md)) |

  [BYTES seg4:0x33ce seg4:0x345a seg4:0x34b5 seg4:0x369c seg4:0x3a51 seg4:0x3b6f seg4:0x4156 seg4:0x5419 seg4:0x589c seg4:0x6233 seg4:0x6317 seg4:0x6b65 seg13:0x6c2f seg13:0x7d6c seg13:0x83a9-0x83ca seg13:0x8c38-0x8c6c seg3:0x2c01]
- **Lengths of commanded actions.** The give-up at +0xa4 + 19000 < now (seg4:0xa7a-0xa91) makes a commanded attack last 27 s − 2 s·byte: PSYCHOPATHIC (0) 27 s, DISINTERESTED (3) 21 s; a commanded help 27 s for LOYAL and 21 s for DISINTERESTED. [BYTES seg13:0x82e3-0x8300 seg13:0x8d09-0x8d2a seg13:0x95df-0x95fc seg13:0x969d-0x96ba seg13:0xa147-0xa164 seg4:0xa7a-0xa91] The other writers of +0xa4 (seg3:0x21ee, seg4:0x6c7, seg4:0xb2a, seg8:0x60fe, seg8:0x757e) read no attitude byte at the store.
- The manual's "Loyal to Friends … stick its neck on the line" and "psychopathic to enemies … relentlessly pursue" are carried by the liked threshold and help cost, the 27-s pursuit for byte 0, the flee test 15·e + 20 > Engine (a PSYCHOPATHIC ship flees below Engine 20, a DISINTERESTED one below 65) and the attack pick's Engine > 10·(e + 2). [MANUAL Customizing Ships (1998)]
- MASTER.SHP holds 118 records, per team 15, 21, 13, 8, 14, 25, 16, 6. The friends byte 0/1/2/3 and enemies byte 0/1/2/3 per team: AVENGERS 2/5/8/0 and 2/3/10/0, PREDATORS 0/4/15/2 and 6/9/4/2, FUZZY ONES 6/3/4/0 and 0/0/4/9, PIRATES 0/2/4/2 and 4/2/2/0, KNIGHTS 9/3/2/0 and 2/4/4/4, SPEED DEMONS 1/5/14/5 and 7/7/10/1, RENEGADES 1/2/6/7 and 5/6/3/2, ENFORCERS 0/4/2/0 and 2/2/1/1 (for team 7 the class). No record is named OUTLAW FALCON. [BYTES MASTER.SHP]

## Where a ship's team is tested
Every operand of DGROUP:0x970a gives these sites (counts per segment: seg3 14, seg4 79, seg7 2, seg8 3, seg9 18, seg11 8, seg12 4, seg13 98, seg14 12, seg16 0, seg17 18); seg16 (the ambulance, the shop, the visit) tests no team. [BYTES INSPACE.EXE]

| Routine | Team value | What the branch does |
|---|---|---|
| seg3:0xf4 target words, seg13:0x50b0 right display | team(ship) = team(P) | string 322 / 2042 TEAMMATE, else seg13:0x218a(team) |
| seg3:0x6ec case 110 | the capturer's team | "Score 1 For The %s" ([core.md](core.md)) |
| seg3:0x1d0a activity text | 7; 3; 6; 3 / 7 | an Enforcer in a race skips the race line; 1743 for a Pirate in the fight assessment; 502 ".Ooh, What A Rebel." instead of 503; 510 "Hands Off, It's Mine Laddy!" (PIRATE), 1092 and 512 (ENFORCER) |
| seg4:0x78 think | 7 | Enforcer clean-ups, re-plan, patrol upkeep ([pilots.md](pilots.md)) |
| seg4:0x2f98 goal choice | 7; 4; 2/4/5; 3/6; 1 vs 2; 2/5, 6; 3 | Enforcer branch; liked test (team 4: rel > −100) and cost quarter; attack-ship cost (cost + 500)·2 and a[j] −= 2 (teams 2, 4, 5), cost −¼ and a[j] += 1 (teams 3, 6); a team-3 ship pays another −¼ when j's +0xce > 250 and cost/−3 when its +0xcd = j; team 1 against team 2 cost/2 and a[j] += 2; pods Pirates cost/3, others ·3; capture teams 2/5 cost sar 2, team 6 −¼, claimants skipped for team 6; attack object team 6 −¼, team 2 cost sar 1; the capture pick of team 4 with enemies < 1 draws `rand()` % 600; the attack-object pick of team 6 skips its `rand()` % (e + 2) < 2 test |
| seg4:0x474c, seg4:0x485c | 3; 7, 6; 3; same or 4 | 0xad for a disliked Pirate; no offer of help from Enforcers and Renegades; a Pirate offers only to Pirates; l8 −15 for a teammate or a Knight |
| seg4:0x5e8e attack reaction | 5 or same; 4; 7; 2, 0 | patience cnt += 1 when the victim is a SPEED DEMON or of the attacker's team, +1 more when it is a KNIGHT; Enforcer exceptions; FUZZY ONES hand their fight to the last team-0 ship |
| seg4:0x6700 rivals | 2/5; s's team; 0; 7 | FUZZY ONES and SPEED DEMONS steal s's capture goal, not from their own team; team 2 never from team 0; message 0xbf for team 7 |
| seg4:0x6a78 weapon score | 3, 1, 4 | wanted level +2 [BYTES seg4:0x6b7f-0x6b9f] |
| seg4:0x702e revenge | 4; 2; same; 0; 7 | no revenge for KNIGHTS; FUZZY ONES call their whole team; Avengers with memory 3 or 1 join; Enforcers skip |
| seg4:0x7636 death | 7; 3; same | team-7 killer; no revenge slot for a Pirate killed by the ship it was called in for ([ship-contact.md](ship-contact.md)) |
| seg4:0x79ae cloak and shield | 3 | Pirates cloak while hunting with nobody hunting them (`rand()` % 4 ≤ 2); only non-Pirates take the other cloak branches |
| seg4:0x7e2a call-ins | T(3, tp), T(4, tp), T(7, tp) | below |
| seg9:0x60bc wave start | 7 with +0x5e = 0 | every ship but a Terminator gets +0xcd = −1 |
| seg11:0x5ab6 thrust | 5 | speed cap 120 instead of 90 |
| seg11:0x7c12 launcher | 7; same | weapon 16 (DOUGHNUTS): every Enforcer takes the doughnut as its capture estimate; a teammate target scores (s + 50)·5 |
| seg13:0x6900 executor | 7; 6; 4; same | Enforcers to seg13:0xa6bc; RENEGADES drop every order (message 0x83, no text); KNIGHTS answer with 0x80 and A(i, k) −140; a teammate sends 0x59 (sound 0x36, string 683) in order 0x0d |
| seg13:0x78b8, 0x7ba2, 0x81c2, 0x8570, 0x8e98, 0x915c, 0x9810, 0x9ce0, 0x9f3e, 0xa01c | 7; 2; 6; 4; 3 | Enforcers and RENEGADES refuse or skip; FUZZY ONES call for help when threatened; +100 for a teammate; an AVENGER asked by a FUZZY ONE gets +350; the refusals 0x93 (1858 "We Don't Work That Way, We Are Pacifists."), 0x94 (1859 "We Are Honorable Knights. Not Mercenaries!"), 0x95 (1860), 0x96 (1861 "Not Unless Law And Order Is Involved!"), 0x97 (1862); on an accepted challenge a KNIGHT or AVENGER challenger takes +0x52 = 3 instead of 2 |
| seg13:0xae68 call-in | 2 (T(0, 2) > 50), 3, 6 | the kind-4 helper team and its refusals ([ships.md](ships.md#mid-wave-arrivals-seg130xadbe-seg130xae68)) |
| seg13:0x498e pod | 7 with +0x5e > 1, or 3 | the first such live ship takes the death pod |
| seg14:0x2300, 0x3274 | team(P), 7 | best new design and best known ship ([ships.md](ships.md)) |

Where the strings are: string = code + 0x6af for the attack refusals. [BYTES seg3:0x128f-0x1294 seg13:0x8714-0x88ee] [BYTES ENG_LANG.DLL STRING 111] ids 1850-1873

## The teams, sentence by sentence
For each team: the manual topic and the help text ENG_LANG.DLL #5000 306-313 (M8), what code carries each sentence, and the MASTER.SHP bytes +0x00 … +0x09 of two of its ships (fuel, thruster, armor, team, friends, enemies, weapon, +0x07, +0x08, flags). Each bullet ends with its manual topic.

- **AVENGERS (team 0).** "Likes to gain resources" has no team-0 term in the goal choice. "Fight if the odds favour them" is the generic strength ratio seg4:0x5d9c, not a team rule. "Vengeance is called for": a team-0 ship with memory 3 or 1 joins a FUZZY ONE's revenge with order 2 (seg4:0x702e); the FUZZY hand-over gives a FUZZY ONE's fight to the last team-0 ship; seg13:0x81c2 adds 350 to an Avenger asked by a FUZZY ONE; seg13:0xae68 sends an Avenger as a FUZZY ONE's kind-4 helper when T(0, 2) > 50. "Avoid conflict": 10 of 15 designs have enemies 2. TRANSFORMER (record 1) `21 29 22 00 00 02 08 00 0a 15`, SKY TALON (59) `21 2e 23 00 01 02 07 09 00 1c`. [BYTES seg4:0x7412-0x7417 seg13:0x842f-0x8453 MASTER.SHP] [MANUAL Avengers]
- **PREDATORS (team 1).** The call of battle: weapon level +2, the attack cost against a FUZZY ONE halved with a[j] += 2 (seg4:0x35d3-0x3607), +20 (not +100) for an Enforcer attacker in seg13:0x78b8. "Good allies and tough opponents": 15 of 21 designs have friends 2 and 15 of 21 enemies 0 or 1. JAGUAR (4) `2c 38 21 01 02 01 08 0c 0c 1c`, SHARK (108) `15 2f 23 01 02 00 11 0c 0d 14`. [BYTES seg4:0x6b7f-0x6b9f seg4:0x35d3-0x3607 seg13:0x796d-0x798c] [MANUAL Predators]
- **FUZZY ONES (team 2).** Non-violent: seg13:0x8570 refuses an attack with 0x93; attack cost (cost + 500)·2, a[j] −= 2. Provoked: the generic reaction, plus calling for help when threatened (seg13:0x7ba2 step 8), calling their whole team in a revenge and handing their fight to an Avenger (seg4:0x6583-0x65f2). Stealing what others go for: seg4:0x6700 ("I'm Stealing <goal> To Annoy <s>", strings 1413 and 1414, for the player). No damage or armour rule by team (seg8 and seg16 have no team-2 test). RUBBER DUCK (65) `2a 37 16 02 01 03 0a 0c 0c 15`, TEDDY BEAR (11) `1f 28 1b 02 01 03 0d 0c 00 15`. [BYTES seg13:0x8709-0x8726 seg4:0x3546-0x3572 seg13:0x8020-0x80a2 seg4:0x6700-0x6a76] [MANUAL Fuzzy Ones]
- **PIRATES (team 3).** T(3, 7) = T(7, 3) = −200, so a Pirate victim is attacked without crime 3 ([law.md](law.md)); no site tests a ship's own team before raising a crime. Loot: the robbery (below), the call-ins on a rich player and a rich capturer, the pods. Fighting: attack-ship cost ×3/4 and a[j] += 1; weapon level +2. No team-3 retreat rule: the flee of seg13:0x7ba2 depends only on the enemies byte and the threat count; seg4:0x79ae lets a Pirate cloak while it hunts and nobody hunts it. ROGUE (75) `24 2b 29 03 02 01 12 0c 0c 1c`, GRIM REAPER (95) `21 2f 32 03 02 02 06 0f 04 1d`. [BYTES seg4:0x3572-0x358f seg4:0x7c06-0x7c7f] [MANUAL Pirates]
- **KNIGHTS (team 4).** Allies: the liked test admits a Knight's candidate at rel > −100, the help cost −¼ (seg4:0x3d78) and the liked branch quarter (seg4:0x3478), seg4:0x485c subtracts 15, seg13:0x78b8 doubles la, seg4:0x7e2a calls a Knight to a player under attack. They rarely kill: seg4:0x702e exits for team 4 and as a victim a Knight tolerates one more hit (seg4:0x60f6-0x60fc). A Knight called to help sends 0x80 "From Your Perspective, Knights Are Not So Knice!" to the attacker and lowers its own A(i, k) by up to 140; the 0x7f branch (1416) is dead. A Knight still attacks (order 1 sets act 1). SAMURAI (105) `1f 31 1e 04 01 02 15 00 04 15`, EXCALIBUR (66) `1d 2c 2a 04 00 01 15 0c 00 1d`. [BYTES seg4:0x33dc-0x33e6 seg4:0x4ac2-0x4ae7 seg13:0x79c9-0x79e9 seg13:0x6a8f-0x6a96] [MANUAL Knights]
- **ENFORCERS (team 7).** [law.md](law.md) and [core.md](core.md) have every rule; PATROLMAN (47) `1b 20 1e 07 01 02 0f 01 0c 0c` (+0x05 = 2, Patrol class), INTERCEPTOR (22) `1d 21 2b 07 02 01 0f 0c 0c 0c` (class 1). [BYTES MASTER.SHP] [MANUAL Enforcers]
- **SPEED DEMONS (team 5).** The cap +0xda = 120 for team 5 against 90 (seg11:0x5cd7-0x5cf6); attack-ship cost like FUZZY ONES and KNIGHTS; the patience count +1 for a SPEED DEMON victim; they steal capture goals with the FUZZY ONES. SCREAMING ROD (51) `2b 3c 15 05 01 00 02 04 06 15`, VIPER (45) `20 2f 25 05 00 01 09 0c 04 1d`. [BYTES seg11:0x5cd7-0x5cf6 seg4:0x60e5-0x60f3] [MANUAL Speed Demons]
- **RENEGADES (team 6).** No offer of help (seg4:0x485c returns for team 6), every order given to one is dropped (seg13:0x6900), refusals 0x95 and the defend refusal; the goal choice skips the claimant loop; attack-object cost −¼ and no `rand()` gate; 502 ".Ooh, What A Rebel."; row T(6, ·) is −200/−250 to all but PIRATES and SPEED DEMONS; attack-ship cost ×3/4. MIDNIGHT DRAGON (25) `2e 29 31 06 01 01 01 06 04 1d`, REBEL (114) `18 27 1e 06 01 01 12 0c 0c 15`. [BYTES seg4:0x4881-0x4893 seg13:0x6940-0x69e0 seg13:0x8ffa-0x8fff seg4:0x4594-0x4598] [MANUAL Renegades]

## The relation code

### seg13:0x2da4 and seg13:0x2db8: empty hooks
Both are 20-byte bodies (`sub sp, 0x6e` between prologue and epilogue) with no memory access. They leave AX = SS and every one of the ten callers reloads AX or does not read it. seg13:0x2da4 follows each team-word change (arguments ta, tb, amount; cdecl) and seg13:0x2db8 each ship-word change. The port needs nothing for them. [BYTES seg13:0x2da4-0x2db7 seg13:0x2db8-0x2dcb seg13:0x294d seg13:0x2959 seg13:0x29d3 seg13:0x2a44 seg13:0x2a98 seg13:0x2ab5 seg13:0x2af8 seg13:0x2b20 seg13:0x2bb2 seg13:0x2bdc]

### seg13:0x2e60(x, y, k): the event bytes (Pascal, `retf 6`)
x = [bp+0xa], y = [bp+8], k = [bp+6]. It is the writer of the event bytes +0xf6 + 9j + k ([ships.md](ships.md#the-relation-memory-seg140x421c)). [BYTES seg13:0x2e60-0x2f2c]
```
if k == -1: k = 9
w = word DGROUP:0x131e[k]            // 0, 2, 4, 2, 10, 5, 3, 2, 4, 7 for k = 0 … 9
m = (y == DGROUP:0x9646) ? 12 : 5
seg13:0x4eec(x, lo16(m·w)); seg13:0x4eec(y, lo16(m·w))     // x first, both calls
if k == 9: return
if (k == 2 || k == 3) && (team(x) == team(y) || seg13:0x2688(x, y) > 70): return   // signed
byte x.+0xf6 + 9y + k += lo8(w)       // an 8-bit add that wraps
```
The kinds k that callers pass are seg13:0x2714's own `kind` (1, 3, 6, 7, 8, −1 and the commands' values) and 6 / 3 for the spreading; seg8:0x6827 passes 4 (the death, [ship-contact.md](ship-contact.md)). The byte for k = 1 (+0xf7 + 9y) is the grudge that seg4:0x7636 and seg4:0x5e8e read; +0xfc + 9y (k = 6) and +0xfe + 9y (k = 8) are read by seg13:0x78b8. [BYTES seg13:0x2e6e-0x2ec3 seg13:0x2ec6-0x2f21] [BYTES DGROUP:0x131e-0x1331]

### seg4:0x474c(i, pool, rec, kind): the helper's announcement to the player (cdecl)
Callers seg4:0x3f77 and seg4:0x40b2, in the goal choice's help pick when best_help is the player: seg4:0x474c(i, 14, a ship that attacks best_help, 5) right after i's estimate is set to that ship (+0x36 = 1, +0x3a = 2), and seg4:0x474c(i, best_help.+0x32, best_help.+0x34, 2) after the estimate copies best_help's goal. The attacker is [bp−0x58], stored at seg4:0x3de1 during the scan: state 0, alive, k ≠ i, k ≠ best_help, goal (14, best_help) with +0x38 = 1 and word DGROUP:0x8680 + 2k ≠ i. [BYTES seg4:0x3f47-0x3f7a seg4:0x4079-0x40b5 seg4:0x3dc0-0x3de1]
```
if dword DGROUP:0x1d06 > now (unsigned ja): return
if pool14[i].+0x1a == 0: return                               // not on screen
dword DGROUP:0x1d06 = now + 20000                              // set even when no message follows
kind 5: code 0xa5
kind 2: pool 3, 8 or 1 -> 0xa6; pool 9 -> 0xa7;
        pool 0 with pool-0 record rec byte +0x53 == 1 -> 0xa8; other pool 0 -> 0xa9; pool 2 -> 0xaa;
        pool 14: seg13:0x2688(i, rec) < 0 and team(rec) == 3 -> 0xad; < 0 -> 0xab; else 0xac
        any other pool: no message
any other kind: no message (the cooldown is still set)
seg3:0x6ec(DGROUP:0x9646, 14, i, code)
```
[BYTES seg4:0x4757-0x4781 seg4:0x4785-0x484b] The dispatcher drops the message unless its first argument is the player and (pool, rec) ≠ (14, player). DGROUP:0x1d06 has no other reference, is 0 at start-up and is never reset, so the 20 s spacing carries across waves and games of one session. [BYTES seg4:0x475f seg4:0x477e DGROUP:0x1d06 seg3:0x6fa-0x70d] Cases 164-172 of seg3:0x1351 push 2 and code + 0x6c7 and go to seg3:0x8d9 (mode 2, no sound), so the codes 0xa5 … 0xad print: [BYTES seg3:0x12a9-0x12bc]

| code | string | text |
|---|---|---|
| 0xa5 | 1900 | You Look To Be In Trouble. I'm Coming To Help Out. |
| 0xa6 | 1901 | Let Me Help Get That Rubble Out Of Here. |
| 0xa7 | 1902 | Here's The Plan: I'll Shoot, You Divert The Lightning. |
| 0xa8 | 1903 | Should We Be Doing This? We Could Get In Trouble. |
| 0xa9 | 1904 | This Icon Is Just A Bunch Of Rubbish Now. |
| 0xaa | 1905 | There's A Tricky Target. Lets See Who Can Hit Him. |
| 0xab | 1906 | I'd Like To Have A Piece Of Him Too. Need An Ally? |
| 0xac | 1907 | I'm Torn. I Guess I'll Take Your Side In This Fight. |
| 0xad | 1908 | Lets Finish Him Off And Split His Booty! |

[BYTES ENG_LANG.DLL STRING 119] ids 1900-1903 [BYTES ENG_LANG.DLL STRING 120] ids 1904-1908

### seg13:0x78b8(i, j): the answer to a call for help (cdecl)
i = [bp+6] (the asked ship), j = [bp+8] (the ship to help). Callers seg4:0x4c6d (the offer of help), seg13:0x6a00 and seg13:0x6ef5 (orders 1 and 5 of the executor, j = i's +0x56). Returns an attacker k ≥ 0 of j that i will fight, −1 (accept, no attacker) or a refusal −2 … −6. [BYTES seg13:0x78b8-0x7b3f]
```
if lo16(design word +0x1e (tank) / 10) > i.fuel (+0x1e): return -6            // cwd; idiv 10; signed jle
l8 = seg13:0x2688(i, j)
if team(j) == team(i): l8 += 200
if sbyte j.+0x5d < 3: l8 += (3 - sbyte j.+0x5d) << 2
l8 += AX(20 x sbyte i.+0xfc + 9j)        // event kind 6 toward j; imul byte, 16-bit product
l8 += AX(40 x sbyte i.+0xfe + 9j)        // event kind 8
if sbyte i.+0xcd == j: l8 += 600
for k = 0 .. DGROUP:0x9316:
    skip unless pool14[k].state == 0, k != i, k != j, byte k.+0xec != 0
    skip unless (k.+0x32, k.+0x34) == (i.+0x54, i.+0x56)        // i's ORDER object, not j
    skip unless k.+0x38 == 1 or seg13:0x2688(k, j) < 0
    l6 = seg13:0x2688(i, k); if team(k) == team(i): l6 += 200
    if team(k) == 7: l6 += (team(i) in {3, 6}) ? -150 : (team(i) in {1, 5}) ? 20 : 100
    l6 += AX(25 x sbyte k.+0xf7 + 9j)
    la = seg4:0x5d9c(i, k); la += lo16(sbyte i.+0x5d x la) / -5      // imul word, cwd: the low word only
    if team(j) == team(i) or team(i) == 4: la = lo16(la << 1)
    if sbyte i.+0xcd == j: la += 50
    if la < 50: return -2
    if l8 >= l6: return k
    if team(k) == 7: return -3
    return (sbyte j.+0xf7 + 9k + 2 < sbyte k.+0xf7 + 9j) ? -4 : -5
return -1
```
[BYTES seg13:0x78c6-0x78e4 seg13:0x78e7-0x7960 seg13:0x7a61-0x7ac6 seg13:0x7ac8-0x7b32 seg13:0x796d-0x799f seg13:0x79a2-0x7a08 seg13:0x7a0b-0x7a5e seg13:0x7b35]
- The first qualifying k decides; later attackers are never looked at.
- The attackers counted are those whose goal is i's order object. From the executor that is (14, j); from seg4:0x485c it is what i's +0x54/+0x56 held before, because the call precedes the order stores (seg4:0x4c84-0x4c97): the offer of help weighs the attackers of i's previous order object. [BYTES seg4:0x4c67-0x4c90 seg13:0x7a99-0x7aaf]
- From the executor the returned attacker is the ship the helper fights: a result k ≥ 0 of seg13:0x6a00 becomes i's estimate (14, k) with +0x36 = 1, +0x3a = 2; a result > −1 of seg13:0x6ef5 gives +0x08 = k, +0x36 = 1, +0x3a = 2, +0x52 = 1 and byte +0xed = 1. In the Knight block the live message 0x80 goes to that attacker. [BYTES seg13:0x69e3-0x6a1f seg13:0x6ee6-0x6f19 seg13:0x6aed-0x6afd]
- The block seg13:0x6a98-0x6aeb (message 0x7f, +0x52 = 4, seg4:0x8346(i, 14, k, 11)) never runs: AX holds i's design offset from seg13:0x6a6c to seg13:0x6a8f, so seg13:0x6a91 re-tests team(i) = 4 and always jumps to the 0x80 path. [BYTES seg13:0x6a63-0x6a96]

### seg4:0x485c(i, a): the offer of help (Pascal, `retf 4`)
i = [bp+8]; a = [bp+6] is −1 from its only caller seg4:0x5cd and never read. `chosen` [bp−0x12] is set to −1 once at seg4:0x486a and only ever to j afterwards (sites seg4:0x4a18, 0x4b55, 0x4b73, 0x4b93, 0x4be1, 0x4bf7, 0x4c5e), so a later j that passes the skip tests with n > 1 reaches seg13:0x78b8 with an earlier j's choice. [BYTES seg4:0x485c-0x4cfb seg4:0x486a seg4:0x4c61-0x4c78]
```
if team(i) == 7 or team(i) == 6: return
for j = 0 .. DGROUP:0x9316 with pool14[j].state == 0, j != i, byte j.+0xec != 0:
    skip if some k <= DGROUP:0x9316 has +0x52 in {5, 1} and +0x56 == j (any pool)    // no state, alive or self test
    skip if team(i) == 3 and team(j) != 3
    skip if sbyte i.+0xc2 + j > 0
    skip if 0 < sbyte i.+0xee + j <= 5
    skip if j's goal (+0x32, +0x34, +0x38) == (14, i, 1)
    skip if any sbyte i.+0xf6 + 9j + k > 5, k = 1..5
    l = 10; n = (j.+0x26 < 50) + (j.+0x38 == 4); h = 0; e = 0
    for k = 0 .. DGROUP:0x9316:
        if pool14[k].state == 0 and k != i, k != j, alive, goal (14, j, 1):
            l += seg13:0x2688(i, k) / 45; st = seg4:0x5d9c(j, k); h += 1; if st < 40h: chosen = j
        if seg13:0x2688(k, j) < -50 and k != j and k alive: e += 1      // k == i counts; no state test
    n += (chosen != -1) + (h > 1) + (h != 0) + (sbyte i.+0x5e + sbyte i.+0x5d < 3)
    if n <= 1: continue
    d = seg8:0x285a(j's pos, i's pos); if d < 1000: l -= 10
    if team(j) == team(i) or team(i) == 4: l -= 15
    l += sbyte i.+0x5d << 2
    r = seg13:0x2688(i, j)
    if r >= 10*l:                                    // else straight to the choice test
        h += #{defender entries k < DGROUP:0x940a: word DGROUP:0x52fe + 0x24k == 15, +0x0a == 14, +0x0c == j}   // no state test
        if e + h > 0:                                // else straight to the choice test
            if h > 2: chosen = j
            if j.+0x28 < 9h + 14 or j.+0x2a < 9h + 14: chosen = j
            if 4e + 10h + 21 > j.+0x26: chosen = j
            r = seg13:0x2688(i, j); l += 15
            if 10*(l - 6h) <= r and h != 0:
                if sbyte j.+0x5e > 0 and sbyte j.+0x5d < 3:        // else the choice test
                    if h > 1: chosen = j
                    if j.+0x28 < 30 or j.+0x2a < 30: chosen = j
                    if not (j.Engine >= 45 and 10*(l + 12) >= seg13:0x2688(i, j)) and j == DGROUP:0x9646: chosen = j
            elif e > 2 and j.+0x26 < 35 and 10*(l + 10) < seg13:0x2688(i, j): chosen = j    // 10*(l - 6h) > r or h == 0
    if chosen < 0: continue
    if seg13:0x78b8(i, j) < -1: continue
    i: byte +0xed = 1; dword +0x52 = 0x000e0001 (+0x52 = 1, +0x54 = 14); +0x56 = j; +0x58 = i;
       dword +0x98 = now + 18000; dword +0x94 = now + 300; return
```
[BYTES seg4:0x486f-0x4970 seg4:0x4974-0x4a4f seg4:0x4a53-0x4a8d seg4:0x4a91-0x4af8 seg4:0x4afb-0x4b96 seg4:0x4b99-0x4c5e seg4:0x4c75-0x4cb9 seg4:0x4c7a-0x4cb9] The choice test that every path reaches last is `chosen ≥ 0` and seg13:0x78b8(i, j) ≥ −1.

- **Texts not loaded.** Strings 1187 " WILL SEEK REVENGE AGAINST " and 1188 "FOR KILLING THEIR TEAMMATE" are not loaded: no instruction of INSPACE.EXE forms either id. The debriefing's revenge line is 3013 ([core.md](core.md#the-debriefing)). [BYTES INSPACE.EXE all segments] [BYTES ENG_LANG.DLL STRING 75] ids 1187–1188

## Pirates and Knights

### The Pirate's robbery in the goal choice
In the attack pick of seg4:0x2f98 (pick = 1, best_att ≠ −1): [BYTES seg4:0x4129-0x4236]
```
r = rand() % 3 + 1                                       // drawn only on this path; tests in the order rand, Engine, money
if r >= a[best]: fall to seg4:0x4347
if 10·(sbyte i.+0x5e + 2) >= i.Engine (+0x26): fall
if sext(i.+0xce) + dword i.+0xdc <= -50 (signed 32): fall
i: +0x06 = 14, +0x08 = best, +0x36 = 1, +0x3a = 2; seg3:0xf4(i, 14, best)       // i's target words, the player's display only for the player
if team(i) == 3 and best.+0xce > 400 (signed word):
    i: +0x54 = 14, +0x56 = best, byte +0xcd = lo8(best)
    seg4:0x8346(i, 14, best, 13)
    i: +0x52 = 4, dword +0x98 = now + 30000, +0x58 = i, byte +0xed = 0
    words DGROUP:0x9682, 0x9680, 0x8e06, 0x8e04, 0x8e02, 0x8e00 = 0
    seg3:0x6ec(best, 14, i, 0x67)                        // shown only when best is the player (seg3:0x6fa)
    i: dword +0x94 = now + 500; go to the tail seg4:0x4740
```
[BYTES seg4:0x417c-0x41a2 seg4:0x41a5-0x4236 seg3:0x102-0x11b] Message 0x67 is case 102 at seg3:0x110f: seg10:0x744c(0x3f) (GETYOU.WAV) and string 695 "Aye Laddy, I'm Coming For Yer Booty!" in mode 2. [BYTES seg3:0x110f-0x111c] [BYTES ENG_LANG.DLL STRING 44] id 695 The robbery is a 30-s attack order on a ship holding more than 400 resources; the Pirate marks itself as that ship's caller (+0xcd), which seg4:0x7636 uses to skip the revenge slot when the robbed ship kills it. Nothing moves resources directly: the gain is the pod the victim drops.

### The Pirate called on a rich capturer: seg13:0x3008's tail
After a capture by ship s ([bp+8]): [BYTES seg13:0x3219-0x32f5]
```
if s == DGROUP:0x9646: return
if s.+0xce <= 350 or DGROUP:0x9208 + 3 <= DGROUP:0x9316 or team(s) == 3 or DGROUP:0x992 + 20 >= DGROUP:0x932a: return
c = (s.+0xce - 200)/50 + T(3, team(s))/-100 - DGROUP:0x9316/2 + DGROUP:0x9334/2 + 2     // each halving: cwd; sub; sar
if s.Engine (+0x26) < 40: c += 1
r = rand() % 30                                          // one draw whenever the gate passes
if r >= c or DGROUP:0x9334 <= 0: return
for j = 0 .. DGROUP:0x9316 (re-read at every test, seg13:0x32ef):
    if byte j.+0xec == 0 or team(j) == 0 or byte j.+0xcd == 0: seg13:0xadbe(s, 3, 0x69)
```
The loop calls the Pirate call-in once for every ship j that is dead, an AVENGER, or was called in for ship 0, not once in all; seg13:0xadbe can raise DGROUP:0x9316 inside the loop and the bound is re-read. A second call finds the Pirate already built and enlists it again through seg13:0xae68 step 4. Message 0x69 is case 104 at seg3:0x1147: seg10:0x744c(0x2c) and string 699 "Hold On To Your Wallet, A Pirate Is Entering!"; its recipient is the requester s, so it never shows for a computer capturer. [BYTES seg13:0x3219-0x32a8 seg13:0x32af-0x32f5 seg13:0x32ef seg3:0x1147-0x1154]

### seg4:0x7e2a's call-ins: the scores
The gates are in [pilots.md](pilots.md); the scores read against the listing are: [BYTES seg4:0x7f73-0x7fe4 seg4:0x81c5-0x822d seg4:0x82b2-0x832b]
```
Pirate:  c = (P.+0xce - 220)/32 + T(3, tp)/-100 + DGROUP:0x9334/3 - q - DGROUP:0x9316,  +1 when P.Engine < 40
         (P.+0xce - 220)/32 is cwd; and dx, 0x1f; add; sar 5 (toward zero)
         r = rand() % 720 (drawn first, seg4:0x7fc7); c = lo16(n·c)/2; call or warn when c > r and DGROUP:0x9334 > 0
Knight:  c = T(4, tp)/120 + 2·(2h - f) - P.Engine/15 + DGROUP:0x9334/2 - DGROUP:0x9316 + 5;  c = lo16(c·n)/2
         r = rand() % 300 (seg4:0x821f) drawn only when h != 0; call or warn when r < c
Patrol:  c = DGROUP:0x964a/2 + T(7, tp)/-140 + DGROUP:0x9334/2;  r = rand() % 300 (seg4:0x831d) drawn only with no team-7 ship; call when r < c
```
T(3, tp), T(4, tp) and T(7, tp) are DGROUP:0x3854 + 2tp, DGROUP:0x3864 + 2tp and DGROUP:0x3894 + 2tp (tp = the player's team). In the Knight block the counts skip the player and dead ships before every test, so f counts the player's live teammates other than the player; the helper kind is team 0 for a team-2 player, team 3 for a team-3 player and team 4 otherwise; h adds the pool-2 defenders in state 10 guarding the player (entry +0 = 10, +0x0a = 14, +0x0c = P). The Pirate block counts its team-3 ships in any state and q counts only ships whose pool-14 object word +0x1a ≠ 0, +1 more when their +0x34 is the player; n is decremented per Pirate and set to 0 by a Pirate with +0xcd = player. The third deadline DGROUP:0x1d12 is cleared before frame 500 and has no other reference. [BYTES seg4:0x7eac-0x7eb2 seg4:0x804a-0x8050 seg4:0x82f4-0x82fc seg4:0x8141-0x817b seg4:0x80a0-0x80d3 seg4:0x8185-0x81bb seg4:0x7f05-0x7f69]

Messages: 0x6b (case 106 at seg3:0x115f) sound 0x30 and string 701 "You're Loaded With Stuff. Watch Out for Thieves!"; 0x6c (case 107 at seg3:0x1157) string 705 "Hang In There, You Could Get Help Anytime Now." with no sound; kind 3 with 0x69 (699, sound 0x2c); kind 4 with 0x6a, case 105 at seg3:0x1137: sound 0x37 and 703 "The Force Is with You, A Knight Is Coming!"; kind 0x16 with 0x6d, case 108 at seg3:0x117f: sound 0x2c and 730. They go out from (7, 0) only when a new ship is built (seg13:0xae68 step 5). The arriving ship's own line: kind 3 sends 0x67 (695) and sets the new Pirate's A(n, s) = −300; kind 4 sends 0x68, case 103 at seg3:0x1127: sound 0x2c and 697 "Someone's In Trouble. I'm Coming To Help!", with A(n, s) = +300 (both lie outside the ±200 clamp of seg13:0x2714 until the first change). [BYTES seg3:0x1137-0x118c seg3:0x1127-0x1134] [BYTES ENG_LANG.DLL STRING 44] ids 695, 697 [BYTES ENG_LANG.DLL STRING 45] ids 699, 701, 703, 705, 730

### Loot: the pods
- A dead ship's pod is offered first to the first live ship that is team 7 with sbyte +0x5e > 1, or team 3: +0x52 = 0, goal and estimate (11, pod), +0x38 = +0x3c = 2. seg13:0x498e's handout runs only when its second argument [bp+8] ≠ 0 (the death call passes 1, the Ctrl+Alt+S call 0) and has no player test: a player flying a team-3 ship can be picked, its +0x52 and goal words overwritten. Stores: +0x52 = 0, +0x32 = +0x06 = 11, +0x08 = +0x34 = pod, +0x38 = +0x3c = 2; +0x36 and +0x3a are left. [BYTES seg13:0x4a46-0x4abc seg13:0x4a5e-0x4abc]
- The goal choice prices pods: a pod named for i (pod word +0 = 3, or any pod in a kind-7 wave, with DGROUP:0x8680 + 2·(pod word +0x0a) = i) at cost/5, then /3 for a Pirate; any other pod costs a Pirate cost/3 and every other team cost·3. The activity text says 510 for a Pirate whose capture goal is a pod. [BYTES seg4:0x38c0-0x3971 seg3:0x2e84]
- What the taker gets is the kind-1 pod hand-over ([core.md](core.md)): resources, weapons, message 0x56 "Resource Pack Captured! %s Resource Gained." (string 680) and, for a non-Enforcer outside Demon's Gate, crime 2. The pool-11 name is string 926 "Resource Pack^N" (seg3:0x192d-0x193a). [BYTES seg3:0x192d-0x193a]

### The Knight for the player
Called by seg4:0x7e2a when the player is under attack and T(4, tp) > −50; seg13:0xae68 kind 4 builds a KNIGHT (team 0 for a FUZZY requester when T(0, 2) > 50, team 3 for a PIRATE requester, refused for a RENEGADE) with order 1 on the player. The executor's order 1 asks seg13:0x78b8(i, P) (the Knight doubles la, so it seldom refuses); with an attacker k it targets k (act 1), sends 0x80 (1417, no sound: case 127 at seg3:0x1225) to k and runs seg13:0x2714(i, k, 0, −140, 0, 3); a non-Knight helper sends 0x81 (1418 "This Ones For My Buddy, Who You Just Attacked."). The 1417 line shows only when the attacker is the player. [BYTES seg3:0x1225-0x122d]

### seg4:0x6700 (the rivals): the message codes
To each rival claimant j of s's capture goal: seg3:0x6ec(j, 14, s, code) with code 0x66 when j is not team 7 (case 101 at seg3:0x10fb: string 693 "I'm Getting %D Leave It To Me." with %D = (s's +0x32, +0x34, 5), mode 2, no sound) and 0xbf when it is (case 190 at seg3:0x1313: string 2002 "By Law, You Can't Take That. It Contains Evidence!", which needs a team-7 player and never shows in a normal game). The stealer j within 1900 cells sends seg3:0x6ec(s, 14, j, 0x17): case 22 at seg3:0xca6, string 360 "I See You Want %D. Well I'm Taking It!!" with %D = the player's +0x06/+0x08, visible when s is the player. [BYTES seg4:0x6a55-0x6a6c seg4:0x6742-0x674c seg3:0x10fb-0x110c seg3:0x1313-0x1318 seg4:0x6895-0x68a8 seg3:0xca6-0xcb8]

## The computer ships' pace, commentary and virus rules
- **The pilot's pace (AI-11).** The think seg4:0x78 runs on the shared frame counter: DGROUP:0x134e % (10 − max(2·Detail, 5)) = 0 on screen (object +0x1a ≠ 0), or DGROUP:0x134e % (18 − 4·Detail) = 0, or a race wave: no per-ship or per-design term. Detail 0 … 4 gives fast divisors 5, 5, 5, 4, 2 and slow 18, 14, 10, 6, 2; `Detail` DGROUP:0x9208 is the INI value as read (default 3, no clamp), so at Detail = 5 the fast divisor is 0 and the original's `idiv` faults, a case for ADR 0016 decision 4. The design enters through the steer: seg13:0x616 calls seg4:0xbde whenever the accumulator +0x16 < 10 after adding the turn word +0x14 (×3 off screen outside a race), else subtracts 10; the turn word is lo16(1200·body byte +0x1d / T') with T' = SHP thruster·5 ([world.md](world.md#turning)), so a ship with more thrust per body reaches the steer on more frames and re-runs its aim, brake tests, thrust decision and off-screen capture more often. That is the code behind the manual's "faster ships' pilots think faster". The re-plan deadline +0x94 takes constants (now + 3000 in seg4:0x2f98 and step 4f, now + 4000 in seg13:0x6900 and seg4:0x4d00, now + 750 for an Enforcer, now + 300/500/200 in the orders); the gun wait +0xcc = max(1, 7 − 2·DGROUP:0x9000 − DGROUP:0x9334); the weapon wait +0xca = 4·enemies + W+0x28: no speed term. [BYTES seg13:0x3e3-0x430 seg13:0x4ae-0x4d8 seg13:0x616-0x688 seg14:0x22a2-0x22f2 seg6:0xc6d-0xc7b seg4:0xcc4-0xcd2] [MANUAL Editing Ship Bitmaps (1998)]
- **The computer ships' ambulance visit.** The stay shows no text: seg16:0x872's message 0x54 goes to the served ship and seg3:0x6ec drops it for a non-player recipient. Strings 1184 "%D HAS LANDED.." and 2540 "REFUELING %D..." are pushed at seg16:0xf41 and seg16:0x172d, both inside seg16:0xcfe (the visit, state 6, player only) with %D = (14, DGROUP:0x952e, 1). [BYTES seg16:0xf37-0xf48 seg16:0x1723-0x1734] The computer shop's steps are in [core.md](core.md#purchases-seg160x3784).
- **Death lines.** [ship-contact.md](ship-contact.md) has all of seg4:0x7636's lines (1050, 1052, 1054, 1058, 1425). ENG_LANG.DLL has no ids 1051, 1053, 1055 and 1057, and string 1056 "Game Over For Me! I Hit %D." has no reference: no instruction of INSPACE.EXE pushes 0x420. [BYTES INSPACE.EXE all segments] [BYTES ENG_LANG.DLL STRING 66] ids 1050-1058
- **The duel commentary (seg3:0x1d0a seg3:0x2282-0x26fb).** The strings 1710-1747 (the "." lines) are the second line of the activity text's attack branch, built for the watch window (seg13:0x50b0 calls seg3:0x1d0a(a, s, 3) with a = the player, or 100 when s is the player). The entry needs ((2 ≤ s.+0x52 ≤ 4 and not (s = P in a player game)) or a duel wave (DGROUP:0x9320 = 7)), s.+0x58 = s, mode 3 and s.+0x54/+0x56 = (14, P); a Pirate's robbery of the player, a revenge recall on the player (order 2/3/4 with +0x58 = i) and an accepted challenge all qualify, so it is reached outside duels. [BYTES seg3:0x2282-0x22d2 seg13:0x51a4-0x51c5] The reading (E, F averages over the ships k ≠ a in state 0 with order object (14, a); s counts twice; a dead such k other than s resets the Engine sum to −100; n = 0 is forced to 1; both averages are signed `idiv`): [BYTES seg3:0x22d7-0x2382]
  ```
  q = (3·a.Engine)/4; x = word DGROUP:0x8e00 (dealt by P); y = word DGROUP:0x8e04 (taken by P); e = sbyte s.+0x5e; "e<2 ?" = s.+0x5e < 2
  if DGROUP:0x9682 < 3 and DGROUP:0x9680 < 3: 1735
  elif E < 0: (s.+0x5d < 2) ? 1736 : 1738
  elif s dead (+0xec == 0): 1737
  elif a dead: 1745 if a == word DGROUP:0x856a and word DGROUP:0x8562 <= 0;  elif s.+0x5e == 3: 1744;  elif team(s) == 3: 1743;
               elif s.Engine > 65: 1746;  elif s.+0x5e == 0: 1747;  elif s.+0x5d < 2: 1740;  elif byte DGROUP:0x93b6 != 0xff: 1741;
               elif odd wave (test byte DGROUP:0x91f8, 1): 1739;  else 1742
  elif q < E:
      if y > x: if F > 2 and y > 80: (e<2 ? 1710 : 1711)
                elif x > 120 and F < -2 and dword DGROUP:0x1e68 > 900: 1712
                else (e<2 ? 1713 : 1714)
      elif lo16(3x)/5 < y: F > 1 -> (e<2 ? 1715 : 1716); F < -2 -> 1717; else (e<2 ? 1719 : 1718)
      elif a.Engine < E: 1720
      elif F > 2: (e<2 ? 1715 : 1716)
      else: 1721
  elif lo16(3x)/4 < y and a.Engine/2 < E: F > 1 -> (e<2 ? 1722 : 1716); F < -2 -> 1717; else (e<2 ? 1723 : 1724)
  elif x/3 > y: e<2 -> 1725; else (F >= -2 or E >= 35) ? 1728 : 1727
  elif F > 1: (e<2 ? 1730 : 1731)
  elif F < -2 and E < 30: (e<2 ? 1729 : 1727)
  else: 1732
  ```
  [BYTES seg3:0x2386-0x23d0 seg3:0x23d3-0x2485 seg3:0x2488-0x26fb] String 1726 ".Ohhh! I'll See You In Hell!" is unreachable: its branch lies inside e ≥ 2 and tests e < 2 again (seg3:0x261f-0x2641); the one computed id of the function (seg3:0x2cc7) is LoadString's return or 0x44a + byte DGROUP:0xa163, never 1726. The path for mode ≠ 3 or an order object ≠ (14, P) (seg3:0x269e) gives 1733 / 1707 for s byte +0x146 = 0x14, 1734 / 1708 for 0x15 (the first when s's goal is (14, a)), and 458 otherwise. The tallies DGROUP:0x9680/0x9682/0x8e00/0x8e04 are seg4:0x7d36's, cleared by the robbery and the goal choice; DGROUP:0x856a/0x8562 are pod record 0's owner and resources words. [BYTES seg3:0x261f-0x2641 seg3:0x269e] [BYTES ENG_LANG.DLL STRING 107-110] ids 1707-1747
- **Virus rules (AI-09).** All are in ported routines: the hazard step's virus dodge (the nearest on-screen virus within 250 cells: estimate (9, k), act 3), the goal choice's pool-9 attack-object cost, the reactions' step 12 (`rand()` % 3 = 0 and the cooldown passed: target the first pool-9 record in play and ask others with seg13:0x9970), seg13:0x8570's pool-9 gates, seg13:0x7b40's virus reward, the player-activity score 20 (seg4:0x8626), the 0xa7 line of seg4:0x474c and seg4:0x59bc's `rand()` % 5 = 1 for a pool-9 order object. No rule makes the virus an enemy through the team table (pool 9 has no team). [BYTES seg4:0x4fc8-0x55e0 seg4:0x8626 seg4:0x59bc]
- **The New Game TEAM field (TEAM-10).** ISPACE.DLL seg10:0x41cc(team byte, buf) = GetPrivateProfileString("Team" + "s", "Team" + itoa(team + 1), "", 20, INSPACE.INI) into static 326, set at the init when MainShip names a record and on SHIP CBN_SELCHANGE (seg10:0x2978) ([shell.md](shell.md#game-start-dialogs)). [BYTES ISPACE.DLL seg10:0x41e7-0x4243 seg10:0x2a0a seg10:0x2a21]

## Not read
- seg14:0x1b84's design-word block beyond the attitude loop (the store inventory is the roster track's: `+0x4e` and `+0x32` are written twice at seg14:0x1b98/0x20a3 and seg14:0x1e59/0x1e8f). [OPEN] [BYTES seg14:0x1b98-0x20a3]
- The answers 0x2e and 0x2f of seg4:0x5e8e fall to the shared tail seg3:0x14d6 with no text, so their strings 415/416 are not shown by those codes. [BYTES seg3:0x14d6]
- The seg17 help pages of M8 (teams, team relations, team overview).
- Whether a recording agrees: the Pirate's arrival and robbery, the Pirate warning (701, sound 0x30; 699, sound 0x2c), the Knight call (705, 703 with sound 0x37, 697), the helper's announcement 1900-1908 at most once per 20 s of process time, the team flavours in the watch window, the refusals by team, the SPEED DEMONS' cap, the attitude lengths (+0xa4 = now + 8000 and now + 2000) and a computer ship at the ambulance. [OPEN]

## Undefined reads
1. **seg3:0x1d0a's duel commentary with a = 100.** seg13:0x50b0 passes a = 100 when the watched ship is the player; if the entry holds, seg3:0x23d3 reads byte +0xec of ship record 100 (DGROUP:0x717c + 0x15a·100), outside the eight records. A port reads 0 and logs once (ADR 0016). [BYTES seg13:0x51a4-0x51c4 seg3:0x23d3-0x23dd]
2. **seg13:0x78b8(i, j) with j outside 0 … 7.** From the executor j is i's +0x56, which a non-ship order object can leave at any record number; the routine reads i's bytes +0xfc + 9j and +0xfe + 9j, j's +0x5d and team(j) through ship record j. The port guards the bytes (ADR 0016). [BYTES seg13:0x78f6-0x7953]
3. **seg13:0x2e60(x, y, k)** writes byte x +0xf6 + 9y + k: y > 7 or k outside 0 … 9 (after −1 → 9) leaves the record or the 10-word table DGROUP:0x131e. The port drops the write and reads weight 0 (ADR 0016). [BYTES seg13:0x2e81-0x2e86 seg13:0x2f13-0x2f21]
4. **seg13:0x3219's loop** re-reads DGROUP:0x9316 at every test, so a ship built inside it is visited; a port keeps the bound live. [BYTES seg13:0x32b6-0x32f5]
5. **seg16:0x3b18's powerup tries** price from the unchanged roster byte and can buy the same powerup more than once; seg16:0x4030 then writes the roster byte past 5. Defined: a fidelity quirk to keep. [BYTES seg16:0x3dc5-0x3e27 seg16:0x381d-0x385e]
6. **seg13:0x0's fast divisor at Detail = 5** is 0: an `idiv` fault in the original (see "The pilot's pace"). [BYTES seg13:0x3e3-0x3fa]
