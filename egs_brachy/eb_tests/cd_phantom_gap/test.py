"""

A phantom in a CD geometry after a base region without a geometry. egs_brachy
numbers the children of a CD geometry as consecutive blocks, so it would give
the phantom the regions of base region 1. It must stop before the simulation
and say why.

"""

EGSINP = "cd_phantom_gap.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'phantom_named': True,
    'gap_reported': True,
}


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'phantom_named': "the region numbers of the phantom geometry 'phantom' cannot be determined" in egslst,
        'gap_reported': 'which has no geometry in base region 1 but has one in base region 2' in egslst,
    }

    return actual == EXPECTED, actual, EXPECTED
