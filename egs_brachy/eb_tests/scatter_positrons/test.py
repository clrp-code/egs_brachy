"""

Primary and scatter doses of a source of positrons.

Positrons of 1 MeV leave a small source in a calcification phantom, where they
annihilate. An annihilation counts as a scatter: nearly all of the dose of the
photons near the source is single-scatter dose. Only the bremsstrahlung photons
are primary until they interact.

"""

from eb_tests.utils import read3ddose

EGSINP = "scatter_positrons.egsinp"

MIN_SINGLE = 0.8  # part of the total dose of the first sphere
MAX_PRIMARY = 0.1

EXPECTED = {"single/total": "> %g" % MIN_SINGLE, "primary/total": "< %g" % MAX_PRIMARY}


def compare_results(egslst, inp_name):

    first = dict((kind, read3ddose("%s.phantom.%s.3ddose" % (inp_name, kind))["doses"][0])
                 for kind in ("pr", "ss", "to"))
    actual = {"single/total": first["ss"]/first["to"], "primary/total": first["pr"]/first["to"]}

    return actual["single/total"] > MIN_SINGLE and actual["primary/total"] < MAX_PRIMARY, actual, EXPECTED
