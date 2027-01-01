"""

Compton events that are rejected do not count as a scatter.

With `Bound Compton scattering = On`, EGSnrc takes the binding of the electrons
into account by rejecting some of the sampled Compton events: the photon goes on
as it was, and is still primary. With `norej`, no event is rejected, since the
cross section has the binding in it. Both must give the same primary, single-
and multiple-scatter doses.

egs_brachy counted the rejected events too: for photons of 30 keV in water, the
primary dose was 7% too low at 5 cm, and the multiple-scatter dose 6% too high.

"""

import os

from eb_tests.utils import read3ddose, doses_of_changed_input

EGSINP = "scatter_rejected_compton.egsinp"

N_SIGMA = 5
KINDS = ("pr", "ms")

EXPECTED = "the doses with norej, within %d standard deviations" % N_SIGMA


def compare_results(egslst, inp_name):

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()

    actual = {}
    for kind in KINDS:
        ext = ".phantom.%s.3ddose" % kind
        on = read3ddose(inp_name + ext)
        # other random numbers, so that the two runs are independent
        code, text, norej = doses_of_changed_input(
            inp, inp_name + "_norej",
            [("Scattering = On", "Scattering = norej"), ("initial seeds = 51 27", "initial seeds = 52 28")], ext)
        if norej is None:
            return False, "the run with norej failed:\n" + text[-2000:], EXPECTED
        # differences in standard deviations
        actual[kind] = [(a - b)/((a*ua)**2 + (b*ub)**2)**0.5
                        for a, ua, b, ub in zip(on["doses"], on["uncs"], norej["doses"], norej["uncs"])]

    passed = all(len(d) > 0 and all(abs(x) < N_SIGMA for x in d) for d in actual.values())
    return passed, actual, EXPECTED
