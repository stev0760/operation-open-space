"""The programs that a soak plays, their Wine prefix and their processes (tools/debug/soak.py)."""
from __future__ import annotations

import fcntl
import os
import re
import resource
import shutil
import signal
import subprocess
import time
from collections.abc import Iterable
from dataclasses import dataclass, field
from pathlib import Path
from typing import BinaryIO

from soak_files import Fault, SoakDirectory
from soak_log import End
from soak_plan import RunPlan, ini_text, save_bytes, script_text
from soak_registration import NONE, Registration, scrub_ini

ROOT = Path(__file__).resolve().parents[2]
KILL_WAIT_S = 3
POLL_S = 0.05
INI_NAME = "INSPACE.INI"
SERVER_LINGER_S = 600       # if the tool dies, its wineserver ends so long after the last run
MOST_LOG_BYTES = 512 << 20  # a run whose log grows to this is stopped
MOST_TRACE_BYTES = 2 << 30  # the same with Wine's trace of exceptions in it


# ---- the programs and Wine

@dataclass
class Program:
    name: str
    path: Path
    lacks: list[str] = field(default_factory=list)  # the words of PROBES it does not know
    machine: str | None = None  # of a Windows program: "x86_64" or "i686"

    def __post_init__(self) -> None:
        with open(self.path, "rb") as file:
            head = file.read(4096)
        at = int.from_bytes(head[0x3C:0x40], "little")
        if head[:2] == b"MZ" and head[at:at + 4] == b"PE\0\0":
            self.machine = {0x8664: "x86_64", 0x14C: "i686"}.get(int.from_bytes(head[at + 4:at + 6], "little"))


def cached_value(presets: Iterable[str], name: str) -> str | None:
    """A variable of the CMake cache of one of these builds, or of any other."""
    caches = [ROOT / "build" / preset / "CMakeCache.txt" for preset in presets]
    for cache in (*caches, *sorted((ROOT / "build").glob("*/CMakeCache.txt"))):
        text = cache.read_text(encoding="utf-8", errors="replace") if cache.is_file() else ""
        if found := re.search(rf"^{name}:[A-Z]*=(.+)$", text, re.MULTILINE):
            return found[1]
    return None


