"""

A test of a phase space source in parallel runs. The input file of the
phsp_run test (with fewer histories) is run as three parallel jobs, once with
the job control file run control and once with the uniform run control (-u).

Each job must use its own part of the phase space file: no two jobs may read
the same records. The combined doses must agree with those of the single job
run by the test suite, which also checks the normalization of the combined
run.

"""

import glob
import math
import os
import re
import shutil
from subprocess import PIPE, Popen

from eb_tests.iaea import IAEAPhaseSpace
from eb_tests.utils import read3ddose

EGSINP = "phsp_parallel.egsinp"
TIME_LIMIT_S_PER_MHZ = 20/2993. # s / MHz

N_JOBS = 3
N_CHUNKS = 10 # default number of chunks per job of the job control file run control
# phase space used as the source: its number of records is read from the header
PHSP = "eb_tests/phsp_run/phsp_run_gen.phsp"
PARALLEL_INP = "eb_test_run_parallel"
TIMEOUT_S = 600
MAX_SIGMA = 5.

RECORDS_RE = re.compile(r"EB_IAEASource: using phsp records (\d+) to (\d+)")


def expected_results(n_records):
    return {
        'jcf': {
            'chunks': N_JOBS*N_CHUNKS,
            'overlapping_chunks': 0,
            'records_covered': n_records,
            'doses_agree': True,
        },
        'uniform': {
            'parts': N_JOBS,
            'overlapping_parts': 0,
            'records_covered': n_records,
            'doses_agree': True,
        },
    }


def cleanup():
    for f in glob.glob(PARALLEL_INP+"*"):
        try:
            os.remove(f)
        except OSError:
            pass


def run_parallel(extra_args):
    """Run N_JOBS parallel jobs and return the record ranges reported by each
    job, in the order they were reported."""

    cleanup()
    shutil.copy("eb_test_run.egsinp", PARALLEL_INP+".egsinp")

    procs = []
    for job in range(1, N_JOBS + 1):
        command = "egs_brachy -i %s -P %d -j %d %s" % (PARALLEL_INP, N_JOBS, job, extra_args)
        procs.append(Popen(command, shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE, close_fds=True))

    for p in procs:
        p.communicate(timeout=TIMEOUT_S)

    ranges = []
    for job in range(1, N_JOBS + 1):
        with open("%s_w%d.egslog" % (PARALLEL_INP, job)) as f:
            ranges.append([(int(a), int(b)) for a, b in RECORDS_RE.findall(f.read())])

    return ranges


def count_overlaps(ranges):
    ordered = sorted(ranges)
    return len([1 for (_, last), (first, _) in zip(ordered[:-1], ordered[1:]) if first <= last])


def records_covered(ranges):
    return sum(last - first + 1 for first, last in set(ranges))


def doses_agree(single):
    """Compare the combined doses of the parallel run with the single job"""

    combined = read3ddose(PARALLEL_INP+".phantom.3ddose")

    if len(combined['doses']) != len(single['doses']) or not combined['doses']:
        return False

    for d1, u1, d2, u2 in zip(single['doses'], single['uncs'], combined['doses'], combined['uncs']):
        sigma = math.hypot(d1*u1, d2*u2)
        if not (d1 > 0 and d2 > 0 and abs(d1 - d2) <= MAX_SIGMA*sigma):
            return False

    return True


def compare_results(egslst, inp_name):

    single = read3ddose(inp_name+".phantom.3ddose")

    expected = expected_results(IAEAPhaseSpace(PHSP + IAEAPhaseSpace.header_ext).num_particles())

    actual = {}

    try:
        # Job control file run control: the source first takes the part of
        # the file of its job (first range reported), then one part per chunk
        # of histories. Which job runs which chunk depends on timing, but
        # every chunk must be run exactly once, each from its own part.
        ranges = run_parallel("")
        chunks = [r for job_ranges in ranges for r in job_ranges[1:]]
        actual['jcf'] = {
            'chunks': len(chunks),
            'overlapping_chunks': count_overlaps(chunks),
            'records_covered': records_covered(chunks),
            'doses_agree': doses_agree(single),
        }

        # Uniform run control: one part of the file per job
        ranges = run_parallel("-u")
        parts = [r for job_ranges in ranges for r in job_ranges]
        actual['uniform'] = {
            'parts': len(parts),
            'overlapping_parts': count_overlaps(parts),
            'records_covered': records_covered(parts),
            'doses_agree': doses_agree(single),
        }
    finally:
        cleanup()

    return actual == expected, actual, expected
