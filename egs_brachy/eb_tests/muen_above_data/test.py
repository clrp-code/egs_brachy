"""

Photons with more energy than the muen data.

egs_brachy stops if the muen data do not reach the highest energy of the
source. The photons of positrons that annihilate can have more energy than
that. Their coefficient was read from past the end of the data, so that the
dose depended on what was there in memory.

Positrons of 0.4 MeV annihilate in water. The run is repeated, with the same
random numbers, with muen data that end at 0.45 MeV: nearly all of the dose is
then scored above the data, by photons of 0.511 MeV and a few of up to 1.1 MeV.
The doses must agree with those of the run with all the data, whose
coefficients are not extrapolated, and a warning must say how many photon steps
were above the data.

"""

import os
import re

from eb_tests.utils import read3ddose, doses_of_changed_input

EGSINP = "muen_above_data.egsinp"

MAX_ENERGY = 0.45 # MeV
MAX_DIFF = 0.02 # relative
MUEN_FILE = "$EGS_HOME/egs_brachy/lib/muen/materials_1500keV.muendat"
MEDIUM = "WATER_0.998"
WARNING = re.compile(r"extrapolated muen data in (\d+) photon steps")

EXPECTED = {"largest difference": "< %g" % MAX_DIFF, "steps above all the data": 0,
            "steps above the short data": "> 0"}


def write_short_muen_file(name):
    """Write the data of the medium up to MAX_ENERGY."""

    with open(os.path.expandvars(MUEN_FILE)) as f:
        block = f.read().split("MEDIUM = " + MEDIUM + "\n")[1].split("MEDIUM = ")[0]
    data = [line.split() for line in block.splitlines()]
    data = [d for d in data if len(d) == 2 and re.match(r"\d", d[0]) and float(d[0]) <= MAX_ENERGY]
    with open(name, "w") as f:
        f.write("Muen values for medium MEDIUM = %s\nMedium used is %s\n"
                "Number of energy intervals is %d\nEnergy[MeV] Muen[cm^2/g]\n" % (MEDIUM, MEDIUM, len(data)))
        f.writelines("%s %s\n" % tuple(d) for d in data)


def steps_above(text):
    found = WARNING.search(text)
    return int(found.group(1)) if found else 0


def compare_results(egslst, inp_name):

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()

    short = os.path.abspath("short.muendat")
    write_short_muen_file(short)
    full = read3ddose(inp_name + ".phantom.3ddose")
    code, text, doses = doses_of_changed_input(inp, inp_name + "_short", [(MUEN_FILE, short)])
    if doses is None:
        return False, "the run with the short muen data failed:\n" + text[-2000:], EXPECTED

    diffs = [abs(b/a - 1) if a > 0 else float("inf") for a, b in zip(full["doses"], doses["doses"])]
    actual = {"largest difference": max(diffs), "steps above all the data": steps_above(egslst),
              "steps above the short data": steps_above(text)}
    passed = max(diffs) < MAX_DIFF and steps_above(egslst) == 0 and steps_above(text) > 0

    return passed, actual, EXPECTED
