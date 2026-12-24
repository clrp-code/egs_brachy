"""

A test of the normalization of the spectra in a region with a phase space
source.

A phase space is scored around an x-ray target, together with the photon fluence
and energy fluence spectra in a region of the phantom. The phase space is then
the source of a second run. The spectra are per original history in both runs,
which track the same particles, so they must agree.

The number of original histories is not a multiple of the number of particles in
the phase space, which is the number of histories of the second run. It is
smaller for the electron beam of the test input, whose bremsstrahlung photons
are split. It is between one and two times as large for a beam of photons that
the target partly absorbs.

"""

import os
import re
from subprocess import PIPE, Popen

from eb_tests.utils import read_csv_spectrum

EGSINP = "spec_phsp.egsinp"

USE_TEMPLATE = os.path.join(
    os.path.dirname(os.path.abspath(__file__)), "..", "phsp_history", "phsp_history_use.egsinp.template"
)
SCORE_INP = "eb_test_run_spec_phsp"
USE_INP = "eb_test_run_spec_phsp_use"
TIMEOUT_S = 600

PHOTON_BEAM = [
    ("type = monoenergetic\n            energy = 0.05\n", "type = monoenergetic\n            energy = 0.012\n"),
    ("charge = -1\n", "charge = 0\n"),
    ("split brem photons = 100\n", "split brem photons = 1\n"),
]
SCORING = ":start scoring options:\n"
SPECTRA = ["fluence", "energy_fluence"]

MAX_DIFF = 0.15 # relative, five standard deviations for the bin with the fewest particles

EXPECTED = {
    'electron beam': {'bins with particles': 5, 'histories per particle': "below 1", 'spectra that differ': []},
    'photon beam': {'bins with particles': 2, 'histories per particle': "from 1 to 2", 'spectra that differ': []},
}


def run(inp, name):
    with open(name + ".egsinp", "w") as f:
        f.write(inp)
    p = Popen("egs_brachy -i " + name, shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE)
    p.communicate(timeout=TIMEOUT_S)


def compare_with_phsp_run(inp, name):
    """Use the phase space scored in the run called name, of the input inp, as
    the source of another run. Returns how many original histories it has per
    particle, and the bins of the spectra that differ between the two runs."""

    header = name + ".phsp.IAEAheader"
    with open(header) as f:
        text = f.read()
    histories, particles = [int(re.search(r"\$%s:\s*(\d+)" % key, text).group(1))
                            for key in ("ORIG_HISTORIES", "PARTICLES")]

    spectrum_inputs = "".join(re.findall(r" *:start spectrum scoring:.*?:stop spectrum scoring:\n", inp, re.S))
    with open(USE_TEMPLATE) as f:
        use = f.read().replace("HEADER_FILE", header).replace("NCASE", "%d" % particles)
    run(use.replace(SCORING, SCORING + spectrum_inputs), USE_INP)

    differ = []
    for spectrum in SPECTRA:
        energies, scored, _ = read_csv_spectrum("%s.%s.csv" % (name, spectrum))
        used = read_csv_spectrum("%s.%s.csv" % (USE_INP, spectrum))[1]
        differ += [(spectrum, e, s, u) for e, s, u in zip(energies, scored, used)
                   if not abs(u - s) <= MAX_DIFF*s]

    ratio = histories/float(particles)
    return {
        'bins with particles': sum(s > 0 for s in scored),
        'histories per particle': "below 1" if ratio < 1 else "from 1 to 2" if 1 < ratio < 2 else ratio,
        'spectra that differ': differ,
    }


def compare_results(egslst, inp_name):

    with open(inp_name + ".egsinp") as f:
        inp = f.read()
    actual = {'electron beam': compare_with_phsp_run(inp, inp_name)}

    for old, new in PHOTON_BEAM:
        assert inp.count(old) == 1
        inp = inp.replace(old, new)
    run(inp, SCORE_INP)
    actual['photon beam'] = compare_with_phsp_run(inp, SCORE_INP)

    return actual == EXPECTED, actual, EXPECTED
