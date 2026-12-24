"""

Volume corrections of a phantom that is inside a rotated and shifted geometry.

The seeds and the ball each take their volume off one voxel. The volume
corrections looked for the voxel in the coordinates of the simulation geometry
instead of those of the phantom, so the volume was taken off another voxel or
off none. The volumes must be those of the geometry, and the volumes and doses
those of the same input without the transformation, for the random points and
the voxel rays, in a superposition run, when an auto envelope with a
transformation holds the phantom, and with one transformation in another.

A phantom that is placed twice at the same position must run, with the volumes
and doses of one placement. A phantom at two positions must stop, also when the
second one is in another base region of a CD geometry, unless its volumes are
given: those must stay as they are, and the volumes of another phantom must be
corrected. There must be a warning when the shape of the source volume
correction, which holds a source at the origin, was moved with the geometry and
misses the sources, and when the shape of the extra volume correction was not
moved with it and misses the phantom. The metadata of the dose file must have
the position of the phantom.

"""

import json
import math
import os
import re

from eb_tests.utils import doses_of_changed_input, run_changed_input, runs_with, stops_with

EGSINP = "volume_correction_moved_phantom.egsinp"

TRANSFORMATION = """            translation = 1 2 -3
            rotation = 0.4 0.7 1.1
"""

# in the shape of the extra volume correction
EXTRA_POSITION = """            :start transformation:
                translation = 1 2 -3
                rotation = 0.4 0.7 1.1
            :stop transformation:
        :stop shape:
    :stop extra volume correction:
"""

MOVED = """        name = moved
        library = egs_gtransformed
        my geometry = loaded_with_ball
        :start transformation:
%s        :stop transformation:
    :stop geometry:
""" % TRANSFORMATION

# in place of MOVED: the same transformation, first the rotation and then the translation
NESTED = """        name = rotated
        library = egs_gtransformed
        my geometry = loaded_with_ball
        :start transformation:
%s        :stop transformation:
    :stop geometry:

    :start geometry:
        name = moved
        library = egs_gtransformed
        my geometry = rotated
        :start transformation:
%s        :stop transformation:
    :stop geometry:
""" % tuple(reversed(TRANSFORMATION.splitlines(True)))

# in place of MOVED: the phantom is inscribed in a water box
INSCRIBED = """        name = water
        library = egs_ndgeometry
        type = EGS_XYZGeometry
        x-planes = -4 6
        y-planes = -3 7
        z-planes = -8 2
        :start media input:
            media = WATER_0.998
        :stop media input:
    :stop geometry:

    :start geometry:
        name = moved
        library = egs_autoenvelope
        type = EGS_AEnvelope
        base geometry = water
        :start inscribed geometry:
            inscribed geometry name = loaded_with_ball
            :start transformations:
                :start transformation:
%s                :stop transformation:
            :stop transformations:
            :start region discovery:
                action = discover
                density of random points (cm^-3) = 1E4
                :start shape:
                    library = egs_box_shape
                    box size = 4
                :stop shape:
            :stop region discovery:
        :stop inscribed geometry:
    :stop geometry:
""" % TRANSFORMATION

# the phantom a second time, without the seeds and the ball
SECOND = """
    :start geometry:
        name = second
        library = egs_gtransformed
        my geometry = phantom
        :start transformation:
            translation = 20 0 0
        :stop transformation:
    :stop geometry:

    :start geometry:
        name = both
        library = egs_gunion
        geometries = moved second
    :stop geometry:
"""

# the phantom a second time at the position of the first
SECOND_AT_SAME = SECOND.replace("            translation = 20 0 0\n", TRANSFORMATION)

# the same in a CD geometry, one in each base region
SECOND_IN_CD = """
    :start geometry:
        name = halves
        library = egs_planes
        type = EGS_Xplanes
        positions = -10 10 30
    :stop geometry:
""" + SECOND.replace("""        library = egs_gunion
        geometries = moved second
""", """        library = egs_cdgeometry
        base geometry = halves
        set geometry = 0 moved
        set geometry = 1 second
""")

# the volumes of both in the input
BOTH_VOLUMES = """    :start phantom region volumes:
        phantom name = phantom
        region numbers = %s
        region volumes = %s
    :stop phantom region volumes:
:stop volume correction:
"""

