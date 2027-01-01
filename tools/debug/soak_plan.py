"""What each run of a soak plays (tools/debug/soak.py): drawn from the soak's seed and the run's number alone, so that
the same seed plans the same runs. It gives the run's script, its INI and its saved games as text and bytes."""
from __future__ import annotations

import random
import re
import struct
from collections.abc import Iterable
from dataclasses import dataclass, field
from pathlib import Path

FIRST_ROUND_MS = 360_000    # game time of the short runs at the start: to the first wave, also past a briefing that
                            # the driver leaves after three minutes (kScreens of src/debug/game_driver.cpp)


@dataclass(frozen=True)
class Settings:
    """What the runs are drawn from: two soaks with the same settings plan the same runs."""
    name: str
    seed: int
    programs: list[str]
    trees: list[str]
    game_hours: float
    keys_percent: float
    extra_lines: list[str]  # script lines of every run after its driver starts
    races_percent: float = 0.0    # of the runs that play whole games, the share that looks for races,
    duels_percent: float = 0.0    # and the one that looks for duels
    registered: bool = False      # the game's files are a registered copy
    scripts: list[str] = field(default_factory=list)  # of tests/debug, which the first round plays as they stand


@dataclass
class RunPlan:
    run: int
    first: bool  # of the first round
    preset: str
    tree: str
    driver: str
    seed: int    # the driver's
    length_ms: int
    tick: int
    date: str
    screen: str
    ini: dict[str, int | str]
    answers: list[str]
    extra_lines: list[str]
    saves: list[list] = field(default_factory=list)  # what save_bytes() takes, behind the file's path
    closes: bool = False  # the program is closed at the end, as the player closes it
    trial_day: int | None = None  # the day of the trial that the edition check takes
    script: str | None = None     # plays this one of tests/debug; the driver is SCRIPTED then


# ---- the date and the settings

# The hours the game has something to say about (Breakfast, Coffee, Lunch and Tea; formats.md), and days at the
# turn of the year.
MEALS = (800, 1000, 1200, 1530)
YEARS_END = ((12, 24), (12, 25), (12, 31), (1, 1))
SCREENS_DRAWN = (("1024 768", 50), ("640 480", 14), ("800 600", 10), ("1280 960", 10), ("1600 1200", 10),
                 ("1920 1080", 4), ("2560 1440", 1), ("2560 1080", 1))
INI_DRAWN = {"Detail": 3, "Complex": 4, "Tree": 1, "Border": 1, "Braking": 1, "ShipAnim": 1, "Enhance": 1, "Bright": 1,
             "ShowLaunch": 2, "QuickIntro": 2, "SmWnd": 1, "SScale": 1, "VScale": 1, "SoundFX": 1, "VoiceFX": 1,
             "Music": 1}
# The choices of Navigation's two boxes: the INI's key and its rows (src/nav/boxes.cpp). The driver draws its own for most
# races and duels (src/debug/strategy_navigation.cpp); these are the others'.
BOXES = {"Racers": 4, "RaceDiff": 3, "RaceLaps": 3, "RaceOpp": 6, "Duelers": 3, "DuelDiff": 3, "DuelOpp": 6}
NO_ROW = (-1, 9)        # of a box: the list then has no choice
# `Path`, the program's own directory, is a race wherever a directory's path ends with it (docs/re/races.md, "The
# generator's race in an ordinary directory"): in the tree's root alone, or in every directory.
RACE_PATHS = (("", 80), ("T:\\", 10), ("\\", 10))
TRIAL_DAYS = 14         # behind them the game is the Limited edition, which locks two of the races and the duel
JOYSTICK_BUTTONS = 6  # what a button may do, JBtn0 ... JBtn3 (world.md "Joystick")


