"""

A test of the conversion to absolute dose against a value that is known
without a simulation.

A point source in vacuum has an air-kerma strength per history s_K, which is
in the 'source data' block of its source model. The air kerma of that source
at a distance r is s_K / r^2 per history, so the absolute air kerma is

    S_K * tau * (1 - exp(-T/tau)) / r^2

whatever the energy of the photons, where S_K is the air-kerma strength, T the
treatment time and tau the mean life. Here S_K = 10 U (0.1 Gy cm^2 / h),
T = 2 d and the half-life is that of Ir-192 in lib/nuclides/half_lives.dat.

The dose is scored in a thin shell of air from r1 = 9.975 cm to r2 = 10.025 cm.
Photons cross the shell radially, so 1/r^2 is replaced by its exact mean over
the volume of the shell, 3 / (r1^2 + r1 r2 + r2^2). Attenuation and scatter in
the shell change the dose by about 1 part in 10^5.

"""

import json
import math

from eb_tests.utils import read3ddose, values_close

EGSINP = "absolute_dose_point.egsinp"
TIME_LIMIT_S_PER_MHZ = 3/2993. # s / MHz

AIR_KERMA_STRENGTH = 10.        # U
AIR_KERMA_PER_HISTORY = 1.30775E-13  # Gy cm^2, as in eb_tests/test_geoms/abs_point/point.geom
HALF_LIFE_D = 73.829            # Ir-192 in lib/nuclides/half_lives.dat
TREATMENT_TIME_H = 48.
R1, R2 = 9.975, 10.025          # cm

TAU_H = HALF_LIFE_D*24/math.log(2)
EFFECTIVE_TIME_H = TAU_H*(1 - math.exp(-TREATMENT_TIME_H/TAU_H))
HISTORIES_PER_HOUR = AIR_KERMA_STRENGTH*0.01/AIR_KERMA_PER_HISTORY
FACTOR = HISTORIES_PER_HOUR*EFFECTIVE_TIME_H
DOSE = AIR_KERMA_STRENGTH*0.01*EFFECTIVE_TIME_H*3/(R1**2 + R1*R2 + R2**2)  # Gy

# the dose is not exactly the analytic value: the shell attenuates and
# scatters a little, and the run has a statistical uncertainty
MAX_DOSE_REL_DIFF = 0.0005

EXPECTED = {
    'dose in the shell / Gy': DOSE,
    'factor': FACTOR,
    'histories per hour': HISTORIES_PER_HOUR,
    'effective time / h': EFFECTIVE_TIME_H,
    'half-life / d': HALF_LIFE_D,
    'treatment time / h': TREATMENT_TIME_H,
    'treatment': 'time',
    'nuclide': 'Ir-192',
    'unit': 'Gy',
    'unit of the dose file': 'Gy',
    'factor of the dose file': FACTOR,
    'log has the conversion': True,
}


def compare_results(egslst, inp_name):

    dose = read3ddose(inp_name + '.phantom.3ddose')['doses'][1]

    with open(inp_name + '.phantom.json') as f:
        metadata = json.load(f)
    conversion = metadata['simulation']['absolute dose']

    actual = {
        'dose in the shell / Gy': dose,
        'factor': conversion['factor'],
        'histories per hour': conversion['histories per hour'],
        'effective time / h': conversion['effective time / h'],
        'half-life / d': conversion['half-life / d'],
        'treatment time / h': conversion['treatment time / h'],
        'treatment': conversion['treatment'],
        'nuclide': conversion['nuclide'],
        'unit': conversion['unit'],
        'unit of the dose file': metadata['dose'].get('unit'),
        'factor of the dose file': metadata['dose']['dose scaling factor'],
        'log has the conversion': 'Factor applied to the doses' in egslst and 'absolute dose in Gy' in egslst,
    }

    passed = True
    for key, expected in EXPECTED.items():
        if isinstance(expected, float):
            tolerance = MAX_DOSE_REL_DIFF if key.startswith('dose') else 1e-6
            ok = values_close(expected, actual[key], tolerance)
        else:
            ok = actual[key] == expected
        if not ok:
            print("%s: actual = %s, expected = %s" % (key, actual[key], expected))
            passed = False

    return passed, actual, EXPECTED
