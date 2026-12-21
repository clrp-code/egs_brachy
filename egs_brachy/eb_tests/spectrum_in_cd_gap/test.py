"""

A fluence spectrum scored in a geometry placed in base region 2 of a CD
geometry with no geometry in base regions 0 and 1. egs_brachy numbers the
children of a CD geometry as consecutive blocks, so it would score the spectrum
in the wrong region. It must stop before the simulation and say why.

"""

EGSINP = "spectrum_in_cd_gap.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'spectrum_geometry_named': True,
    'gap_reported': True,
}


def compare_results(egslst, inp_name):
    actual = {
        'finished': "Finished simulation" in egslst,
        'spectrum_geometry_named': "the region numbers of the spectrum scoring geometry 'lower_box' cannot be determined" in egslst,
        'gap_reported': 'which has no geometry in base region 0 but has one in base region 2' in egslst,
    }
    return actual == EXPECTED, actual, EXPECTED