def draw_date(rng: random.Random) -> str:
    year, month, day = rng.randint(1994, 2030), rng.randint(1, 12), rng.randint(1, 28)
    minutes = rng.randrange(24 * 60)
    kind = rng.random()
    if kind < 0.35:
        meal = rng.choice(MEALS)
        minutes = meal // 100 * 60 + meal % 100 + rng.randint(-5, 25)
    elif kind < 0.55:
        minutes = (22 * 60 + rng.randrange(7 * 60)) % (24 * 60)
    if rng.random() < 0.15:
        month, day = rng.choice(YEARS_END)
    return f"{year}-{month:02}-{day:02} {minutes // 60:02}:{minutes % 60:02}:{rng.randrange(60):02}"


def draw_ini(rng: random.Random, driver: str) -> dict[str, int | str]:
    size = rng.randint(0, 2)
    ini: dict[str, int | str] = {key: rng.randint(0, most) for key, most in INI_DRAWN.items()}
    # New Game's dialog writes SetSize over Size.
    ini |= {"Size": size, "SetSize": size}
    ini["PlayMode"] = {"strategy": 1, "action": 0, "races": 0}.get(driver, rng.randint(0, 1))
    # 11: the question about Command mode has been asked, by New Game and by F12.
    ini["StratAsk"] = rng.choice((11, 11, 11, 0, 1, 10))
    ini["FrameRateSet"] = rng.choice((36, 36, 36, 36, 18, 24, 50, 72))
    ini["SoundSystem"] = rng.choice((3, 3, 3, 3, 0, 1, 2))
    ini["MixChannels"] = rng.randint(1, 8)
    ini["Quick"] = rng.randint(0, 2)
    ini["JoyStick"] = int(rng.random() < (0.5 if driver in ("action", "races") else 0.1))
    if rng.random() < 0.3:
        ini |= {f"JBtn{button}": rng.randint(0, JOYSTICK_BUTTONS) for button in range(4)}
    if rng.random() < 0.1:  # the Limited edition turns every name into its own ship's
        ini["MainShip"] = rng.choice(("EAGLE", "NO SUCH SHIP", "PREDATOR"))
    # A window, and the menu bar: the system's own sizes, equal on one machine.
    ini["Full"] = int(rng.random() >= 0.12)
    ini["Menu"] = int(rng.random() < 0.12)
    if rng.random() < 0.2:
        ini["Port/Scale"] = rng.randint(1, 2)
    ini |= {key: rng.choice(NO_ROW) if rng.random() < 0.04 else rng.randrange(rows) for key, rows in BOXES.items()}
    ini["Path"] = rng.choices(*zip(*RACE_PATHS))[0]
    return ini


def draw_trial_day(rng: random.Random, driver: str, registered: bool) -> int | None:
    """Now and then a run of an unregistered copy is in its trial, which has every race and the duel, or a few days
    behind it. The driver of duels has nothing to look for in another one."""
    day = rng.randint(1, TRIAL_DAYS + 4)
    if registered:
        return None
    if driver == "duels":
        return min(day, TRIAL_DAYS)
    return day if rng.random() < 0.2 else None


def ini_text(drawn: dict[str, int | str]) -> str:
    """INSPACE.INI. A key "SECTION/KEY" goes to a section of its own."""
    keys = {"Full": 1, "Menu": 0, "Drive": "T", "Path": "", "SoundSystem": 3, "Music": 1, "ThePlayer": "PILOT",
            **drawn}
    sections: dict[str, list[str]] = {"Inner Space": []}
    for name, value in keys.items():
        section, slash, key = name.rpartition("/")
        sections.setdefault(section if slash else "Inner Space", []).append(f"{key}={value}\r\n")
    return "".join(f"[{section}]\r\n" + "".join(lines) for section, lines in sections.items())


# ---- the saved games

