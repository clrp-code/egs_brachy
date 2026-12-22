"""

A phantom with densities from a .egsphant file in a CD geometry with 'new
indexing style = 1'. egs++ in EGSnrc v2026 gave the first voxel of the
phantom the relative density of another region, so the voxel densities were
0.998 and 1.2475 g/cm^3 instead of the 1.2475 and 1.497 g/cm^3 of the file.
The phantom must get the compact region numbers 1 and 2, and its voxels the
densities of the file.

"""

import json
import re

from eb_tests.utils import values_close

EGSINP = "compact_density.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

def placements(egslst):
    """{name: [(first, last), ...]} from the geometry table"""
    found = {}
    for name, first, last in re.findall(r"^(\w+) +\| *(\d+) *\| *(\d+) *\| *\d+ *$", egslst, re.M):
        found.setdefault(name, []).append((int(first), int(last)))
    return found


EXPECTED = {
    'finished': True,
    'phantom': [(1, 2)],
    'seed': [(3, 4)],
    'lowest density': 1.2475,
    'highest density': 1.497,
}


def compare_results(egslst, inp_name):

    found = placements(egslst)
    with open(inp_name + '.phantom.json') as f:
        media = json.load(f)['phantom']['media']['WATER_0.998']

    actual = {
        'finished': "Finished simulation" in egslst,
        'phantom': found.get('phantom'),
        'seed': found.get('seed'),
        'lowest density': media['lowest density / (g/cm^3)'],
        'highest density': media['highest density / (g/cm^3)'],
    }

    passed = True
    for key, expected in EXPECTED.items():
        if isinstance(expected, float):
            ok = values_close(expected, actual[key], 1e-5)
        else:
            ok = actual[key] == expected
        if not ok:
            print("%s: actual = %s, expected = %s" % (key, actual[key], expected))
            passed = False

    return passed, actual, EXPECTED