# a phantom at two positions whose volume must be given, beside the first one
CELLS = "".join("""
    :start geometry:
        name = cell_%d
        library = egs_gtransformed
        my geometry = cell
        :start transformation:
            translation = %d 0 0
        :stop transformation:
    :stop geometry:
""" % position for position in ((1, 20), (2, 25)))

BOTH_AND_CELLS = """
    :start geometry:
        name = cell
        library = egs_box
        box size = 1
        :start media input:
            media = WATER_0.998
        :stop media input:
    :stop geometry:
""" + CELLS + """
    :start geometry:
        name = both
        library = egs_gunion
        geometries = moved cell_1 cell_2
    :stop geometry:
"""

CELL_VOLUME = """    :start phantom region volumes:
        phantom name = cell
        region numbers = 0
        region volumes = 2
    :stop phantom region volumes:
:stop volume correction:
"""

# each variation of the input
VARIATIONS = {
    "random points": [],
    "voxel rays": [("method = random points", "method = voxel rays"),
                   ("        density of random points (cm^-3) = 1E7\n", "")],
    "superposition": [("run mode = normal", "run mode = superposition"),
                      ("type = EGS_AEnvelope", "type = EGS_ASwitchedEnvelope")],
    "inscribed": [(MOVED, INSCRIBED)],
    "nested": [(MOVED, NESTED)],
}

X = (-1, -0.25, 0.25, 1)
Y = (-0.3, 0.4, 1)
Z = (-0.4, 0.3, 0.8)

# (center, radius) in the coordinates of the phantom, each inside one voxel
SPHERES = [((0.6, 0.1, 0.1), 0.1), ((-0.6, 0.7, 0.55), 0.1), ((0, 0, 0), 0.2)]

# difference between volumes, as a fraction of the voxel
VOLUME_TOL = 1E-3

N_SIGMA = 4

# of the transformation: rotations by 1.1 about z, 0.7 about y and 0.4 about x
ROTATION = [
    0.346929450, 0.681632987, -0.644217687,
    -0.707062595, 0.641367049, 0.297843577,
    0.616200004, 0.352171521, 0.704466305,
]

NO_SOURCE_POINT = "no random point of the source volume correction is in a source"
EXTRA_OUTSIDE = "the shape of the extra volume correction is outside of the\nphantoms"


def nominal_volumes():
    return [(X[i+1] - X[i])*(Y[j+1] - Y[j])*(Z[k+1] - Z[k]) for k in range(2) for j in range(2) for i in range(3)]


def expected_volumes():
    volumes = nominal_volumes()
    for center, radius in SPHERES:
        i, j, k = [max(n for n in range(len(planes)) if planes[n] < c) for c, planes in zip(center, (X, Y, Z))]
        volumes[i + 3*(j + 2*k)] -= 4/3.*math.pi*radius**3
    return volumes


def volumes_in(text, phantom="phantom"):
    """the volumes in the table of the results for the phantom, by region"""
    text = text.partition("dose results for geometry named '%s'" % phantom)[2]
    text = text.partition("dose results for geometry named")[0]
    rows = re.findall(r"^ +(\d+) +\d+ +(\S+?)\(\S+?\) \+/-", text, re.M)
    return [float(volume) for _, volume in sorted(rows, key=lambda row: int(row[0]))]


def same_volumes(a, b):
    return len(a) == len(b) == 12 and all(abs(x - y) < VOLUME_TOL*v for x, y, v in zip(a, b, nominal_volumes()))


def same_doses(a, b):
    return len(a["doses"]) == len(b["doses"]) == 12 and all(
        d1 > 0 and d2 > 0 and abs(d1 - d2) < N_SIGMA*math.hypot(d1*u1, d2*u2)
        for d1, u1, d2, u2 in zip(a["doses"], a["uncs"], b["doses"], b["uncs"]))


