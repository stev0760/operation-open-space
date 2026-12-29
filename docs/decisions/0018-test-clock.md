# ADR 0018: The test clock and unattended runs

- **Status:** Accepted (2026-12-22; decision 8 on 2026-12-29). [DESIGN]
- **Scope:** where the port's time comes from, and the port's debug mode: a way to run the game with nobody at the keyboard, no window and no waiting, reached from the command line alone. It serves the tests, the replay of recorded sessions and the soak harness of [PLAN.md](../PLAN.md). It changes nothing a player sees or hears. [DESIGN]
- **Facts:** [timing.md](../re/timing.md) and [rng.md](../re/rng.md) hold the original's timing and seeds, and [ADR 0001](0001-timestep.md) the port's timestep. Each Context bullet keeps only the conclusion the decision needs.

## Context
- **The original takes the time once per pass.** `GetCurrentTime` goes to DGROUP:0x1e50 on every pass of its loop, the wall-clock deadlines compare against that sample, and game time counts frames ([Per-pass work](../re/timing.md#per-pass-work-in-seg70x0), [Game time](../re/timing.md#game-time)). [BYTES seg7:0x1f]
- **The port keeps that shape.** It samples one millisecond tick per pass and schedules its frames from it (ADR 0001 decisions 1, 4 and 5). Game logic takes the time from its host interface. [DESIGN]
- **The seeds come from the same tick.** Each of the three `srand` calls passes the low word of `GetCurrentTime` ([Seeds](../re/rng.md#seeds)), so a run whose tick is known draws known numbers. [BYTES seg2:0x1b65 seg11:0xb22 seg11:0xa4b5]
- **The port's tick has one source, and a few other doors to the system.** Counted in `src/` on 2026-12-22: the tick is read at 51 places in 15 files, all through one function over the system's counter; the loop and the hooks wait on the system at 10 places in 7 files; the calendar (the saved game's date, the greeting, the times of day) is asked at 20 places in 10 files; held keys at 3 places, the pointer and the joystick at 2; 20 places in 12 files open a modal dialog or box with a message loop of its own; the sound output is the only thread. [DESIGN]
- **Play needs no hands in Strategy mode.** A script gives the commands, the game's own pilot flies, and after the debriefing the Navigation window opens by itself. [ORACLE strategy-0001]
- **The original does not repeat itself.** Two runs of one key script agree in kind and not word for word, because its seeds follow the real clock. [ORACLE strategy-0001]
- **No test plays a game.** The tests check single systems and replay recorded waves; whole sessions of the port are run by hand at stage ends, in real time, and the checked builds see only what the tests reach. [DESIGN]

## Decision
1. **One clock, handed down.** The port's time is one interface, `Clock`: the millisecond tick that stands for `GetCurrentTime` and `timeGetTime`. The app owns it and hands it to the layers, and no other code asks the system for the time. The log's stamps come from it too. The sound output thread keeps the device's own timing, which never reaches game logic. [DESIGN]
2. **The calendar is a second interface.** `Calendar` gives the date and the time of day to the saved game's stamp, the greeting and the special times of day. A test fixes it. [DESIGN]
3. **Two clocks.** `SystemClock` is today's monotonic counter and stays the default, so a player's run is unchanged. `ManualClock` moves only when the loop moves it. [DESIGN]
4. **With the manual clock the loop does not wait: it steps the clock to the next due time.** Where the loop would sleep N ms for the next frame or deadline (ADR 0001 decision 1), it adds N to the clock and goes on; a blocking hold, as in the intro, adds its length. The run is the one a machine that is never late gives in real time. Frame counts and wall-clock deadlines advance together, so the game's rules keep their proportions. [DESIGN]
   - With nothing due and no input left, the run ends and reports it. That is the check for a hang. [DESIGN]
5. **A manual-clock run is a function of its inputs:** the game's files, the INI, the saved games, the fixture tree the Navigation window walks, the calendar, the start tick and the input script. The seeds follow from the tick. To keep it so: [DESIGN]
   - Input reaches the game only through the input interface: key and mouse messages, and the held-key, pointer and joystick state, all from the script.
   - The directory walk keeps its sorted order. [ORACLE setup-0001]
   - The screen size is the script's.
   - Nothing a thread does reaches the logic. Sound and music play on a backend with no device that takes its time from the clock, so the music's end notice comes at a clock time.
   - **The determinism test.** CTest runs one script twice and compares a hash of the world at every wave's end; a difference fails the build.
6. **Input is a script of events stamped in clock ticks,** delivered where the window procedure delivers them. A driver that decides from the game's state, as the soak's does, writes what it sent as such a script, so its run replays without it. A modal dialog or box takes its answer from the script through a dialog interface; in a manual-clock run none opens a message loop of its own. [DESIGN]
7. **Two programs use it.** [DESIGN]
   - **The port itself with test switches** (a script file, the manual clock, no window; the names are settled with the code): the whole program, the Windows layer included, under Wine or Windows. This comes first, and with `mingw-x64-san` it is the soak's first vehicle. With the manual clock and a window, the steps paced at a chosen multiple of real time, a recorded run can be watched.
   - **A native runner** built by the `host` presets from the portable libraries, for the address and leak checks of `host-san`. It needs the session's logic (the wave's pass, the briefing, the ambulance visit, the Hall of Justice) to run without the Windows layer, which holds part of it today in the `*_win32.*` and hooks files. The maintainability pass's "platform at the edge" step moves that logic, and the runner is that step's proof.
8. **A debug mode in every build, reached from the command line alone.** Every build carries the switches, the release build included, so that a test on real Windows runs the same scripts as a test under Wine. No menu, key or INI key of the game reaches the manual clock, and the game's own speed controls are untouched (ADR 0001 decision 6). A run without a switch takes the system's doors and is unchanged. The script is read like any other file the port reads: every length and index is checked, and a script that cannot be read ends the run with its line and reason. A fast-forward for players is a remaster idea (M10), not this ADR. [DESIGN]
9. **Runs write under `work/soak/`,** which git ignores: the script, the log, a record per wave, and the ADR 0016 guards and the logged stubs the run reached. A script that pins a regression is committed as a test. The runs use no agents. [DESIGN]

## Alternatives
| Alternative | Verdict |
|---|---|
| Real time under Wine, driven by key events from outside, as the oracle runs are | Kept for the comparisons with the original, which has no other way. Rejected as the port's only unattended run: a night is eight hours of play, a run does not repeat, and it needs a display. [DESIGN] |
| The game's own maximum speed (`FrameRateSet` above 1000, frames back to back) | Rejected. Frame-counted time speeds up and the wall-clock deadlines do not ([Game time](../re/timing.md#game-time)), so the rules change their proportions: a different game. [DESIGN] |
| A real clock scaled by a factor | Rejected as the test clock: a loaded machine makes frames late, so runs differ. Decision 7's paced manual clock gives the watching. [DESIGN] |
| Faking the system's clock from outside the program | Rejected. It leaves the waits, the threads and the held-key reads as they are, and works differently under Wine and on Windows. [DESIGN] |
| A separate simulation core written beside the port | Rejected. Two copies of the logic would drift; the native runner of decision 7 reaches the same end with the one copy. [DESIGN] |

## Consequences
- **The maintainability pass builds the seam.** Its steps 5 and 6 route the direct doors of the Context through `Clock`, `Calendar`, the input interface and the dialog interface; the counts there are the measure. The manual clock, the script and the determinism test come with M5 stage 7 part B's scripted Strategy session, the native runner when the logic is free of the Windows layer, and the soak harness after that. [DESIGN]
- **ADR 0001 stands.** Its rules are the same under both clocks; only decision 1's sleep belongs to `SystemClock`. [DESIGN]
- **What a manual-clock run proves:** that the game's logic holds over long play: no crash, no hang, no finding of the checked builds, no broken invariant, and the same result twice. A failure carries its script and replays. [DESIGN]
- **What it does not prove:** the picture and the sound, which stay with the oracle comparisons; the real loop's lateness, the focus pause and the real timing of messages, which stay with the real-time runs at stage ends; and anything about the original, which keeps the real clock. Against the original the comparison is of distributions, or word for word where a seed can be forced. [DESIGN] [ORACLE strategy-0001]
- **How much play a night covers** is measured when it runs; nothing here rests on a figure. [OPEN]
