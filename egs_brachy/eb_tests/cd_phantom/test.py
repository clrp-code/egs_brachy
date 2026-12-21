"""Check the region numbers and both dose estimators for a second CD member."""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "cd_phantom.egsinp"
TIME_LIMIT_S_PER_MHZ = 1 / 2993.


def compare_results(egslst, inp_name):
    expected = {
        "partition": (0, 3),
        "lower": (0, 0),
        "phantom": (2, 3),
        "seed": (4, 5),
        "regions with both doses": [0, 1],
    }
    actual = {}
    for name, first, last in re.findall(
        r"^(partition|lower|phantom|seed) +\| *(\d+) *\| *(\d+) *\|", egslst, re.M
    ):
        actual[name] = (int(first), int(last))
    actual["regions with both doses"] = [
        int(region) for region, tlen, _, edep, _ in extract_all_doses(egslst)
        if float(tlen) > 0 and float(edep) > 0
    ]
    return actual == expected, actual, expected
