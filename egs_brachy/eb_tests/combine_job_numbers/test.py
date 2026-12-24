"""

A test of which jobs calculation = combine finds. Jobs with a number of 500 and
more used to be left out of the combined results without a message.

Three jobs are run, and their egsdat files are then given other numbers, up to
the highest one that is looked for, before they are combined. The combined
results must hold the histories of all of them.

The log must name the jobs that have no file, since the combined dose files are
written all the same, with fewer histories. If the number of jobs is given on
the command line, it must also name the missing jobs after the last file, and
the jobs that are combined although they are outside the range of the run.

The list of missing jobs can be longer than the buffer that messages are written
to (8192 characters), so a run with every second job missing is combined too.

"""

import glob
import json
import os
import re
import shutil
from subprocess import PIPE, STDOUT, Popen

from eb_tests.parallel import run_parallel_jobs

EGSINP = "combine_job_numbers.egsinp"

PARALLEL_INP = "eb_test_run_jobs"
N_JOBS = 3
N_HISTORIES = 3000 # of the three jobs together
TIMEOUT_S = 600

LAST_OF_MANY = 2999 # the files of the odd job numbers up to this one exist

# exit code, histories, number of jobs combined, and jobs that the log names as
# missing and as outside the range of the run
EXPECTED = {
    'jobs ran': True,
    'jobs 1, 2, 3': (0, 3000, 3, None, None),
    'jobs 1, 500, 8192': (0, 3000, 3, "2-499, 501-8191", None),
    'jobs 1, 3': (0, 2000, 2, "2", None),
    'jobs 1, 3 of 6': (0, 2000, 2, "2, 4-6", None),
    'jobs 1, 3 of 2': (0, 2000, 2, "2", "3"),
    'jobs 500, 502 of 500 to 503': (0, 2000, 2, "501, 503", None),
    'every second job': (0, 1500000, 1500, ", ".join(str(j) for j in range(2, LAST_OF_MANY, 2)), None),
    'no jobs': (255, None, None, None, None),
    'message without jobs': True,
}


def cleanup():
    for f in glob.glob(PARALLEL_INP+"*"):
        try:
            os.remove(f)
        except OSError:
            pass


def egsdat(job):
    return "%s_w%d.egsdat" % (PARALLEL_INP, job)


def listed_jobs(message, log):
    """The jobs that the log lists after a message, or None"""
    found = re.search(message + r".*:[ ]*\n((?:\t[-, \d]+\n)+)", log)
    return " ".join(found.group(1).split()) if found else None


def combine(extra_args=""):
    """Combine the jobs. Return the exit code, the histories and the number of
    jobs in the metadata, the missing jobs and those outside the range of the
    run in the log, and the log."""

    metadata = PARALLEL_INP + ".phantom.json"
    if os.path.exists(metadata):
        os.remove(metadata)

    p = Popen("egs_brachy -i %s %s" % (PARALLEL_INP, extra_args), shell=True, stdin=PIPE, stdout=PIPE, stderr=STDOUT, close_fds=True)
    log = p.communicate(timeout=TIMEOUT_S)[0].decode(errors="replace")

    histories = jobs = None
    if os.path.exists(metadata):
        with open(metadata) as f:
            simulation = json.load(f)['simulation']
        histories, jobs = simulation['histories'], simulation['parallel jobs combined']

    return (p.returncode, histories, jobs,
            listed_jobs("do not include these jobs", log), listed_jobs("include these jobs, which are outside", log)), log


def compare_results(egslst, inp_name):

    actual = {}

    cleanup()
    try:
        with open("eb_test_run.egsinp") as f:
            inp = re.sub(r"ncase = \d+", "ncase = %d" % N_HISTORIES, f.read(), count=1)
        with open(PARALLEL_INP+".egsinp", "w") as f:
            f.write(inp)
        actual['jobs ran'] = run_parallel_jobs(PARALLEL_INP, N_JOBS, "-u", timeout=TIMEOUT_S)

        with open(PARALLEL_INP+".egsinp", "w") as f:
            ncase = "ncase = %d" % N_HISTORIES
            f.write(inp.replace(ncase, ncase + "\n    calculation = combine"))

        actual['jobs 1, 2, 3'], _ = combine()

        shutil.move(egsdat(2), egsdat(500))
        shutil.move(egsdat(3), egsdat(8192))
        actual['jobs 1, 500, 8192'], _ = combine()

        os.remove(egsdat(500))
        shutil.move(egsdat(8192), egsdat(3))
        actual['jobs 1, 3'], _ = combine()
        actual['jobs 1, 3 of 6'], _ = combine("-P 6")
        actual['jobs 1, 3 of 2'], _ = combine("-P 2")

        shutil.move(egsdat(1), egsdat(500))
        shutil.move(egsdat(3), egsdat(502))
        actual['jobs 500, 502 of 500 to 503'], _ = combine("-P 4 -f 500")

        os.remove(egsdat(502))
        shutil.move(egsdat(500), egsdat(1))
        for job in range(3, LAST_OF_MANY + 1, 2):
            shutil.copy(egsdat(1), egsdat(job))
        actual['every second job'], _ = combine()

        for job in range(1, LAST_OF_MANY + 1, 2):
            os.remove(egsdat(job))
        actual['no jobs'], log = combine()
        actual['message without jobs'] = "No egsdat file to combine could be opened" in log
    finally:
        cleanup()

    return actual == EXPECTED, actual, EXPECTED