PILOTS = ("ADA", "BORIS", "CLEO", "DMITRI", "EVE", "FELIX", "GRETA", "HUGO", "INES", "JONAS")
SAVE_HEADER = 0x1C0         # of a file, with the filling that the blocks have (formats.md "Layout")
SAVE_ROSTER = 0x80
SCORE_LIST_BYTES = 0x26     # so much of each file the score list reads; a shorter one ends it (formats.md "Score list")


def save_bytes(pilot: str, game: int, score: int, ship: int, wave: int, length: int) -> bytes:
    """A saved game of a made-up pilot, as far as the lists and Restore Game read it: the header's first fields
    (formats.md "Header") and zeroes, cut to `length`."""
    dates = bytes((2, 14, 99, 5, 3, 100))  # month from 0, day, year from 1900: the start and the save
    head = struct.pack("<I20s", game, pilot.encode("ascii")) + dates + struct.pack("<IHH", score, ship, wave)
    return head.ljust(SAVE_HEADER + SAVE_ROSTER, b"\0")[:length]


def draw_saves(rng: random.Random) -> list[list]:
    """The saved and the ended games that a run starts with, in the directories that the port gives a new INI: often none,
    now and then more than the score table of ten holds."""
    if rng.random() < 0.5:
        return []
    saves = []
    whole = SAVE_HEADER + SAVE_ROSTER
    counts = (("GAMES", "SAV", rng.randint(0, 3)), ("RETIRED", "ded", rng.choice((0, 2, 8, 14))),
              ("RETIRED", "don", rng.choice((0, 0, 1, 4))))
    for directory, ending, count in counts:
        for number in range(count):
            saves.append([f"{directory}/{ending[0].upper()}{number:02}.{ending}", rng.choice(PILOTS),
                          rng.randrange(1, 2**31), rng.randrange(400_000), rng.randrange(60), rng.randrange(1, 80), whole])
    if saves and rng.random() < 0.15:  # a file that was cut off
        rng.choice(saves)[-1] = rng.randrange(SCORE_LIST_BYTES + 8)
    return saves


# ---- the answers

ROWS = 60  # `any` counts round the list, whatever its length


def any_row(rng: random.Random, control: int) -> str:
    return f"any {control} {rng.randrange(ROWS)}"


def on_or_off(rng: random.Random, control: int) -> str:
    return f"check {control} {rng.choice(('on', 'off'))}"


def shop_acts(rng: random.Random) -> str:
    """What the ambulance's dialog 194 is answered with: some of its goods added, now and then a sale, and OK."""
    acts = []
    for _ in range(rng.randint(0, 3)):
        acts += [any_row(rng, 101), "press 105"]
    if rng.random() < 0.2:
        acts += [any_row(rng, 102), "press 106"]
    if rng.random() < 0.3:
        acts.append("press 195")
    return "; ".join([*acts, "press 1"])


def options_acts(rng: random.Random) -> str:
    """The options' dialog 100 (src/dialogs/audio_options.h `opt`): some of its controls, then OK or Cancel. The speed
    stays near the normal one, as the run's time goes by the frames."""
    acts = rng.sample([
        *(any_row(rng, combo) for combo in (114, 118, 119, 126, 137)), on_or_off(rng, 130), on_or_off(rng, 148),
        f"slide 107 {rng.randint(300, 700)}", f"slide 111 {rng.randint(0, 100)}",
        "press 106", "press 110", "press 132", "press 139", "press 147"], rng.randint(1, 5))
    return "; ".join([*acts, "press 1" if rng.random() < 0.8 else "press 2"])


def audio_acts(rng: random.Random) -> str:
    """The audio options' dialog 999 behind it (`aud`)."""
    acts = rng.sample([*(on_or_off(rng, box) for box in (101, 102, 103, 1003, 1004)), any_row(rng, 128),
                       any_row(rng, 1008), f"slide 1001 {rng.randint(0, 100)}"], rng.randint(0, 4))
    return "; ".join([*acts, "press 1" if rng.random() < 0.8 else "press 2"])


