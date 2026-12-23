"""

A phantom, and a copy of it at another position made with egs_gtransformed.
egs_brachy finds the phantom in the copy as well, and has one volume and one
dose for each voxel of a phantom. Up to v2026a it ran, and the dose was the sum
of the doses at the two positions. It must stop before the simulation.

"""

EGSINP = "transformed_phantom_copy.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'reason_given': True,
}

REASONS = [
    "copies of the phantom geometry 'chip' are at several positions\nin the geometry 'final'.",
]


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'reason_given': any(reason in egslst for reason in REASONS),
    }

    return actual == EXPECTED, actual, EXPECTED
