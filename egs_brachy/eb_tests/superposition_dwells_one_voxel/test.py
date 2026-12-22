"""

Superposition with five positions of a source in one voxel. The source takes up
a quarter of the voxel, and the five of them more than all of it: a corrected
volume with every source taken off says that the voxel is covered. In each
history only one source is there, so the dose must be scored with the volume of
the voxel less that of one source. egs_brachy used the full volume, and the dose
was 1.309E-12.

"""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "superposition_dwells_one_voxel.egsinp"
TIME_LIMIT_S_PER_MHZ = 4/2993. # s / MHz

# the regions of each geometry in the simulation geometry, one pair for each
# place it has
expected_placements = {'lower': [(0, 0)]}

# Expected values are {region: (tracklength dose, interaction dose)} in
# Gy/history. The tracklength dose is the dose of the same input without volume
# correction, 1.30886E-12, times 0.13552/(0.13552 - 4/3*pi*0.2^3).
expected_doses = {
    0: (1.737E-12, 1.76422E-12),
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
