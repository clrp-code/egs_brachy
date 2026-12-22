"""

A fluence spectrum in a geometry that a CD geometry places in two base
regions. The name of the geometry does not say which placement is meant, so
egs_brachy must stop before the simulation.

"""

EGSINP = "spectrum_geometry_placed_twice.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'placements_given': True,
}


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'placements_given': "the spectrum scoring geometry 'lower' is placed 2 times in\nthe simulation geometry, in regions 0 and 2." in egslst,
    }

    return actual == EXPECTED, actual, EXPECTED
