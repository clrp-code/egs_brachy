"""

A test of phase space scoring in parallel runs.

The test input, which scores a phase space around an x-ray target with
bremsstrahlung splitting, is run as three parallel jobs, once with the job
control file run control and once with the uniform run control (-u). The
phase space files of the jobs must be combined into one file holding all
their particles and the sum of their original histories.

The job that combines the results at the end of a parallel run does not wait
for the other jobs to move their output files to the output directory, so
with jobs this short it may leave some of them out. The test therefore only
requires that this job wrote a valid combined file. Once all the jobs have
ended, the results are combined again with calculation = combine, which must
write a combined file with the particles and histories of all the jobs.

That file is then used as the source of a dose calculation, which must
reproduce the doses and uncertainties of the combined parallel run that scored
it: this checks the normalization of the combined file and that the particles
of each history are still delivered together.

"""

import glob
import os
import re
import shutil
from subprocess import PIPE, Popen

from eb_tests.parallel import run_parallel_jobs
from eb_tests.utils import read3ddose

EGSINP = "phsp_parallel_scoring.egsinp"
TIME_LIMIT_S_PER_MHZ = 20/2993. # s / MHz

N_JOBS = 3
N_HISTORIES = 90000 # ncase of the test input
PARALLEL_INP = "eb_test_run_pscore"
USE_INP = "eb_test_run_pscore_use"
USE_TEMPLATE = os.path.join(
    os.path.dirname(os.path.abspath(__file__)), "..", "phsp_history", "phsp_history_use.egsinp.template"
)
HEADER_EXT = ".IAEAheader"
TIMEOUT_S = 600

MAX_DOSE_DIFF = 0.05 # relative
MAX_UNC_DIFF = 0.10 # relative

EXPECTED = {
    'jcf': {
        'last_job_combined': True,
        'has_all_job_files': True,
        'histories': N_HISTORIES,
        'has_all_particles': True,
        'doses_agree': True,
        'uncertainties_agree': True,
    },
    'uniform': {
        'last_job_combined': True,
        'has_all_job_files': True,
        'histories': N_HISTORIES,
        'has_all_particles': True,
    },
}


def cleanup():
    for f in glob.glob(PARALLEL_INP+"*"):
        try:
            os.remove(f)
        except OSError:
            pass


def run(command):
    p = Popen(command, shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE, close_fds=True)
    p.communicate(timeout=TIMEOUT_S)


def read_header(path):
    """Return the number of original histories and of particles recorded in
    an IAEA header, or (0, 0) if the header does not exist"""

    try:
        with open(path) as f:
            header = f.read()
    except IOError:
        return 0, 0

    def value(key):
        found = re.search(r"\$%s:\s*(\d+)" % key, header)
        return int(found.group(1)) if found else 0

    return value("ORIG_HISTORIES"), value("PARTICLES")


def score_in_parallel(extra_args):
    """Run the test input as N_JOBS parallel jobs. Return whether the last job
    wrote a valid combined phase space file."""

    cleanup()
    shutil.copy("eb_test_run.egsinp", PARALLEL_INP+".egsinp")

    run_parallel_jobs(PARALLEL_INP, N_JOBS, extra_args, timeout=TIMEOUT_S)

    histories, particles = read_header(PARALLEL_INP + ".phsp" + HEADER_EXT)

    # the histories of one or more whole jobs
    return particles > 0 and 0 < histories <= N_HISTORIES


def combine():
    """With all the jobs ended, delete the combined phase space and combine
    the results of the jobs again without running a simulation. Return what
    the combined file and the job files hold."""

    for f in glob.glob(PARALLEL_INP + ".phsp.*"):
        os.remove(f)

    with open(PARALLEL_INP+".egsinp") as f:
        inp = f.read()

    with open(PARALLEL_INP+".egsinp", "w") as f:
        f.write(inp.replace("ncase = %d" % N_HISTORIES, "ncase = %d\n    calculation = combine" % N_HISTORIES))

    run("egs_brachy -i %s" % PARALLEL_INP)

    job_headers = glob.glob("%s_w*.phsp%s" % (PARALLEL_INP, HEADER_EXT))
    n_job_particles = sum(read_header(h)[1] for h in job_headers)

    histories, particles = read_header(PARALLEL_INP + ".phsp" + HEADER_EXT)

    # a job that started once the others had run all the histories has no
    # results and no phase space file
    n_jobs_with_results = len(glob.glob("%s_w*.egsdat" % PARALLEL_INP))

    results = {
        'has_all_job_files': 0 < len(job_headers) == n_jobs_with_results,
        'histories': histories,
        'has_all_particles': particles > 0 and particles == n_job_particles,
    }

    return results, particles


def compare_with_scoring_run(n_particles):
    """Run a dose calculation from the combined phase space and compare it
    with the combined results of the parallel run that scored it"""

    header = PARALLEL_INP + ".phsp" + HEADER_EXT

    with open(USE_TEMPLATE) as f:
        inp = f.read().replace("HEADER_FILE", header).replace("NCASE", "%d" % n_particles)

    with open(USE_INP+".egsinp", "w") as f:
        f.write(inp)

    run("egs_brachy -i %s" % USE_INP)

    try:
        scored = read3ddose(PARALLEL_INP+".phantom.3ddose")
        used = read3ddose(USE_INP+".phantom.3ddose")
    except IOError:
        return False, False

    if len(used['doses']) != len(scored['doses']) or not scored['doses']:
        return False, False

    max_dose_diff = max(abs(d2/d1 - 1) for d1, d2 in zip(scored['doses'], used['doses']))
    max_unc_diff = max(abs(u2/u1 - 1) for u1, u2 in zip(scored['uncs'], used['uncs']))

    return max_dose_diff < MAX_DOSE_DIFF, max_unc_diff < MAX_UNC_DIFF


def compare_results(egslst, inp_name):

    actual = {}

    try:
        last_job_combined = score_in_parallel("")
        actual['jcf'], n_particles = combine()
        actual['jcf']['last_job_combined'] = last_job_combined
        doses_agree, uncs_agree = compare_with_scoring_run(n_particles)
        actual['jcf']['doses_agree'] = doses_agree
        actual['jcf']['uncertainties_agree'] = uncs_agree

        last_job_combined = score_in_parallel("-u")
        actual['uniform'], _ = combine()
        actual['uniform']['last_job_combined'] = last_job_combined
    finally:
        cleanup()

    return actual == EXPECTED, actual, EXPECTED
