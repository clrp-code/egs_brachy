"""

A union of three spheres with priorities 1 3 2, with no phantom or source
inside. EGS_UnionGeometry in this version of egs++ applies these priorities in
the wrong order, so the simulation must stop although egs_brachy could number
the regions.

"""

EGSINP = "union_priority_transport.egsinp"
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
        'union_named': "the union geometry 'marker'\nhas 'priorities' that egs++ in this version applies in the wrong order" in egslst,
        'fix_given': "List the geometries from highest to lowest priority in 'geometries' and remove\n'priorities'" in egslst,
    }

    return actual == EXPECTED, actual, EXPECTED
