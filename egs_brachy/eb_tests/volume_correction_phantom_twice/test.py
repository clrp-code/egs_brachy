"""

A phantom in two base regions of a CD geometry, with a box in the base region
between them. An extra volume correction removes the 4 cm^3 of each voxel
that the box covers. The box is between the first and the last region of the
phantom, but not in the phantom, so the correction must find it. Without it,
the voxels kept their 16 cm^3 instead of 12 cm^3, and both doses were 25% low.

"""

import re

from eb_tests.utils import doses_approx_equal, extract_all_doses

EGSINP = "volume_correction_phantom_twice.egsinp"
TIME_LIMIT_S_PER_MHZ = 4/2993. # s / MHz

# one placement in each of base regions 1 and 3, in blocks of two regions
expected_placements = [(2, 3), (6, 7)]

# Expected values are {region: (dose, relative uncertainty)}.
#
# The doses are from a run of 4E6 histories of one phantom with the box
# inscribed in it and the same extra volume correction, which does not depend
# on how egs_brachy numbers repeated placements. The uncertainty is the one
# reported by a run of volume_correction_phantom_twice.egsinp.
expected_doses = {
    "tlen": {
        0: (1.340E-14, 0.0156),
        1: (4.489E-15, 0.0255),
    },
    "edep": {
        0: (1.334E-14, 0.0591),
        1: (4.473E-15, 0.1041),
    },
}

# a dose passes if it is within N_SIGMA of the expected dose, where sigma
# is the uncertainty reported by the run being tested
N_SIGMA = 4

# the reported uncertainty must be within this fraction of the expected one
MAX_UNC_REL_DIFF = 0.5


def compare_results(egslst, inp_name):

    actual = {
        "placements": [
            (int(first), int(last)) for first, last in
            re.findall(r"^phantom +\| *(\d+) *\| *(\d+) *\|", egslst, re.M)
        ],
        "tlen": {},
        "edep": {},
    }

    for reg, tlen, tlen_unc, edep, edep_unc in extract_all_doses(egslst):
        actual["tlen"][int(reg)] = (float(tlen), float(tlen_unc)/100)
        actual["edep"][int(reg)] = (float(edep), float(edep_unc)/100)

    all_close = actual["placements"] == expected_placements
    if not all_close:
        print("phantom placements %s, expected %s" % (actual["placements"], expected_placements))

    for calc_type, region_doses in expected_doses.items():
        for region, (expected_dose, expected_unc) in region_doses.items():

            calc_dose, calc_unc = actual[calc_type].get(region, (0., 1.))

            doses_close = calc_dose > 0 and doses_approx_equal(
                expected_dose, expected_unc, calc_dose, calc_unc,
                max_percent_diff=N_SIGMA * calc_unc,
                compare_unc=True,
                max_unc_percent_diff=MAX_UNC_REL_DIFF * expected_unc,
            )

            if not doses_close:
                msg = "%s dose comparison failed for reg %d: Actual= %.4E +/- %.3F%% Expected= %.4E +/- %.3F%%"
                print((msg % (calc_type, region, calc_dose, 100*calc_unc, expected_dose, 100*expected_unc)))
                all_close = False

    expected = {"placements": expected_placements, "doses": expected_doses}
    return all_close, actual, expected
