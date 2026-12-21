"""Variants of the two-voxel phantom in cd_phantom, with known region offsets."""

import re
from pathlib import Path

import pytest

from eb_tests.utils import extract_all_doses

INPUT = Path(__file__).parent / "cd_phantom" / "cd_phantom.egsinp"
CD = """library = egs_cdgeometry
        base geometry = slabs
        set geometry = 0 lower
        set geometry = 1 phantom"""
UNION = """library = egs_gunion
        geometries = lower phantom
        priorities = 1 2"""
SPHERE = """library = egs_spheres
        radii = 5
        :start media input:
            media = WATER_0.998
        :stop media input:"""
GAP = """positions = -2 0.25 0.5 2.5
        :start media input:
            media = WATER_0.998
        :stop media input:"""


def check_layout(sandbox, tmp_path, text, first, seed):
    path = tmp_path / "layout.egsinp"
    path.write_text(text)
    code, out, err = sandbox.run(path)
    assert code == 0 and "Finished simulation" in out, out[-1000:] + err[-1000:]
    rows = re.findall(r"^(phantom|seed) +\| *(\d+) *\| *(\d+) *\|", out, re.M)
    assert sorted((name, int(a), int(b)) for name, a, b in rows) == [
        ("phantom", first, first + 1), ("seed", *seed)
    ]
    doses = extract_all_doses(out)
    assert [int(row[0]) for row in doses] == [0, 1]
    assert all(float(tlen) > 0 and float(edep) > 0 for _, tlen, _, edep, _ in doses)
    return out


@pytest.mark.parametrize("compact, gap, first, seed", [
    # Without compact indexing each base region reserves two slots, even
    # when empty. With it, the lower member and each gap occupy one slot.
    (False, True, 4, 6),
    (True, False, 1, 3),
    (True, True, 2, 4),
])
def test_cd_blocks(sandbox, tmp_path, compact, gap, first, seed):
    text = INPUT.read_text()
    if gap:
        text = text.replace("positions = -2 0.5 2.5", GAP)
        text = text.replace("set geometry = 1 phantom", "set geometry = 2 phantom")
    if compact:
        text = text.replace("base geometry = slabs", "base geometry = slabs\n        new indexing style = 1")
    check_layout(sandbox, tmp_path, text, first, (seed, seed + 1))


@pytest.mark.parametrize("assignment", [
    "set geometry = 0 1 lower",  # the stop index is excluded
    "set geometry = 0 phantom\n        set geometry = 0 lower",  # last assignment wins
])
def test_cd_assignments(sandbox, tmp_path, assignment):
    text = INPUT.read_text().replace("set geometry = 0 lower", assignment)
    check_layout(sandbox, tmp_path, text, 2, (4, 5))


def test_union_priorities(sandbox, tmp_path):
    text = INPUT.read_text().replace(CD, UNION)
    check_layout(sandbox, tmp_path, text, 0, (4, 5))


def test_repeated_member(sandbox, tmp_path):
    text = INPUT.read_text().replace("positions = -2 0.5 2.5", "positions = -2 -0.5 0.5 2.5")
    text = text.replace("set geometry = 0 lower", "set geometry = 0 2 lower")
    text = text.replace("set geometry = 1 phantom", "set geometry = 2 phantom")
    out = check_layout(sandbox, tmp_path, text, 4, (6, 7))
    assert re.findall(r"^lower +\| *(\d+) *\|", out, re.M) == ["0", "2"]


def test_repeated_union_member(sandbox, tmp_path):
    # The same lower geometry occurs twice, with the phantom between them.
    union = UNION.replace("lower phantom", "lower lower phantom").replace("1 2", "3 1 2")
    out = check_layout(sandbox, tmp_path, INPUT.read_text().replace(CD, union), 2, (6, 7))
    assert re.findall(r"^lower +\| *(\d+) *\|", out, re.M) == ["0", "4"]


@pytest.mark.parametrize("compact", [False, True])
def test_envelope(sandbox, tmp_path, compact):
    # A single-region base and a single-region seed precede the phantom.
    text = INPUT.read_text().replace(CD, SPHERE).replace("radii = 0.035 0.04", "radii = 0.04")
    entries = "inscribed geometries = seed phantom"
    if compact:
        entries += "\n        new indexing style = 1"
    text = text.replace("inscribed geometries = seed", entries)
    check_layout(sandbox, tmp_path, text, 2 if compact else 3, (1, 1))
