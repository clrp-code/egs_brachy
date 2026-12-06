"""

A test of phase space scoring in parallel runs.

The test input, which scores a phase space around an x-ray target with
bremsstrahlung splitting, is run as three parallel jobs, once with the job
control file run control and once with the uniform run control (-u). The
last job must combine the phase space files of the jobs into one file holding
all their particles and the sum of their original histories.

The combined file is then used as the source of a dose calculation, which must
reproduce the doses and uncertainties of the combined parallel run that scored
it: this checks the normalization of the combined file and that the particles
of each history are still delivered together.

Finally the combined file is deleted and the results are combined again with
calculation = combine, which must write the same combined file.

"""

import glob
import os
import shutil
from subprocess import PIPE, Popen

from eb_tests.iaea import IAEAPhaseSpace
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
TIMEOUT_S = 600

MAX_DOSE_DIFF = 0.05 # relative
MAX_UNC_DIFF = 0.10 # relative

EXPECTED = {
    'jcf': {
        'job_files': N_JOBS,
        'histories': N_HISTORIES,
        'has_all_particles': True,
        'doses_agree': True,
        'uncertainties_agree': True,
    },
    'combine_only': {
        'job_files': N_JOBS,
        'histories': N_HISTORIES,
        'has_all_particles': True,
    },
    'uniform': {
        'job_files': N_JOBS,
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


def score_in_parallel(extra_args):
    """Run the test input as N_JOBS parallel jobs and return what the
    combined phase space file and the job files hold"""

    cleanup()
    shutil.copy("eb_test_run.egsinp", PARALLEL_INP+".egsinp")

    procs = []
    for job in range(1, N_JOBS + 1):
        command = "egs_brachy -i %s -P %d -j %d %s" % (PARALLEL_INP, N_JOBS, job, extra_args)
        procs.append(Popen(command, shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE, close_fds=True))

    for p in procs:
        p.communicate(timeout=TIMEOUT_S)

    return read_phsp_files()


def read_phsp_files():
    """Return what the combined phase space file and the job files hold"""

    job_headers = glob.glob("%s_w*.phsp%s" % (PARALLEL_INP, IAEAPhaseSpace.header_ext))
    n_job_particles = sum(IAEAPhaseSpace(h).num_particles() for h in job_headers)

    combined = IAEAPhaseSpace("%s.phsp%s" % (PARALLEL_INP, IAEAPhaseSpace.header_ext))
    n_particles = combined.num_particles()

    results = {
        'job_files': len(job_headers),
        'histories': combined.num_orig_particles(),
        'has_all_particles': n_particles > 0 and n_particles == n_job_particles,
    }

    return results, n_particles


def combine_only():
    """Delete the combined phase space and combine the results of the jobs
    again without running a simulation"""

    for ext in (IAEAPhaseSpace.header_ext, IAEAPhaseSpace.phsp_ext):
        os.remove("%s.phsp%s" % (PARALLEL_INP, ext))

    with open(PARALLEL_INP+".egsinp") as f:
        inp = f.read()

    with open(PARALLEL_INP+".egsinp", "w") as f:
        f.write(inp.replace("ncase = %d" % N_HISTORIES, "ncase = %d\n    calculation = combine" % N_HISTORIES))

    run("egs_brachy -i %s" % PARALLEL_INP)

    return read_phsp_files()


def compare_with_scoring_run(n_particles):
    """Run a dose calculation from the combined phase space and compare it
    with the combined results of the parallel run that scored it"""

    header = "%s.phsp%s" % (PARALLEL_INP, IAEAPhaseSpace.header_ext)

    with open(USE_TEMPLATE) as f:
        inp = f.read().replace("HEADER_FILE", header).replace("NCASE", "%d" % n_particles)

    with open(USE_INP+".egsinp", "w") as f:
        f.write(inp)

    run("egs_brachy -i %s" % USE_INP)

    scored = read3ddose(PARALLEL_INP+".phantom.3ddose")
    used = read3ddose(USE_INP+".phantom.3ddose")

    if len(used['doses']) != len(scored['doses']) or not scored['doses']:
        return False, False

    max_dose_diff = max(abs(d2/d1 - 1) for d1, d2 in zip(scored['doses'], used['doses']))
    max_unc_diff = max(abs(u2/u1 - 1) for u1, u2 in zip(scored['uncs'], used['uncs']))

    return max_dose_diff < MAX_DOSE_DIFF, max_unc_diff < MAX_UNC_DIFF


def compare_results(egslst, inp_name):

    actual = {}

    try:
        actual['jcf'], n_particles = score_in_parallel("")
        doses_agree, uncs_agree = compare_with_scoring_run(n_particles)
        actual['jcf']['doses_agree'] = doses_agree
        actual['jcf']['uncertainties_agree'] = uncs_agree

        actual['combine_only'], _ = combine_only()

        actual['uniform'], _ = score_in_parallel("-u")
    finally:
        cleanup()

    return actual == EXPECTED, actual, EXPECTED
