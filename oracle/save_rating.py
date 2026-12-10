#!/usr/bin/env python3
"""Write a copy of a saved game with another rating, so that the original's (or the
port's) wave generator runs at a chosen level.

Usage: save_rating.py <in.sav> <out.sav> (--rating N | --level L)

The header of a saved game holds the rating as a dword at +0x16a, read back into
DGROUP:0x5078 [BYTES seg6:0x8fa2 seg6:0x969b] (docs/re/formats.md, "Header"). No other
byte depends on it and the file has no check value, so the copy differs in that dword
only. The wave generator derives the level DGROUP:0x9334 from the rating once per wave:
the number of the twelve thresholds of DGROUP:0x9bc that are below it
[BYTES seg9:0x485b seg9:0x4870 seg9:0x4882] (docs/re/globals.md).

Why: a hazard class is picked against its "level needed" byte (docs/re/hazards.md 3.1).
At level 0 the mine layer, the fan and the battery launcher (needing 6, 6 and 7) almost
never win a pick; from level 7 every class competes without a penalty. A recording made
from such a copy names it in its digest.
"""
from __future__ import annotations

import argparse
import pathlib
import struct
import sys

RATING_OFFSET = 0x16A
HEADER_SIZE = 0x1A9
# DGROUP:0x9bc, long[12] [BYTES DGROUP:0x9bc]
THRESHOLDS = (26000, 40000, 55000, 70000, 90000, 120000, 150000, 200000,
              280000, 400000, 550000, 700000)
INT32_MAX = 0x7FFFFFFF


def level_of(rating: int) -> int:
    """The level seg9:0x484c gives a rating: the thresholds below it (signed 32-bit)."""
    return sum(1 for t in THRESHOLDS if t < rating)


def rating_for(level: int) -> int:
    """The lowest rating that reads as `level` (0 for level 0)."""
    if not 0 <= level <= len(THRESHOLDS):
        raise ValueError(f"level {level} is outside 0 ... {len(THRESHOLDS)}")
    return 0 if level == 0 else THRESHOLDS[level - 1] + 1


def rating_in(data: bytes) -> int:
    if len(data) < HEADER_SIZE:
        raise ValueError(f"{len(data)} bytes is shorter than a saved game's header")
    return struct.unpack_from("<i", data, RATING_OFFSET)[0]


def with_rating(data: bytes, rating: int) -> bytes:
    """`data` with the header's rating replaced; every other byte is kept."""
    if not 0 <= rating <= INT32_MAX:
        raise ValueError(f"rating {rating} is outside 0 ... {INT32_MAX}")
    rating_in(data)  # the length check
    out = bytearray(data)
    struct.pack_into("<i", out, RATING_OFFSET, rating)
    return bytes(out)


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("src", type=pathlib.Path)
    ap.add_argument("dst", type=pathlib.Path)
    what = ap.add_mutually_exclusive_group(required=True)
    what.add_argument("--rating", type=int)
    what.add_argument("--level", type=int)
    args = ap.parse_args(argv)
    try:
        rating = args.rating if args.rating is not None else rating_for(args.level)
        data = args.src.read_bytes()
        before = rating_in(data)
        out = with_rating(data, rating)
    except (OSError, ValueError) as e:
        print(f"save_rating: {e}", file=sys.stderr)
        return 1
    args.dst.write_bytes(out)
    print(f"rating {before} (level {level_of(before)}) -> {rating} (level {level_of(rating)})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
