"""

A test of the results of a watcher job: a job of a parallel run that waits for
the other jobs and then combines them all (by default, the last job).

The watcher job waits before its own results are written, and again after the
results of the finished jobs have been combined, if some are still missing.
During the first wait it only counts the jobs that have finished. It used to
combine them as well, which replaced its own results: its dose files held nan
for every voxel, with 0 histories. During the second wait it combines the
results at the first check, and again when another job has finished. It used to
stop when one job was still missing.

The last of three jobs is the watcher job. It is run:
- alone
- after job 1 has finished, while job 2 never does. This is done with the
  uniform run requested on the command line (-u), and in the input
- after job 1 has finished, while job 2 finishes during the second wait. The
  results of job 2 are prepared in advance, and put in place once the watcher
  job has combined the results for the second time: when it has already seen
  that only one job is missing

The dose files of the watcher job must always be the same, and the combined
results must hold the histories of all the jobs that have finished.

"""

import glob
import json
import os
import re
import time
from subprocess import DEVNULL, Popen, TimeoutExpired

EGSINP = "watcher_job.egsinp"

PARALLEL_INP = "eb_test_run_watcher"
N_JOBS = 3
N_HISTORIES = 3000 # of the three jobs together
TIMEOUT_S = 600

WATCHER = "%s_w%d" % (PARALLEL_INP, N_JOBS)
DOSE_FILES = [".phantom.3ddose", ".phantom.edep.3ddose"]

# For each run: the exit code and histories of the watcher job, whether its
# dose files are those of the job run alone, the histories and the number of
# jobs of the combined results, and what the watcher job logs in its first wait
# and in its second one
EXPECTED = {
    'watcher job alone': (0, 1000, True, (1000, 1), [], ["Combining 1 jobs ..."]),
    'job 1 finished': (0, 1000, True, (2000, 2), ["1 of the 2 other jobs finished"], ["Combining 2 jobs ..."]),
    'job 1 finished, uniform run in the input': (0, 1000, True, (2000, 2), ["1 of the 2 other jobs finished"], ["Combining 2 jobs ..."]),
    'job 1 finished, job 2 late': (0, 1000, True, (3000, 3), ["1 of the 2 other jobs finished"], ["Combining 2 jobs ...", "Combining 3 jobs ..."]),
    'nan in the dose files': False,
}


def remove(pattern):
    for f in glob.glob(pattern):
        try:
            os.remove(f)
        except OSError:
            pass


def start_job(job, uniform_option=True):
    command = ["egs_brachy", "-i", PARALLEL_INP, "-P", str(N_JOBS), "-j", str(job)]
    if uniform_option:
        command.append("-u")
    return Popen(command, stdin=DEVNULL, stdout=DEVNULL, stderr=DEVNULL)


def wait_for(process):
    try:
        return process.wait(timeout=TIMEOUT_S)
    except TimeoutExpired:
        process.kill()
        raise


def write_input(uniform_run_in_input=False):
    with open("eb_test_run.egsinp") as f:
        inp = re.sub(r"ncase = \d+", "ncase = %d" % N_HISTORIES, f.read(), count=1)
    if uniform_run_in_input:
        inp = inp.replace(":start run control:", ":start run control:\n    rco type = uniform", 1)
    with open(PARALLEL_INP+".egsinp", "w") as f:
        f.write(inp)


def simulation(name):
    with open(name + ".phantom.json") as f:
        return json.load(f)['simulation']


def watcher_doses():
    doses = []
    for ext in DOSE_FILES:
        with open(WATCHER + ext) as f:
            doses.append(f.read())
    return doses


def combined_log():
    try:
        with open(PARALLEL_INP + ".egslog") as f:
            return f.read()
    except OSError:
        return ""


def log_messages(name):
    with open(name + ".egslog") as f:
        return re.findall(r"^=> (.*(?:jobs finished|Combining).*?)\s*$", f.read(), re.M)


def run_watcher(doses_alone=None, uniform_option=True, late_file=None):
    """Run the watcher job. If late_file is given, the egsdat file of another
    job is put in place once the watcher job has combined the results twice."""

    remove(PARALLEL_INP + ".egslog")
    process = start_job(N_JOBS, uniform_option)
    if late_file:
        # this line follows the list of the jobs that were combined
        start = time.time()
        while combined_log().count("Total ncase") < 2 and process.poll() is None:
            if time.time() - start > TIMEOUT_S:
                break
            time.sleep(0.02)
        os.rename(*late_file)
    exit_code = wait_for(process)

    doses = watcher_doses()
    combined = simulation(PARALLEL_INP)
    results = (
        exit_code,
        simulation(WATCHER)['histories'],
        doses_alone is None or doses == doses_alone,
        (combined['histories'], combined.get('parallel jobs combined')),
        log_messages(WATCHER),
        log_messages(PARALLEL_INP),
    )
    return results, doses


def compare_results(egslst, inp_name):

    actual = {}
    job2, job2_kept = PARALLEL_INP + "_w2.egsdat", "kept_" + PARALLEL_INP + "_w2.egsdat"

    remove(PARALLEL_INP + "*")
    try:
        write_input()
        actual['watcher job alone'], doses = run_watcher()
        actual['nan in the dose files'] = any("nan" in d for d in doses)

        wait_for(start_job(1))
        actual['job 1 finished'], _ = run_watcher(doses)

        write_input(uniform_run_in_input=True)
        actual['job 1 finished, uniform run in the input'], _ = run_watcher(doses, uniform_option=False)

        write_input()
        wait_for(start_job(2))
        os.rename(job2, job2_kept)
        actual['job 1 finished, job 2 late'], _ = run_watcher(doses, late_file=(job2_kept, job2))
    finally:
        remove(PARALLEL_INP + "*")
        remove(job2_kept)

    return actual == EXPECTED, actual, EXPECTED
