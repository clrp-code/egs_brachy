"""
Checks of the data files of the library. No simulation is run.
"""

import os
import sys

LIB_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "lib")
MEDIA_DIR = os.path.join(LIB_DIR, "media")
MATERIAL_DAT = os.path.join(MEDIA_DIR, "material.dat")
MUENDAT = os.path.join(LIB_DIR, "muen", "materials_1500keV.muendat")


def duplicates(path, marker):
    """Names that follow marker on more than one line of the file"""
    seen = set()
    repeated = []
    with open(path) as f:
        for line in f:
            if marker not in line or line[0] == "#":
                continue
            name = line.strip().split()[-1]
            if name in seen:
                repeated.append(name)
            seen.add(name)
    return repeated


def test_material_dat_has_no_duplicates():
    assert duplicates(MATERIAL_DAT, "medium =") == []


def test_muendat_has_no_duplicates():
    assert duplicates(MUENDAT, "Muen values for medium MEDIUM = ") == []


def test_material_dat_ivalues():
    """The ivalue of every compound matches its composition, and every
    medium without one is a known alloy or mixture"""
    sys.path.insert(0, MEDIA_DIR)
    try:
        import material_ivalues
        problems = material_ivalues.check(MATERIAL_DAT)
    finally:
        sys.path.remove(MEDIA_DIR)
    assert problems == []
