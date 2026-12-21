"""

Superposition with a region discovery shape much larger than the seed, so
that the switched envelope lists each seed for the voxel of the other seed as
well. Only its own seed is in each voxel, and the dose of a voxel from its
own seed must be scored with the volume left by that seed. egs_brachy used
to take the listed seed for a seed in the voxel, and scored with the full
voxel volume: the dose of voxel 0 was 12% low (2.579E-13).

"""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "superposition_discovery_radius.egsinp"
TIME_LIMIT_S_PER_MHZ = 4/2993. # s / MHz

# the regions of each geometry in the simulation geometry, one pair for each
# place it has
expected_placements = {'lower': [(6, 7)]}

# Expected values are {region: (tracklength dose, interaction dose)} in
# Gy/history. From a run of the same input with a discovery radius of
# 0.21 cm, for which the envelope lists one seed for each voxel.
expected_doses = {
    0: (2.93143E-13, 3.12774E-13),
    1: (2.99416E-13, 3.55914E-13),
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
