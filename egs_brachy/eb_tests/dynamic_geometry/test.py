"""

A phantom in a dynamic geometry. egs_brachy does not simulate motion: if it ran,
the phantom would stay in one place and the dose would be wrong. It must stop
before the simulation.

"""

EGSINP = "dynamic_geometry.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'reason_given': True,
}

REASONS = [
    "the geometry 'moving' is a dynamic geometry, or has one as a part.",
]


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'reason_given': any(reason in egslst for reason in REASONS),
    }

    return actual == EXPECTED, actual, EXPECTED
