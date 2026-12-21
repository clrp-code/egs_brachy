"""

The geometry 'marker' is an egs_glib geometry whose definition holds a union
with priorities 1 3 2. egs_brachy numbers an egs_glib geometry as one
geometry, so it must list 'marker' and none of the geometries of its
definition.

"""

import re

EGSINP = "glib_union_priorities.egsinp"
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
    'inner_marker': None,
    'marker': [(7, 9)],
    'marker_a': None,
    'marker_b': None,
    'marker_c': None,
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
