"""

A phantom in a CD geometry after a base region without a geometry. egs++
gives each base region the same number of regions, the number of regions of
the largest geometry, also when the base region holds no geometry, so the
phantom starts at region 4, not at region 3. Both voxels of the phantom must
score both doses.

"""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "cd_phantom_gap.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993.


def compare_results(egslst, inp_name):
    expected = {
        "finished": True,
        "phantom": (4, 5),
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
