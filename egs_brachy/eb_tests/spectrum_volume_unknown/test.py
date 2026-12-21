"""

A fluence spectrum in a region of a CD geometry. egs++ does not give the
volumes of the regions of a CD geometry, and the fluence is per volume, so
egs_brachy must stop before the simulation and say which geometry to give.

"""

EGSINP = "spectrum_volume_unknown.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'geometry_named': True,
}


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'geometry_named': "egs_brachy does not know the volumes of the\nregions of the geometry 'partition' (type egs_cdgeometry)" in egslst,
    }

    return actual == EXPECTED, actual, EXPECTED
