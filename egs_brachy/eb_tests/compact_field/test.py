"""

A phantom with magnetic field scaling in a CD geometry with 'new indexing
style = 1'. egs++ in EGSnrc v2026 gave the first voxel of the phantom the
field scaling of another region; the egs++ test compact_properties_test checks
the scaling itself. Here the simulation must run, with the compact region
numbers 1 and 2 for the phantom.

"""

import re

EGSINP = "compact_field.egsinp"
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
}


def compare_results(egslst, inp_name):

    found = placements(egslst)
    actual = {
        'finished': "Finished simulation" in egslst,
        'phantom': found.get('phantom'),
        'seed': found.get('seed'),
    }

    return actual == EXPECTED, actual, EXPECTED
