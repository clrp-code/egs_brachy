"""

A rotating shield in one superposition run: an Ir-192 source with a tungsten
shield on one side, at two positions with two angles of the shield at each. Each
position with an angle is a source location, with its own weight.

The shield covers a different side in each of the four, and the two angles at a
position are copies at the same place, so the doses are only right if one copy
is there at a time, with its own angle and weight.

A part of the shield is in the voxel at the centre. The shield is in the list of
source geometries, so the source volume correction must take the volume of the
present copy off that of the voxel.

The same input with particle recycling must give the same doses around the shield.
The source in the shield is then the only source geometry, so that the particles
are recycled before they reach the shield. The voxel at the centre is left out:
its volume is not corrected for the shield then.

"""

import os

from eb_tests.utils import doses_of_changed_input, read3ddose

EGSINP = "superposition_shield_angles.egsinp"

# Expected values are {voxel: tracklength dose} in Gy/history, for the voxels of
# 1 cm^3 with centres at 0.9 cm from the axis: the sum of the doses of four runs
# with `run mode = normal` and one source location each, with 1E7 histories,
# multiplied by the weights 1, 0.75, 0.5 and 0.25 (0.1%). With the shield at the
# same side in all four, two of the doses would be off by about 25%.
AROUND_THE_SHIELD = {
    3 + 5*2 + 25*1: 2.8818E-13, # +x
    1 + 5*2 + 25*1: 3.2464E-13, # -x
    2 + 5*3 + 25*1: 3.2412E-13, # +y
    2 + 5*1 + 25*1: 2.8709E-13, # -y
}

# The voxel at the centre, of 0.8 cm x 0.8 cm x 1 cm: 7.948E-13 from the same kind
# of runs without a volume correction, divided by the part of the voxel that is
# not in the shield, 1 - pi*(0.25 cm)^2*(0.8 cm)/(0.64 cm^3)
CENTRE = {2 + 5*2 + 25*1: 1.0533E-12}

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
SOURCE_ONLY = ("source geometries = shielded_source, seed", "source geometries = seed")


def compare_results(egslst, inp_name):

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()
    _, text, recycled = doses_of_changed_input(inp, inp_name + "_changed", [SOURCE_ONLY, (TRANSPORT, RECYCLING + TRANSPORT)])

    passed = "Finished simulation" in egslst and "Finished simulation" in text
    actual = {}
    expected = {"no recycling": {**AROUND_THE_SHIELD, **CENTRE}, "recycling": AROUND_THE_SHIELD}
    for name, doses in (("no recycling", read3ddose(inp_name + ".phantom.3ddose")), ("recycling", recycled)):
        actual[name] = {}
        for voxel, dose in expected[name].items():
            run_dose, unc = (doses["doses"][voxel], doses["uncs"][voxel]) if doses else (0., 0.)
            actual[name][voxel] = run_dose
            passed = passed and run_dose > 0 and abs(run_dose - dose) <= N_SIGMA*unc*run_dose

    return passed, actual, expected
