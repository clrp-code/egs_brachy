"""

Superposition with a source that steps through a needle, with a source volume
correction and an extra volume correction for the needle. The source is in the
lumen of the needle at each of its three positions, so a voxel loses the volume
of the needle, whichever position is active. The positions overlap.

egs_brachy v2026 took the source off once for each position and scored doses up
to 20% too high. A first version of v2026a added the volume of the absent
sources to the voxel, although the lumen fills that space, and scored 3% to 8%
too low.

No source is ever in a voxel, so the source volume correction can be left out: the
doses must be the same, without the warning that is there for a phantom that a
source can be in.

"""

import os
import re

from eb_tests.utils import doses_of_changed_input, extract_all_doses, read3ddose

EGSINP = "superposition_needle_dwells.egsinp"
TIME_LIMIT_S_PER_MHZ = 8/2993. # s / MHz

# the regions of each geometry in the simulation geometry, one pair for each
# place it has
expected_placements = {'phantom': [(0, 224)]}

# Expected values are {region: tracklength dose} in Gy/history, for the voxels
# that hold most of a source position: the sum of the doses of three runs with
# `run mode = normal` and one source position each, with 3E6 histories (0.5%).
expected_doses = {
    37: 1.5813E-12,
    62: 1.7380E-12,
    87: 1.4249E-12,
    112: 1.9632E-12,
    137: 1.4219E-12,
    162: 1.7319E-12,
    187: 1.5787E-12,
}

# a dose passes if it is within N_SIGMA of the expected dose, where sigma
# is the uncertainty reported by the run being tested
N_SIGMA = 4

SOURCE_CORRECTION = ":start source volume correction:\n correction type = correct\n"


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

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()
    _, text, doses = doses_of_changed_input(
        inp, inp_name + "_changed", [(SOURCE_CORRECTION, SOURCE_CORRECTION.replace("correct\n", "none\n"))])
    actual["same doses without source correction"] = (
        doses is not None and doses["doses"] == read3ddose(inp_name + ".phantom.3ddose")["doses"])
    actual["warning"] = "corrected without a source volume correction" in text
    passed = passed and actual["same doses without source correction"] and not actual["warning"]

    expected = {"finished": True, "placements": expected_placements, "doses": expected_doses,
                "same doses without source correction": True, "warning": False}
    return passed, actual, expected
