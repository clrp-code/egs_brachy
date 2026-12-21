"""

A CD geometry with new indexing style = 1 and a relative density, with no
phantom or source inside. With that indexing style, egs++ in this version can
apply the relative density of another region, so the simulation must stop.

"""

EGSINP = "compact_density.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'geometry_named': True,
    'fix_given': True,
}


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'geometry_named': "the geometry 'lower' uses 'new indexing style = 1' and relative\ndensities" in egslst,
        'fix_given': "Remove 'new indexing style'" in egslst,
    }

    return actual == EXPECTED, actual, EXPECTED
