"""

Dose scoring in a phantom that is a CD geometry: two slabs, the first holding a
one-region box with the source and the second a two-region box. egs++ numbers
the regions of a CD geometry in blocks of two, one block per base region, so
the phantom regions are 0, 2 and 3 (region 1 is not a real region). The doses
of the second box must be scored in regions 2 and 3. Without the fix of
composite phantoms (#150), they were scored in regions 0 and 1, the region
numbers within the box, which left regions 2 and 3 without dose.

"""

from eb_tests.utils import doses_approx_equal, extract_all_doses

EGSINP = "cd_composite_phantom.egsinp"
TIME_LIMIT_S_PER_MHZ = 4/2993. # s / MHz

# Expected values are {region: (dose, relative uncertainty)}.
#
# The doses are from a run of 4E7 histories in which the two boxes of the CD
# geometry are listed as two separate phantoms, with the same region volumes.
# Neither of them is composite, so they do not depend on how composite phantoms
# are handled. The uncertainty is the one reported by a run of
# cd_composite_phantom.egsinp.
expected_doses = {
    "tlen": {
        0: (1.7828E-14, 0.00063),
        2: (1.2122E-14, 0.0015),
        3: (5.0373E-15, 0.0024),
    },
    "edep": {
        0: (1.7811E-14, 0.00274),
        2: (1.2102E-14, 0.0054),
        3: (5.0257E-15, 0.0084),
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
