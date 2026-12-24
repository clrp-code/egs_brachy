"""

Superposition with five positions of a source in one voxel. The source takes up
a quarter of the voxel, and the five of them more than all of it: a corrected
volume with every source taken off says that the voxel is covered. In each
history only one source is there, so the dose must be scored with the volume of
the voxel less that of one source. egs_brachy used the full volume, and the dose
was 1.309E-12.

The uncertainty that the volume adds to the dose is that of the volume of one
source, and egs_brachy reported 0. When the volume of the voxel comes from a file,
which has all five taken off, those of the other four are added again: their
uncertainties add up, because the same random points are used for each of them.

"""

import math
import os
import re

from eb_tests.utils import extract_all_doses, run_changed_input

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

VOLUME = 0.13552 - 4/3.*math.pi*0.2**3 # of the voxel with one source
SHAPE_VOLUME = 4/3.*math.pi*0.21**3
FILE_BLOCK = """    :start volume correction from file:
        phantom file = lower %s
    :stop volume correction from file:
:stop volume correction:
"""


def volume_uncertainties(name):
    """ratio of the uncertainty that the volume adds to the dose to the
    expected one, without and with a volume correction file"""

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()
    volcor = name + "_volumes.volcor"
    with open(volcor, "w") as f:
        f.write("1\n0 0 0\n")

    ratios = {}
    few_points = ("(cm^-3) = 1E6\n        :start shape:\n            library = egs_sphere_shape\n            radius = 0.21\n"
                  "        :stop shape:\n    :stop source volume",
                  "(cm^-3) = 1E5\n        :start shape:\n            library = egs_sphere_shape\n            radius = 0.21\n"
                  "        :stop shape:\n    :stop source volume")
    try:
        for run, changes, sources in (("calculated", [], 1),
                                      ("file", [(":stop volume correction:\n", FILE_BLOCK % volcor)], 4)):
            _, text, _ = run_changed_input(inp, name, [few_points] + changes)
            points = re.search(r"Number of source points used += +(\d+)", text)
            row = re.search(r"^ +0 +0 +\S+\(\S+\) \+/- .*?\( *\S+%, +(\S+)%\)", text, re.M)
            if points and row:
                p = (0.2/0.21)**3 # of a point in the shape to be in the source
                unc = sources*SHAPE_VOLUME*math.sqrt(p*(1 - p)/int(points.group(1)))/VOLUME
                ratios[run] = float(row.group(1))/(100*unc)
            else:
                ratios[run] = 0.
    finally:
        os.remove(volcor)
    return ratios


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

    actual["volume uncertainty / expected"] = volume_uncertainties(inp_name + "_changed")
    passed = passed and all(abs(ratio - 1) < 0.05 for ratio in actual["volume uncertainty / expected"].values())

    expected = {"finished": True, "placements": expected_placements, "doses": expected_doses,
                "volume uncertainty / expected": {"calculated": 1, "file": 1}}
    return passed, actual, expected
