"""

A phantom that is a transformed copy (egs_gtransformed) of an XYZ geometry.
A transformed geometry does not report the volumes of its regions: egs++
answers 1 cm3 for any region, so the doses of the 16 cm3 voxels of this
phantom were 16 times too high (1.916E-13 instead of 1.197E-14 Gy/history in
voxel 0). The only message was a warning that the voxel bounds are not
reported; nothing said that the doses were affected. The volume corrections
also test points against the voxels as they are before the transformation.
egs_brachy must stop before the simulation and name the phantom.

"""

EGSINP = "transformed_xyz_phantom.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'reason_given': True,
}


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'reason_given': "the phantom geometry 'copy' is a transformed\ncopy (egs_gtransformed) of an XYZ geometry" in egslst,
    }

    return actual == EXPECTED, actual, EXPECTED
