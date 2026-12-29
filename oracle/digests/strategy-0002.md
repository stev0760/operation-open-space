# strategy-0002: a game restored again and again in one run of the program, a Command-mode session with the seed forced, and the fire keys in Command mode

- **Date:** 2026-12-29. **Host:** Wine 11.0 old WoW64 with the ExtractIcon patch (`oracle/env.sh` default), Xvfb 1024x768x24 on display `:264` (`ORACLE_ID=154`), a PulseAudio null sink of its own, INI `Size=1 SoundSystem=1 Music=0`. [ORACLE strategy-0002]
- **Prefix:** a copy of the registered prefix of the flown runs, removed afterwards; saved game ORACLE3X (the same SHA-1 before and after the runs), fixture `basic` as `E:`. Pictures that show the pilot's name were deleted; the DGROUP dumps that hold it stay in the bulk. [ORACLE strategy-0002]
- **Bulk (gitignored):** `work/oracle/m5s7b-restore-1` … `-5`, `m5s7b-strat-1` … `-5`, `m5s7b-border-1`; the tools are in `work/world/m5s7/oracle/` (`grab.c`, `seq.sh`, `q2.sh`, `q3new.sh`, `ships.py`, `cmpdumps.py`, `cmptrace.py`, `first.py`, `q3.py`). The wave dumps are those of [setup-0001](setup-0001.md)'s snapshot tool. 11 runs of the program, 15 restores. [ORACLE strategy-0002]
- **The seed is forced in memory.** Three bytes of `srand` in the running program are written, and no file is changed: at INSPACE.EXE seg5:0xc4 the instruction that loads the argument (`8b 46 06`) becomes `mov ax, imm16` (`b8 lo hi`). Every `srand` of the run then seeds with that value: the Enter click, the briefing's repaint, the wave start and the lightning. The per-frame trace is keyed by the frame counter DGROUP:0x1e68. [ORACLE strategy-0002]

## 1. A game restored again in the same process
Route between two restores: ESC in the wave, "Exit", ESC on the intro, OK in Restore Game (ORACLE3X), ESC on the desk, the Navigation row, Enter, ESC on the briefing. Runs `restore-1` and `-2` (seed 1a21 three times, row GAMES), `restore-3` (seeds 5c3b, 0826, d224, row GAMES), `restore-4` and `-5` (seeds 3f77, 1225, ef32, row TOOLS).
- **The ship sheets are gone after Exit.** At the intro after the abort and at the desk after the next restore, the DC and bitmap words of the image slots 0x28 … 0x2f (DGROUP:0x3a38 + 2i, DGROUP:0x3b20 + 2i) are all 0, in each of the 10 aborts; the roster count DGROUP:0x931a is 0 there too. In the next wave the slots of the ships present hold new handles. The ship records keep stale bytes over the abort (design, roster index, object +0x3a). [ORACLE strategy-0002]
- **The same seed gives the same ships.** `restore-1` and `-2`, three restores each: three ships each time, SKY TALON, GOLDEN VIPER and PLATYPUS (SHP 59, 44, 88; roster indices 0, 1, 2; sizes, object +0x22, of 33, 35, 31; slots 0x28 … 0x2a), and the roster block is byte-equal between the restores of a run. [ORACLE strategy-0002]
- **Other seeds, the same row** (`restore-3`): the same three ships in all three restores, while the rocks, the tanks and the icons' places differ with the seed. [ORACLE strategy-0002]
- **A roster that changes between restores** (`restore-4` and `-5`, the same seeds in both, which agree): SKY TALON, EAGLE and COLD HEART; then SKY TALON and EAGLE; then SKY TALON alone. No ship has size 0 in a built slot, the slots of the ships that are gone are 0, and no further ship appears. [ORACLE strategy-0002]
- **Pictures.** The All Ships window (Alt+R) shows one picture for each computer ship, each of its own design; no ship is without a picture and none has another design's. In the TOOLS wave the window is empty 3 s into the wave and filled at about 11 s: the ships had not entered yet. [ORACLE strategy-0002]
- **The first restore of a process differs from the later ones** with the same seed: icon 0 stands at (4976, 1664) in restore 1 and at (3920, 23760) in restores 2 and 3 (`restore-1` and `-2` alike), and the current target at the wave start is BRAVO, CHARLIE, ALPHA in restores 1, 2, 3. The generator's state at the set-up's end is the same (3ef856f3). The cause is not read. [ORACLE strategy-0002] [OPEN]

