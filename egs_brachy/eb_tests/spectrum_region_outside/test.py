"""

A fluence spectrum in region 2 of a two-region phantom. The geometry has no
region 2, so egs_brachy must stop before the simulation.

"""

EGSINP = "spectrum_region_outside.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'region_reported': True,
}


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'region_reported': "the geometry 'phantom' has no region 2\n('scoring region'). Its regions are 0 to 1." in egslst,
    }

    return actual == EXPECTED, actual, EXPECTED
