"""

An egs_glib geometry whose definition has a simulation geometry with the same
name as the egs_glib geometry itself, which egs++ accepts. The inner geometry
is a union with misapplied priorities and is part of the simulation geometry,
so egs_brachy must stop before the simulation.

"""

EGSINP = "glib_same_name_union.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'reason_given': True,
}

REASONS = ["the union geometry 'marker' in the egs_glib geometry 'marker'\nhas 'priorities' that egs++ in this version applies in the wrong order"]


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'reason_given': any(reason in egslst for reason in REASONS),
    }

    return actual == EXPECTED, actual, EXPECTED
