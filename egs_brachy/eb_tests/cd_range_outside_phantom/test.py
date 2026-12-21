"""

A CD geometry below the phantom whose children are given by a range of base
regions and by a repeated base region, with no phantom or source inside it.
egs_brachy cannot number its children, but it does not need to, so the
simulation must run as with one 'set geometry' input per base region: the
phantom must get the egs++ region numbers 3 and 4, and both voxels must score
both doses.

"""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "cd_range_outside_phantom.egsinp"
TIME_LIMIT_S_PER_MHZ = 1 / 2993.


def compare_results(egslst, inp_name):

    expected = {
        "finished": True,
        "phantom": (3, 4),
        "seed": (6, 7),
        "regions with both doses": [0, 1],
    }

    actual = {"finished": "Finished simulation" in egslst}
    for name, first, last in re.findall(r"^(phantom|seed) +\| *(\d+) *\| *(\d+) *\|", egslst, re.M):
        actual[name] = (int(first), int(last))
    actual["regions with both doses"] = [
        int(region) for region, tlen, _, edep, _ in extract_all_doses(egslst)
        if float(tlen) > 0 and float(edep) > 0
    ]

    return actual == expected, actual, expected
