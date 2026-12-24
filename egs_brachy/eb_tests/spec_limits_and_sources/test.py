"""

A test of the energy limits and the normalization of the spectra.

- The energies in a phase space are in single precision, and the maximum energy
  in its header has 4 significant digits. The photons of a line must be scored if
  its energy is above the one in the header, and if it is the maximum or minimum
  energy of the spectrum. The spectra must then be those of the run that scored
  the phase space. The line can also be scored alone, from the energy in the
  header.
- An energy range that is empty stops the run.
- The spectra in a region are per effective history of each source, like the
  doses. The ratio of the dose to the fluence and energy fluence must therefore not
  depend on the number of sources.
- A spectrum in which nothing was scored is 0, not nan: a surface spectrum with a
  phase space source, and the spectra of a run without histories.
- An unsupported 'egsnrc format mode' gives the same file as mode 0.

"""

import os
import re
from subprocess import PIPE, Popen

from eb_tests.utils import read3ddose, read_csv_spectrum, stops_with

EGSINP = "spec_limits_and_sources.egsinp"

NAME = "eb_test_run_spec_limits"
TIMEOUT_S = 600
REGION = 5 # where the spectra are scored: the voxel beside the middle source

LINE = "energy = 0.035492\n"
MIN_ENERGY = "minimum energy = 0.001\n"

# Lines that single precision rounds up and down
ROUNDED_UP = "energy = 0.0355\n", "maximum energy = 0.0355\n"
ROUNDED_DOWN = "energy = 0.03\n", "minimum energy = 0.03\n        maximum energy = 0.04\n"

PHSP_SOURCE = """    :start source:
        name = photons
        library = eb_iaeaphsp_source
        header file = %s.phsp.IAEAheader
    :stop source:
"""

SPECTRA = ["fluence", "energy_fluence"]

MAX_DIFF = 0.05 # relative, between spectra
MAX_DIFF_ABS = 0.001 # of the highest value, for bins with very few photons
MAX_DIFF_RATIO = 0.03 # relative, for the difference between the photon energies around one and three sources

EXPECTED = {
    'spectra that differ, maximum energy of the source': [],
    'spectra that differ, line at the maximum energy': [],
    'spectra that differ, line at the minimum energy': [],
    'line alone, from the energy in the header': True,
    'empty energy range stops the run': True,
    'dose per fluence is the same for one and three sources': [True, True],
    'surface spectrum without particles': [0]*8,
    'spectra without histories': [0]*8,
    'mode of the egsnrc file': (["4,0.001,0"], True),
}


def run(inp, name):
    with open(name + ".egsinp", "w") as f:
        f.write(inp)
    p = Popen("egs_brachy -i " + name, shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE, universal_newlines=True)
    return p.communicate(timeout=TIMEOUT_S)[0]


def replace(pattern, new, inp, n_expected=1):
    inp, n = re.subn(pattern, lambda match: new, inp, flags=re.S)
    assert n == n_expected, (pattern, n)
    return inp


def values(name, spectrum):
    """The values of a spectrum and their uncertainties"""
    _, results, uncertainties = read_csv_spectrum("%s.%s.csv" % (name, spectrum))
    return list(results) + list(uncertainties)


def with_phsp_source(inp, name):
    """The input with the phase space scored in the run called name as its source"""

    with open(name + ".phsp.IAEAheader") as f:
        particles = re.search(r"\$PARTICLES:\s*(\d+)", f.read()).group(1)

    inp = replace(r"    :start source:.*?:stop source:\n", PHSP_SOURCE % name, inp)
    inp = replace(r" *:start phsp scoring:.*:stop phsp scoring:\n", "", inp)
    return replace(r"ncase = \d+", "ncase = " + particles, inp)


