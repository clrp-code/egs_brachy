"""

A phantom used as a dimension of an N-dimensional geometry in a CD geometry.
Each region of the N-dimensional geometry combines a region of each dimension,
so the regions of the phantom have no numbers of their own in the simulation
geometry. egs_brachy must stop before the simulation and say why.

"""

EGSINP = "nd_phantom_dimension.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'phantom_named': True,
    'dimension_reported': True,
}


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'phantom_named': "the region numbers of the phantom geometry 'phantom' are not known" in egslst,
        'dimension_reported': "a dimension of an N-dimensional\ngeometry" in egslst,
    }

    return actual == EXPECTED, actual, EXPECTED
