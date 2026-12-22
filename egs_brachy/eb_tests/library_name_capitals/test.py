"""

A union with misapplied priorities whose library name is written in capitals.
Where the file system ignores case egs++ loads the union library, and
egs_brachy must stop for the priorities as it does for the usual spelling.
Elsewhere egs++ cannot load the library and stops while it creates the
geometries. The simulation must not run in either case.

"""

EGSINP = "library_name_capitals.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'reason_given': True,
}

REASONS = ["has 'priorities' that egs++ in this version applies in the wrong order", 'Failed to load library']


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'reason_given': any(reason in egslst for reason in REASONS),
    }

    return actual == EXPECTED, actual, EXPECTED
