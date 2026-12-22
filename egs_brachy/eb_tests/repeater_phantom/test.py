"""

A phantom that an XYZ repeater holds at two positions. egs_brachy has one volume
and one dose for each voxel of a phantom. If it ran, the energy deposited in
both copies would be divided by the mass of one, and the dose would be the sum
of the doses at the two positions. It must stop before the simulation.

"""

EGSINP = "repeater_phantom.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'reason_given': True,
}

# The second reason is that of an EGSnrc in which a repeater does not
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
