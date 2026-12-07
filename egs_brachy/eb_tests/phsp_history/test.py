"""

A test of the grouping of phase space particles in histories.

A phase space is scored around an x-ray target with bremsstrahlung splitting:
each incident electron then writes many correlated photons to the file. The
file is used as the source of a second run, which must deliver the particles
of each electron as one history. If it does, the second run reports the same
doses and the same uncertainties as the run that scored the phase space, which
tracked the same particles. If every particle is treated as an independent
history, the uncertainties come out several times too small.

"""

import glob
import os
from subprocess import PIPE, Popen

from eb_tests.iaea import IAEAPhaseSpace
from eb_tests.utils import read3ddose

EGSINP = "phsp_history.egsinp"
TIME_LIMIT_S_PER_MHZ = 20/2993. # s / MHz

USE_TEMPLATE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "phsp_history_use.egsinp.template")
USE_INP = "eb_test_run_phsp_history_use"
TIMEOUT_S = 600

MAX_DOSE_DIFF = 0.05 # relative
MAX_UNC_DIFF = 0.10 # relative

EXPECTED = {
    'doses_agree': True,
    'uncertainties_agree': True,
}


def cleanup():
    for f in glob.glob(USE_INP+".*"):
        try:
            os.remove(f)
        except OSError:
            pass


def run_from_phsp(inp_name):
    """Run a dose calculation using all the particles of the phase space
    scored by the test input as the source and return its doses"""

    header = "%s.phsp%s" % (inp_name, IAEAPhaseSpace.header_ext)
    n_particles = IAEAPhaseSpace(header).num_particles()

    with open(USE_TEMPLATE) as f:
        inp = f.read().replace("HEADER_FILE", header).replace("NCASE", "%d" % n_particles)

    with open(USE_INP+".egsinp", "w") as f:
        f.write(inp)

    p = Popen("egs_brachy -i %s" % USE_INP, shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE, close_fds=True)
    p.communicate(timeout=TIMEOUT_S)

    return read3ddose(USE_INP+".phantom.3ddose")


def compare_results(egslst, inp_name):

    scored = read3ddose(inp_name+".phantom.3ddose")

    try:
        cleanup()
        used = run_from_phsp(inp_name)
    finally:
        cleanup()

    doses_agree = len(used['doses']) == len(scored['doses']) and len(scored['doses']) > 0
    uncs_agree = doses_agree

    max_dose_diff = max_unc_diff = None
    if doses_agree:
        dose_diffs = [abs(d2/d1 - 1) for d1, d2 in zip(scored['doses'], used['doses'])]
        unc_diffs = [abs(u2/u1 - 1) for u1, u2 in zip(scored['uncs'], used['uncs'])]
        max_dose_diff = max(dose_diffs)
        max_unc_diff = max(unc_diffs)
        doses_agree = max_dose_diff < MAX_DOSE_DIFF
        uncs_agree = max_unc_diff < MAX_UNC_DIFF

    actual = {
        'doses_agree': doses_agree,
        'uncertainties_agree': uncs_agree,
        'max_dose_diff': max_dose_diff,
        'max_unc_diff': max_unc_diff,
    }

    passed = doses_agree and uncs_agree

    return passed, actual, EXPECTED
