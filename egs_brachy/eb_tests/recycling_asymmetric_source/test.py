"""

Recycled particles that are rotated about the axis of a source that is not
symmetric about it: an Ir-192 source with a tungsten shield on one side.

The particles are recycled where they leave the source geometries. If the shield
is one of them, the rotation takes the particles that left on the open side to
every side, and the dose is the same all around. egs_brachy gave this average
without a message. It must stop, and calculate the average only with
`allow asymmetric source = yes`.

The shield must keep its direction, and the simulation must run, without rotation
and if only the source inside of the shield is a source geometry: the particles
are then recycled before they reach the shield.

A symmetric source with a position that is rounded in the source definition must
not stop. A run that does not simulate particles must not stop either: the
analysis of the average, without the input that allows it, and
`run mode = volume correction only`. If the source is not at its geometry, the
message must say so.

"""

import glob
import os
import re
from subprocess import PIPE, STDOUT, Popen

from eb_tests.utils import doses_of_changed_input, read3ddose

EGSINP = "recycling_asymmetric_source.egsinp"
EXPECTS_STOP = True

# Tracklength dose in Gy/history in the voxels of 1 cm^3 with centres at 0.9 cm
# from the source, from runs without recycling, 4E7 histories (0.1%)
SHIELDED_SIDE = 9.629E-14 # +x
OPEN_SIDE = 1.7461E-13 # -x
AVERAGE = 1.3492E-13 # +x, -x, +y and -y

SHIELDED_VOXEL = 3 + 5*2 + 25*1
OPEN_VOXEL = 1 + 5*2 + 25*1

# a dose passes if it is within N_SIGMA of the expected dose, where sigma
# is the uncertainty reported by the run being tested
N_SIGMA = 4

STOPPED = "Simulation stopped. This also happens if the source transformations are not the same"
NOT_SYMMETRIC = "the source geometries are not symmetric about this axis"
END_OF_BLOCK = "    :stop particle recycling:\n"
ALLOW = (END_OF_BLOCK, "        allow asymmetric source = yes\n" + END_OF_BLOCK)
SOURCE_ONLY = ("source geometries = shielded_source, seed", "source geometries = seed")
ANALYZE = (":stop run control:", "    calculation = analyze\n:stop run control:")
# the transformations of the geometry and of the source have another indent
GEOMETRY_POSITION = "                translation = 0 0 0\n"
SOURCE_POSITION = "\n            translation = 0 0 0\n"

# name: (changes of the input, dose of the shielded side, dose of the open side,
# is the source symmetric about its axis: None if this is not checked)
RUNS = {
    "average allowed": ([ALLOW], AVERAGE, AVERAGE, "no"),
    "shield not a source geometry": ([SOURCE_ONLY], SHIELDED_SIDE, OPEN_SIDE, "yes"),
    "no rotation": (
        [("recycled particles = 2", "recycled particles = 1")], SHIELDED_SIDE, OPEN_SIDE, None),
}


def analyze(inp, name):
    """Analyze the results of a run that allows the average, with an input that
    does not. Returns the exit code, the output and the doses of both."""

    results = []
    try:
        for changes in ([ALLOW], [ANALYZE]):
            text = inp
            for old, new in changes:
                assert text.count(old) == 1
                text = text.replace(old, new)
            with open(name + ".egsinp", "w") as f:
                f.write(text)
            p = Popen("egs_brachy -i " + name, shell=True, stdin=PIPE, stdout=PIPE, stderr=STDOUT)
            out, _ = p.communicate(timeout=600)
            dose_file = name + ".phantom.3ddose"
            doses = read3ddose(dose_file)["doses"] if os.path.exists(dose_file) else None
            results.append((p.returncode, out.decode("utf-8", "replace"), doses))
            if doses:
                os.remove(dose_file)
    finally:
        for f in glob.glob(name + ".*"):
            os.remove(f)
    return results


def compare_results(egslst, inp_name):

    actual = {"stopped": STOPPED in egslst and NOT_SYMMETRIC in egslst and "Finished simulation" not in egslst}
    expected = {"stopped": True}
    passed = actual["stopped"]

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()

    for name, (changes, shielded_side, open_side, symmetric) in RUNS.items():
        _, text, doses = doses_of_changed_input(inp, inp_name + "_changed", changes)
        found = re.search(r"Source symmetric about its axis += (\w+)", text)
        warned = NOT_SYMMETRIC in text
        actual[name] = (found.group(1) if found else None, warned)
        expected[name] = (symmetric, symmetric == "no", shielded_side, open_side)
        passed = passed and "Finished simulation" in text and actual[name] == expected[name][:2]
        for voxel, dose in ((SHIELDED_VOXEL, shielded_side), (OPEN_VOXEL, open_side)):
            run_dose, unc = (doses["doses"][voxel], doses["uncs"][voxel]) if doses else (0., 0.)
            actual[name] += (run_dose,)
            passed = passed and run_dose > 0 and abs(run_dose - dose) <= N_SIGMA*unc*run_dose

    # results of an earlier run: a warning, and the same doses
    (_, _, average), (code, text, analyzed) = analyze(inp, inp_name + "_analyze")
    actual["analyzed"] = (code, NOT_SYMMETRIC in text, average is not None and average == analyzed)
    expected["analyzed"] = (0, True, True)

    # no particles are recycled in this mode, so there is nothing to say
    code, text, _ = doses_of_changed_input(
        inp, inp_name + "_volumes", [("run mode = normal", "run mode = volume correction only")])
    actual["volume correction only"] = (code, NOT_SYMMETRIC in text)
    expected["volume correction only"] = (0, False)

    few_histories = (re.search(r"ncase = \S+", inp).group(0), "ncase = 100")
    code, text, _ = doses_of_changed_input(
        inp, inp_name + "_rounded", [few_histories, SOURCE_ONLY,
                                     (GEOMETRY_POSITION, GEOMETRY_POSITION.replace("0 0 0", "0.12344 0.05656 0.3")),
                                     (SOURCE_POSITION, SOURCE_POSITION.replace("0 0 0", "0.1234 0.0566 0.3"))])
    actual["rounded position"] = (code, NOT_SYMMETRIC in text)
    expected["rounded position"] = (0, False)

    code, text, _ = doses_of_changed_input(
        inp, inp_name + "_elsewhere", [few_histories, (SOURCE_POSITION, SOURCE_POSITION.replace("0 0 0", "3 0 0"))])
    distance = re.search(r"not in a source geometry: the closest one is (\S+) cm away", text)
    actual["source elsewhere"] = (code != 0, distance is not None and abs(float(distance.group(1)) - 2.75) < 0.05)
    expected["source elsewhere"] = (True, True)

    for name in ("analyzed", "volume correction only", "rounded position", "source elsewhere"):
        passed = passed and actual[name] == expected[name]

    return passed, actual, expected
