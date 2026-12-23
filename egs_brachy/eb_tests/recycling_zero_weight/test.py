"""

Particle recycling with a source that has a weight of 0.

There is a seed in each of two voxels, and the second source has a weight of 0.
Every photon that leaves the first seed is recycled once at each source. The
copies at the second source have no weight, so the doses must be those of a run
of the same histories without the second source: with recycling, doses are per
history and per source.

egs_brachy started every second history with the weight of the second source,
although the particles of every history are used at all the sources. With a
weight of 0, these histories were lost but still counted: all doses were half
of what they should be.

"""

import os

from eb_tests.utils import doses_of_changed_input, read3ddose

EGSINP = "recycling_zero_weight.egsinp"

SECOND_SOURCE = """        # second source
        :start transformation:
            translation = 0 0 -1
        :stop transformation:
"""

DOSE_FILE = ".phantom.3ddose"
MAX_SIGMA = 4
MAX_UNCERTAINTY = 0.03 # relative, of each dose

EXPECTED = {"doses agree": True, "max uncertainty below": MAX_UNCERTAINTY}


def compare_results(egslst, inp_name):

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()
    changes = [(SECOND_SOURCE, ""), ("source weights = 1 0", "source weights = 1")]

    two = read3ddose(inp_name + DOSE_FILE)
    code, text, one = doses_of_changed_input(inp, inp_name + "_one", changes, DOSE_FILE)
    if one is None:
        return False, "the run without the second source failed:\n" + text[-2000:], EXPECTED

    # the copies without a weight use random numbers, so the runs differ
    sigmas, uncertainties = [], []
    for d1, u1, d2, u2 in zip(one["doses"], one["uncs"], two["doses"], two["uncs"]):
        sigmas.append(abs(d1 - d2)/((d1*u1)**2 + (d2*u2)**2)**0.5)
        uncertainties += [u1, u2]

    actual = {"two sources": two["doses"], "one source": one["doses"],
              "difference in sigma": sigmas, "uncertainties": uncertainties}

    passed = (len(sigmas) == 2 and all(s < MAX_SIGMA for s in sigmas) and
              all(0 < u < MAX_UNCERTAINTY for u in uncertainties))

    return passed, actual, EXPECTED
