"""

A fluence spectrum in region 2 of a two-region phantom. The geometry has no
region 2, so egs_brachy must stop before the simulation. It must also stop when
the scoring region is not one integer: egs_brachy read 1.5 as region 1, and used
region 0 for a value that is not a number.

"""

import os

from eb_tests.utils import stops_with

EGSINP = "spectrum_region_outside.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'region_reported': True,
    "stops for '1.5'": True,
    "stops for 'one'": True,
    "stops for '0 1'": True,
}


def compare_results(egslst, inp_name):

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()

    actual = {
        'finished': "Finished simulation" in egslst,
        'region_reported': "the geometry 'phantom' has no region 2\n('scoring region'). Its regions are 0 to 1." in egslst,
    }

    for value in ("1.5", "one", "0 1"):
        actual["stops for '%s'" % value] = stops_with(
            inp, inp_name + "_changed", [("scoring region = 2", "scoring region = " + value)],
            "the 'scoring region' is '%s'.\nIt must be the number of one region of the geometry 'phantom'." % value)

    return actual == EXPECTED, actual, EXPECTED
