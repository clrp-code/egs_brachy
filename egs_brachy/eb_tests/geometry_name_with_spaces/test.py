"""

A union with misapplied priorities whose name contains a space. egs++ reads
'my geometry' as one name, so the union is part of the simulation geometry and
egs_brachy must stop before the simulation.

"""

EGSINP = "geometry_name_with_spaces.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'reason_given': True,
}

REASONS = ["the union geometry 'inner marker'\nhas 'priorities' that egs++ in this version applies in the wrong order"]


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'reason_given': any(reason in egslst for reason in REASONS),
    }

    return actual == EXPECTED, actual, EXPECTED
