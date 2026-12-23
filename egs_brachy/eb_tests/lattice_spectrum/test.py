"""

A spectrum scored in a geometry that a lattice holds at three positions. The
geometry has one block of region numbers, so it looks as if it is placed once.
If egs_brachy ran, the fluence would be the sum over the three copies, divided
by the volume of one. It must stop before the simulation.

"""

EGSINP = "lattice_spectrum.egsinp"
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
    "the spectrum scoring geometry 'chip' is in the lattice 'chips'.",
    "the region numbers of the spectrum scoring geometry 'chip' are not known.",
]


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'reason_given': any(reason in egslst for reason in REASONS),
    }

    return actual == EXPECTED, actual, EXPECTED
