"""

'set geometry' in a CD geometry as egs++ reads it: a range ends before its
last number, a later line replaces an earlier one for the same base region,
and a base region that does not exist is ignored. The phantom is in base
region 1 alone, so it must get the regions 2 and 3, and both of its voxels
must score both doses.

"""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "cd_set_geometry_rules.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz


def compare_results(egslst, inp_name):
    expected = {
        "finished": True,
        "phantom": (2, 3),
        "seed": (4, 5),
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
