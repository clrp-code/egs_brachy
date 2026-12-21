"""

A CD geometry with 'new indexing style' and .egsphant densities that is
renamed twice: it is the simulation geometry of an egs_glib definition inside
another egs_glib definition. egs_brachy must find it under its final name and
stop for the densities that egs++ in this version gives the wrong regions.

"""

EGSINP = "glib_nested_compact_density.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'reason_given': True,
}

REASONS = ["the geometry 'internal' uses 'new indexing style'"]


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'reason_given': any(reason in egslst for reason in REASONS),
    }

    return actual == EXPECTED, actual, EXPECTED
