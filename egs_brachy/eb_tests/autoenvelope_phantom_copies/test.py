"""

A phantom that an auto-envelope holds at two positions. egs_brachy has one volume
and one dose for each voxel of a phantom. When it ran, the dose was the sum of
the doses at the two positions. It must stop before the simulation.

"""

EGSINP = "autoenvelope_phantom_copies.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'reason_given': True,
}

REASONS = [
    "copies of the phantom geometry 'chip' are at several positions\nin the geometry 'chips'.",
]


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'reason_given': any(reason in egslst for reason in REASONS),
    }

    return actual == EXPECTED, actual, EXPECTED
