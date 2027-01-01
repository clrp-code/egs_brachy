"""

A test of the uncertainties calculated with a phase space source.

A phase space is scored around a source that absorbs most of the photons it
starts, and is then the source of other runs. These track the same photons as
the run that scored the phase space, so the uncertainties must be the same: they
depend on the number of original histories, including those that wrote nothing to
the phase space. With the number of particles read in its place, they are much
too small, because nearly every particle scores in the regions of the phantom.

This is also tested with a run that reads part of the file, where the number of
original histories is not a whole number, and with a file that has more particles
than original histories without telling which ones belong together: each particle
is then a history.

With recycled particles, the uncertainties are between those without recycling
and those of as many independent particles.

The uncertainty in the table of batches, which can stop a run, must be that of
the 3ddose file.

The primary and scatter doses are per energy that leaves the source, and are
calculated with the number of histories too. For a radionuclide source, which
starts several particles per history, their sum times that energy must be the
total dose.

"""

import re
import shutil
from itertools import count
from subprocess import PIPE, Popen

from eb_tests.utils import read3ddose, read_csv_spectrum

EGSINP = "phsp_uncertainty.egsinp"

USE_INP = "eb_test_run_phsp_uncertainty"
TIMEOUT_S = 600

N_HISTORIES = 50000
N_RECYCLE = 4
REGIONS = 1, 2

PHSP_SOURCE = """:start source definition:
    :start source:
        name = photons
        library = eb_iaeaphsp_source
        header file = %s.phsp.IAEAheader
    :stop source:
    simulation source = photons
:stop source definition:
"""

RECYCLING = """:start variance reduction:
    :start particle recycling:
        times to reuse recycled particles = %d
        rotate recycled particles = yes
    :stop particle recycling:
:stop variance reduction:
""" % N_RECYCLE

RADIONUCLIDE_SOURCE = """    :start source:
        name = photons
        library = egs_radionuclide_source
        charge = 0
        base source = position
        :start spectrum:
            type = radionuclide
            nuclide = I-125
        :stop spectrum:
    :stop source:

    simulation source = photons
"""

MEV_PER_G = 1.602176634E-10 # Gy, EGS_MEV_PER_G_TO_GY of egs_constants.h

JOBS = 2

# relative, with the seeds of the test they are below 2%
MAX_DIFF = {'doses': 0.05, 'uncertainties': 0.10, 'spectrum': 0.10}
MIN_RATIO_RECYCLED = 0.65 # 0.5 if the recycled particles were independent

EXPECTED = {
    'fewer particles than histories': True,
    'phase space source': {'doses': True, 'uncertainties': True, 'spectrum': True, 'table of batches': True},
    'part of the phase space': {'spectrum': True, 'independent histories': True},
    'more particles than original histories': {'independent histories': True},
    'parallel jobs': {'doses': True, 'uncertainties': True, 'spectrum': True},
    'restarted run': {'doses': True, 'uncertainties': True, 'spectrum': True, 'table of batches': True},
    'uncertainties with recycled particles are in between': True,
    'primary and scatter doses of a radionuclide': True,
}


def run(inp, name, options=""):
    with open(name + ".egsinp", "w") as f:
        f.write(inp)
    p = Popen("egs_brachy -i %s %s" % (name, options), shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE,
              universal_newlines=True)
    return p.communicate(timeout=TIMEOUT_S)[0]


def replace(pattern, new, inp):
    inp, n = re.subn(pattern, lambda match: new, inp, flags=re.S)
    assert n == 1, pattern
    return inp


def close(a, b, max_diff):
    return len(a) == len(b) > 0 and all(abs(x - y) <= max_diff*y for x, y in zip(a, b))


def independent_histories(log):
    match = re.search(r"Independent histories = (\d+)", log)
    return int(match.group(1)) if match else 0


def results_of(name):
    """The doses and uncertainties in the shells, and the fluence with its uncertainty"""
    dose = read3ddose(name + ".phantom.3ddose")
    _, fluence, uncertainty = read_csv_spectrum(name + ".fluence.csv")
    return ([dose['doses'][i] for i in REGIONS], [dose['uncs'][i] for i in REGIONS],
            [fluence[0], uncertainty[0]])


def compare(results, scored, egslst=None):
    checks = {name: close(r, s, MAX_DIFF[name])
              for name, r, s in zip(('doses', 'uncertainties', 'spectrum'), results, scored)}
    if egslst is not None:
        batches = re.findall(r"^ +\d+ +[\d.]+ +\S+ +([\d.]+) *$", egslst, re.M)
        checks['table of batches'] = abs(float(batches[-1]) - 100*results[1][0]) < 0.006
    return checks


