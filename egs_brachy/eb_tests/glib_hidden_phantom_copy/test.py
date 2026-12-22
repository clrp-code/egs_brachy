"""

A phantom that is part of the simulation geometry twice, once inside an
egs_glib geometry and once by name. egs_brachy lists and numbers only the
second place. If it ran, the regions of the first place would not score, and
the dose of the phantom would be wrong. It must stop before the simulation.

"""

EGSINP = "glib_hidden_phantom_copy.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'reason_given': True,
}

REASONS = ["the region numbers of the phantom geometry 'phantom' cannot be determined.\nIt is inside the egs_glib geometry 'copy'"]


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'reason_given': any(reason in egslst for reason in REASONS),
    }

    return actual == EXPECTED, actual, EXPECTED
