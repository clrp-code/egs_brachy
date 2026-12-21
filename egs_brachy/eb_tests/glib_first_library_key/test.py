"""

A geometry block with two 'library' inputs, of which egs++ reads the first.
egs_brachy must take the geometry for what egs++ makes of it, an egs_glib
geometry, and stop for the phantom inside it.

"""

EGSINP = "glib_first_library_key.egsinp"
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
