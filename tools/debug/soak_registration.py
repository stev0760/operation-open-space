"""What makes a copy of the game a registered one, and that none of it leaves the run that needs it (tools/debug/soak.py
--registration; docs/decisions/0008-registration.md): the section [Registration] of an INI, which each run gets, and the
name record of the game's INSPACE.EXE. The section stands in the INI of a run while that runs and in no file behind it,
and a text that holds one of the values or the name loses it before it is written."""
from __future__ import annotations

import re
import struct
from dataclasses import dataclass, field
from pathlib import Path

from soak_files import Fault

KEYS = ("vidsp", "32BitSP", "PDev")
STAND_IN = "(registration)"
LEAST_DIGITS = 3  # a shorter value is no news in a text, and its digits stand everywhere
SECTION = re.compile(rb"(?im)^[ \t]*\[registration\][^\n]*\n?(?:(?![ \t]*\[)[^\n]*(?:\n|\Z))*")


@dataclass(frozen=True)
class Registration:
    """The section as a run's INI gets it, and the words that no text may hold."""
    section: bytes = b""
    words: tuple[str, ...] = field(default=(), repr=False)

    def __call__(self, text: str) -> str:
        for word in self.words:
            edge = r"\d" if word.isdigit() else r"\w"
            text = re.sub(rf"(?i)(?<!{edge}){re.escape(word)}(?!{edge})", STAND_IN, text)
        return text

    def of_bytes(self, data: bytes) -> bytes:
        """The same for a file's bytes, which may be no text."""
        return self(data.decode("latin-1")).encode("latin-1") if self.words else data


NONE = Registration()


def without_section(ini: bytes) -> bytes:
    return SECTION.sub(b"", ini)


def scrub_ini(path: Path) -> None:
    """Takes the section out of a run's INI, when the run has ended."""
    try:
        ini = path.read_bytes()
    except FileNotFoundError:
        return
    if (left := without_section(ini)) != ini:
        path.write_bytes(left)


def read_registration(path: Path, game: Path) -> Registration:
    """The section of an INI, and the name of the copy in `game`."""
    try:
        ini = path.read_bytes()
    except OSError as error:
        raise Fault(f"{path.name} cannot be read: {error.strerror}") from error
    values = {}
    if found := SECTION.search(ini):
        for line in found[0].decode("latin-1").splitlines()[1:]:
            key, equals, value = line.partition("=")
            if equals:
                values[key.strip().lower()] = value.strip()
    if any(key.lower() not in values for key in KEYS):
        raise Fault(f"{path.name} has no section [Registration] with {', '.join(KEYS)}")
    section = "[Registration]\r\n" + "".join(f"{key}={values[key.lower()]}\r\n" for key in KEYS)
    numbers = {values[key.lower()].lstrip("+-") for key in KEYS}
    words = {word for word in numbers if len(word) >= LEAST_DIGITS} | name_words(game)
    return Registration(section.encode("latin-1"), tuple(sorted(words, key=len, reverse=True)))


# ---- the name record (docs/re/formats.md, "Resources rewritten in place")

def resource(data: bytes, kind: int, number: int) -> bytes | None:
    """A resource of an NE program, both of its ids numbers."""
    header = struct.unpack_from("<I", data, 0x3C)[0]
    if data[header:header + 2] != b"NE":
        return None
    at = header + struct.unpack_from("<H", data, header + 0x24)[0]
    shift = struct.unpack_from("<H", data, at)[0]
    at += 2
    while (found := struct.unpack_from("<HH", data, at))[0]:
        for entry in range(at + 8, at + 8 + 12 * found[1], 12):
            start, length, _flags, name = struct.unpack_from("<HHHH", data, entry)
            if (found[0], name) == (kind | 0x8000, number | 0x8000):
                return data[start << shift:(start + length) << shift]
        at += 8 + 12 * found[1]
    return None


def name_words(game: Path) -> set[str]:
    """The name and the organization that the copy was installed for, and both as the game shows them."""
    program = next((path for path in sorted(game.iterdir()) if path.name.lower() == "inspace.exe"), None)
    try:
        record = resource(program.read_bytes(), 5000, 143) if program else None
    except (OSError, struct.error) as error:
        raise Fault("the game's INSPACE.EXE cannot be read") from error
    key = (0x2A, 0x32, 0x2D)
    shown = bytes(0 if byte >= 0x80 else byte ^ key[i % 3] for i, byte in enumerate((record or b"")[:0x30]))
    whole = shown.partition(b"\0")[0].decode("latin-1").strip()
    return {word for word in (whole, *(part.strip() for part in whole.split(" - "))) if len(word) >= LEAST_DIGITS}