def compare_results(egslst, inp_name):

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()

    actual = {"finished": "Finished simulation" in egslst}
    for variation, changes in VARIATIONS.items():
        _, text, doses = doses_of_changed_input(inp, inp_name + "_moved", changes)
        # the transformation of the geometry, the shape and the sources
        still = [(line, "") for line in TRANSFORMATION.splitlines(True)]
        _, text_still, doses_still = doses_of_changed_input(inp, inp_name + "_still", changes + still)

        actual[variation + ", no warning"] = NO_SOURCE_POINT not in text and EXTRA_OUTSIDE not in text
        volumes = volumes_in(text)
        actual[variation + ", expected volumes"] = same_volumes(volumes, expected_volumes())
        actual[variation + ", same volumes"] = same_volumes(volumes, volumes_in(text_still))
        actual[variation + ", same doses"] = bool(doses and doses_still) and same_doses(doses, doses_still)
        if not all(ok for name, ok in actual.items() if name.startswith(variation)):
            print("%s:\nvolumes   %s\nunmoved   %s\nexpected  %s" % (variation, volumes, volumes_in(text_still),
                                                                     ["%.4f" % v for v in expected_volumes()]))

    name = inp_name + "_changed"
    both = [("simulation geometry = moved", "simulation geometry = both")]
    copies = "copies of the phantom geometry '%s' are at several positions\nin the geometry 'both'."
    actual["two positions, stops"] = stops_with(
        inp, name, both + [(MOVED, MOVED + SECOND)], copies % "phantom")
    actual["two positions in a CD geometry, stops"] = stops_with(
        inp, name, both + [(MOVED, MOVED + SECOND_IN_CD)], copies % "phantom")
    code, text, doses = doses_of_changed_input(inp, name, both + [(MOVED, MOVED + SECOND_AT_SAME)])
    _, _, doses_once = doses_of_changed_input(inp, name + "_once", [])
    actual["twice at one position, runs"] = (
        code == 0 and copies % "phantom" not in text and same_volumes(volumes_in(text), expected_volumes()) and
        same_doses(doses, doses_once))

    volumes = [2*v for v in nominal_volumes()]
    given = [(":stop volume correction:\n", BOTH_VOLUMES % (
        ", ".join(str(i) for i in range(12)), ", ".join("%.8g" % v for v in volumes)))]
    # the shape of the extra volume correction is at the second position
    at_second = [(EXTRA_POSITION, EXTRA_POSITION.replace(
        TRANSFORMATION.replace(" "*12, " "*16), " "*16 + "translation = 20 0 0\n"))]
    for variation, changes in (("", []), (", shape at the second, voxel rays", at_second + VARIATIONS["voxel rays"])):
        code, text, _ = run_changed_input(inp, name, both + [(MOVED, MOVED + SECOND)] + given + changes)
        actual["two positions, volumes given" + variation] = (
            code == 0 and copies % "phantom" in text and EXTRA_OUTSIDE not in text and len(volumes_in(text)) == 12 and
            all(abs(a - b) < 1E-3*b for a, b in zip(volumes_in(text), volumes)))
    code, text, _ = run_changed_input(
        inp, name, both + [(MOVED, MOVED + BOTH_AND_CELLS), (":stop volume correction:\n", CELL_VOLUME),
                           ("phantom geometries = phantom", "phantom geometries = phantom cell")])
    actual["two positions, given volume"] = (
        code == 0 and copies % "cell" in text and volumes_in(text, "cell") == [2])
    actual["two positions, given volume, volumes of the other phantom"] = same_volumes(
        volumes_in(text, "phantom"), expected_volumes())
    actual["source shape moved, warning"] = runs_with(
        inp, name, [("            library = egs_sphere_shape\n            radius = 0.105\n",
                     "            library = egs_sphere_shape\n            midpoint = 1 2 -3\n            radius = 0.105\n")],
        NO_SOURCE_POINT)
    extra = [(EXTRA_POSITION, EXTRA_POSITION[EXTRA_POSITION.index("        :stop shape"):])]
    actual["extra shape not moved, warning"] = runs_with(inp, name, extra, EXTRA_OUTSIDE)
    actual["extra shape not moved, voxel rays, warning"] = runs_with(
        inp, name, extra + VARIATIONS["voxel rays"], EXTRA_OUTSIDE)
    actual["extra shape not moved, superposition, warning"] = runs_with(
        inp, name, extra + VARIATIONS["superposition"], EXTRA_OUTSIDE)

    with open(inp_name + ".phantom.json") as f:
        position = json.load(f)["phantom"].get("position in the simulation geometry", {})
    rotation = position.get("rotation matrix by rows", [])
    actual["position in the metadata"] = (
        position.get("translation / cm") == [1, 2, -3] and len(rotation) == 9 and
        all(abs(a - b) < 1E-6 for a, b in zip(rotation, ROTATION)))

    expected = dict((k, True) for k in actual)
    return actual == expected, actual, expected
