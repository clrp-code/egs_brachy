"""

A phantom and a copy of it made with egs_gtransformed, at the same distance from
the source, with the volume of both in 'phantom region volumes'. The dose is
then the mean dose in the two, which is that of one. egs_brachy must run, with a
warning.

"""

from eb_tests.utils import extract_all_doses

EGSINP = "phantom_copies_total_volume.egsinp"
TIME_LIMIT_S_PER_MHZ = 4/2993. # s / MHz

# (tracklength dose, interaction dose) in Gy/history of the voxel, from a run
# of 1E7 histories with the phantom at one position. The uncertainties of that
# run are 0.37% and 2.24%.
EXPECTED_DOSES = (1.655E-14, 1.712E-14)

WARNING = "copies of the phantom geometry 'chip' are at several positions\nin the geometry 'final'. Its doses are the mean doses"

# a dose passes if it is within N_SIGMA of the expected dose, where sigma
# is the uncertainty reported by the run being tested
N_SIGMA = 4


def compare_results(egslst, inp_name):

    actual = {"finished": "Finished simulation" in egslst, "warned": WARNING in egslst, "doses": None}
    expected = {"finished": True, "warned": True, "doses": EXPECTED_DOSES}

    rows = list(extract_all_doses(egslst))
    if not (actual["finished"] and actual["warned"]) or len(rows) != 1:
        return False, actual, expected

    reg, tlen, tlen_unc, edep, edep_unc = [float(x) for x in rows[0]]
    actual["doses"] = (tlen, edep)

    passed = True
    for dose, percent_unc, exp in zip((tlen, edep), (tlen_unc, edep_unc), EXPECTED_DOSES):
        if not (dose > 0 and abs(dose - exp) <= N_SIGMA*percent_unc/100*dose):
            print("dose %.4E +/- %.2f%%, expected %.4E" % (dose, percent_unc, exp))
            passed = False

    return passed, actual, expected
