"""
A test for ensuring x-ray sources mode is working.  The test consists of a
1cm^2 beam of electrons incident on a thin cylindrical disc with dose
being calculated in cylindrical slabs behind the target.  The egs_brachy
energy deposition doses are compared with values calculated by dosrznrc.
"""

from eb_tests.utils import doses_approx_equal, extract_all_doses

EGSINP = "brem_cyl.egsinp"
TIME_LIMIT_S_PER_MHZ = 185/2993. # s / MHz

# NOTE: all uncertainties in this file are relative uncertainties expressed as
# fractions (0.01 == 1%), not percent.

# The expected doses below were calculated with EGSnrc v2026 (EGSnrc_CLRP
# updated to the v2026 release). They depend on the EGSnrc version: v2026
# calculates the mean excitation energy of Ti10W90 with ESTAR (639.6 eV,
# previously 722.7 eV), which lowers the dose in the first slab by 2%.

# (dose, uncertainty) in the four water slabs calculated with dosrznrc using
# dosrz_brem_cyl.egsinp (1E8 histories, pegsless mode)
DOSRZ_NRC_DOSES = [
    (2.9629E-13, 0.0001),
    (1.0796E-16, 0.0024),
    (6.056E-17, 0.0026),
    (4.046E-17, 0.0026),
]

# egs_brachy tracklength doses in the four water slabs as
# (dose, uncertainty on dose, typical uncertainty reported by a single run).
# The doses are the mean of 30 runs of brem_cyl.egsinp with different RNG
# seeds.
TLEN_DOSES = [
    (3.714E-16, 0.0020, 0.0092),
    (1.0805E-16, 0.0022, 0.0094),
    (6.046E-17, 0.0020, 0.0096),
    (4.043E-17, 0.0021, 0.0100),
]

# a dose passes if it is within N_SIGMA combined uncertainties (uncertainty
# of this run and of the expected dose added in quadrature) of the expected
# dose
N_SIGMA = 4

# the tracklength uncertainty reported by this run must be within this
# fraction of the typical uncertainty
MAX_UNC_REL_DIFF = 0.5


def compare_results(egslst, inp_name):

    actual = {
        "tlen": [],
        "edep": [],
    }

    expected = {
        "tlen": TLEN_DOSES,
        "edep": [(dose, unc, None) for dose, unc in DOSRZ_NRC_DOSES],
    }

    doses = extract_all_doses(egslst)
    doses = doses[1:] # ignore first region since covered by source

    for reg, tlen, tlen_unc, edep, edep_unc in doses:
        actual['tlen'].append((float(tlen), float(tlen_unc)/100))
        actual['edep'].append((float(edep), float(edep_unc)/100))

    all_close = True
    for calc_type, region_doses in expected.items():

        for region, (expected_dose, expected_unc, typical_unc) in enumerate(region_doses):

            calc_dose, calc_unc = actual[calc_type][region]

            max_diff = N_SIGMA * (calc_unc**2 + expected_unc**2)**0.5

            if typical_unc is None:
                # edep vs dosrznrc: uncertainties are not expected to match
                doses_close = doses_approx_equal(
                    expected_dose, expected_unc, calc_dose, calc_unc,
                    max_percent_diff=max_diff, compare_unc=False,
                )
            else:
                doses_close = doses_approx_equal(
                    expected_dose, typical_unc, calc_dose, calc_unc,
                    max_percent_diff=max_diff, compare_unc=True,
                    max_unc_percent_diff=MAX_UNC_REL_DIFF * typical_unc,
                )

            if not doses_close:
                msg = "%s dose comparison failed for reg %d: Actual= %.4E +/- %.2F%% Expected= %.4E +/- %.2F%%"
                print((msg % (calc_type, region + 1, calc_dose, 100*calc_unc, expected_dose, 100*expected_unc)))
                all_close = False

    return all_close, actual, expected
