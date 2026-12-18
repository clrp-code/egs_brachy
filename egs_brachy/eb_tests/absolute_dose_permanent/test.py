"""

A test of the conversion to absolute dose for a permanent implant, and of the
inputs that must stop the simulation.

The source model has no 'source data' block, so the air kerma per history and
the half-life are given in the 'absolute dose' block. The factor applied to
the doses must be (S_K / s_K) * tau, with S_K = 0.5 U, s_K = 5.0E-14 Gy cm^2
and tau the mean life for a half-life of 60 d.

Each of the other inputs is this one with one change. It must stop before any
history is run, with a message that names what is missing or inconsistent.

"""

import glob
import json
import math
import os
import shutil
from subprocess import PIPE, Popen

from eb_tests.utils import values_close

EGSINP = "absolute_dose_permanent.egsinp"
TIME_LIMIT_S_PER_MHZ = 6/2993. # s / MHz

FACTOR = 0.5*0.01/5.0E-14*(60*24/math.log(2))

BLOCK_END = "    :stop absolute dose:"
LIBRARY_6711 = "lib/geometry/sources/I125_LDR/OncoSeed_6711/"
TEST_6702 = "eb_tests/test_geoms/6702/"

# name: (changes to the input as (old, new), text that the message must have)
MUST_STOP = {
    'source model without source data': (
        [("        air kerma per history = 5.0E-14\n", "")],
        "no air kerma per history was found"),
    'no half-life and no nuclide': (
        [("        half-life = 60 d\n", "")],
        "no half-life was found"),
    'spectrum is not that of the source model': (
        [(TEST_6702 + "6702.geom", LIBRARY_6711 + "OncoSeed_6711.geom"),
         (TEST_6702 + "6702.shape", LIBRARY_6711 + "OncoSeed_6711.shape"),
         (TEST_6702 + "boundary.shape", LIBRARY_6711 + "boundary.shape"),
         ("        air kerma per history = 5.0E-14\n", "")],
        "holds for the spectrum\n    I125_NCRP_line.spectrum\nand the simulation source uses\n    I125_TG43.spectrum"),
    'dose scaling factor as well': (
        [(BLOCK_END, BLOCK_END + "\n    dose scaling factor = 2")],
        "both 'dose scaling factor' and an 'absolute dose' block"),
    'scatter dose': (
        [(BLOCK_END, BLOCK_END + "\n    score scatter dose = yes")],
        "cannot be converted to absolute dose"),
    'no air kerma strength': (
        [("        air kerma strength = 0.5\n", "")],
        "the 'air kerma strength' input is required"),
    'no treatment time': (
        [("        treatment time = permanent\n", "")],
        "the 'treatment time' input is required"),
    'treatment time with an unknown unit': (
        [("treatment time = permanent", "treatment time = 30 days")],
        "'treatment time' is one of"),
    'dwell times in normal mode': (
        [("treatment time = permanent", "treatment time = dwell times")],
        "is for the superposition run mode"),
}

EXPECTED = {
    'factor': FACTOR,
    'treatment': 'permanent',
    'air-kerma strength per history from': "'air kerma per history' input",
    'half-life from': "'half-life' input",
    'unit': 'Gy',
    'stopped with the right message': dict((name, True) for name in MUST_STOP),
}


def stops(inp, name, changes, message):
    """Run a changed input; true if it stops with the message and writes no dose"""

    for old, new in changes:
        if inp.count(old) < 1:
            raise ValueError("'%s' is not in the input" % old)
        inp = inp.replace(old, new)
    try:
        with open(name + '.egsinp', 'w') as f:
            f.write(inp)
        p = Popen('egs_brachy -i ' + name, shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE)
        out, err = p.communicate(timeout=600)
        text = out.decode('utf-8', 'replace') + err.decode('utf-8', 'replace')
        return p.returncode != 0 and message in text and not os.path.exists(name + '.phantom.3ddose')
    finally:
        for f in glob.glob(name + '.*'):
            os.remove(f)
        # a simulation that stops leaves its working directory behind
        for d in glob.glob('egsrun_*_%s_*' % name):
            shutil.rmtree(d)


def compare_results(egslst, inp_name):

    with open(inp_name + '.phantom.json') as f:
        conversion = json.load(f)['simulation']['absolute dose']

    with open(inp_name + '.egsinp') as f:
        inp = f.read()

    actual = dict((key, conversion[key]) for key in EXPECTED if key in conversion)
    actual['stopped with the right message'] = dict(
        (name, stops(inp, '%s_stop_%d' % (inp_name, i), changes, message))
        for i, (name, (changes, message)) in enumerate(sorted(MUST_STOP.items())))

    passed = True
    for key, expected in EXPECTED.items():
        if isinstance(expected, float):
            ok = values_close(expected, actual[key], 1e-6)
        else:
            ok = actual[key] == expected
        if not ok:
            print("%s: actual = %s, expected = %s" % (key, actual[key], expected))
            passed = False

    return passed, actual, EXPECTED
