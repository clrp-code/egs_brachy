"""

A phantom used as a dimension of an N-dimensional geometry in a CD geometry.
Each region of the N-dimensional geometry combines a region of each dimension,
so the regions of the phantom have no numbers of their own in the simulation
geometry. egs++ does not report the dimensions of such a geometry, so
egs_brachy cannot tell this from a phantom that is not part of the simulation
geometry: it must stop before the simulation and give both possible reasons.

"""

EGSINP = "nd_phantom_dimension.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'phantom_named': True,
    'dimension_given_as_possible_reason': True,
}


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'phantom_named': "the region numbers of the phantom geometry 'phantom' are not known" in egslst,
        'dimension_given_as_possible_reason': "or it is a dimension of an\nN-dimensional geometry" in egslst,
    }

    return actual == EXPECTED, actual, EXPECTED
