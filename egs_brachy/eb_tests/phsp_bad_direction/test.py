"""

A test of a phase space source in which no record has a usable direction (not
a number, or of zero length). The source must deliver such records with zero
weight: the simulation finishes without geometry errors and scores no dose.

bad_direction.phsp is made by make_phsp.py from the phase space of the phsp_run
test.

"""

import math
import re

from eb_tests.utils import read3ddose

EGSINP = "phsp_bad_direction.egsinp"
TIME_LIMIT_S_PER_MHZ = 10/2993. # s / MHz

EXPECTED = {
    'finished': True,
    'geometry_errors': 0,
    'nonzero_doses': 0,
}


def compare_results(egslst, inp_name):

    finished = "Finished simulation" in egslst

    match = re.search(r"Number of geometry errors \(/max allowed\)\s*=\s*(\d+)", egslst)
    geometry_errors = int(match.group(1)) if match else None

    doses = read3ddose(inp_name+".phantom.3ddose")['doses']
    # a dose that is not a number counts as nonzero
    nonzero_doses = len([d for d in doses if d != 0 or math.isnan(d)])

    actual = {
        'finished': finished,
        'geometry_errors': geometry_errors,
        'nonzero_doses': nonzero_doses,
    }

    return actual == EXPECTED and len(doses) > 0, actual, EXPECTED
