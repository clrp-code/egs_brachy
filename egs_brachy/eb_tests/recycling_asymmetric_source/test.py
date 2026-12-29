"""

Recycled particles that are rotated about the axis of a source that is not
symmetric about it: an Ir-192 source with a tungsten shield on one side.

The particles are recycled where they leave the source geometries. If the shield
is one of them, the rotation takes the particles that left on the open side to
every side, and the dose is the same all around. egs_brachy gave this average
without a message. It must stop, and calculate the average only with
`allow asymmetric source = yes`.

The shield must keep its direction, and the simulation must run, without rotation
and if only the source inside of the shield is a source geometry: the particles
are then recycled before they reach the shield.

"""

import os
import re

from eb_tests.utils import doses_of_changed_input

EGSINP = "recycling_asymmetric_source.egsinp"
EXPECTS_STOP = True

# Tracklength dose in Gy/history in the voxels of 1 cm^3 with centres at 0.9 cm
# from the source, from runs without recycling, 4E7 histories (0.1%)
SHIELDED_SIDE = 9.629E-14 # +x
OPEN_SIDE = 1.7461E-13 # -x
AVERAGE = 1.3492E-13 # +x, -x, +y and -y

SHIELDED_VOXEL = 3 + 5*2 + 25*1
OPEN_VOXEL = 1 + 5*2 + 25*1

# a dose passes if it is within N_SIGMA of the expected dose, where sigma
# is the uncertainty reported by the run being tested
N_SIGMA = 4

STOPPED = "Simulation stopped. For the dose of the source as it is placed"
NOT_SYMMETRIC = "the source geometries are not symmetric about this axis"
END_OF_BLOCK = "    :stop particle recycling:\n"

# name: (changes of the input, dose of the shielded side, dose of the open side,
# is the source symmetric about its axis: None if this is not checked)
RUNS = {
    "average allowed": (
        [(END_OF_BLOCK, "        allow asymmetric source = yes\n" + END_OF_BLOCK)], AVERAGE, AVERAGE, "no"),
    "shield not a source geometry": (
        [("source geometries = shielded_source, seed", "source geometries = seed")], SHIELDED_SIDE, OPEN_SIDE, "yes"),
    "no rotation": (
        [("recycled particles = 2", "recycled particles = 1")], SHIELDED_SIDE, OPEN_SIDE, None),
}


def compare_results(egslst, inp_name):

    actual = {"stopped": STOPPED in egslst and NOT_SYMMETRIC in egslst and "Finished simulation" not in egslst}
    expected = {"stopped": True}
    passed = actual["stopped"]

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()

    for name, (changes, shielded_side, open_side, symmetric) in RUNS.items():
        _, text, doses = doses_of_changed_input(inp, inp_name + "_changed", changes)
        found = re.search(r"Source symmetric about its axis += (\w+)", text)
        warned = NOT_SYMMETRIC in text
        actual[name] = (found.group(1) if found else None, warned)
        expected[name] = (symmetric, symmetric == "no", shielded_side, open_side)
        passed = passed and "Finished simulation" in text and actual[name] == expected[name][:2]
        for voxel, dose in ((SHIELDED_VOXEL, shielded_side), (OPEN_VOXEL, open_side)):
            run_dose, unc = (doses["doses"][voxel], doses["uncs"][voxel]) if doses else (0., 0.)
            actual[name] += (run_dose,)
            passed = passed and run_dose > 0 and abs(run_dose - dose) <= N_SIGMA*unc*run_dose

    return passed, actual, expected
