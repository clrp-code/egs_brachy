"""

Superposition with two seeds in one voxel. Each history has one seed, so the
dose must be scored with the voxel volume less the volume of one seed. The
corrected volume has both seeds taken off, and the uncorrected volume none:
egs_brachy used the uncorrected one, and the dose was that of a run without
volume correction, 2.609E-13, instead of 2.609E-13 * 0.5/0.4665 = 2.796E-13.

The part of the dose uncertainty that comes from the volume must be that of the
volume with one seed taken off as well. A second run with few points in the
volume correction checks it. egs_brachy reported that of the volume with both
seeds taken off, 1.17% instead of 0.55%.

"""

import math
import os
import re

from eb_tests.utils import extract_all_doses, run_changed_input

EGSINP = "superposition_shared_voxel.egsinp"
TIME_LIMIT_S_PER_MHZ = 4/2993. # s / MHz

# the regions of each geometry in the simulation geometry, one pair for each
# place it has
expected_placements = {'lower': [(0, 0)]}

# Expected values are {region: (tracklength dose, interaction dose)} in
# Gy/history. The tracklength dose is the dose of the same input
# without volume correction, 2.60876E-13, times 0.5/(0.5 - 4/3*pi*0.2^3).
expected_doses = {
    0: (2.79552E-13, 3.13678E-13),
}

# a dose passes if it is within N_SIGMA of the expected dose, where sigma
# is the uncertainty reported by the run being tested
N_SIGMA = 4

NOMINAL_VOLUME = 0.5
SHAPE_VOLUME = 4/3.*math.pi*0.21**3


def volume_uncertainties(inp, name):
    """uncertainty in % that the volume adds to the dose of the voxel, in a run
    with few points in the volume correction, and its expected value"""

    _, text, _ = run_changed_input(inp, name, [("(cm^-3) = 1E6", "(cm^-3) = 1E3")])
    points = re.search(r"Number of source points used += +(\d+)", text)
    row = re.search(r"^ +0 +0 +(\S+)\(\S+\) \+/- .*?\( *\S+%, +(\S+)%\)", text, re.M)
    if not (points and row):
        return 0., 1.

    # the points in a seed follow a binomial distribution
    seed = (NOMINAL_VOLUME - float(row.group(1)))/2
    p = seed/SHAPE_VOLUME
    unc = SHAPE_VOLUME*math.sqrt(p*(1 - p)/int(points.group(1)))/(NOMINAL_VOLUME - seed)
    return float(row.group(2)), 100*unc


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

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        actual["volume uncertainty"], expected_unc = volume_uncertainties(f.read(), inp_name + "_changed")
    passed = passed and abs(actual["volume uncertainty"] - expected_unc) < 0.03*expected_unc

    expected = {"finished": True, "placements": expected_placements, "doses": expected_doses,
                "volume uncertainty": expected_unc}
    return passed, actual, expected
