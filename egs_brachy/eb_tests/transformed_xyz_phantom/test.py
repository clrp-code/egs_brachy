"""

A phantom that is a transformed copy (egs_gtransformed) of an XYZ geometry.
A transformed geometry does not report the volumes of its regions: egs++
answers 1 cm3 for any region, so the doses of the 16 cm3 voxels of this
phantom were 16 times too high (1.916E-13 instead of 1.197E-14 Gy/history in
voxel 0). The only message was a warning that the voxel bounds are not
reported; nothing said that the doses were affected. egs_brachy must stop
before the simulation, and name the phantom and the geometry to use instead.
With that geometry as the phantom, the doses must be right.

"""

import os

from eb_tests.utils import doses_of_changed_input

EGSINP = "transformed_xyz_phantom.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'reason_given': True,
    'runs with the other geometry': True,
}

# Gy/history in the two voxels
EXPECTED_DOSES = (1.19721E-14, 5.07693E-15)
N_SIGMA = 4


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'reason_given': "the phantom geometry 'copy' is a transformed\ncopy (egs_gtransformed) of an XYZ geometry" in egslst
                        and "'phantom' in 'phantom geometries' scores the dose in the copy." in egslst
                        and "define one XYZ geometry for each" in egslst,
    }

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()
    _, _, doses = doses_of_changed_input(inp, inp_name + "_changed",
                                         [("phantom geometries = copy", "phantom geometries = phantom"),
                                          ("geometry = copy\n", "geometry = phantom\n")])
    actual['runs with the other geometry'] = doses is not None and all(
        abs(dose - expected) < N_SIGMA*unc*dose
        for dose, unc, expected in zip(doses['doses'], doses['uncs'], EXPECTED_DOSES))

    return actual == EXPECTED, actual, EXPECTED