def scatter_doses_agree(inp):
    """Whether the primary and scatter doses add up to the total dose, for a radionuclide source"""

    inp = replace(r"name = photons\n", "name = position\n", inp)
    inp = replace(r"    simulation source = photons\n", RADIONUCLIDE_SOURCE, inp)
    inp = replace(r" *:start phsp scoring:.*:stop phsp scoring:\n", "    score scatter dose = yes\n", inp)
    name = USE_INP + "_scatter"
    log = run(inp, name)

    def value(text):
        return float(re.search(re.escape(text) + r"\s*[:=]\s*(\S+)", log).group(1))

    energy_per_history = value("Total Energy Escaping Sources")/value("Effective histories")
    parts = [read3ddose("%s.phantom.%s.3ddose" % (name, part))['doses'] for part in ("pr", "ss", "ms")]
    total = read3ddose(name + ".phantom.3ddose")['doses']
    return close([sum(p[i] for p in parts)*energy_per_history*MEV_PER_G for i in REGIONS],
                 [total[i] for i in REGIONS], 0.005)


def compare_results(egslst, inp_name):

    with open(inp_name + ".egsinp") as f:
        inp = f.read()
    with open(inp_name + ".phsp.IAEAheader") as f:
        particles = int(re.search(r"\$PARTICLES:\s*(\d+)", f.read()).group(1))

    scored = results_of(inp_name)
    actual = {'fewer particles than histories': 0.2 < particles/float(N_HISTORIES) < 0.5}

    use = replace(r":start source definition:.*:stop source definition:\n", PHSP_SOURCE % inp_name, inp)
    use = replace(r" *:start phsp scoring:.*:stop phsp scoring:\n", "", use)

    def with_histories(n, text=use):
        return replace(r"ncase = \d+", "ncase = %d" % n, text)

    # all the particles, in one run, in parallel jobs and in a run that is restarted
    log = run(with_histories(particles), USE_INP)
    actual['phase space source'] = compare(results_of(USE_INP), scored, log)
    _, uncertainties, _ = results_of(USE_INP)

    for job in range(1, JOBS + 1):
        run(with_histories(particles), USE_INP + "_jobs", "-b -P %d -j %d -f 1 -u" % (JOBS, job))
    actual['parallel jobs'] = compare(results_of(USE_INP + "_jobs"), scored)

    # half of the particles, for a number of original histories that is rounded up
    part = next(n for n in count(particles//2) if 2*(n*N_HISTORIES % particles) > particles)
    log = run(with_histories(part), USE_INP + "_restart")
    fluence, _ = results_of(USE_INP + "_restart")[2]
    actual['part of the phase space'] = {
        'spectrum': close([fluence], scored[2][:1], MAX_DIFF['spectrum']),
        'independent histories': independent_histories(log) == part*N_HISTORIES//particles + 1}

    restart = with_histories(particles - part)
    log = run(restart.replace("    ncase =", "    calculation = restart\n    ncase ="), USE_INP + "_restart")
    actual['restarted run'] = compare(results_of(USE_INP + "_restart"), scored, log)

    run(with_histories(particles) + RECYCLING, USE_INP + "_recycle")
    _, recycled, _ = results_of(USE_INP + "_recycle")
    actual['uncertainties with recycled particles are in between'] = all(
        MIN_RATIO_RECYCLED < r/u < 1 for r, u in zip(recycled, uncertainties))

    few = USE_INP + "_few"
    shutil.copy(inp_name + ".phsp.IAEAphsp", few + ".phsp.IAEAphsp")
    with open(inp_name + ".phsp.IAEAheader") as f, open(few + ".phsp.IAEAheader", "w") as f_few:
        f_few.write(replace(r"\$ORIG_HISTORIES:\s*\d+", "$ORIG_HISTORIES:\n1000", f.read()))
    log = run(with_histories(particles, use.replace(inp_name + ".phsp", few + ".phsp")), few)
    delivered = int(re.search(r"current case +=\s*(\d+)", log).group(1))
    actual['more particles than original histories'] = {
        'independent histories': independent_histories(log) == delivered > 1000}

    actual['primary and scatter doses of a radionuclide'] = scatter_doses_agree(inp)

    return actual == EXPECTED, actual, EXPECTED
