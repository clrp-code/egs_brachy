"""

A test of the numbers of geometry errors and stuck particles in the combined
results of a parallel run, which must be the totals of the jobs.

The geometry has no errors, so the test writes known numbers at the end of the
egsdat files of two jobs and then combines them. They are combined again after
removing the numbers from one file, as in a file of an older version, which
must still be read.

The egsdat files also have the checksums of the input of each job. The metadata of
the combined results must tell that the jobs had the same input as the combining
run, although its run control block differs, that a job had another input, and that
the input is not known for a file of an older version.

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
    'same input': (2, True, 1),
    'another input': (2, False, 2),
    'totals with an old file': (3, 40, N_HISTORIES, 2),
    'input with an old file': (2, None, 2),
}


def cleanup():
    for f in glob.glob(PARALLEL_INP+"*"):
        try:
            os.remove(f)
        except OSError:
            pass


def egsdat_tail(job, change):
    """Change the last three lines of the egsdat file of a job, which are the
    error counts, the number of origins (1) and the origin"""

    name = "%s_w%d.egsdat" % (PARALLEL_INP, job)
    with open(name) as f:
        lines = f.read().rstrip().split("\n")
    with open(name, "w") as f:
        f.write("\n".join(lines[:-3] + change(lines[-3:])) + "\n")
    return lines[-3].split()


def set_error_counts(job, counts):
    """Replace the error counts of a job and return the old ones"""
    return egsdat_tail(job, lambda tail: ["%d %d" % counts] + tail[1:])


def set_other_input(job):
    """Change the checksum of the resolved input of a job"""
    def change(tail):
        fields = tail[2].split("\t")
        fields[1] = "0"*64
        return tail[:2] + ["\t".join(fields)]
    egsdat_tail(job, change)


def combine():
    """Combine the jobs. Return the numbers in the metadata and in the log."""

    p = Popen("egs_brachy -i %s" % PARALLEL_INP, shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE, close_fds=True)
    log = p.communicate(timeout=TIMEOUT_S)[0].decode(errors="replace")

    with open(PARALLEL_INP + ".phantom.json") as f:
        metadata = json.load(f)
    simulation = metadata['simulation']
    read = metadata['results read']

    errors = re.search(r"^Number of geometry errors.*= (\d+) /", log, re.M)
    stuck = re.search(r"^Number of 'stuck' particles.*= (\d+)", log, re.M)

    return (
        (simulation['geometry errors'], simulation['stuck particles discarded'],
         simulation['histories'], simulation['parallel jobs combined']),
        (errors.group(1) if errors else None, stuck.group(1) if stuck else None),
        (read['egsdat files'], read['same input as this run'], len(read['origins'])),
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
        actual['totals'], actual['totals in the log'], actual['same input'] = combine()

        set_other_input(2)
        _, _, actual['another input'] = combine()

        egsdat_tail(2, lambda tail: [])
        actual['totals with an old file'], _, actual['input with an old file'] = combine()
    finally:
        cleanup()

    return actual == EXPECTED, actual, EXPECTED
