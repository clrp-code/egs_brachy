"""

A test of the conversion to absolute dose for a stepping source: superposition
mode with the source weights as dwell times in seconds.

The source is a model of the library (microSelectron-v2), so the air kerma per
history and the nuclide are read from its 'source data' block, and the
half-life from lib/nuclides/half_lives.dat.

The doses must be those of the same simulation without the 'absolute dose'
block, multiplied by

    (S_K / s_K) * tau * (1 - exp(-T/tau))

with S_K = 40000 U, s_K the air kerma per history of the model, T the longest
dwell time (20 s) and tau the mean life of Ir-192. The simulation without the
block is run here with the same random number seeds.

There must be one dwell time for each of the three source positions, none of
them negative and one of them more than zero: other source weights must stop
the simulation. A dwell time of zero is accepted.

"""

import glob
import json
import math
import os
import re
from subprocess import PIPE, Popen

from eb_tests.utils import read3ddose, runs_with, stops_with, values_close

EGSINP = "absolute_dose_dwell_times.egsinp"
TIME_LIMIT_S_PER_MHZ = 12/2993. # s / MHz

AIR_KERMA_STRENGTH = 40000.          # U
AIR_KERMA_PER_HISTORY = 1.1514E-13   # Gy cm^2, microSelectron-v2.geom
HALF_LIFE_D = 73.829                 # Ir-192, lib/nuclides/half_lives.dat
LONGEST_DWELL_TIME_H = 20/3600.

TAU_H = HALF_LIFE_D*24/math.log(2)
EFFECTIVE_TIME_H = TAU_H*(1 - math.exp(-LONGEST_DWELL_TIME_H/TAU_H))
FACTOR = AIR_KERMA_STRENGTH*0.01/AIR_KERMA_PER_HISTORY*EFFECTIVE_TIME_H

# doses are written with 6 significant digits
MAX_RATIO_REL_DIFF = 1e-4

WEIGHTS = "source weights = 5 10 20"

# source weights, text that the message must have
MUST_STOP = {
    '5 10': "'source weights' has 2 values and there are 3 source positions",
    '5 10 20 100': "'source weights' has 4 values and there are 3 source positions",
    '5 -10 20': "Value 2 of 'source weights' is -10",
    '0 0 0': "All values of 'source weights' are zero",
}

# source weights, text that the log must have
MUST_RUN = {
    '5 0 20': "(the longest dwell time)",
}

EXPECTED = {
    'factor': FACTOR,
    'treatment': 'dwell times',
    'treatment time / h': LONGEST_DWELL_TIME_H,
    'air-kerma strength per history / Gy cm^2': AIR_KERMA_PER_HISTORY,
    'nuclide': 'Ir-192',
    'half-life / d': HALF_LIFE_D,
    'voxels with dose': 12,
    'smallest and largest ratio to the doses per history': (FACTOR, FACTOR),
    'maximum dose in the log is in Gy': True,
    'stopped with the right message': dict((weights, True) for weights in MUST_STOP),
    'ran': dict((weights, True) for weights in MUST_RUN),
}


def doses_per_history(inp_name):
    """Run the same input without the 'absolute dose' block"""

    name = inp_name + '_per_history'
    with open(inp_name + '.egsinp') as f:
        inp = f.read()
    inp, n = re.subn(r":start absolute dose:.*?:stop absolute dose:", "", inp, flags=re.S)
    assert n == 1
    try:
        with open(name + '.egsinp', 'w') as f:
            f.write(inp)
        p = Popen('egs_brachy -i ' + name, shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE)
        p.communicate(timeout=600)
        return read3ddose(name + '.phantom.3ddose')['doses']
    finally:
        for f in glob.glob(name + '.*'):
            os.remove(f)


def compare_results(egslst, inp_name):

    doses = read3ddose(inp_name + '.phantom.3ddose')['doses']
    reference = doses_per_history(inp_name)
    ratios = [d/r for d, r in zip(doses, reference) if r > 0]

    with open(inp_name + '.phantom.json') as f:
        conversion = json.load(f)['simulation']['absolute dose']

    actual = dict((key, conversion[key]) for key in EXPECTED if key in conversion)
    actual['voxels with dose'] = len(ratios)
    actual['smallest and largest ratio to the doses per history'] = (min(ratios), max(ratios)) if ratios else None

    max_dose = re.findall(r"^\s*Max dose\s*=\s*\S+\s+(\S+)\s*$", egslst, re.M)
    actual['maximum dose in the log is in Gy'] = len(max_dose) > 0 and all(unit == 'Gy' for unit in max_dose)

    with open(inp_name + '.egsinp') as f:
        inp = f.read()
    actual['stopped with the right message'] = dict(
        (weights, stops_with(inp, '%s_stop_%d' % (inp_name, i), [(WEIGHTS, "source weights = " + weights)], message))
        for i, (weights, message) in enumerate(sorted(MUST_STOP.items())))
    actual['ran'] = dict(
        (weights, runs_with(inp, '%s_run_%d' % (inp_name, i), [(WEIGHTS, "source weights = " + weights)], message))
        for i, (weights, message) in enumerate(sorted(MUST_RUN.items())))

    passed = True
    for key, expected in EXPECTED.items():
        if isinstance(expected, (dict, bool)):
            ok = actual[key] == expected
        elif isinstance(expected, tuple):
            ok = actual[key] is not None and all(
                values_close(e, a, MAX_RATIO_REL_DIFF) for e, a in zip(expected, actual[key]))
        elif isinstance(expected, float):
            ok = values_close(expected, actual[key], 1e-6)
        else:
            ok = actual[key] == expected
        if not ok:
            print("%s: actual = %s, expected = %s" % (key, actual[key], expected))
            passed = False

    return passed, actual, EXPECTED
