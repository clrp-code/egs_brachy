"""

Two geometries that are not part of the simulation geometry: a CD geometry
with 'new indexing style = 1' around geometries with relative densities, and
an egs_glib geometry with a union whose 'priorities' egs++ in this version
applies in the wrong order. Neither changes the transport or the region
numbers, so the simulation must run, and both voxels of the phantom must score
both doses.

"""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "unused_geometries.egsinp"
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
