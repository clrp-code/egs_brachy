"""

Two source geometries, one of which (slabs) is not part of the simulation
geometry. egs_brachy must name it in a warning and run: all particles start
in the other one.

"""

EGSINP = "source_not_placed.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

EXPECTED = {
    'finished': True,
    'source_named': True,
}


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'source_named': "no region numbers of their own in the\nsimulation geometry 'final': 'slabs'." in egslst,
    }

    return actual == EXPECTED, actual, EXPECTED
