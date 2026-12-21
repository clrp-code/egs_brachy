"""

A phantom in a CD geometry with new indexing style = 2 and a base region
without a geometry after it. egs++ uses its new indexing style for any nonzero
value, so egs_brachy cannot number the phantom and must stop before the
simulation.

"""

EGSINP = "cd_phantom_indexing_two.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'phantom_named': True,
    'indexing_reported': True,
}


def compare_results(egslst, inp_name):
    actual = {
        'finished': "Finished simulation" in egslst,
        'phantom_named': "the region numbers of the phantom geometry 'phantom' cannot be determined" in egslst,
        'indexing_reported': "It is inside the geometry 'partition', which uses 'new indexing style'." in egslst,
    }
    return actual == EXPECTED, actual, EXPECTED
