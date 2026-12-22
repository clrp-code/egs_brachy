"""

A phantom with a relative density as the base geometry of an envelope with
'new indexing style = 1' and one inscribed geometry. With one inscribed
geometry, both indexing styles give the same region numbers and egs++ applies
the right densities, so the simulation must run. The phantom must get the
regions 3 and 4, and both of its voxels must score both doses.

"""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "envelope_base_density.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz


def compare_results(egslst, inp_name):
    expected = {
        "finished": True,
        "phantom": (3, 4),
        "marker": (5, 5),
        "seed": (6, 7),
        "regions with both doses": [0, 1],
    }
    actual = {"finished": "Finished simulation" in egslst}
    for name, first, last in re.findall(r"^(phantom|marker|seed) +\| *(\d+) *\| *(\d+) *\|", egslst, re.M):
        actual[name] = (int(first), int(last))
    actual["regions with both doses"] = [
        int(region) for region, tlen, _, edep, _ in extract_all_doses(egslst)
        if float(tlen) > 0 and float(edep) > 0
    ]
    return actual == expected, actual, expected
