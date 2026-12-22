"""

A 'set geometry' input whose first value joins a base region and a name,
'1lower phantom'. egs++ takes the number from the start of the value and
reads the name from the rest, so the geometry in base region 1 is 'lower' and
the phantom is not placed. egs_brachy must say so and stop, instead of taking
the last value as the name.

"""

EGSINP = "cd_set_geometry_joined_token.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'reason_given': True,
}

REASONS = ["the region numbers of the phantom geometry 'phantom' are not known.\nIt is not part of the simulation geometry 'final',"]


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'reason_given': any(reason in egslst for reason in REASONS),
    }

    return actual == EXPECTED, actual, EXPECTED
