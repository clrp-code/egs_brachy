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


def media_index_errors(path):
    """The 'set medium' inputs of the file that give a medium that is not in
    the 'media' list of their 'media input' block. The last number of such an
    input (the third of four, when a step is given) counts from 0 in that
    list; egs++ does not check it and reads past the end of the list."""
    errors = []
    media = None
    inputs = []
    in_block = False
    with open(path, errors="replace") as f:
        for number, line in enumerate(f, 1):
            line = line.split("#")[0]
            if ":start media input:" in line:
                in_block, media, inputs = True, None, []
            elif ":stop media input:" in line and in_block:
                in_block = False
                for where, values in inputs:
                    index = values[2] if len(values) > 2 else values[-1]
                    if media is not None and len(values) > 1 and index >= len(media):
                        errors.append("%s:%d: medium %d of a list of %d" % (
                            os.path.relpath(path, LIB_DIR), where, index, len(media)))
            elif in_block and "=" in line:
                key, value = line.split("=", 1)
                words = value.replace(",", " ").split()
                if key.strip() == "media":
                    media = words
                elif key.strip() == "set medium":
                    try:
                        inputs.append((number, [int(w) for w in words]))
                    except ValueError:
                        pass
    return errors


def test_set_medium_inputs_are_in_their_media_list():
    errors = []
    for directory, _, names in os.walk(LIB_DIR):
        for name in sorted(names):
            if name.endswith((".geom", ".egsinp", ".inp")):
                errors += media_index_errors(os.path.join(directory, name))
    assert errors == []
