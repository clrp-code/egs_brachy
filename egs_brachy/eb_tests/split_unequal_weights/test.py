"""

Splitting of fluorescent photons with source weights that differ.

Electrons start in the silver core of a small x-ray source, which is at the
centre of each of three voxels. The bremsstrahlung and fluorescent photons are
split, and the particles that leave the source are recycled at the three
positions. The weights of the sources are 1, 1 and 0.9.

egs_brachy splits a fluorescent photon only if it has the full weight of its
history. That was taken as 1, but with recycling every history is started with
the mean weight of the sources. No fluorescent photon was split, and the
uncertainties of the doses were three times those of a run with equal weights.

The two runs here use the same random numbers and differ in the weights alone.
The uncertainties must be close, and the dose in the voxel of the third source
must be 0.9 times that of the run with equal weights, apart from the few per
cent that come from the other two sources.

"""

import os

from eb_tests.utils import doses_of_changed_input, read3ddose

EGSINP = "split_unequal_weights.egsinp"

DOSE_FILE = ".phantom.3ddose"
EXPECTED = {"uncertainty ratios": "0.9 to 1.1", "dose ratios": "1, 1 and 0.9, within 0.02"}


def compare_results(egslst, inp_name):

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()

    unequal = read3ddose(inp_name + DOSE_FILE)
    code, text, equal = doses_of_changed_input(
        inp, inp_name + "_equal", [("source weights = 1 1 0.9", "source weights = 1 1 1")], DOSE_FILE)
    if equal is None:
        return False, "the run with equal weights failed:\n" + text[-2000:], EXPECTED

    uncs = [a/b for a, b in zip(unequal["uncs"], equal["uncs"])]
    doses = [a/b for a, b in zip(unequal["doses"], equal["doses"])]

    actual = {"uncertainty ratios": uncs, "dose ratios": doses,
              "doses": unequal["doses"], "uncertainties": unequal["uncs"]}

    passed = (len(uncs) == 3 and all(0.9 < u < 1.1 for u in uncs) and
              all(abs(d - w) < 0.02 for d, w in zip(doses, (1, 1, 0.9))))

    return passed, actual, EXPECTED
