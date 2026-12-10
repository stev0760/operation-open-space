"""oracle/save_rating.py: a saved game's copy at another rating."""
import struct

import pytest

import save_rating as sr


def fake_save(rating: int = 1726, size: int = 1504) -> bytes:
    data = bytearray((i * 7 + 3) & 0xFF for i in range(size))
    struct.pack_into("<i", data, sr.RATING_OFFSET, rating)
    return bytes(data)


def test_levels_follow_the_thresholds():
    assert sr.level_of(0) == 0
    assert sr.level_of(26000) == 0      # "below the rating": 26000 is not below 26000
    assert sr.level_of(26001) == 1
    assert sr.level_of(250000) == 8
    assert sr.level_of(700001) == 12
    assert sr.level_of(-5) == 0


def test_rating_for_is_the_lowest_rating_of_a_level():
    assert sr.rating_for(0) == 0
    for level in range(1, 13):
        r = sr.rating_for(level)
        assert sr.level_of(r) == level
        assert sr.level_of(r - 1) == level - 1
    with pytest.raises(ValueError):
        sr.rating_for(13)
    with pytest.raises(ValueError):
        sr.rating_for(-1)


def test_only_the_rating_dword_changes():
    src = fake_save()
    out = sr.with_rating(src, 250000)
    assert len(out) == len(src)
    assert sr.rating_in(out) == 250000
    changed = [i for i in range(len(src)) if src[i] != out[i]]
    assert changed and set(changed) <= set(range(sr.RATING_OFFSET, sr.RATING_OFFSET + 4))


def test_bad_input_is_refused():
    with pytest.raises(ValueError):
        sr.with_rating(b"\0" * (sr.HEADER_SIZE - 1), 100)
    with pytest.raises(ValueError):
        sr.with_rating(fake_save(), -1)
    with pytest.raises(ValueError):
        sr.with_rating(fake_save(), sr.INT32_MAX + 1)


def test_cli_writes_the_copy(tmp_path, capsys):
    src = tmp_path / "A.sav"
    dst = tmp_path / "B.sav"
    src.write_bytes(fake_save())
    assert sr.main([str(src), str(dst), "--level", "8"]) == 0
    assert sr.rating_in(dst.read_bytes()) == 200001
    assert "level 0" in capsys.readouterr().out
    assert sr.main([str(tmp_path / "missing.sav"), str(dst), "--rating", "5"]) == 1