def start_answers(rng: random.Random) -> list[str]:
    """What the intro asks: Restore Game, New Game, a new demo and the order form. Each has its odd answers first and
    once; the standing one starts a new game. New Game stays open when its question about Command mode, or its ship, is
    refused: then it is cancelled, and the driver's next Esc opens it again."""
    lines = []
    if rng.random() < 0.4:  # the Limited edition refuses a saved game, and the dialog opens again
        lines.append(f"dialog 267 with {any_row(rng, 332)}; press 1")
    if rng.random() < 0.2:
        lines.append("dialog 267 with press 333")
    lines.append("dialog 267 always with row 332 0; press 1")
    if rng.random() < 0.2:
        lines.append("dialog 321 with press 333")
    if rng.random() < 0.4:
        lines.append(f'dialog 321 with write 322 "{rng.choice(PILOTS)}"; {any_row(rng, 325)}; {any_row(rng, 332)}; press 1; press 333')
    if rng.random() < 0.2:
        lines.append(f"dialog 321 with {any_row(rng, 324)}; press 1; press 333")
    lines += ["dialog 321 always with press 1; press 333", f"dialog 589 with press {rng.choice((1, 333))}",
              "dialog 589 always with press 1", f"dialog 693 with press {rng.choice((709, 711))}; press 333",
              "dialog 693 always with press 333"]
    return lines


def draw_answers(rng: random.Random, driver: str, closes: bool) -> list[str]:
    """The answers to the boxes, dialogs and menus that play opens. The first of a name that fit are used once each."""
    lines = ["box regenerate-ini with ok"]
    for box in ("command-mode", "command-mode-f12"):
        lines += [f"box {box} with no"] * (rng.random() < 0.3) + [f"box {box} always with yes"]
    lines += start_answers(rng)
    lines += [f"dialog 100 with {options_acts(rng)}" for _ in range(rng.randint(0, 6))]
    lines.append("dialog 100 always with press 1")
    lines += [f"dialog 999 with {audio_acts(rng)}" for _ in range(rng.randint(0, 2))]
    lines.append("dialog 999 always with press 1")
    # A name that is refused leaves the dialog open.
    lines += [f"dialog 167 with {any_row(rng, 332)}; press 1; press 333", "dialog 167 always with press 1; press 333"]
    if driver != "keys":  # the random keys reach Alt+X, whose OK closes the program
        if not closes:
            # Cancel; and Save & Exit, which the exit box has twice: a Save Game that is cancelled behind the one that
            # closes the program leaves the game frozen, as in the original (shell.md "Exit").
            lines += ["dialog 244 with press 333"] * (rng.random() < 0.4)
            lines += ["dialog 244 with press 593"] * rng.randint(0, 2)
        lines += ["dialog 244 always with press 1", f"dialog 799 always with press {rng.choice((1, 2))}"]
        lines += [f"popup popup-menu with {rng.choice(('192', '208', 'none'))}" for _ in range(rng.randint(0, 4))]
    lines += [f"dialog 194 with {shop_acts(rng)}" for _ in range(rng.randint(0, 5))]
    lines.append(f"dialog 194 always with {any_row(rng, 101)}; press 105; {any_row(rng, 101)}; press 105; press 1")
    lines.append(f"dialog 378 always with {any_row(rng, 101)}; press 105; press 1")
    return lines


# ---- the run

SCRIPTED = "a script"  # in place of a driver's name


def script_file(name: str) -> Path:
    return Path(__file__).resolve().parents[2] / "tests" / "debug" / f"{name}.txt"


ACTION_SHARE = 0.35    # of the runs that look for nothing in the whole games they play, so many fly by hand
CLOSING_SHARE = 0.25   # and so many close the program at their end


