"""

A source geometry that is part of the simulation geometry twice, once by name
and once inside an egs_glib geometry. egs_brachy does not number the
geometries of an egs_glib definition, so it would not treat the regions of
the second place as a source. It must stop before the simulation.

"""

EGSINP = "glib_hidden_source_copy.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'reason_given': True,
}

REASONS = ["the region numbers of the source geometry 'seed' cannot be determined.\nIt is inside the egs_glib geometry 'far_seed'"]


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'reason_given': any(reason in egslst for reason in REASONS),
    }

    return actual == EXPECTED, actual, EXPECTED
