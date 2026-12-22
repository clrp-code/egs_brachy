"""

Superposition with two seeds in one voxel, a source volume correction and a
volume for that voxel given in a `phantom region volumes` block. Such a volume
is used as given in every history. egs_brachy added the volume of the seed that is
away to it, and scored the dose 2.609E-13 instead of 2.796E-13. It must be used as
given without a source volume correction as well.

A volume from a volume correction file has both seeds taken off. Without a source
volume correction, egs_brachy does not know the volume of one seed and uses the
full volume of the voxel: a warning must say so.

"""

import os
import re

from eb_tests.utils import doses_of_changed_input, extract_all_doses

EGSINP = "superposition_given_volume.egsinp"
TIME_LIMIT_S_PER_MHZ = 4/2993. # s / MHz

# the regions of each geometry in the simulation geometry, one pair for each
# place it has
expected_placements = {'lower': [(5, 5)]}

# Expected values are {region: (tracklength dose, interaction dose)} in
# Gy/history. The given volume is the one that the source volume correction
# finds for one seed, so the doses are those of superposition_shared_voxel.
expected_doses = {
    0: (2.79552E-13, 3.13678E-13),
}

# a dose passes if it is within N_SIGMA of the expected dose, where sigma
# is the uncertainty reported by the run being tested
N_SIGMA = 4

GIVEN_VOLUME = """    :start phantom region volumes:
        phantom name = lower
        region numbers = 0
        region volumes = 0.4665967
    :stop phantom region volumes:
"""
FILE_VOLUME = """    :start volume correction from file:
        phantom file = lower %s
    :stop volume correction from file:
"""
NO_SOURCE_CORRECTION = ("correction type = correct", "correction type = none")
WARNING = "The volumes of 'lower' are corrected without a source volume correction."
ONE_SEED = 0.4665967 # cm^3 left by one seed
BOTH_SEEDS = 0.4331934


def variations(name):
    """each variation of the input passes if the dose is as expected and the
    warning is there only if the volume of a seed is not known"""

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()
    volcor = name + "_volumes.volcor"
    with open(volcor, "w") as f:
        f.write("1\n0 %s 0\n" % BOTH_SEEDS)
    from_file = (GIVEN_VOLUME, FILE_VOLUME % volcor)

    results = {}
    try:
        for variation, changes, volume, warns in (
                ("given volume, no source correction", [NO_SOURCE_CORRECTION], ONE_SEED, False),
                ("file, source correction", [from_file], ONE_SEED, False),
                ("file, no source correction", [from_file, NO_SOURCE_CORRECTION], 0.5, True)):
            code, text, doses = doses_of_changed_input(inp, name, changes, ".lower.3ddose")
            expected = expected_doses[0][0]*ONE_SEED/volume
            results[variation] = (code == 0 and (WARNING in text) == warns and
                                  abs(doses["doses"][0] - expected) < 0.01*expected)
    finally:
        os.remove(volcor)
    return results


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

    actual["variations"] = variations(inp_name + "_changed")
    passed = passed and all(actual["variations"].values())

    expected = {"finished": True, "placements": expected_placements, "doses": expected_doses,
                "variations": dict((k, True) for k in actual["variations"])}
    return passed, actual, expected
