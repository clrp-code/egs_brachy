"""

Fluorescent photons in the primary and scatter doses.

Photons of 5 keV start in a small source in a calcification phantom. Nearly
all of them are absorbed by the photoelectric effect, and calcium then emits
fluorescent photons of 3.7 to 4.0 keV. These have interacted once (the
absorption of the photon of 5 keV), so their dose is single-scatter dose. They
cannot produce any more photons: they are below the K edge of calcium, and the
other fluorescent photons of the phantom are below the cutoff. Multiple-scatter
dose can only come from rare Compton events.

egs_brachy counted a scatter when the fluorescent photon was emitted and
another one after the interaction that led to it: nearly all of this dose was
multiple-scatter dose.

The run is repeated with splitting of the photons and Russian roulette of the
electrons. This must not change how the interactions are counted.

"""

import os

from eb_tests.utils import read3ddose, doses_of_changed_input

EGSINP = "scatter_fluorescence.egsinp"

MAX_MULTIPLE = 0.02 # largest ratio of multiple- to single-scatter dose
N_SIGMA = 5

EXPECTED = {"multiple/single": "< %g" % MAX_MULTIPLE,
            "with variance reduction": "the same doses within %d standard deviations" % N_SIGMA}


def compare_results(egslst, inp_name):

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()

    doses = dict((kind, read3ddose("%s.phantom.%s.3ddose" % (inp_name, kind))) for kind in ("ss", "ms"))
    ratios = [ms/ss if ss > 0 else float("inf") for ms, ss in zip(doses["ms"]["doses"], doses["ss"]["doses"])]
    actual = {"multiple/single": ratios}
    passed = len(ratios) > 0 and max(ratios) < MAX_MULTIPLE

    changes = [("split brem photons = 1", "split brem photons = 10"), ("russian roulette = no", "russian roulette = yes")]
    code, text, vr = doses_of_changed_input(inp, inp_name + "_vr", changes, ".phantom.ss.3ddose")
    if vr is None:
        return False, "the run with variance reduction failed:\n" + text[-2000:], EXPECTED

    # difference in standard deviations of the single-scatter doses
    actual["with variance reduction"] = [
        (b - a)/((a*ua)**2 + (b*ub)**2)**0.5 if a > 0 and b > 0 else float("inf")
        for a, ua, b, ub in zip(doses["ss"]["doses"], doses["ss"]["uncs"], vr["doses"], vr["uncs"])]
    passed = passed and all(abs(d) < N_SIGMA for d in actual["with variance reduction"])

    return passed, actual, EXPECTED
