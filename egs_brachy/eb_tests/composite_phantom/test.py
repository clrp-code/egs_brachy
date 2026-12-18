"""

Dose scoring in a phantom that is a composite geometry: an envelope made of two
concentric water spheres with a third water sphere inscribed off centre. The
dose in the inscribed sphere must be scored in its own region of the phantom
(region 2). It used to be scored in region 0, the region number within the
inscribed sphere, which left region 2 without dose.

"""

from eb_tests.utils import doses_approx_equal, extract_all_doses

EGSINP = "composite_phantom.egsinp"
TIME_LIMIT_S_PER_MHZ = 4/2993. # s / MHz

# Expected values are {region: (dose, relative uncertainty)}.
#
# The doses are from a run of 4E7 histories in which the two geometries of the
# envelope (the concentric spheres and the inscribed sphere) are listed as two
# separate phantoms, with the same region volumes. Neither of them is composite,
# so they do not depend on how composite phantoms are handled. The uncertainty
# is the one reported by a run of composite_phantom.egsinp.
expected_doses = {
    "tlen": {
        0: (8.3974E-14, 0.00048),
        1: (7.6717E-15, 0.00064),
        2: (8.8356E-15, 0.00500),
    },
    "edep": {
        0: (8.3799E-14, 0.00393),
        1: (7.6650E-15, 0.00256),
        2: (8.8112E-15, 0.01720),
    },
}

# a dose passes if it is within N_SIGMA of the expected dose, where sigma
# is the uncertainty reported by the run being tested
N_SIGMA = 4

# the reported uncertainty must be within this fraction of the expected one
MAX_UNC_REL_DIFF = 0.5


def compare_results(egslst, inp_name):

    actual = {
        "tlen": {},
        "edep": {},
    }

    for reg, tlen, tlen_unc, edep, edep_unc in extract_all_doses(egslst):
        actual["tlen"][int(reg)] = (float(tlen), float(tlen_unc)/100)
        actual["edep"][int(reg)] = (float(edep), float(edep_unc)/100)

    all_close = True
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

    return all_close, actual, expected_doses