def differences(inp, name):
    """Use the phase space scored in the run called name as the source of
    another run. Returns the bins of the spectra that differ."""

    run(with_phsp_source(inp, name), name + "_use")

    differ = []
    for spectrum in SPECTRA:
        energies, scored, uncertainties = read_csv_spectrum("%s.%s.csv" % (name, spectrum))
        used = read_csv_spectrum("%s_use.%s.csv" % (name, spectrum))[1]
        assert sum(scored) > 0
        differ += [(spectrum, e, s, u) for e, s, ds, u in zip(energies, scored, uncertainties, used)
                   if not abs(u - s) <= max(MAX_DIFF*s, 6*ds, MAX_DIFF_ABS*max(scored))]
    return differ


def line_alone(inp, name):
    """Whether the line above the maximum energy in the header of the phase space
    is scored, when that energy is the minimum energy of the spectrum. Most of the
    fluence of the last bin of the spectrum of all energies is from this line."""

    log = run(replace(MIN_ENERGY, "minimum energy = 0.03549\n", with_phsp_source(inp, name), 3), name + "_line")
    total = re.search(r"Total fluence +: (\S+)", log)
    if not total or not float(total.group(1)) > 0:
        return False
    total = float(total.group(1))
    line = read_csv_spectrum(name + "_line.fluence.csv")[1]
    energies, scored, _ = read_csv_spectrum(name + ".fluence.csv")
    last_bin = scored[-1]*(energies[1] - energies[0])
    # the maximum energy is 0.05% above the one in the header
    bin_width = 0.0005*0.03549/len(line)
    return abs(sum(line)*bin_width/total - 1) < 0.01 and 0.5 < total/last_bin < 1.01


def doses_per_fluence(name):
    dose = read3ddose(name + ".phantom.3ddose")['doses'][REGION]
    return [dose/sum(read_csv_spectrum("%s.%s.csv" % (name, spectrum))[1]) for spectrum in SPECTRA]


def compare_results(egslst, inp_name):

    with open(inp_name + ".egsinp") as f:
        inp = f.read()
    actual = {'spectra that differ, maximum energy of the source': differences(inp, inp_name)}
    actual['surface spectrum without particles'] = values(inp_name + "_use", "surface")

    actual['line alone, from the energy in the header'] = line_alone(inp, inp_name)
    actual['empty energy range stops the run'] = stops_with(
        inp, NAME + "_empty", [(MIN_ENERGY, MIN_ENERGY + "        maximum energy = 0.001\n")],
        "(0.001 MeV) is not above its minimum energy (0.001 MeV)")

    for limit, (energy, limits) in (("maximum", ROUNDED_UP), ("minimum", ROUNDED_DOWN)):
        name = "%s_%s" % (NAME, limit)
        line = replace(LINE, energy, inp)
        line = replace(MIN_ENERGY, limits if limit == "minimum" else MIN_ENERGY + limits, line, 3)
        run(line, name)
        actual['spectra that differ, line at the %s energy' % limit] = differences(line, name)

    one = inp
    for y in ("-2", "2"):
        one = replace(r" *:start transformation:\s*translation = 0 %s 0\s*:stop transformation:\n" % y, "", one, 2)
    run(one, NAME + "_one")
    actual['dose per fluence is the same for one and three sources'] = [
        abs(one/three - 1) < MAX_DIFF_RATIO
        for one, three in zip(doses_per_fluence(NAME + "_one"), doses_per_fluence(inp_name))]

    run(inp.replace("run mode = normal", "run mode = volume correction only"), NAME + "_none")
    actual['spectra without histories'] = values(NAME + "_none", "energy_fluence")

    files = []
    for mode in (0, 5):
        name = "%s_mode%d" % (NAME, mode)
        run(inp.replace("output format = csv", "output format = egsnrc\n        egsnrc format mode = %d" % mode), name)
        with open(name + ".energy_fluence.spectrum") as f:
            files.append(f.read())
    actual['mode of the egsnrc file'] = (files[1].splitlines()[1:2], files[0] == files[1])

    return actual == EXPECTED, actual, EXPECTED
