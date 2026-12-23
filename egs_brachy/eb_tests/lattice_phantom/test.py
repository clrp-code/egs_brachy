"""

A phantom that a lattice holds at three positions. All copies in a lattice have
the same region numbers. If egs_brachy ran, the dose would be the sum of the
doses at the three positions. It must stop before the simulation.

"""

EGSINP = "lattice_phantom.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'reason_given': True,
}

# The second reason is that of an EGSnrc in which a lattice does not
# report the geometry it holds.
REASONS = [
    "copies of the phantom geometry 'chip' are at several positions\nin the geometry 'chips'.",
    "the region numbers of the phantom geometry 'chip' are not known.",
]


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'reason_given': any(reason in egslst for reason in REASONS),
    }

    return actual == EXPECTED, actual, EXPECTED