class Prefix:
    """A Wine prefix that one soak has for itself: with its lock, and with a wineserver of its own that ends with it."""

    def __init__(self, directory: Path, wine: str):
        self.directory = directory
        self.wine = wine
        beside = Path(wine).with_name("wineserver")
        self.server = str(beside) if beside.exists() else shutil.which("wineserver") or "wineserver"
        self.lock: BinaryIO | None = None
        self.server_pid: int | None = None
        self.mark = f"{os.getpid()}.{time.time_ns()}"
        self.environment = {key: value for key, value in os.environ.items()
                            if key not in ("DISPLAY", "WAYLAND_DISPLAY", "IS_TEST_BRIEFING")}
        # Without winedbg.exe a crash ends the program at once, and nothing asks about it.
        self.environment |= {"WINEPREFIX": str(directory), "WINEDEBUG": "-all",
                             "WINEDLLOVERRIDES": "mscoree,mshtml,winedbg.exe=d", "IS_SOAK": self.mark}

    def __enter__(self) -> Prefix:
        self.directory.mkdir(parents=True, exist_ok=True)
        self.lock = open(self.directory / "soak.lock", "wb")
        try:
            fcntl.flock(self.lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            self.lock.close()
            raise Fault(f"another soak runs in the prefix {self.directory.name}: give --prefix another name") from None
        try:
            made = self.call(["cmake", f"-DIS_WINE={self.wine}", f"-DIS_PREFIX={self.directory}", "-P",
                              str(ROOT / "cmake" / "debug-prefix.cmake")], timeout=600)
            if made != 0:
                raise Fault(f"the Wine prefix {self.directory.name} cannot be made")
            self.serve()
        except BaseException:
            self.lock.close()
            raise
        return self

    def serve(self) -> None:
        # The server of the making, or of a run that has just ended, goes after some seconds.
        until = time.monotonic() + 20
        while (code := self.call([self.server, f"-p{SERVER_LINGER_S}"])) == 2 and time.monotonic() < until:
            time.sleep(1)
        if code == 2:
            raise Fault(f"something else runs in the prefix {self.directory.name}: give --prefix another name")
        if code != 0:
            raise Fault(f"wineserver does not start: exit {code}")
        self.server_pid = next((pid for pid, name in self.processes().items() if name == "wineserver"), None)

    def processes(self) -> dict[int, str]:
        """The processes that this soak started, straight or through Wine, by their mark, with their names."""
        mark, found = f"IS_SOAK={self.mark}".encode(), {}
        for entry in Path("/proc").glob("[0-9]*"):
            try:
                if mark in (entry / "environ").read_bytes().split(b"\0"):
                    found[int(entry.name)] = (entry / "comm").read_text(errors="replace").strip()
            except OSError:
                continue  # it has ended, or it is another user's
        return found

    def server_died(self) -> bool:
        try:
            return self.server_pid is not None and Path(f"/proc/{self.server_pid}/comm").read_text() != "wineserver\n"
        except OSError:
            return True

    def serve_again(self) -> None:
        """After the server's death: the programs of Wine that it left wait for it for ever."""
        self.end_processes()
        self.serve()

    def end_processes(self) -> None:
        for pid in self.processes():
            try:
                os.kill(pid, signal.SIGKILL)
            except ProcessLookupError:
                pass  # Ignored: it has ended by itself.

    def call(self, command: list[str], timeout: float = 60) -> int:
        nothing = subprocess.DEVNULL
        try:
            return subprocess.run(command, env=self.environment, stdin=nothing, stdout=nothing, stderr=nothing,
                                  timeout=timeout, check=False, start_new_session=True).returncode
        except FileNotFoundError:
            raise Fault(f"{Path(command[0]).name} is not there") from None
        except subprocess.TimeoutExpired:
            raise Fault(f"{Path(command[0]).name} did not end") from None

    def __exit__(self, *_: object) -> None:
        self.call([self.server, "-k"])
        self.call([self.server, "-w"])
        self.end_processes()
        if self.lock:
            self.lock.close()


def place_of(program: Program, address: str) -> str | None:
    """The function and the line of the port at an address of a Windows program."""
    places = places_at(program, [address])
    return f"{places[0][0]} ({places[0][1]})" if places else None


def place_of_abort(program: Program, callers: list[str]) -> str | None:
    """Where the program was when it called abort(): the port's innermost function, which is often one that reads a
    table for the others, and the port's function that called it. `callers`: each goes on at its address, so what it
    called stands before that."""
    places = [place for place in places_at(program, [f"{int(address, 16) - 1:x}" for address in callers])
              if place[1].startswith("src/") and place[0] != "tell_abort"]
    if not places:
        return None
    called_by = next((place for place in places if place[0] != places[0][0]), None)
    return f"{places[0][0]} ({places[0][1]})" + (f", called by {called_by[0]} ({called_by[1]})" if called_by else "")


def places_at(program: Program, addresses: list[str]) -> list[tuple[str, str]]:
    """For each address, the innermost function that is the port's own, as a check that is compiled into it belongs to
    its caller, or else the innermost: its name, and its file with the line. An address without a name is left out."""
    tool = shutil.which(f"{program.machine}-w64-mingw32-addr2line")
    if not tool or not addresses:
        return []
    command = [tool, "-a", "-f", "-i", "-C", "-e", str(program.path), *("0x" + address for address in addresses)]
    try:
        told = subprocess.run(command, capture_output=True, text=True, errors="replace", stdin=subprocess.DEVNULL,
                              timeout=300, check=False).stdout.splitlines()
    except (OSError, subprocess.TimeoutExpired):
        return []
    starts = [i for i, line in enumerate(told) if re.fullmatch(r"0x[0-9a-f]+", line)]
    places = []
    for start, stop in zip(starts, [*starts[1:], len(told)]):
        frames = [(name.replace("(anonymous namespace)::", "").partition("(")[0], re.sub(r" \(discriminator \d+\)$", "", where.replace("\\", "/")))
                  for name, where in zip(told[start + 1:stop:2], told[start + 2:stop:2])]
        own = [(name, at) for name, where in frames for at in ["src/" + where.rpartition("/src/")[2]]
               if (ROOT / at.rpartition(":")[0]).is_file()]
        known = own or [(name, Path(where).name) for name, where in frames if not where.startswith("??")]
        places += known[:1]
    return places


# ---- the processes

@dataclass
class Job:
    """A process that plays the script of its directory."""
    directory: Path
    process: subprocess.Popen[bytes]
    began: float
    traced: bool                   # Wine traces its exceptions
    measured: bool                 # the process is the program's own
    plan: RunPlan | None = None    # none for a probe
    replay_of: dict | None = None  # the summary of the run that it plays again
    stopped: str | None = None     # why the tool stopped it
    written: int = -1              # the bytes of its log and its record when watch() looked last,
    grown_at: float = 0.0          # and when they had grown

    def watch(self) -> None:
        """Looks whether the run writes on. One in play does at all times, its record at every key and every move."""
        written = self.bytes_of("run.log") + self.bytes_of("record.txt")
        if written != self.written:
            self.written, self.grown_at = written, time.monotonic()

    def silent_s(self) -> float:
        return time.monotonic() - (self.grown_at or self.began)

    def most_log_bytes(self) -> int:
        return MOST_TRACE_BYTES if self.traced else MOST_LOG_BYTES

    def ended(self) -> bool:
        """Whether the process has ended. It is not taken off the system's list yet: its group keeps its number."""
        return os.waitid(os.P_PID, self.process.pid, os.WEXITED | os.WNOHANG | os.WNOWAIT) is not None

    def signal(self, number: int) -> None:
        try:
            os.killpg(self.process.pid, number)
        except ProcessLookupError:
            pass  # Ignored: nothing of the group is left.

    def bytes_of(self, name: str) -> int:
        try:
            return (self.directory / name).stat().st_size
        except OSError:
            return 0

    def log_is_full(self) -> bool:
        return self.bytes_of("run.log") >= self.most_log_bytes()

    def collect(self) -> End:
        """Waits for the process, ends what it left in its group and gives how it ended. The registration goes out of the
        run's INI with it."""
        while not self.ended():
            time.sleep(POLL_S)
        wall, silent = time.monotonic() - self.began, self.silent_s()
        if self.stopped is None and self.log_is_full():  # it could not write on, whatever it made of that
            self.stopped = "log-flood"
        self.signal(signal.SIGKILL)
        _pid, status, usage = os.wait4(self.process.pid, 0)
        self.process.returncode = os.waitstatus_to_exitcode(status)
        scrub_ini(self.directory / INI_NAME)
        return End(self.process.returncode, wall, usage.ru_maxrss // 1024 if self.measured else None, self.stopped,
                   silent)


def stop_jobs(jobs: Iterable[Job], why: str) -> None:
    """Ends the process groups of these runs: kindly first, then not."""
    jobs = [job for job in jobs if not job.ended()]
    for job in jobs:
        job.stopped = why
        job.signal(signal.SIGTERM)
    until = time.monotonic() + KILL_WAIT_S
    while any(not job.ended() for job in jobs) and time.monotonic() < until:
        time.sleep(POLL_S)
    for job in jobs:
        job.signal(signal.SIGKILL)


@dataclass
class Player:
    """Starts runs: the programs, the trees, the game's files, what registers them, and Wine."""
    where: SoakDirectory
    trees: Path
    game: Path
    prefix: Prefix | None
    registration: Registration = NONE

    def start(self, program: Program, directory: Path, traced: bool = False) -> Job:
        """Starts the script that `directory` holds. The run gets the lowest claim on the machine's time."""
        environment = dict(self.prefix.environment if self.prefix else os.environ)
        if traced:
            environment["WINEDEBUG"] = "-all,+seh"
        wine = [self.prefix.wine] if self.prefix and program.machine else []
        command = ["nice", "-n", "10", *wine, str(program.path), "--game", str(self.game), "--ini", INI_NAME,
                   "--script", "script.txt", "--record", "record.txt"]
        if self.registration.section:  # in the INI that the program reads alone, not in the one of start/
            ini = (directory / INI_NAME).read_bytes()
            (directory / INI_NAME).write_bytes(ini + b"\r\n" + self.registration.section)
        with open(directory / "run.log", "wb") as log:
            process = subprocess.Popen(command, cwd=directory, env=environment, stdin=subprocess.DEVNULL, stdout=log,
                                       stderr=subprocess.STDOUT, start_new_session=True)
        # Wine starts a program of 32 bits through one of its own, whose memory would be the one that is told.
        job = Job(directory, process, time.monotonic(), traced, measured=program.machine != "i686")
        # The system holds the log to its bound, as the tool may be at work on another run's.
        try:
            resource.prlimit(process.pid, resource.RLIMIT_FSIZE, (job.most_log_bytes(), job.most_log_bytes()))
        except ProcessLookupError:
            pass  # Ignored: it has ended already.
        return job

    def lay_out(self, directory: Path, script: str, files: dict[str, bytes], tree: str) -> None:
        """`files`: the INI and the saved games, by their paths."""
        for name, data in files.items():
            for path in (directory / "start" / name, directory / name):
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
        (directory / "script.txt").write_text(script, encoding="utf-8")
        (directory / "tree").symlink_to(os.path.relpath(self.trees / tree, directory))

    def play(self, program: Program, plan: RunPlan) -> Job:
        directory = self.where.make(f"run-{plan.run:04}")
        files = {INI_NAME: ini_text(plan.ini).encode("ascii")}
        files |= {name: save_bytes(*save) for name, *save in plan.saves}
        self.lay_out(directory, script_text(plan, program.lacks), files, plan.tree)
        job = self.start(program, directory)
        job.plan = plan
        return job

    def play_again(self, program: Program, plan: RunPlan, summary: dict) -> Job:
        """The kept run of a summary from its record, or from its script when it left none."""
        kept = self.where.root / f"run-{plan.run:04}"
        try:
            script = (kept / "script.txt").read_text(encoding="utf-8")
            files = {path.relative_to(kept / "start").as_posix(): path.read_bytes()
                     for path in sorted((kept / "start").rglob("*")) if path.is_file()}
        except OSError as error:
            raise Fault(f"run {plan.run} was not kept: {error.strerror}") from error
        if (kept / "record.txt").is_file():
            record = (kept / "record.txt").read_text(encoding="utf-8", errors="replace")
            if "\n@" in record:
                script = record[:record.rfind("\n") + 1]  # a line that was cut off is none
        directory = self.where.make_next(f"again-{plan.run:04}")
        self.lay_out(directory, script, files, plan.tree)
        job = self.start(program, directory, traced=summary["outcome"] == "crash" and program.machine is not None)
        job.plan, job.replay_of = plan, summary
        return job
