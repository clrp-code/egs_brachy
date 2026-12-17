"""

A test of the numbers of geometry errors and stuck particles in the combined
results of a parallel run, which must be the totals of the jobs.

The geometry has no errors, so the test writes known numbers at the end of the
egsdat files of two jobs and then combines them. They are combined again after
removing the numbers from one file, as in a file of an older version, which
must still be read.

"""

import glob
import json
import os
import re
import shutil
from subprocess import PIPE, Popen

from eb_tests.parallel import run_parallel_jobs

EGSINP = "parallel_error_counts.egsinp"
TIME_LIMIT_S_PER_MHZ = 10/2993. # s / MHz

PARALLEL_INP = "eb_test_run_errors"
N_HISTORIES = 2000 # ncase of the test input
JOB_ERRORS = {1: (3, 40), 2: (5, 60)}
TIMEOUT_S = 600

EXPECTED = {
    'jobs ran': True,
    'counts of the jobs': [['0', '0'], ['0', '0']],
    'totals': (8, 100, N_HISTORIES, 2),
    'totals in the log': ('8', '100'),
    'totals with an old file': (3, 40, N_HISTORIES, 2),
}


def cleanup():
    for f in glob.glob(PARALLEL_INP+"*"):
        try:
            os.remove(f)
        except OSError:
            pass


def set_error_counts(job, counts):
    """Replace the last line of the egsdat file of a job and return the old one"""

    name = "%s_w%d.egsdat" % (PARALLEL_INP, job)
    with open(name) as f:
        lines = f.read().rstrip().split("\n")
    with open(name, "w") as f:
        f.write("\n".join(lines[:-1] + ["%d %d" % counts] if counts else lines[:-1]) + "\n")
    return lines[-1].split()


def combine():
    """Combine the jobs. Return the numbers in the metadata and in the log."""

    p = Popen("egs_brachy -i %s" % PARALLEL_INP, shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE, close_fds=True)
    log = p.communicate(timeout=TIMEOUT_S)[0].decode(errors="replace")

    with open(PARALLEL_INP + ".phantom.json") as f:
        simulation = json.load(f)['simulation']

    errors = re.search(r"^Number of geometry errors.*= (\d+) /", log, re.M)
    stuck = re.search(r"^Number of 'stuck' particles.*= (\d+)", log, re.M)

    return (
        (simulation['geometry errors'], simulation['stuck particles discarded'],
         simulation['histories'], simulation['parallel jobs combined']),
        (errors.group(1) if errors else None, stuck.group(1) if stuck else None),
    )


def compare_results(egslst, inp_name):

    actual = {}

    cleanup()
    try:
        shutil.copy("eb_test_run.egsinp", PARALLEL_INP+".egsinp")
        actual['jobs ran'] = run_parallel_jobs(PARALLEL_INP, len(JOB_ERRORS), "-u", timeout=TIMEOUT_S)

        with open(PARALLEL_INP+".egsinp") as f:
            inp = f.read()
        with open(PARALLEL_INP+".egsinp", "w") as f:
            ncase = "ncase = %d" % N_HISTORIES
            f.write(inp.replace(ncase, ncase + "\n    calculation = combine"))

        actual['counts of the jobs'] = [set_error_counts(job, JOB_ERRORS[job]) for job in sorted(JOB_ERRORS)]
        actual['totals'], actual['totals in the log'] = combine()

        set_error_counts(2, None)
        actual['totals with an old file'], _ = combine()
    finally:
        cleanup()

    return actual == EXPECTED, actual, EXPECTED
