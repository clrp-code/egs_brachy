"""

Superposition with a voxel (1) that holds a permanent insert and one of the two
source positions, with an extra volume correction for the insert. While the
source is at the other position, the voxel has its volume less that of the
insert. egs_brachy used the full volume, and the dose was 3.448E-14.

"""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "superposition_absent_source_extra.egsinp"
TIME_LIMIT_S_PER_MHZ = 4/2993. # s / MHz

# the regions of each geometry in the simulation geometry, one pair for each
# place it has
expected_placements = {'lower': [(1, 3)]}

# Expected values are {region: (tracklength dose, interaction dose)} in
# Gy/history. The tracklength dose of voxel 1 is the dose without the extra
# correction, 3.44816E-14, times 0.25/(0.25 - 0.48*0.48*0.28).
expected_doses = {
    0: (8.23311E-15, 9.25113E-15),
    1: (4.64741E-14, 4.71506E-14),
    2: (2.84372E-13, 2.62986E-13),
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
