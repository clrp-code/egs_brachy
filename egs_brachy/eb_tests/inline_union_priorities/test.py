"""

The union 'inner_marker', with priorities 1 3 2, is defined inside the
transformed geometry 'marker'. egs_brachy must find the geometries defined
inside other geometries, and number those of the union in priority order.

"""

import re

EGSINP = "inline_union_priorities.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

def placements(egslst):
    """{name: [(first, last), ...]} from the geometry table"""
    found = {}
    for name, first, last in re.findall(r"^(\w+) +\| *(\d+) *\| *(\d+) *\| *\d+ *$", egslst, re.M):
        found.setdefault(name, []).append((int(first), int(last)))
    return found


# (first, last) region of each placement in the simulation geometry, or None
# for a geometry that egs_brachy must not list
EXPECTED = {
    'finished': True,
    'inner_marker': [(7, 9)],
    'marker': [(7, 9)],
    'marker_a': [(9, 9)],
    'marker_b': [(7, 7)],
    'marker_c': [(8, 8)],
    'phantom': [(2, 3)],
    'seed': [(4, 5)],
}


def compare_results(egslst, inp_name):

    found = placements(egslst)
    actual = {'finished': "Finished simulation" in egslst}
    for name in EXPECTED:
        if name != 'finished':
            actual[name] = found.get(name)

    return actual == EXPECTED, actual, EXPECTED
