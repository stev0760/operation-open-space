# The debug mode

The port's program, started with `--script`, plays the game with nobody at the keyboard: a script gives the input and the answers to the dialogs, and the clock moves only when the message loop moves it, so the run waits for nothing and opens no sound device. A run is a function of its inputs (the game's files, the INI, the saved games, the script with its directory tree, and the command line), so the same inputs give the same run. Every build carries the mode, the release build included, and only the command line reaches it. [DESIGN]

A run shows that the game's logic holds over the play the script drives. It does not show the picture, the sound, the lateness of the real loop or the real timing of messages, and it says nothing about the original: see [ADR 0018's Consequences](decisions/0018-test-clock.md#consequences), and the ADR for why the mode is built this way. [DESIGN]

## Switches

```
inspace.exe [--game <dir>] --ini <path> --script <file> [--state-log <file>] [--record <file>] [--seed <hex>] [--window [--pace <n>]]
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
| `--window` | Show the run's window, at real time | needs `--script` [DESIGN] |
| `--pace <n>` | Show it at `n` times real time, 1 to 1000 | needs `--window` [DESIGN] |

A relative path on the command line starts at the current directory. No two of `--ini`, `--script`, `--state-log` and `--record` may name one file, and neither the state log nor the record may lie in the game directory. A run without `--script` is a player's run. [DESIGN]

What a debug run does differently from a player's run ([`src/app/debug_run.cpp`](../src/app/debug_run.cpp)): [DESIGN]

- It writes only in the INI's directory and to the files the command line names. The INI changes and saved games appear there, so give it a copy. `LocalPath` is the INI's directory, and the INI's `Games` and `Dead` must stay inside it. [DESIGN]
- The INI's `Drive` should be the letter of the script's tree. Another letter walks a disk of the machine, and the log says so. With `Full=1` and `Menu=0` the window is the script's screen; another setting leaves its size to the system. [DESIGN]
- Without `--window` the program runs on a desktop of its own where the system gives one. With it, the machine's keyboard and mouse still do not reach the game. [DESIGN]
- It can run beside a player's run and other debug runs, and a crash opens no system box. [DESIGN]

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
| `set tree` | letter `C` ... `Z`, `"directory"` | none | the directory the program sees as that drive; a relative one starts at the script's directory [DESIGN] |
| `set unanswered` | `least` or `stop` | `least` | what a question without an answer gets [DESIGN] |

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
| `driver` | `keys` SEED, or `off` | a [driver](#drivers) starts or stops [DESIGN] |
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
| `frames` | frames the program ran [DESIGN] |
| `playing`, `navigation` | 1 or 0: not paused; the Navigation window is open [DESIGN] |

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
| `double ID` | a double click on a list box [DESIGN] |
| `check ID on` or `off` | a check box or radio button [DESIGN] |
| `write ID "text"` | replaces an edit control's text [DESIGN] |
| `slide ID N` | a scroll bar's thumb [DESIGN] |

An act on a disabled control does nothing. [DESIGN]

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
| `fatal` | 14 | an exception left the program [DESIGN] |
| `closed` | 15 | the window closed before the script's end [DESIGN] |
| `unanswered` | 16 | a question had no answer that fits, or an event could not be delivered (no Navigation window for `navigate`, `start` in the intro's measuring) [DESIGN] |

## State log

`--state-log` writes a text file with a digest of the World's parts at every frame ([`src/debug/state_log.h`](../src/debug/state_log.h)). [DESIGN]

| Line | Meaning |
|---|---|
| `open-space state log 1` | the first line [DESIGN] |
| `parts random objects ...` | the names of the digests, in order [DESIGN] |
| `f FRAME TICK STATE HEX ...` | a frame; one digest of eight hex digits per part [DESIGN] |
| `s TICK FROM TO` | the screen state changed [DESIGN] |
| `w WAVE TICK FRAME name=value ... HEX ...` | a wave ended: its totals and digests [DESIGN] |
| `e WORD TICK FRAME` | the run ended with this outcome; a player's run and a crashed run have no such line [DESIGN] |

The file is flushed at each wave's end and at the run's, so a crash loses what came after the last flush. To compare two logs: [DESIGN]

```
python3 -I tools/debug/compare_state_logs.py A.log B.log
```

It prints `equal: N frames, M waves`, or the first place that differs with its frame, tick and parts. A log without its `e` line is reported as cut off and compared as far as it goes. Exit code 0 is equal, 1 different, 2 unreadable. [DESIGN]

## Running under Wine

[`tools/debug/run.sh`](../tools/debug/run.sh) runs one script with the built program, in a Wine prefix under `work/wine/`, without a display. Build a Windows preset first (`mingw-x64` is the default; `-p` picks another). [DESIGN]

```
tools/debug/run.sh [-p PRESET] [-l LABEL] [-d DIR] [-g GAME] [-w NAME] SCRIPT [SWITCH...]
```

- `-d DIR` holds `INSPACE.INI` and any `GAMES` and `DEAD` directories (default: the script's directory). The tree is taken from beside the script. [DESIGN]
- `-l LABEL` names the run's directory, `work/soak/LABEL` (default: the script's name). It is made anew and holds `script.txt`, `run.log`, `state.log`, `record.txt`, the INI and saves as the run left them, and `start/` with them as they were. [DESIGN]
- `-g GAME` is the game's files, `-w NAME` the prefix (default `debug`). Further words go to the program, such as `--seed 1f` or `--window --pace 4`. [DESIGN]
- It exits with the program's code, 124 after `RUN_TIMEOUT` seconds of real time (default 3600), 2 for a line it cannot read. [DESIGN]

To play a run again from its record and compare: [DESIGN]

```
tools/debug/run.sh -l again -d work/soak/drive/start work/soak/drive/record.txt
python3 -I tools/debug/compare_state_logs.py work/soak/drive/state.log work/soak/again/state.log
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
2. Copy `work/soak/LABEL/record.txt` to `tests/debug/NAME.txt` and cut what the fault does not need. Its tree path is relative to its own directory. Run it after each cut. [DESIGN]
3. Add a `check` that fails with the fault and holds without it, and an `end`. A crash or a hang needs no check: the run does not end with 0. The record of a run that ended another way than by its `end` line has no `end`, and a check that failed is already its last line. [DESIGN]
4. In [`tests/debug_run_test.cmake`](../tests/debug_run_test.cmake), before the ends that are not good, add `play(NAME "${IS_INPUTS}/NAME.txt")`. It fails unless the run ends with 0. `play` gives the run the tests' INI and tree and no saved games. [DESIGN]
5. Run `ctest --preset mingw-x64 -R debug_run`. [DESIGN]

The determinism test is that same CTest entry, `debug_run`: it plays `tests/debug/session.txt` twice and then the first run's record, and the three state logs must be equal. It is skipped without the game's files, and it covers only what that session reaches. [DESIGN]

## Drivers

A driver is a player without hands: after each step of the program it gets a `StateView` (the check values, the Navigation window's row count and the World, read only) and appends events, and it can change the game by events alone ([`src/debug/event_source.h`](../src/debug/event_source.h)). It draws from a generator of its own, never the game's, and what it sends lands in the record, so a replay runs without it. The one driver is `keys` ([`src/debug/key_driver.h`](../src/debug/key_driver.h)): random keys in a wave and the least that leads to the next one in between. Another driver is a class derived from `Driver`, with its name in `make_driver` and `is_driver`. [DESIGN]
