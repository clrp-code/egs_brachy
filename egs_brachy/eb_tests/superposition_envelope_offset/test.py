"""

Superposition with the switched envelope second in a union, so that its
regions start at region 4 of the simulation geometry. Each of two water
voxels holds a seed that fills 27% of it. The seed in voxel 0 emits almost
nothing, so the dose in voxel 0 comes from the seed in voxel 1, while the seed
of voxel 0 is not there, and is scored with the full voxel volume. When
egs_brachy looked up the inactive seeds with the region numbers of the
simulation geometry, voxel 0 was scored with its corrected volume, and its
dose was 37% high.

"""

import re

from eb_tests.utils import doses_approx_equal, extract_all_doses

EGSINP = "superposition_envelope_offset.egsinp"
TIME_LIMIT_S_PER_MHZ = 4/2993. # s / MHz

# the switched envelope takes regions 4 to 7 of the union, its phantom 4 and 5
expected_placements = [(4, 5)]

# Expected values are {region: (dose, relative uncertainty)}.
#
# The doses are from a run of 2E7 histories of the same input with the
# switched envelope first in the union, where its region numbers are those of
# the simulation geometry. The uncertainty is the one reported by a run of
# superposition_envelope_offset.egsinp.
expected_doses = {
    "tlen": {
        0: (2.9109E-14, 0.0133),
        1: (1.0245E-13, 0.0039),
    },
    "edep": {
        0: (2.9203E-14, 0.0618),
        1: (1.0256E-13, 0.0381),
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
