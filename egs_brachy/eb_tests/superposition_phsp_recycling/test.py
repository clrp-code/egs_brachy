"""

Superposition with a phase space source and particle recycling.

The first run writes a phase space of the particles leaving one seed. Two
superposition runs with a seed in each of two voxels then use every particle
of it once: one without recycling, and one that recycles each particle once,
without rotation. Both transport the same particles from the same places, so
they must give the same doses.

With recycling, the particle from the file is at the first source location
and its copy goes to the active source. egs_brachy left the seed of the first
location present for that history instead of the active one, so half the
histories were transported with the wrong seed present and scored with the
volume of a voxel without its seed: the dose of voxel 0 was 12% low.

The two runs are repeated with a weight of 0 for the second source. The copies
got their weight from a division by that of the active source, so all doses
were "nan".

"""

import glob
import os
from subprocess import PIPE, Popen, TimeoutExpired

from eb_tests.iaea import IAEAPhaseSpace
from eb_tests.utils import read3ddose

EGSINP = "superposition_phsp_recycling.egsinp"
USE_TEMPLATE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "superposition_phsp_recycling_use.egsinp.template")
USE_INP = "eb_test_run_superposition_phsp_recycling_use"
TIMEOUT_S = 600

RECYCLING = """:start variance reduction:
    :start particle recycling:
        times to reuse recycled particles = 1
        rotate recycled particles = no
    :stop particle recycling:
:stop variance reduction:
"""

DOSE_FILES = (".lower.3ddose", ".lower.edep.3ddose")
MAX_DOSE_DIFF = 1E-5 # relative

WEIGHTS = ("1 1", "1 0")

EXPECTED = dict((w, {'doses_scored': True, 'doses_agree': True}) for w in WEIGHTS)


def cleanup():
    for f in glob.glob(USE_INP+".*"):
        try:
            os.remove(f)
        except OSError:
            pass


def run_from_phsp(header, n_particles, weights, recycle):
    """Run the superposition input with all the particles of the phase space
    as the source and return the doses of its dose files"""

    with open(USE_TEMPLATE) as f:
        inp = f.read().replace("HEADER_FILE", header).replace("NCASE", "%d" % n_particles)
    inp = inp.replace("RECYCLING", RECYCLING if recycle else "").replace("WEIGHTS", weights)

    cleanup()
    with open(USE_INP+".egsinp", "w") as f:
        f.write(inp)

    p = Popen("egs_brachy -i %s" % USE_INP, shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE, close_fds=True)
    try:
        p.communicate(timeout=TIMEOUT_S)
    except TimeoutExpired:
        p.kill()
        p.communicate()
        raise RuntimeError("the run using the phase space as its source did not finish in %d s" % TIMEOUT_S)

    if p.returncode != 0 or not all(os.path.exists(USE_INP+ext) for ext in DOSE_FILES):
        raise RuntimeError("the run using the phase space as its source failed (exit status %s)" % p.returncode)

    return [dose for ext in DOSE_FILES for dose in read3ddose(USE_INP+ext)['doses']]


def compare_results(egslst, inp_name):

    header = "%s.phsp%s" % (inp_name, IAEAPhaseSpace.header_ext)
    n_particles = IAEAPhaseSpace(header).num_particles()

    actual = {}
    for weights in WEIGHTS:
        try:
            direct = run_from_phsp(header, n_particles, weights, recycle=False)
            recycled = run_from_phsp(header, n_particles, weights, recycle=True)
        finally:
            cleanup()

        doses_scored = len(direct) == 4 and len(recycled) == 4 and min(direct) > 0
        actual[weights] = {
            'doses_scored': doses_scored,
            # false for a dose that is not a number
            'doses_agree': doses_scored and all(abs(d2/d1 - 1) < MAX_DOSE_DIFF for d1, d2 in zip(direct, recycled)),
            'doses': {'direct': direct, 'recycled': recycled},
        }

    passed = all(a['doses_scored'] and a['doses_agree'] for a in actual.values())

    return passed, actual, EXPECTED
