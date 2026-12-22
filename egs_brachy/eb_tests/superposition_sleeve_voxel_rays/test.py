"""

Superposition with a source in a sleeve that moves with it, with a source volume
correction and an extra volume correction by voxel rays. The sleeve is inscribed
together with the source, but is not one of the `source geometries`. Its volume
must be taken off only the voxels around the active source.

"""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "superposition_sleeve_voxel_rays.egsinp"
TIME_LIMIT_S_PER_MHZ = 8/2993. # s / MHz

# the regions of each geometry in the simulation geometry, one pair for each
# place it has
expected_placements = {'phantom': [(1, 1053)]}

# Expected values are {region: tracklength dose} in Gy/history, for the voxels
# that hold most of a sleeve: the sum of the doses of four runs with
# `run mode = normal` and one source position each, with 1E6 histories.
expected_doses = {
    362: 2.3583E-12,
    445: 1.3070E-12,
    455: 1.2064E-12,
    526: 2.7506E-12,
    536: 2.6823E-12,
    607: 1.5602E-12,
    617: 1.3226E-12,
    688: 2.0578E-12,
    769: 1.8632E-12,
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
    for region, exp_tlen in expected_doses.items():
        tlen, tlen_unc = rows.get(region, (0., 1., 0., 1.))[:2]
        actual["doses"][region] = tlen
        if not (tlen > 0 and abs(tlen - exp_tlen) <= N_SIGMA*tlen_unc*tlen):
            print("dose comparison failed for region %d: actual %.4E +/- %.2f%%, expected %.4E"
                  % (region, tlen, 100*tlen_unc, exp_tlen))
            passed = False

    expected = {"finished": True, "placements": expected_placements, "doses": expected_doses}
    return passed, actual, expected
