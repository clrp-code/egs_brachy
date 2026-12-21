"""

A union geometry with 'priorities' that egs++ in this version applies in the
wrong order, defined inside a transformed geometry instead of on its own.
egs_brachy must find it there and stop before the simulation.

"""

EGSINP = "inline_union_priorities.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'union_named': True,
    'fix_given': True,
}


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'union_named': "the union geometry 'inner_marker'\nhas 'priorities' that egs++ in this version applies in the wrong order" in egslst,
        'fix_given': "List the geometries from highest to lowest priority in 'geometries' and remove\n'priorities'" in egslst,
    }

    return actual == EXPECTED, actual, EXPECTED
