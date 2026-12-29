"""

A rotating shield in one superposition run: an Ir-192 source with a tungsten
shield on one side, at two positions with two angles of the shield at each. Each
position with an angle is a source location, with its own weight.

The shield covers a different side in each of the four, and the two angles at a
position are copies at the same place, so the doses are only right if one copy
is there at a time, with its own angle and weight.

The same input with particle recycling must give the same doses. The source in the
shield is the only source geometry, so that the particles are recycled before
they reach the shield.

"""

import os

from eb_tests.utils import doses_of_changed_input, read3ddose

EGSINP = "superposition_shield_angles.egsinp"

# Expected values are {voxel: tracklength dose} in Gy/history, for the voxels of
# 1 cm^3 with centres at 0.9 cm from the axis: the sum of the doses of four runs
# with `run mode = normal` and one source location each, with 1E7 histories,
# multiplied by the weights 1, 0.75, 0.5 and 0.25 (0.1%). With the shield at the
# same side in all four, two of the doses would be off by about 25%.
expected_doses = {
    3 + 5*2 + 25*1: 2.8818E-13, # +x
    1 + 5*2 + 25*1: 3.2464E-13, # -x
    2 + 5*3 + 25*1: 3.2412E-13, # +y
    2 + 5*1 + 25*1: 2.8709E-13, # -y
}

# a dose passes if it is within N_SIGMA of the expected dose, where sigma
# is the uncertainty reported by the run being tested
N_SIGMA = 4

RECYCLING = """:start variance reduction:
    :start particle recycling:
        times to reuse recycled particles = 2
    :stop particle recycling:
:stop variance reduction:

"""
TRANSPORT = "include file = $EGS_HOME/egs_brachy/lib/transport/high_energy_default"


def compare_results(egslst, inp_name):

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()
    _, text, recycled = doses_of_changed_input(inp, inp_name + "_changed", [(TRANSPORT, RECYCLING + TRANSPORT)])

    passed = "Finished simulation" in egslst and "Finished simulation" in text
    actual = {}
    for name, doses in (("no recycling", read3ddose(inp_name + ".phantom.3ddose")), ("recycling", recycled)):
        actual[name] = {}
        for voxel, dose in expected_doses.items():
            run_dose, unc = (doses["doses"][voxel], doses["uncs"][voxel]) if doses else (0., 0.)
            actual[name][voxel] = run_dose
            passed = passed and run_dose > 0 and abs(run_dose - dose) <= N_SIGMA*unc*run_dose

    return passed, actual, {"no recycling": expected_doses, "recycling": expected_doses}
