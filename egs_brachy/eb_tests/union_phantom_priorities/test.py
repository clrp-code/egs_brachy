"""

A phantom in a union whose priorities put it before the geometry listed first.
egs_brachy numbers the members of a union in the order they are listed, egs++
by priority. egs_brachy must stop before the simulation and say why.

"""

EGSINP = "union_phantom_priorities.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'phantom_named': True,
    'priorities_reported': True,
    'fix_given': True,
}


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'phantom_named': "the region numbers of the phantom geometry 'phantom' cannot be determined" in egslst,
        'priorities_reported': "which has 'priorities' that change the order of its geometries" in egslst,
        'fix_given': "list the\n    geometries from highest to lowest priority and remove 'priorities'" in egslst,
    }

    return actual == EXPECTED, actual, EXPECTED
