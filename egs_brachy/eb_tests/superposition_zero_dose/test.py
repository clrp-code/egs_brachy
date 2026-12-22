"""

Superposition with the zero dose mode of the source volume correction. A voxel
that holds a source position (1 and 2) must have no dose, also in the histories
in which the source is at another position.

"""

from eb_tests.utils import extract_all_doses

EGSINP = "superposition_zero_dose.egsinp"
TIME_LIMIT_S_PER_MHZ = 4/2993. # s / MHz


def compare_results(egslst, inp_name):
    expected = {"finished": True, "voxels with dose": [0]}
    actual = {
        "finished": "Finished simulation" in egslst,
        "voxels with dose": sorted(int(region) for region, tlen, _, edep, _ in extract_all_doses(egslst)
                                   if float(tlen) > 0 or float(edep) > 0),
    }
    return actual == expected, actual, expected
