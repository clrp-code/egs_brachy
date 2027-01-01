"""

Photons with an energy outside of the muen data.

egs_brachy stops if the muen data do not reach the highest energy of the
source. The photons of positrons that annihilate can have more energy than
that. Their coefficient was read from past the end of the data, so that the
dose depended on what was there in memory.

Positrons of 0.2 MeV annihilate in water. The run is repeated, with the same
random numbers, with muen data that end at 0.45 MeV: nearly all of the dose is
then scored above the data, by photons of 0.511 MeV and a few of up to 0.86 MeV.
The doses must agree with those of the run with all the data, whose
coefficients are not extrapolated, and a warning must say how many photon steps
were above the data.

Further from the data, the coefficient would be a guess, so that the run must
stop: with data that end at 0.24 MeV, less than half the energy of the
annihilation photons, and with data that start at 0.6 MeV.

"""

import os
import re

from eb_tests.utils import read3ddose, doses_of_changed_input, stops_with

EGSINP = "muen_above_data.egsinp"

MAX_ENERGY = 0.45 # MeV

# data that the run must stop for: lowest and highest energy in MeV
OUTSIDE = {"short": (0., 0.24), "high": (0.6, 1.5)}
STOPS = "The tracklength dose needs the muen data at"
MAX_DIFF = 0.02 # relative
MUEN_FILE = "$EGS_HOME/egs_brachy/lib/muen/materials_1500keV.muendat"
MEDIUM = "WATER_0.998"
WARNING = re.compile(r"extrapolated muen data in (\d+) photon steps")

EXPECTED = {"largest difference": "< %g" % MAX_DIFF, "steps above all the data": 0,
            "steps above the short data": "> 0", "stops with data that are too short": True,
            "stops with data that start too high": True}


def write_muen_file(name, lowest, highest):
    """Write the data of the medium from the lowest to the highest energy."""

    with open(os.path.expandvars(MUEN_FILE)) as f:
        block = f.read().split("MEDIUM = " + MEDIUM + "\n")[1].split("MEDIUM = ")[0]
    data = [line.split() for line in block.splitlines()]
    data = [d for d in data if len(d) == 2 and re.match(r"\d", d[0]) and lowest <= float(d[0]) <= highest]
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
    write_muen_file(short, 0, MAX_ENERGY)
    full = read3ddose(inp_name + ".phantom.3ddose")
    code, text, doses = doses_of_changed_input(inp, inp_name + "_short", [(MUEN_FILE, short)])
    if doses is None:
        return False, "the run with the short muen data failed:\n" + text[-2000:], EXPECTED

    diffs = [abs(b/a - 1) if a > 0 else float("inf") for a, b in zip(full["doses"], doses["doses"])]
    actual = {"largest difference": max(diffs), "steps above all the data": steps_above(egslst),
              "steps above the short data": steps_above(text)}
    passed = max(diffs) < MAX_DIFF and steps_above(egslst) == 0 and steps_above(text) > 0

    for name, key in (("short", "stops with data that are too short"), ("high", "stops with data that start too high")):
        muen_file = os.path.abspath("outside_%s.muendat" % name)
        write_muen_file(muen_file, *OUTSIDE[name])
        actual[key] = stops_with(inp, inp_name + "_" + name, [(MUEN_FILE, muen_file)], STOPS)
        passed = passed and actual[key]

    return passed, actual, EXPECTED
