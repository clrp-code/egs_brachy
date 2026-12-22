"""

A label ('set label = marker 0') whose name is also the name of a geometry
that is not part of the simulation geometry: an egs_glib geometry with a union
whose priorities egs++ in this version applies in the wrong order. A label
does not place a geometry, so the simulation must run as it did in v2026.

"""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "label_names_unused_geometry.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# the regions of each geometry in the simulation geometry, one pair for each
# place it has
expected_placements = {'phantom': [(2, 3)], 'seed': [(4, 5)]}

# Expected values are {region: (tracklength dose, interaction dose)} in
# Gy/history. From a run of the input on egs_brachy v2026, which
# gives the same doses.
expected_doses = {
    0: (1.06099E-14, 1.08362E-14),
    1: (4.55737E-15, 4.75963E-15),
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
