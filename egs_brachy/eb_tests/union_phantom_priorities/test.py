"""

A phantom in a union geometry with 'priorities' that put it before the other
geometry. egs++ numbers the geometries of a union in priority order, so the
phantom must get the regions 0 and 1, and both of its voxels must score both
doses. Priorities that egs++ applies in the wrong order are tested in
union_priority_transport.

"""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "union_phantom_priorities.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993.


def compare_results(egslst, inp_name):
    expected = {
        "finished": True,
        "phantom": (0, 1),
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
