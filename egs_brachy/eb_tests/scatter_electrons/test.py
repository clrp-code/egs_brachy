"""

Primary and scatter doses of a source of electrons.

Electrons of 1 MeV leave a small source in a calcification phantom, where they
produce bremsstrahlung.

1. Primary and scatter doses are divided by the radiant energy: the kinetic
   energy of the particles that leave the source. It must be equal to the
   energy that leaves the source in the energy summary of the run. egs_brachy
   added the rest mass of each electron, 0.511 MeV.

2. The bremsstrahlung photons are primary until they interact. Russian roulette
   of the electrons must not change that. egs_brachy counted each call of ausgab
   that it turns on, before and after bremsstrahlung, as a scatter.

"""

import json
import os

from eb_tests.utils import read3ddose, doses_of_changed_input

EGSINP = "scatter_electrons.egsinp"

MAX_ENERGY_DIFF = 2E-5 # relative; the energies are written with 6 digits
N_SIGMA = 5

EXPECTED = {"radiant energy / energy escaping sources": 1,
            "primary dose with russian roulette": "the same within %d standard deviations" % N_SIGMA}


def compare_results(egslst, inp_name):

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()

    with open(inp_name + ".phantom.pr.json") as f:
        info = json.load(f)
    ratio = info["dose"]["radiant energy / MeV"]/info["simulation"]["energy escaping sources / MeV"]

    without = read3ddose(inp_name + ".phantom.pr.3ddose")
    code, text, rr = doses_of_changed_input(
        inp, inp_name + "_rr", [("russian roulette = no", "russian roulette = yes")], ".phantom.pr.3ddose")
    if rr is None:
        return False, "the run with russian roulette failed:\n" + text[-2000:], EXPECTED

    # difference in standard deviations
    diffs = [(b - a)/((a*ua)**2 + (b*ub)**2)**0.5 if a > 0 and b > 0 else float("inf")
             for a, ua, b, ub in zip(without["doses"], without["uncs"], rr["doses"], rr["uncs"])]

    actual = {"radiant energy / energy escaping sources": ratio, "primary dose with russian roulette": diffs}
    passed = abs(ratio - 1) < MAX_ENERGY_DIFF and len(diffs) > 0 and all(abs(d) < N_SIGMA for d in diffs)

    return passed, actual, EXPECTED
