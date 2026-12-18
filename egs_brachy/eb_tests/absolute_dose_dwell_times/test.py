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

"""

import glob
import json
import math
import os
import re
from subprocess import PIPE, Popen

from eb_tests.utils import read3ddose, values_close

EGSINP = "absolute_dose_dwell_times.egsinp"
TIME_LIMIT_S_PER_MHZ = 6/2993. # s / MHz

AIR_KERMA_STRENGTH = 40000.          # U
AIR_KERMA_PER_HISTORY = 1.1514E-13   # Gy cm^2, microSelectron-v2.geom
HALF_LIFE_D = 73.829                 # Ir-192, lib/nuclides/half_lives.dat
LONGEST_DWELL_TIME_H = 20/3600.

TAU_H = HALF_LIFE_D*24/math.log(2)
EFFECTIVE_TIME_H = TAU_H*(1 - math.exp(-LONGEST_DWELL_TIME_H/TAU_H))
FACTOR = AIR_KERMA_STRENGTH*0.01/AIR_KERMA_PER_HISTORY*EFFECTIVE_TIME_H

# doses are written with 6 significant digits
MAX_RATIO_REL_DIFF = 1e-4

EXPECTED = {
    'factor': FACTOR,
    'treatment': 'dwell times',
    'treatment time / h': LONGEST_DWELL_TIME_H,
    'air-kerma strength per history / Gy cm^2': AIR_KERMA_PER_HISTORY,
    'nuclide': 'Ir-192',
    'half-life / d': HALF_LIFE_D,
    'voxels with dose': 12,
    'smallest and largest ratio to the doses per history': (FACTOR, FACTOR),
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

    passed = True
    for key, expected in EXPECTED.items():
        if isinstance(expected, tuple):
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
