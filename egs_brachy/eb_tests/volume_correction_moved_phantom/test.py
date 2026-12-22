"""

Volume corrections of a phantom that is inside a rotated and shifted geometry.

The seeds and the ball each take their volume off one voxel. The volume
corrections looked for the voxel in the coordinates of the simulation geometry
instead of those of the phantom, so the volume was taken off another voxel or
off none. The volumes must be those of the geometry, and the volumes and doses
those of the same input without the transformation, for the random points and
the voxel rays, in a superposition run, and when an auto envelope with a
transformation holds the phantom. A phantom at two positions must stop.

"""

import math
import os
import re

from eb_tests.utils import doses_of_changed_input, stops_with

EGSINP = "volume_correction_moved_phantom.egsinp"

TRANSFORMATION = """            translation = 1 2 -3
            rotation = 0.4 0.7 1.1
"""

MOVED = """        name = moved
        library = egs_gtransformed
        my geometry = loaded_with_ball
        :start transformation:
%s        :stop transformation:
    :stop geometry:
""" % TRANSFORMATION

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
                    type = box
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

# each variation of the input
VARIATIONS = {
    "random points": [],
    "voxel rays": [("method = random points", "method = voxel rays"),
                   ("        density of random points (cm^-3) = 1E7\n", "")],
    "superposition": [("run mode = normal", "run mode = superposition"),
                      ("type = EGS_AEnvelope", "type = EGS_ASwitchedEnvelope")],
    "inscribed": [(MOVED, INSCRIBED)],
}

X = (-1, -0.25, 0.25, 1)
Y = (-0.3, 0.4, 1)
Z = (-0.4, 0.3, 0.8)

# (center, radius) in the coordinates of the phantom, each inside one voxel
SPHERES = [((0.6, 0.1, 0.1), 0.1), ((-0.6, 0.7, 0.55), 0.1), ((0, 0, 0), 0.2)]

# difference between volumes, as a fraction of the voxel
VOLUME_TOL = 1E-3

N_SIGMA = 4


def nominal_volumes():
    return [(X[i+1] - X[i])*(Y[j+1] - Y[j])*(Z[k+1] - Z[k]) for k in range(2) for j in range(2) for i in range(3)]


def expected_volumes():
    volumes = nominal_volumes()
    for center, radius in SPHERES:
        i, j, k = [max(n for n in range(len(planes)) if planes[n] < c) for c, planes in zip(center, (X, Y, Z))]
        volumes[i + 3*(j + 2*k)] -= 4/3.*math.pi*radius**3
    return volumes


def volumes_in(text):
    """the volumes in the table of the results, by region"""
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

        volumes = volumes_in(text)
        if variation != "superposition":
            actual[variation + ", expected volumes"] = same_volumes(volumes, expected_volumes())
        actual[variation + ", same volumes"] = same_volumes(volumes, volumes_in(text_still))
        actual[variation + ", same doses"] = bool(doses and doses_still) and same_doses(doses, doses_still)
        if not all(ok for name, ok in actual.items() if name.startswith(variation)):
            print("%s:\nvolumes   %s\nunmoved   %s\nexpected  %s" % (variation, volumes, volumes_in(text_still),
                                                                     ["%.4f" % v for v in expected_volumes()]))

    actual["two positions, stops"] = stops_with(
        inp, inp_name + "_both", [(MOVED, MOVED + SECOND), ("simulation geometry = moved", "simulation geometry = both")],
        "the phantom 'phantom' is placed at more than one position in\nthe simulation geometry.")

    expected = dict((k, True) for k in actual)
    return actual == expected, actual, expected
