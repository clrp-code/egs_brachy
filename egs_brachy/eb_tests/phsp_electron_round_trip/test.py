"""

A test that electrons keep their energy when written to a phase space and
read back.

A 0.5 MeV electron point source sits in a small sphere of low density air,
inside a sphere of water that stops the electrons. The electrons are written
to a phase space as they leave the air, and the dose to the water is scored.
The phase space is then used as the source of a second run in the same
geometry.

The IAEA format stores kinetic energy. The file must therefore hold 0.5 MeV
electrons, and the second run must give the same dose as the first. If the
total energy is written instead, the file holds 1.011 MeV electrons and the
dose of the second run is twice that of the first.

A third run recycles each electron of the phase space once, at the only source
location and without rotation, so it must give the same dose too.
egs_brachy put these electrons on the particle stack without their rest energy,
which gave a dose near zero.

"""

import glob
import os
from subprocess import PIPE, Popen, TimeoutExpired

from eb_tests.iaea import IAEAPhaseSpace
from eb_tests.utils import read3ddose

EGSINP = "phsp_electron_round_trip.egsinp"

USE_TEMPLATE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "phsp_electron_round_trip_use.egsinp.template")
USE_INP = "eb_test_run_phsp_electron_round_trip_use"
TIMEOUT_S = 600

SOURCE_ENERGY = 0.5 # MeV, kinetic
MAX_ENERGY_DIFF = 0.001 # MeV
MAX_DOSE_DIFF = 0.01 # relative

RECYCLING = """:start variance reduction:
    :start particle recycling:
        times to reuse recycled particles = 1
        rotate recycled particles = no
    :stop particle recycling:
:stop variance reduction:
"""

EXPECTED = {
    'max_energy': SOURCE_ENERGY,
    'doses_agree': True,
    'recycled_doses_agree': True,
}


def cleanup():
    for f in glob.glob(USE_INP+".*"):
        try:
            os.remove(f)
        except OSError:
            pass


def run_from_phsp(header, n_particles, recycle=False):
    """Run a dose calculation using all the particles of the phase space
    scored by the test input as the source and return its doses"""

    with open(USE_TEMPLATE) as f:
        inp = f.read().replace("HEADER_FILE", header).replace("NCASE", "%d" % n_particles)
    inp = inp.replace("RECYCLING", RECYCLING if recycle else "")

    with open(USE_INP+".egsinp", "w") as f:
        f.write(inp)

    p = Popen("egs_brachy -i %s" % USE_INP, shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE, close_fds=True)
    try:
        p.communicate(timeout=TIMEOUT_S)
    except TimeoutExpired:
        p.kill()
        p.communicate()
        raise RuntimeError("the run using the phase space as its source did not finish in %d s" % TIMEOUT_S)

    dose_file = USE_INP+".phantom.edep.3ddose"
    if p.returncode != 0 or not os.path.exists(dose_file):
        raise RuntimeError("the run using the phase space as its source failed (exit status %s)" % p.returncode)

    return read3ddose(dose_file)


def max_electron_energy(header):
    """Return the maximum energy of the electrons in the phase space, read
    from the particle statistics in the header file.

    The header is read as text because the maximum energy returned by the IAEA
    library is zero for a file with electrons and no photons."""

    with open(header) as f:
        for line in f:
            if line.strip().endswith("ELECTRONS"):
                # columns: weight, Wmin, Wmax, <E>, Emin, Emax, particle
                return float(line.split()[5])

    return None


def compare_results(egslst, inp_name):

    scored = read3ddose(inp_name+".phantom.edep.3ddose")

    header = "%s.phsp%s" % (inp_name, IAEAPhaseSpace.header_ext)
    n_particles = IAEAPhaseSpace(header).num_particles()
    max_energy = max_electron_energy(header)

    try:
        cleanup()
        used = run_from_phsp(header, n_particles)
        cleanup()
        recycled = run_from_phsp(header, n_particles, recycle=True)
    finally:
        cleanup()

    energy_correct = max_energy is not None and abs(max_energy - SOURCE_ENERGY) < MAX_ENERGY_DIFF

    doses_agree = len(used['doses']) == len(scored['doses']) and len(scored['doses']) > 0

    max_dose_diff = None
    if doses_agree:
        max_dose_diff = max(abs(d2/d1 - 1) for d1, d2 in zip(scored['doses'], used['doses']))
        doses_agree = max_dose_diff < MAX_DOSE_DIFF

    recycled_doses_agree = (len(recycled['doses']) == len(used['doses']) and len(used['doses']) > 0 and
                            all(abs(d2/d1 - 1) < MAX_DOSE_DIFF for d1, d2 in zip(used['doses'], recycled['doses'])))

    actual = {
        'max_energy': max_energy,
        'doses_agree': doses_agree,
        'max_dose_diff': max_dose_diff,
        'recycled_doses_agree': recycled_doses_agree,
        'recycled_doses': recycled['doses'],
    }

    passed = energy_correct and doses_agree and recycled_doses_agree

    return passed, actual, EXPECTED
