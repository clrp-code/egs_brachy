"""

Union priorities followed by a token that is not a number. egs++ reads the
three integers before it and uses them, so egs_brachy must do the same and
stop for the misapplied priorities.

"""

EGSINP = "union_priorities_extra_token.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'reason_given': True,
}

REASONS = ["the union geometry 'inner_marker'\nhas 'priorities' that egs++ in this version applies in the wrong order"]


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'reason_given': any(reason in egslst for reason in REASONS),
    }

    return actual == EXPECTED, actual, EXPECTED
