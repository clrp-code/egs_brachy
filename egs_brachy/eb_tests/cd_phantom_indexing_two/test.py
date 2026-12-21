"""

A phantom in a CD geometry with 'new indexing style = 2'. Any nonzero value
gives the compact indexing style, which gives each base region the regions of
its geometry, or one region if it has none. The phantom must get the regions
1 and 2 and both of its voxels must score both doses.

"""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "cd_phantom_indexing_two.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993.


def compare_results(egslst, inp_name):
    expected = {
        "finished": True,
        "phantom": (1, 2),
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
