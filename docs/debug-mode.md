# The debug mode

The port's program, started with `--script`, plays the game with nobody at the keyboard: a script gives the input and the answers to the dialogs, and the clock moves only when the message loop moves it, so the run waits for nothing and opens no sound device. A run is a function of its inputs (the game's files, the INI, the saved games, the script with its directory tree, and the command line), so the same inputs give the same run. Every build carries the mode, the release build included, and only the command line reaches it. [DESIGN]

A run shows that the game's logic holds over the play the script drives. It does not show the picture, the sound, the lateness of the real loop or the real timing of messages, and it says nothing about the original: see [ADR 0018's Consequences](decisions/0018-test-clock.md#consequences), and the ADR for why the mode is built this way. [DESIGN]

A [driver](#drivers) plays without a script of its keys, the [invariants](#invariants) check the World at every frame, and the [soak](#the-soak) plays many such runs side by side for hours and reports what went wrong. [DESIGN]

## Switches

```
inspace.exe [--game <dir>] --ini <path> --script <file> [--state-log <file>] [--record <file>] [--seed <hex>] [--trial-day <n>] [--window [--pace <n>]]
```

The source is [`src/shell/options.cpp`](../src/shell/options.cpp). [DESIGN]

| Switch | Meaning | Combines |
|---|---|---|
| `--script <file>` | Play the script as a debug run | needs `--ini`; not with `--install` [DESIGN] |
| `--ini <path>` | The run's INI, which must exist and lie outside the game directory | also in a player's run and with `--install` [DESIGN] |
| `--game <dir>` | The game's files, when the program's directory does not hold them ([ADR 0002](decisions/0002-asset-source.md)) | also in a player's run; not with `--install` [DESIGN] |
| `--state-log <file>` | Write the [state log](#state-log) | also in a player's run [DESIGN] |
| `--record <file>` | Write what was delivered and answered, as a script | needs `--script` [DESIGN] |
| `--seed <hex>` | One to four hex digits: every seeding from the clock takes this word. It wins over the script's `set seed` | also in a player's run [DESIGN] |
| `--trial-day <n>` | The edition check takes day `n` of the trial, 1 to 32767, for the day the date gives: days 1 to 14 are the trial, later ones the Limited edition after it ([ADR 0008](decisions/0008-registration.md) decision 5). It wins over the script's `set trial-day` and leaves a registered copy registered | also in a player's run; not with `--install` [DESIGN] |
| `--window` | Show the run's window, at real time | needs `--script` [DESIGN] |
| `--pace <n>` | Show it at `n` times real time, 1 to 1000 | needs `--window` [DESIGN] |

A relative path on the command line starts at the current directory. No two of `--ini`, `--script`, `--state-log` and `--record` may name one file, and neither the state log nor the record may lie in the game directory. A run without `--script` is a player's run. [DESIGN]

What a debug run does differently from a player's run ([`src/app/debug_run.cpp`](../src/app/debug_run.cpp)): [DESIGN]

- It writes only in the INI's directory and to the files the command line names. The INI changes and saved games appear there, so give it a copy. `LocalPath` is the INI's directory, and the INI's `Games` and `Dead` must stay inside it. [DESIGN]
- The INI's `Drive` should be the letter of the script's tree. Another letter walks a disk of the machine, and the log says so. With `Full=1` and `Menu=0` the window is the script's screen; another setting leaves its size to the system. [DESIGN]
- Without `--window` the program runs on a desktop of its own where the system gives one. With it, the machine's keyboard and mouse still do not reach the game. [DESIGN]
- It can run beside a player's run and other debug runs, and a crash opens no system box. [DESIGN]
- An exception ends it as `fatal`, also one that a part of the program catches and goes on from: a player's run logs that one and loses the part alone, a picture or a roster. Three kinds stay out of it: a program file whose icon cannot be read, which has no icon ([ADR 0012](decisions/0012-filesystem-walk.md)); a picture of the desk or the launch scene that does not load, which is a line of the unported paths; and a picture that the wave's blitter cannot load, which is a guard line with the picture's name. The soak's report lists the last two. An abort, as by a check of the standard library, logs `aborted at` with the addresses of the program's functions that were being called. [DESIGN]

## The script

A script is lines of text. The first line is `open-space script 1`. Words are separated by blanks or tabs; `#` starts a comment; a text stands in double quotes, with `\"` and `\\` as its only escapes. Lines end in LF or CRLF. Numbers are decimal or `0x` and hex digits. The words are lower case; key names take any case. The reader is [`src/debug/script.cpp`](../src/debug/script.cpp). [DESIGN]

### Header

`set` lines come before the first event, each setting once. [DESIGN]

| Setting | Arguments | Default | Meaning |
|---|---|---|---|
| `set tick` | 0 ... 4294967295 | 0 | the clock at the start [DESIGN] |
| `set date` | `YYYY-MM-DD HH:MM:SS`, years 1980 ... 2099 | 2001-01-03 12:30:00 | the calendar, which stands still [DESIGN] |
| `set screen` | width 640 ... 7680, height 480 ... 4320 | 1024 768 | the screen's size [DESIGN] |
| `set limit` | ms | none | the run ends as `limit` after this much clock time [DESIGN] |
| `set frames` | number | none | the same after this many frames [DESIGN] |
| `set stuck` | ms, at least 1000 | 60000 | with no input left, this long without a frame, a new screen state or an event is `stuck` [DESIGN] |
| `set seed` | 1 to 4 hex digits | none | as `--seed` [DESIGN] |
| `set trial-day` | 1 ... 32767 | none | as `--trial-day` [DESIGN] |
| `set tree` | letter `C` ... `Z`, `"directory"` | none | the directory the program sees as that drive; a relative one starts at the script's directory [DESIGN] |
| `set unanswered` | `least` or `stop` | `least` | what a question without an answer gets [DESIGN] |
| `set invariants` | `on` or `off` | `off` | check the World's [invariants](#invariants) after every frame [DESIGN] |

### Events

Every other line is a stamp, a verb and its arguments. `+MS` is milliseconds after the stamped line above (the first: after the start tick). `@TICK` is a clock tick, which may not lie before the line above. Events of one tick come in the order of their lines, and all of them reach the program before the pass that samples that tick. [DESIGN]

| Verb | Arguments | Meaning |
|---|---|---|
| `key` | `down` or `up`, KEY | a key goes down or up [DESIGN] |
| `tap` | KEY[+KEY...] [`for` MS] | up to 4 different keys go down in order and up in reverse after MS (1 ... 60000, default 60) [DESIGN] |
| `message` | `alt` or `ctrl`, KEY | the program's Alt+key or Ctrl+key message, without its accelerator [DESIGN] |
| `pointer` | X Y | the pointer stands there [DESIGN] |
| `button` | `left` or `right`, `down`, `up` or `double`, X Y | a mouse button at a point of the screen [DESIGN] |
| `click` | `left` or `right`, X Y [`for` MS] | down and up, as `tap` [DESIGN] |
| `joystick` | `none`, or X Y BUTTONS | the first joystick: X and Y 0 ... 65535, bit `i` of BUTTONS is button `i`+1 [DESIGN] |
| `command` | ID | a menu or accelerator command of the main window [DESIGN] |
| `system` | `minimize`, `maximize`, `restore`, `menus` or `options` | a command of the system menu [DESIGN] |
| `close` | `ask` or `now` | close the window as the player does, or from outside [DESIGN] |
| `focus` | `away` or `here` | the program loses the foreground, or has it back [DESIGN] |
| `navigate` | ACT | an act on the open Navigation window [DESIGN] |
| `start` | | a wave of the tree's root without the Navigation window; only after the intro has measured the speed [DESIGN] |
| `answer` | see below | the answer to a box, dialog, file picker or popup menu [DESIGN] |
| `driver` | `keys`, `strategy`, `action`, `races` or `duels`, SEED; or `off` | a [driver](#drivers) starts or stops [DESIGN] |
| `check` | VALUE, `is`, `below` or `above`, NUMBER | the value must compare so, or the run ends [DESIGN] |
| `note` | `"text"` (ASCII) | a line of the log [DESIGN] |
| `end` | [`closed`] | the run ends well here: with the window open, or closed [DESIGN] |

KEY is a letter, a digit, `esc enter space tab backspace delete insert home end pageup pagedown up down left right shift ctrl alt capslock pause plus minus multiply divide decimal`, `num0` ... `num9`, `f1` ... `f12`, or `vk` and two hex digits of a Win32 virtual key code. `plus`, `minus`, `multiply`, `divide` and `decimal` are the keypad's. [DESIGN]

VALUE is one of: [DESIGN]

| Value | Meaning |
|---|---|
| `state` | the screen: 0 intro, 1 wave, 2 debriefing, 3 briefing, 4 game over, 5 high scores, 6 ambulance, 7 help, 8 Hall of Justice, 9 ending ([`src/shell/game_state.h`](../src/shell/game_state.h)) [DESIGN] |
| `wave`, `seconds`, `score`, `credit` | the wave's number and seconds, the score, the credit in hundredths of an icon [DESIGN] |
| `ships`, `icons` | ships of the wave alive, icons left [DESIGN] |
| `kind` | the wave's kind: 6 a race, 7 a duel ([races.md](re/races.md)) [DESIGN] |
| `race` | 0 outside a race, 1 before the gun, 2 while it runs, 3 over [DESIGN] |
| `laps`, `flag`, `place` | the player's finished laps, next flag (from 0) and place as counted last [DESIGN] |
| `opponents` | the other ships alive that have not left the wave [DESIGN] |
| `frames` | frames the program ran [DESIGN] |
| `playing`, `navigation` | 1 or 0: not paused; the Navigation window is open [DESIGN] |
| `edition`, `trial-day` | what the last edition check left: the edition (-1 registered, 0 Limited, 1 the trial, 2 the 35-day form) and its day ([shell.md](re/shell.md#intro-and-title-screen), **Editions**) [DESIGN] |

### Answers and acts

An answer is not delivered at its tick: it waits there, and is taken when the program asks. The forms are: [DESIGN]

| Line, after the stamp | Note |
|---|---|
| `answer box NAME [always] [after MS] with BUTTON` | BUTTON is `ok cancel abort retry ignore yes no` [DESIGN] |
| `answer dialog NUMBER [always] [after MS] with ACT [; ACT...]` | NUMBER is the dialog's template; the acts must close it [DESIGN] |
| `answer pick NAME [always] [after MS] with "path"` or `with cancel` | a file picker [DESIGN] |
| `answer popup NAME [always] [after MS] with ID` or `with none` | a popup menu [DESIGN] |

The log names every question the program asks (`box regenerate-ini answered by line 4`, `dialog 194 not answered`), which is how to find a NAME or NUMBER. Answers of one name are used once each, in the order of their lines. An `always` answer serves every further question of its name; of several, the last line that is due. `after` lets up to 3600000 ms of clock pass before the answer. An answer that was never asked for is logged at the end. [DESIGN]

Without an answer and with `unanswered least`, a box gets its least button (Cancel, No, Abort, or OK alone), a dialog is cancelled, a picker picks nothing and a popup menu chooses nothing. With `unanswered stop` the run ends. A button, act or menu item that does not fit, and a dialog that stays open, end the run either way. [DESIGN]

| ACT | On |
|---|---|
| `press ID` | a push button; 1 and 2 (OK, Cancel) work without a button [DESIGN] |
| `row ID N`, `text ID "start"` | a list or combo box: row N from 0, or the first row that starts so [DESIGN] |
| `any ID N` | the same, with N counted round the list, whatever its length; an empty list stays as it is [DESIGN] |
| `double ID` | a double click on a list box [DESIGN] |
| `check ID on` or `off` | a check box or radio button [DESIGN] |
| `write ID "text"` | replaces an edit control's text [DESIGN] |
| `slide ID N` | a scroll bar's thumb [DESIGN] |

An act on a disabled control does nothing. [DESIGN]

A box or dialog that closes leaves the main window its paint, as in a player's run ([ADR 0013](decisions/0013-wave-drawing-and-input.md) decision 3). In a wave that paint seeds the generator, so what a script plays after an answered box depends on the tick of the answer. A key within 500 ms of the end of one of the game's dialogs is dropped, as the original drops it; a message box holds no key ([shell.md](re/shell.md#game-start-dialogs), "Around the dialog"). [DESIGN]

### The script's end

`end` must be the last line. A script without it gets one after its last event, plus the time its answers take, plus the `stuck` time, plus 60000 ms: a game that stands still ends as `stuck` first. A window that closes before the end is `closed`, unless the next thing the script has is `end closed` (keys and buttons going up aside). [DESIGN]

### Limits

| What | Most |
|---|---|
| the file | 33554432 bytes (32 MiB) [DESIGN] |
| a line | 1000 bytes [DESIGN] |
| a quoted text | 260 bytes, UTF-8 [DESIGN] |
| events, answers and acts together | 1000000 [DESIGN] |
| the script's length, and `set limit` | 2147483647 ms [DESIGN] |
| a NAME of an answer | 40 characters of `a-z`, `0-9` and `-` [DESIGN] |

### Error texts

A script that cannot be read gives `bad-script`, with `line N:` before the reason when one line is at fault. `...` stands for the script's own words or for a bound. [DESIGN]

| Reason | When |
|---|---|
| `the script does not open`, `the script is empty`, `the script is longer than 33554432 bytes` | the file [DESIGN] |
| `the first line is not "open-space script 1"` | line 1 [DESIGN] |
| `the line is longer than 1000 bytes`, `a byte is no text`, `a text has no closing quote`, `a text has an escape other than \" and \\`, `a text is longer than 260 bytes` | a line's bytes [DESIGN] |
| `the line starts with neither a tick nor "set"`, `"..." is no verb`, `"..." is no setting`, `"..." follows the end of the line`, `a line follows the end` | a line's form [DESIGN] |
| `a setting stands after the first event`, `the setting ... is given twice` | the header [DESIGN] |
| `... is missing`, `... is not a number: "..."`, `... is outside LOW ... HIGH: ...`, `"..." is not one of ...` | an argument [DESIGN] |
| `"..." is no key`, `"..." is no driver`, `"..." is no value`, `"..." is no button`, `a chord has more than 4 keys`, `a chord names a key twice` | a name [DESIGN] |
| `the date is not YYYY-MM-DD HH:MM:SS`, `the year is outside 1980 ... 2099: ...`, `there is no such day`, `the seed is not one to four hex digits`, `the drive is not a letter from C to Z`, `the name is not 1 to 40 of a-z, 0-9 and -` | a value's form [DESIGN] |
| `the tick lies before the line above`, `the script is longer than 2147483647 ms`, `the script has more than 1000000 events` | the stamps and the counts [DESIGN] |

### Two examples

Both use the inputs of the tests: the INI and the small directory tree in `tests/debug/`. Copy them first, from the repository's root: [DESIGN]

```
mkdir -p work/try && cp -r tests/debug/. work/try/
```

Save this as `work/try/first.txt`. It goes through the intro and New Game into the first wave. [DESIGN]

```
open-space script 1
set tick 1000
set tree T "tree"
+0 answer box regenerate-ini with ok
# Esc twice ends the intro, which asks two dialogs: New Game.
+3000 answer dialog 267 with press 1
+0 answer dialog 321 with press 1
+0 tap esc
+5000 tap esc
+8000 check navigation is 1
# Row 0 of the directory list is the drive's root.
+0 navigate row 101 0
+500 navigate press 1
+5000 check state is 3
+15000 tap esc
+2000 check state is 1
+0 check wave is 1
+0 note "in the first wave"
+1000 end
```

```
tools/debug/run.sh -d work/try work/try/first.txt
```

Save this as `work/try/drive.txt`. The key driver plays for two minutes of game time. [DESIGN]

```
open-space script 1
set tick 1000
set seed 1f
set limit 200000
set tree T "tree"
+0 answer box regenerate-ini with ok
+0 answer dialog 267 always with press 1
+0 answer dialog 321 always with press 1
+0 driver keys 7
+120000 check frames above 100
+0 end
```

```
tools/debug/run.sh -d work/try work/try/drive.txt
```

[`tests/debug/strategy.txt`](../tests/debug/strategy.txt) is an example of whole games: ten minutes of the driver `strategy`, with the answers it needs. [DESIGN]

```
tools/debug/run.sh tests/debug/strategy.txt
```

The races and duels have scripts of their own. [DESIGN]

| Script in `tests/debug/` | What it plays | Needs |
|---|---|---|
| `race.txt` | a race on the Lazy Loop from Navigation to the debriefing behind the finish | CTest plays it [DESIGN] |
| `race-wide.txt` | a lap on a 1920 x 1080 screen at `Size` 0, which wants an INI of its own (CTest writes it) | CTest plays it [DESIGN] |
| `race-small.txt` | a race of four ships at 640 x 480 and `Size` 2, where the original's line-up goes wrong ([ADR 0019](decisions/0019-mended-faults.md) decision 5); it wants an INI of its own (CTest writes it) | CTest plays it once [DESIGN] |
| `speedway.txt` | the SDi Speedway alone, five laps | a [registered copy](#a-registered-copy) [DESIGN] |
| `grand-prix.txt` | the Grand Prix with four ships, one lap | a registered copy [DESIGN] |
| `duel.txt` | a duel in Dodge City, won and left by the gate | a registered copy [DESIGN] |

## The end of a run

The program prints one result line on standard error, among its log lines, and exits with the outcome's code ([`src/debug/result.cpp`](../src/debug/result.cpp)). [DESIGN]

```
inspace: debug run: ended after 39500 ms and 2643 frames, at tick 40500
```

A `: detail` follows where there is something to say, such as `line 2: "jump" is no verb`. [DESIGN]

| Outcome | Code | Meaning |
|---|---|---|
| `ended` | 0 | the script ran to its end, the window as `end` expects it [DESIGN] |
| `refused` | 2 | the run could not start: the command line, a file it names, the window [DESIGN] |
| `check-failed` | 10 | a check did not hold, or `end closed` found the window open [DESIGN] |
| `stuck` | 11 | nothing due and no input left for the `stuck` time, or the clock stood still [DESIGN] |
| `limit` | 12 | `set limit` or `set frames` was reached [DESIGN] |
| `bad-script` | 13 | the script could not be read [DESIGN] |
| `fatal` | 14 | an exception left the program, or a part of it caught one and went on [DESIGN] |
| `closed` | 15 | the window closed before the script's end [DESIGN] |
| `unanswered` | 16 | a question had no answer that fits, or an event could not be delivered (no Navigation window for `navigate`, `start` in the intro's measuring) [DESIGN] |
| `broken` | 17 | an [invariant](#invariants) did not hold after a frame [DESIGN] |

A crash leaves no result line, and its exit code is the system's: 3 for an abort, else the exception's code, of which Wine hands on the low byte (5 for an access violation, 29 for a trap of the checked build). [DESIGN]

The log also has a line for every change of the screen, with the wave, its kind and seconds, the score and the icons captured in the game: [DESIGN]

```
inspace: debug run: state 3 -> 1 at tick 21545, wave 1, kind 0, 0 s, score 0, 0 captured
```

## Invariants

With `set invariants on` the World is checked after every frame against conditions that hold whatever the game plays, so that a fault shows at the frame that makes it. A check changes nothing and draws no number: a run with them and one without have the same state log. The list, with the original's evidence for each condition, is [`src/world/invariants.cpp`](../src/world/invariants.cpp). [DESIGN]

The conditions are `pool-storage`, `pool-in-use`, `ship-count`, `pool-roles`, `link-slots`, `held-ends`, `callbacks`, `ship-systems`, `ship-heading`, `ship-mass`, `ship-indices`, `roster-size`, `play-mode`, `play-rectangle`, `positions`, `ambulance`, `counts`, `effect-count`, `smoke-count`, `order-word` and `directory`, and the seven of the table below, which hold in a wave alone. `play-rectangle` says that the rectangle the wave's drawing is clipped to lies inside the view of the `Size` in force ([ADR 0006](decisions/0006-window-scaling.md) decision 6). Outside a wave (the wave, the ambulance's visit and the help are inside) only those hold that no wave set-up makes: `pool-storage`, `pool-in-use`, `pool-roles`, `roster-size`, `play-mode`, `ambulance` and `counts`. [DESIGN]

| Condition | What it holds |
|---|---|
| `player-on-screen` | the player's ship in play lies in the view's boxes, so that what stands round it moves; not before the first frame, while the view flies to another ship, or while the ambulance has the ship [DESIGN] |
| `race-course` | in a race: the course, 1, 5 or 10 laps, a difficulty of 0 to 2, an opponents' speed of 0 to 5 and the course's counts, for a player and the demo alike [DESIGN] |
| `race` | the race's state bytes, the countdown, the place, the flags of the finish line and of the wall pass, and the size of the passage table [DESIGN] |
| `race-ships` | each ship's race status, flag, laps, tank, handicap and last wall hit, and the order of the line crossings of the ships that the race began with [DESIGN] |
| `race-posts` | the course's flags and posts stand at the table's places [DESIGN] |
| `duel-gate` | in a duel the gap of gate 0 is not below 72. It has no upper bound, as every further trigger opens the gate by another step ([races.md](re/races.md#the-duels-rules)) [DESIGN] | 
| `first-gate` | in any wave but a duel the speed of gate 0 is 0 ([ADR 0019](decisions/0019-mended-faults.md) decision 4) [DESIGN] |

The first condition that does not hold ends the run as `broken`, code 17. The detail of the result line is the breach: the condition, the record that broke it by pool and number, the word with its offset or its DGROUP address, its value, and what it may be. [DESIGN]

```
inspace: debug run: broken after 17926 ms and 1136 frames, at tick 702094781: positions: pool 3 record 48: object word +0x4 is -17816, outside -10240 ... 27648
```

To read one: the frame is the first at whose end the condition failed, so the cause lies in that frame, or in the act just before it in `record.txt`. The offsets are those of [structs.md](re/structs.md), and the comment above the condition in `invariants.cpp` names the original's writers of the word. A breach is a fault of the port, a quirk of the original that the condition does not know, or a condition that is wrong; the last two are settled by the original's bytes, never by a wider margin alone. [DESIGN]

## State log

`--state-log` writes a text file with a digest of the World's parts at every frame ([`src/debug/state_log.h`](../src/debug/state_log.h)). [DESIGN]

| Line | Meaning |
|---|---|
| `open-space state log 1` | the first line [DESIGN] |
| `parts random objects ...` | the names of the digests, in order [DESIGN] |
| `f FRAME TICK STATE HEX ...` | a frame; one digest of eight hex digits per part [DESIGN] |
| `s TICK FROM TO` | the screen state changed [DESIGN] |
| `w WAVE TICK FRAME name=value ... HEX ...` | a wave ended: its totals and digests [DESIGN] |
| `b NAME TICK FRAME POOL REC` | an invariant did not hold after this frame; -1 -1 when no record broke it [DESIGN] |
| `e WORD TICK FRAME` | the run ended with this outcome; a player's run and a crashed run have no such line [DESIGN] |

The file is flushed at each wave's end and at the run's, so a crash loses what came after the last flush. To compare two logs: [DESIGN]

```
python3 -I tools/debug/compare_state_logs.py A.log B.log
```

It prints `equal: N frames, M waves`, or the first place that differs with its frame, tick and parts. A log without its `e` line is reported as cut off and compared as far as it goes. Exit code 0 is equal, 1 different, 2 unreadable. [DESIGN]

## Running under Wine

[`tools/debug/run.sh`](../tools/debug/run.sh) runs one script with the built program, in a Wine prefix under `work/wine/`, without a display. Build a Windows preset first (`mingw-x64` is the default; `-p` picks another). [DESIGN]

```
tools/debug/run.sh [-p PRESET] [-l LABEL] [-d DIR] [-g GAME [-r FILE]] [-w NAME] SCRIPT [SWITCH...]
```

- `-d DIR` holds `INSPACE.INI` and any `GAMES`, `RETIRED` and `DEAD` directories (default: the script's directory). The tree is taken from beside the script. [DESIGN]
- `-l LABEL` names the run's directory, `work/soak/LABEL` (default: the script's name). It is made anew and holds `script.txt`, `run.log`, `state.log`, `record.txt`, the INI and saves as the run left them, and `start/` with them as they were. [DESIGN]
- `-r FILE` is an INI with the section `[Registration]` of a registered GAME. The run's INI has the section while the run plays, and nothing that stays of the run does. [DESIGN]
- `-g GAME` is the game's files, `-w NAME` the prefix (default `debug`). Further words go to the program, such as `--seed 1f` or `--window --pace 4`. [DESIGN]
- It exits with the program's code, 124 after `RUN_TIMEOUT` seconds of real time (default 3600), 2 for a line it cannot read. [DESIGN]

To play a run again from its record and compare: [DESIGN]

```
tools/debug/run.sh -l again -d work/soak/drive/start work/soak/drive/record.txt
python3 -I tools/debug/compare_state_logs.py work/soak/drive/state.log work/soak/again/state.log
```

A run without a display leaves two bitmaps of Wine's behind for each window it opens, so GDI handles can be counted only in a run with `--window`. [DESIGN]

### A registered copy

The full game's races and the duel need a registered copy ([ADR 0008](decisions/0008-registration.md)). It is made once with the install step (`inspace.exe --install`) and kept under `work/soak-reg/`, which is never tracked: `GAME/` holds the files, `registration.ini` the section `[Registration]` alone. The values stay in the INIs there and in the INI of a run while it plays. [DESIGN]

```
tools/debug/run.sh -g work/soak-reg/GAME -r work/soak-reg/registration.ini tests/debug/duel.txt
```

## Running on Windows

Put `inspace.exe` (the preset `mingw-x64-release` builds it), a copy of `tests/debug` (INI, tree), the script and the game's files (here in `game`) in one folder, and in `cmd` there: [DESIGN]

```
start /wait "" inspace.exe --game game --ini INSPACE.INI --script first.txt 2>run.log
```

```
echo %ERRORLEVEL%
```

The program is a window program, so `start /wait` is what makes `cmd` wait for it; `run.log` holds the log and the result line. This form runs under Wine's `cmd`; a run on real Windows is not recorded. [OPEN]

## A fault as a regression test

1. Run the script that shows the fault with `--record` (the wrapper always does). The record holds what was delivered and answered, needs no driver, and is written line by line, so it leads up to a crash. [DESIGN]
2. Copy `work/soak/LABEL/record.txt` to `tests/debug/NAME.txt` and cut what the fault does not need. Its tree path is relative to its own directory. Run it after each cut. Copy nothing else from there: `run.log` and the run's `INSPACE.INI` hold directories of the machine. [DESIGN]
3. Add a `check` that fails with the fault and holds without it, and an `end`. A crash or a hang needs no check: the run does not end with 0. The record of a run that ended another way than by its `end` line has no `end`, and a check that failed is already its last line. [DESIGN]
4. In [`tests/debug_run_test.cmake`](../tests/debug_run_test.cmake), before the ends that are not good, add `play(NAME "${IS_INPUTS}/NAME.txt")`. It fails unless the run ends with 0. `play` gives the run the tests' INI and tree and no saved games. A script that needs an INI of its own has it written to `${IS_WORK}/NAME/INSPACE.INI` first, as `call-in` has. A script that hangs on its start tick gets `expect_line(NAME "PATTERN")` too, which fails when the log no longer has the line that the script is for. [DESIGN]
5. Run `ctest --preset mingw-x64 -R debug_run`. [DESIGN]

The determinism test is that same CTest entry, `debug_run` ([`tests/debug_run_test.cmake`](../tests/debug_run_test.cmake)): it plays `session.txt`, `strategy.txt`, `action.txt` and `race.txt` of `tests/debug/` twice each and then the first run's record, and each script's three state logs must be equal. `race.txt`'s log must also show the race finished in first place. It also reads the logs of `strategy` and `action` with the soak's own reader, plays `race-wide.txt` and `race-small.txt`, plays the scripts that each pin one fault and the one of the trial's day (`trial.txt`, by its own setting and under `--trial-day`), and checks the outcomes that are not good, `fatal` aside, with their exit codes. It is skipped without the game's files, and it covers only what those scripts reach. The scripts that need a registered copy are not CTest's; the [soak](#the-soak) plays them. [DESIGN]

## Drivers

A driver is a player without hands: after each step of the program it gets a `StateView` (the check values, the rows of the Navigation window's list, what a computer ship last asked of the player, and the World, read only) and appends events, and it can change the game by events alone ([`src/debug/event_source.h`](../src/debug/event_source.h)). It draws from a generator of its own, never the game's, and what it sends lands in the record, so a replay runs without it. Its line in a script names it and gives its seed: [DESIGN]

```
+0 driver strategy 28
```

| Driver | What it plays |
|---|---|
| `keys` | random keys in a wave, and the least that leads to the next one in between ([`key_driver.h`](../src/debug/key_driver.h)) [DESIGN] |
| `strategy` | whole games in Command mode ([`game_driver.h`](../src/debug/game_driver.h), [`strategy_wave.h`](../src/debug/strategy_wave.h)) [DESIGN] |
| `action` | whole games by the ship's own controls, or by the joystick when the INI's `JoyStick` is 1 ([`action_wave.h`](../src/debug/action_wave.h)) [DESIGN] |
| `races` | whole games that look for races, by the ship's own controls [DESIGN] |
| `duels` | whole games that look for duels, in Command mode [DESIGN] |

`strategy`, `action`, `races` and `duels` go from the intro through New Game, Navigation, the briefing and up to 26 waves to the end of the game, and into the next one: [DESIGN]

- **A wave has a plan,** drawn when it begins and noted in the log. `strategy` gives orders with the letter keys: it captures, attacks ships, icons and guns, calls the ambulance, grants requests, and leaves by the gate, now and then by self-destruction. `action` flies to one aim after another, shoots, changes weapons and flies out by a gate. Demon's Gate, which knows no Command mode, is flown by hand, and races and duels go as below. A game that lasts as long as the driver wants is dropped by Esc. [DESIGN]
- **Navigation.** `races` and `duels` choose a race or a duel four times in five when the list has one. For a race or a duel every driver of whole games makes the choices of the box; one time in four the box stays as the INI has it. [DESIGN]
- **A race** is flown by every driver with the ship's own controls ([`race_wave.h`](../src/debug/race_wave.h)): the driver waits for the gun, rounds the flags, takes a tank when fuel is low, crosses the line and leaves by the gate. Now and then it ends the race by Esc or by the ship's own end; behind its finish it waits for the others, crosses again, presses Esc or takes the exit box. [DESIGN]
- **A duel** is fought until no opponent is left, then the ship leaves by the gate ([`duel_wave.h`](../src/debug/duel_wave.h)). `strategy` and `duels` mostly fight with orders in Command mode (without F12 leading there, by hand), `action` and `races` by hand. Now and then the ship leaves before the gate shuts, by Esc or by its own end. [DESIGN]
- **Each race and duel has its time:** 120 s to the gun, 90 s from flag to flag, 60 s and 130 s a lap for the race, 140 s for the others and 60 s to the gate; 420 s for a duel, 30 s of it without an opponent, and 60 s to its gate. What takes longer is left by the exit box with a note such as `race: stopped: no gun in 120 s`. [DESIGN]
- **Beside the plan** come the displays, orders to other ships and defenders, the menus' commands, the size of the picture, the speed, the options, a window minimised and restored. The menu's commands are sent whether or not the menu greys the item, so a fault met behind one is a player's only if the item can be chosen there. [DESIGN]
- **The dialogs are the script's part.** [`tests/debug/strategy.txt`](../tests/debug/strategy.txt) and [`action.txt`](../tests/debug/action.txt) hold the answers that the drivers' ways need. Without `answer box command-mode-f12 always with yes` the least answer keeps the game in Action mode, and `strategy` only leaves its waves. [DESIGN]
- **Every screen has a patience,** from one minute to four. A screen, a wave or a Navigation window that does not end by then, or a wave whose seconds stand still for a minute, makes the driver give up: a note `driver: no way out of state 6 after 180 s`, and a check that cannot hold, so the run ends as `check-failed`. The record holds both and ends the same way. [DESIGN]

Another driver is a class derived from `Driver`, with its name in `make_driver` and `is_driver`; another way to play the waves is a `WavePlayer` ([`wave_player.h`](../src/debug/wave_player.h)) for the `GameDriver`. [DESIGN]

## The soak

[`tools/debug/soak.py`](../tools/debug/soak.py) plays many debug runs side by side for hours, each with a driver and with the invariants on, keeps those that did not end well, plays them once more from their records, and writes a report. It plays the checked build `mingw-x64-san` unless told otherwise, under Wine and without a display. [DESIGN]

A soak of an hour, eight runs at a time: [DESIGN]

```
tools/debug/soak.py first
```

With a [registered copy](#a-registered-copy) and its scripts: [DESIGN]

```
tools/debug/soak.py full --game work/soak-reg/GAME --registration work/soak-reg/registration.ini --scripts speedway,grand-prix,duel
```

A night, to half past six, fourteen at a time: [DESIGN]

```
tools/debug/soak.py night --until 06:30 --jobs 14
```

It needs the preset built, the game's files, and MinGW's `i686` compiler for the [trees](#what-the-runs-play). A run takes about 300 MB of memory. A build may go on beside it, as it plays copies of the programs. Ctrl+C stops the runs and writes the report of what has ended. [DESIGN]

| Option | Meaning |
|---|---|
| `--hours H`, `--until HH:MM`, `--runs N` | how long: hours (default 1), a time of day, or so many runs after the first round [DESIGN] |
| `--jobs K` | runs side by side (default 8) [DESIGN] |
| `--game-hours G` | game time of a run (default 2) [DESIGN] |
| `--presets LIST`, `--program PATH` | the builds that play, with commas between, or a program of another place [DESIGN] |
| `--trees LIST` | some of the trees (default all) [DESIGN] |
| `--seed S` | the same seed, with the same settings, plans the same runs (default from the clock) [DESIGN] |
| `--keys PERCENT` | the share of the driver `keys` among all runs (default 15) [DESIGN] |
| `--races PERCENT`, `--duels PERCENT` | of the runs that play whole games, the share of the drivers `races` and `duels` (default 10 each, together at most 100); 35 % of what is left are `action`, the rest `strategy` [DESIGN] |
| `--scripts LIST` | scripts of `tests/debug/`, by name without `.txt`, that the first round plays as they stand [DESIGN] |
| `--checks FILE` | script lines for every run after its driver starts [DESIGN] |
| `--silence SECONDS` | a run whose log and record do not grow for so long hangs (default 300) [DESIGN] |
| `--timeout SECONDS` | and so does one of so much real time (default 3600) [DESIGN] |
| `--floor GB` | no run starts with less of the disk free (default 20); at half of it the runs in play are stopped [DESIGN] |
| `--game DIR`, `--prefix NAME`, `--work DIR` | the game's files, the Wine prefix under `work/wine/` (default `soak`), another place than `work/` [DESIGN] |
| `--registration FILE` | an INI under `work/` with the section `[Registration]` of a registered `--game`, which must be given. Every run's INI has the section while it runs. Nothing that the soak keeps or prints has a value of it of three digits or more, or the name of the copy's owner ([`tools/debug/soak_registration.py`](../tools/debug/soak_registration.py)). A first round that does not play the registered edition ends the soak [DESIGN] |

The exit code is 0 when every run ended well, 1 when some did not, 2 when the soak could not run or was broken off by its set-up, 130 after Ctrl+C. [DESIGN]

Two soaks at a time need two names and two prefixes. When the time is over no run starts any more, and those in play go on to their ends; one that is still in play half an hour later is stopped and reported. [DESIGN]

### What the runs play

Each run is drawn from the soak's seed and its own number ([`tools/debug/soak_plan.py`](../tools/debug/soak_plan.py)): the driver with its seed, the date, the screen's size, the INI (among it `Size`, `Detail`, `Complex`, the frame rate, the sound, the joystick, a window in place of the full screen), saved games of made-up pilots, and the answers to the dialogs. A quarter of the runs that play whole games close the program at their end as a player does. [DESIGN]

The INI also has the choices of the two boxes (`Racers`, `RaceDiff`, `RaceLaps`, `RaceOpp`, `Duelers`, `DuelDiff`, `DuelOpp`), now and then one outside its list, and in one run of ten each `Path` is the tree's root or every directory, which makes a race in a directory ([races.md](re/races.md#the-generators-race-in-an-ordinary-directory)). Without a registered copy a fifth of the runs take a day of the trial or shortly behind it (days 1 to 18), and every run of `duels` one of days 1 to 14; the trial has every race and the duel, the Limited edition behind it does not ([ADR 0008](decisions/0008-registration.md)). No tree can hold a race's or a duel's row, as the program lists directories by their short names. [DESIGN]

The trees are made by [`tools/debug/make_trees.py`](../tools/debug/make_trees.py) into `work/soak-trees/`: `small` (the tests' tree), `basic`, `wide`, `deep`, `crowd` (600 programs in one directory; its runs take several times as long), `vast` (588 directories) and `odd` (broken programs, names that are not ASCII). [DESIGN]

The first round is one run of six minutes of game time for each program and tree, and each script of `--scripts` with each program. When one of them is refused or reaches no wave, the set-up is wrong: the soak is broken off, and that run is kept. [DESIGN]

A run that ends well leaves its line in the summary and nothing else. Those of the first round and one in fifty of the others are played again from their records before that, and must be the same run: the same frames, waves, icons, log lines and questions. [DESIGN]

### The directory

| In `work/soak/NAME/` | What |
|---|---|
| `report.md` | the report, written at the end [DESIGN] |
| `summary.json` | a line for each run and each replay, written when it has ended [DESIGN] |
| `plan.json` | the settings, and every run as it was planned [DESIGN] |
| `run-0118/` | a run that did not end well: `script.txt`, `record.txt`, `run.log` (its last 2 MB; of a signature's eleventh run on, 100 KB), `INSPACE.INI` as the run left it, `start/` with the INI and the saved games as they were, `tree` as a link [DESIGN] |
| `again-0118/` | the same run played from its record [DESIGN] |
| `bin/` | the programs that played; gone when every run ended well [DESIGN] |

The report, `summary.json` and `plan.json` name no directory of the machine and no account; the runs' logs and INIs do. A tool that was killed leaves a `summary.json` that is whole up to its last line: `tools/debug/soak.py --report NAME` writes the report from it. A soak never writes over another, so its directory is removed by hand. [DESIGN]

### The report

- **The headline** says `no failure`, or how many kinds there are. `broken off` means that the set-up failed, and `did not play` that no run ended: both say why. [DESIGN]
- **Failures** are grouped by signature, which is the same text for runs that ended the same way. Each group has an example with its command, the runs in it, and how many of those that were played again ended the same. One that never does is no run of its inputs alone, and that is the first thing to look into. [DESIGN]
- **Unported paths** and **guards that fired** are the log's `unimplemented:` lines, with the number of runs that had each: features that play reaches and the port lacks, and [ADR 0016](decisions/0016-undefined-reads.md) guards. Neither is a failure. [DESIGN]
- **Races and duels** is a table by course and by number of opponents: entered, finished (a duel won counts), left (by the gate or the exit box before the finish), died and given up (the driver's time was over), with the reasons for giving up. The driver `keys` does not tell how its races and duels ended. [DESIGN]
- **Coverage** has the screens, the kinds of wave, and what the runs aim at and did not reach. A path that is missing there has not been tested, whatever the headline says. [DESIGN]

| Signature | Meaning |
|---|---|
| `broken NAME` | the invariant that did not hold; the example has the breach [DESIGN] |
| `check of the standard library: ...` | an index or an iterator outside its container, with the container's type; the replay adds the function, its line and its caller [DESIGN] |
| `crash N (...)`, `crash by signal N` | the process ended by a fault, a trap of the checked build among them; the replay adds the function and the line [DESIGN] |
| `fatal: ...` | an exception, by its text [DESIGN] |
| `hang` | the log and the record stood still, or the time was over; the last lines of the logs tell whether it is one fault or several [DESIGN] |
| `no way out of ...` | the driver gave up [DESIGN] |
| `in play for too long after the soak's time` | stopped half an hour after the end [DESIGN] |
| `a log without end after "..."` | the log grew to 512 MB [DESIGN] |
| `a run that ended well does not repeat` | its replay was another run; the example says in what [DESIGN] |
| `more than 1024 MB of memory` | a run takes about a quarter of that [DESIGN] |
| `reached no wave` | in the first round [DESIGN] |
| `check failed: ...`, `stuck`, `closed`, `unanswered: ...`, `refused: ...`, `bad-script: ...` | as the [outcomes](#the-end-of-a-run) of a debug run [DESIGN] |

### From a failure to its cause

The report gives the command that plays the example again, with the program that met it. It says whether the run ends the same, and exits with 0 or 1: [DESIGN]

```
tools/debug/soak.py --replay night 118
```

To play it with the program as it is built now, with a state log, into `work/soak/record/`: [DESIGN]

```
tools/debug/run.sh -d work/soak/night/run-0118/start work/soak/night/run-0118/record.txt
```

A change of the game's rules changes the play, and the record's keys then no longer fit: a record that ends as `unanswered` or `check-failed` after a fix proves nothing. `script.txt` in place of `record.txt` plays the run with its driver. From there on it is [a regression test](#a-fault-as-a-regression-test). [DESIGN]

What the soak does not see: the picture and the sound, handles that are not released (Wine does not tell their number), and, without a registered copy, what the edition locks outside the trial's days. [DESIGN]
