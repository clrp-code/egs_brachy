"""

Superposition with a phantom whose region volumes the input gives. Both
voxels hold a seed, so for half the histories a voxel holds a seed that is
not there. egs_brachy has one volume for each region, the one from the
input, and must use it for every history. It used to score nothing for a
history with an inactive seed in the region, because it asked for the
volume without corrections, which such a phantom does not have: every dose
was zero.

"""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "superposition_user_volumes.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# the regions of each geometry in the simulation geometry, one pair for each
# place it has
expected_placements = {'switchedBase': [(6, 7)]}

# Expected values are {region: (tracklength dose, interaction dose)} in
# Gy/history. From a run of the same geometry with the XYZ geometry
# in the union as the phantom, without volume correction, which has the same
# two regions with volumes of 0.25 cm3.
expected_doses = {
    0: (2.28639E-13, 2.59196E-13),
    1: (3.35778E-14, 3.23239E-14),
}

# a dose passes if it is within N_SIGMA of the expected dose, where sigma
# is the uncertainty reported by the run being tested
N_SIGMA = 4


def compare_results(egslst, inp_name):

    actual = {"finished": "Finished simulation" in egslst, "placements": {}, "doses": {}}
    for name in expected_placements:
        actual["placements"][name] = [
            (int(first), int(last)) for first, last in
            re.findall(r"^%s +\| *(\d+) *\| *(\d+) *\|" % re.escape(name), egslst, re.M)
        ]

    passed = actual["finished"] and actual["placements"] == expected_placements

    rows = {int(reg): (float(tlen), float(tlen_unc)/100, float(edep), float(edep_unc)/100)
            for reg, tlen, tlen_unc, edep, edep_unc in extract_all_doses(egslst)}
    for region, (exp_tlen, exp_edep) in expected_doses.items():
        tlen, tlen_unc, edep, edep_unc = rows.get(region, (0., 1., 0., 1.))
        actual["doses"][region] = (tlen, edep)
        for kind, dose, unc, exp in (("tlen", tlen, tlen_unc, exp_tlen), ("edep", edep, edep_unc, exp_edep)):
            if not (dose > 0 and abs(dose - exp) <= N_SIGMA*unc*dose):
                print("%s dose comparison failed for region %d: actual %.4E +/- %.2f%%, expected %.4E"
                      % (kind, region, dose, 100*unc, exp))
                passed = False

    expected = {"finished": True, "placements": expected_placements, "doses": expected_doses}
    return passed, actual, expected
