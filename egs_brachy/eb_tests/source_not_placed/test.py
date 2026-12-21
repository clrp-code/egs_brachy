"""

Two source geometries, one of which is not part of the simulation geometry.
egs_brachy must stop before the simulation and name it.

"""

EGSINP = "source_not_placed.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'source_named': True,
}


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'source_named': "the region numbers of the source geometry 'slabs' are not known" in egslst,
    }

    return actual == EXPECTED, actual, EXPECTED