def shares_of(settings: Settings) -> dict[str, float]:
    """Out of a hundred runs, how many have each driver."""
    games = 1 - settings.keys_percent / 100
    races, duels = settings.races_percent * games, settings.duels_percent * games
    rest = max(0.0, 100 * games - races - duels)
    return {"keys": settings.keys_percent, "races": races, "duels": duels, "action": rest * ACTION_SHARE,
            "strategy": rest * (1 - ACTION_SHARE)}


def draw_driver(rng: random.Random, settings: Settings) -> str:
    shares = shares_of(settings)
    return rng.choices(list(shares), list(shares.values()))[0]


def drivers_of(settings: Settings) -> list[str]:
    """The drivers that the runs of a soak may have."""
    return [driver for driver, share in shares_of(settings).items() if share > 0]


def first_round(settings: Settings) -> int:
    """The runs of the first round: for each program one short run of each tree, and the scripts."""
    return len(settings.programs) * (len(settings.trees) + len(settings.scripts))


def plan_script(settings: Settings, number: int, script: str) -> RunPlan:
    """A script of the tests, with their INI and their tree, which is the soak's `small`."""
    tick = re.search(r"(?m)^set tick (\d+)", script_file(script).read_text(encoding="utf-8"))
    return RunPlan(
        run=number, first=True, preset=settings.programs[(number - 1) % len(settings.programs)], tree="small",
        driver=SCRIPTED, seed=0, length_ms=0, tick=int(tick[1]) if tick else 0, date="", screen="", ini={}, answers=[],
        extra_lines=[], script=script)


def plan_run(settings: Settings, number: int) -> RunPlan:
    """The run of a number, from 1. The first ones are the first round."""
    rng = random.Random(f"{settings.seed}:{number}")
    programs, trees = settings.programs, settings.trees
    first = number <= first_round(settings)
    of_scripts = (number - 1) // len(programs) - len(trees)
    if first and of_scripts >= 0:
        return plan_script(settings, number, settings.scripts[of_scripts])
    driver = draw_driver(rng, settings)
    closes = driver != "keys" and rng.random() < CLOSING_SHARE
    return RunPlan(
        run=number, first=first, preset=programs[(number - 1) % len(programs)],
        tree=trees[(number - 1) // len(programs) % len(trees)], driver=driver, seed=rng.randint(1, 2**31 - 1),
        length_ms=FIRST_ROUND_MS if first else round(settings.game_hours * 3_600_000), tick=rng.randint(1000, 2**30),
        date=draw_date(rng), screen=rng.choices(*zip(*SCREENS_DRAWN))[0], ini=draw_ini(rng, driver),
        answers=draw_answers(rng, driver, closes), extra_lines=[] if first else settings.extra_lines,
        saves=draw_saves(rng), closes=closes, trial_day=draw_trial_day(rng, driver, settings.registered))


def script_text(plan: RunPlan, lacks: Iterable[str] = ()) -> str:
    """The run's script. `lacks`: the words that the program does not know (PROBES of soak.py)."""
    if plan.script:
        return script_file(plan.script).read_text(encoding="utf-8")
    answers = plan.answers
    if "any" in lacks:
        answers = [line for line in answers if " any " not in line]
        answers += ["dialog 194 always with press 1", "dialog 378 always with press 1"]
    end = plan.tick + plan.length_ms
    return "\n".join([
        "open-space script 1",
        f"# Run {plan.run} of a soak (tools/debug/soak.py).",
        f"set tick {plan.tick}",
        f"set date {plan.date}",
        f"set screen {plan.screen}",
        *([] if "invariants" in lacks else ["set invariants on"]),
        *([] if "trial-day" in lacks or plan.trial_day is None else [f"set trial-day {plan.trial_day}"]),
        'set tree T "tree"',
        *(f"+0 answer {line}" for line in answers),
        f"+0 driver {plan.driver} {plan.seed}",
        *plan.extra_lines,
        *([f"@{end} driver off", "+100 close ask", "+3000 end closed"] if plan.closes else [f"@{end} end"]),
        ""])
