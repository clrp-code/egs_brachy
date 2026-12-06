"""Helpers for tests that run egs_brachy as parallel jobs."""

import os
import time
from subprocess import PIPE, Popen


def run_parallel_jobs(inp, n_jobs, extra_args="", timeout=600, lock_wait=60):
    """Run input file `inp` as `n_jobs` parallel jobs and wait for them to
    end. Returns True if all the jobs ran.

    With the job control file run control, the first job creates the job
    control file (`inp`.lock) and the other jobs open it, without waiting for
    it: a job that gets there before the first job fails to start. The other
    jobs are therefore only started once the file exists. (The scripts that
    submit parallel runs delay the jobs for the same reason.) The uniform run
    control (-u) has no job control file.

    A job can still fail to start if the first job completes the whole run,
    and removes the job control file, before that job opens it. Callers that
    need every job to run should check the returned value.
    """

    def start(job):
        command = "egs_brachy -i %s -P %d -j %d %s" % (inp, n_jobs, job, extra_args)
        return Popen(command, shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE, close_fds=True)

    procs = [start(1)]

    if "-u" not in extra_args.split():
        lock = inp + ".lock"
        waited = 0.
        while not os.path.exists(lock) and procs[0].poll() is None and waited < lock_wait:
            time.sleep(0.005)
            waited += 0.005

    procs += [start(job) for job in range(2, n_jobs + 1)]

    for p in procs:
        p.communicate(timeout=timeout)

    return all(p.returncode == 0 for p in procs)
