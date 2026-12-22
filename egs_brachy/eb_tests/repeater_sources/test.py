"""

Two seeds in an XYZ repeater, with the phantom outside it. Only a phantom or a
spectrum geometry cannot be repeated: the copies of a source need not be told
apart. egs_brachy must run, and the dose must be that of the same two seeds
placed with egs_gtransformed.

"""

from eb_tests.utils import extract_all_doses

EGSINP = "repeater_sources.egsinp"
TIME_LIMIT_S_PER_MHZ = 4/2993. # s / MHz

# (tracklength dose, interaction dose) in Gy/history of the voxel, from a run
# of 2E6 histories with two seeds placed with egs_gtransformed. The
# uncertainties of that run are 0.62% and 4.04%.
EXPECTED_DOSES = (5.595E-14, 5.331E-14)

# a dose passes if it is within N_SIGMA of the expected dose, where sigma
# is the uncertainty reported by the run being tested
N_SIGMA = 4


def compare_results(egslst, inp_name):

    actual = {"finished": "Finished simulation" in egslst, "doses": None}
    expected = {"finished": True, "doses": EXPECTED_DOSES}

    rows = list(extract_all_doses(egslst))
    if not actual["finished"] or len(rows) != 1:
        return False, actual, expected

    reg, tlen, tlen_unc, edep, edep_unc = [float(x) for x in rows[0]]
    actual["doses"] = (tlen, edep)

    passed = True
    for dose, percent_unc, exp in zip((tlen, edep), (tlen_unc, edep_unc), EXPECTED_DOSES):
        if not (dose > 0 and abs(dose - exp) <= N_SIGMA*percent_unc/100*dose):
            print("dose %.4E +/- %.2f%%, expected %.4E" % (dose, percent_unc, exp))
            passed = False

    return passed, actual, expected