## 2. A Command-mode session with the seed forced
Key script `q2.sh`: the ORACLE3X wave (row GAMES) in Action mode with INI `StratAsk=0`; counted from the wave's start (ESC on the briefing), F12 at 5 s, "Yes" at 6.5 s, T at 8 s, C at 9 s, then 60 s. Seed 1a21. Runs `strat-3`, `-4`, `-5`.
- **The keys land on the same frames** in all three runs: `PlayMode` 1 at frame 201, order 7 at 202, the mark from icon 1 to icon 2 at 259, the capture order 9 at 299. The order words, marks, targets, ship count, wave state and score values are the same sequence in all three. [ORACLE strategy-0002]
- **The runs are not equal word for word.** The player's position, velocity and heading are equal on every frame up to the parting: `strat-3` against `-4` first differs at frame 389, `strat-3` against `-5` and `-4` against `-5` at frame 323. From frame 400 on they are equal on almost no frame. [ORACLE strategy-0002]
- **The capture** ends at frame 604, 601 and 596, about 16.5 s after the wave's start, and the score goes from 900 to 4900. [ORACLE strategy-0002]
- **What parts first** in `strat-5` is the fuel word DGROUP:0x70ae, which steps at another frame at 322; the velocity differs at 323. In the other pair the velocity parts first (frame 389) and the fuel later (562). The millisecond clock is not forced in these runs; which deadline acts at frame 389 is not read. [ORACLE strategy-0002] [OPEN]
- **After F12** the ship turns through headings 15, 14, 13 to 12 and its speed word goes −30, −22, −16 and stays (`strat-3` … `-5`, `trace-frames.txt`). [ORACLE strategy-0002]
- **The generator** holds the forced seed during the briefing and has drawn 54, 204, 1857 and 1896 numbers by the end of frames 2, 10, 29 and 60 of the wave. [ORACLE strategy-0002]
- **`strat-1` and `strat-2` are not a pair:** after the "Yes" of `strat-1` the INI kept `StratAsk`, so in `strat-2` F12 switched at once with no box. The box holds the game: with it, T arrives about 60 frames earlier, counted in frames, than without. [ORACLE strategy-0002]
- **Reference for a comparison:** the key script, seed 1a21 and the traces of `strat-3`, `-4` and `-5`; frames 0 … 320 can be compared word for word. [ORACLE strategy-0002]

## 3. The fire keys in Command mode, and the border
- **Space, Shift and Z fire nothing in Command mode** (3 runs of 3, after the 60 s): Space held 2 s, Shift held 2 s, Z twice; no gun-shot slot (DGROUP:0x6098 + 0x94·j + 0x76) changes, pools 5, 6 and 10 stay empty, and the weapon count stays 18. After F12 back to Action mode, Space fills shot slots in 3 runs of 3, and Z launches a missile in 2 of 3 (pool 6, count 17; not in `strat-4`, reason not read). [ORACLE strategy-0002]
- **A wave starts without the circuit-board frame in both modes** under Wine: a new game in Command mode (`border-1`) and a restored wave in Action mode (`restore-1`) alike, until the first F12 brings it. Opening and cancelling Options (Alt+G) does not bring it. [ORACLE strategy-0002]
- **Seen once:** 3 s after Options was cancelled the "Cmd Mode:" line was absent with `PlayMode` still 1 (`border-1`, `after-options.png`). [ORACLE strategy-0002] [OPEN]

## Not checked
- Whether the sheets are freed by the exits of a race or Demon's Gate, or by Save & Exit: only "Exit" was used. [OPEN]
- Another saved game restored second; the sheets' pixels (the All Ships pictures are the check). [OPEN]
- A forced clock; the fire keys with Ctrl or the joystick. [OPEN]

## Cleanup
- Stopped at the end, by pid and module id: the runner's programs, Xvfb on `:264` and its null sink; the prefix is removed. [ORACLE strategy-0002]
