"""

A test of what the jobs of a parallel run with the uniform run control (-u) do
with their results from an earlier run.

The watcher jobs count the egsdat files in the output directory to know how many
jobs have finished, so a job must not leave its earlier file there while it runs.
It used to delete this file before it was read, whatever the calculation was: the
results were lost.

Three jobs are run, and then run again:
- with calculation = resume, for text and gzip files. The jobs must continue from
  their earlier results, and give the doses of jobs that are run once with all
  the histories
- with calculation = resume, and one of them is stopped in its first batch. Its
  earlier results must be in its working directory, and not in the output
  directory, where they would count as those of a finished job. The job can be
  resumed once they are moved back
- with calculation = resume, for text and gzip files, and one of them is stopped
  after its first batch. The file in its working directory must be complete: the
  job can be resumed, and has the histories of the earlier run and of the batches.
  The phantom has more voxels here, since the end of a file is only missing if the
  file is larger than what is written at once
- with calculation = resume, and the file of one of them cannot be read. The file
  must not be changed
- with calculation = analyze and calculation = combine, which must not change the
  files
- with calculation = first, and one of them is stopped in its first batch. Its
  earlier results must be gone

"""

import glob
import json
import os
import re
import shutil
import time
from concurrent.futures import ThreadPoolExecutor
from subprocess import DEVNULL, Popen

EGSINP = "uniform_run_resume.egsinp"

NAME = "eb_test_run_uresume"
N_JOBS = 3
N_HISTORIES = 1000 # of each job
N_BATCHES = 10
TIMEOUT_S = 600

# Exit codes of the jobs, histories of each job, histories of the combined results
EXPECTED = {
    'first': ([0, 0, 0], [1000, 1000, 1000], 3000),
    'resumed': ([0, 0, 0], [2000, 2000, 2000], 6000),
    'resumed, gzip': ([0, 0, 0], [2000, 2000, 2000], 6000),
    'doses of the resumed jobs': 'as in one run',
    'doses of the resumed jobs, gzip': 'as in one run',
    'resumed and stopped: earlier results': 'only in the working directory',
    'stopped, then resumed': (0, 2000),
    'stopped after a batch, then resumed': (0, 'histories of both runs and of the batches'),
    'stopped after a batch, then resumed, gzip': (0, 'histories of both runs and of the batches'),
    'file cannot be read': ('job stops', 'file not changed'),
    'analyzed': ([0, 0, 0], 'files not changed'),
    'combined': 'files not changed',
    'first, stopped: earlier results': 'deleted',
}


def remove(pattern):
    for f in glob.glob(pattern):
        if os.path.isdir(f):
            shutil.rmtree(f)
        else:
            os.remove(f)


class Run:
    """Parallel jobs with their own input file"""

    def __init__(self, name, gzip=False, voxels=3):
        self.name = NAME + "_" + name
        self.extension = ".egsdat.gz" if gzip else ".egsdat"
        self.gzip = gzip
        self.voxels = voxels # in each direction

    def write_input(self, calculation, histories=N_HISTORIES):
        lines = ["ncase = %d" % (histories*N_JOBS), "calculation = " + calculation]
        if self.gzip:
            lines.append("egsdat file format = gzip")
        with open("eb_test_run.egsinp") as f:
            text = re.sub(r"ncase = \d+", "\n    ".join(lines), f.read(), count=1)
        if self.voxels != 3:
            planes = ", ".join("%.4f" % (-0.75 + 1.5*i/self.voxels) for i in range(self.voxels + 1))
            text, n = re.subn(r"([xyz]-planes) = .*", r"\1 = " + planes, text)
            assert n == 3
        with open(self.name + ".egsinp", "w") as f:
            f.write(text)

    def start(self, job):
        return Popen(["egs_brachy", "-i", self.name, "-P", str(N_JOBS), "-j", str(job), "-u"],
                     stdin=DEVNULL, stdout=DEVNULL, stderr=DEVNULL)

    def run(self, job):
        process = self.start(job)
        try:
            return process.wait(timeout=TIMEOUT_S)
        finally:
            if process.poll() is None:
                process.kill()

    def run_all(self, calculation, histories=N_HISTORIES):
        # one after the other: the last one then combines the results of all
        self.write_input(calculation, histories)
        return [self.run(job) for job in range(1, N_JOBS + 1)]

    def data_file(self, job):
        return "%s_w%d%s" % (self.name, job, self.extension)

    def data(self, job):
        try:
            with open(self.data_file(job), "rb") as f:
                return f.read()
        except OSError:
            return None

    def all_data(self):
        return [self.data(job) for job in range(1, N_JOBS + 1)]

    def histories(self, job=None):
        name = self.name if job is None else "%s_w%d" % (self.name, job)
        with open(name + ".phantom.json") as f:
            return json.load(f)['simulation']['histories']

    def summary(self, exit_codes):
        return exit_codes, [self.histories(job) for job in range(1, N_JOBS + 1)], self.histories()

    def doses(self):
        doses = []
        for job in range(1, N_JOBS + 1):
            with open("%s_w%d.phantom.3ddose" % (self.name, job)) as f:
                doses.append(f.read())
        return doses

    def stop(self, job, calculation, after_batch=False, histories=10**8):
        """Stop the job in its first batch, or once it has written the results
        of a batch. Returns its file in the working directory, or None"""
        self.write_input(calculation, histories)
        before = self.data(job)
        process = self.start(job)
        run_dir = "egsrun_%d_*/" % process.pid

        def ready():
            if after_batch:
                files = glob.glob(run_dir + self.data_file(job))
                if not files:
                    return False
                with open(files[0], "rb") as f:
                    return f.read() != before
            logs = glob.glob(run_dir + "%s_w%d.egslog" % (self.name, job))
            if not logs:
                return False
            with open(logs[0]) as f:
                return "Running" in f.read()

        try:
            start = time.time()
            while time.time() - start < TIMEOUT_S and process.poll() is None:
                try:
                    if ready():
                        break
                except OSError:
                    pass # the file was just replaced
                time.sleep(0.02)
        finally:
            process.kill()
            process.wait()
        files = glob.glob(run_dir + self.data_file(job))
        return files[0] if files else None


def not_changed(before, after):
    files = "files" if isinstance(before, list) else "file"
    return files + (" not changed" if before == after else " changed or deleted")


def resumed(one_run, gzip):
    actual = {}
    label = ", gzip" if gzip else ""
    jobs = Run("gzip" if gzip else "text", gzip)

    first = jobs.summary(jobs.run_all("first"))
    if not gzip:
        actual['first'] = first
    exit_codes = jobs.run_all("resume")
    actual['resumed' + label] = jobs.summary(exit_codes)
    same = jobs.doses() == one_run.result()
    actual['doses of the resumed jobs' + label] = 'as in one run' if same else 'different'
    return actual


def one_run():
    jobs = Run("one")
    jobs.run_all("first", 2*N_HISTORIES)
    return jobs.doses()


def stopped():
    actual = {}
    jobs = Run("stopped")
    jobs.run_all("first")
    before = jobs.data(1)

    moved = jobs.stop(1, "resume")
    in_output = jobs.data(1) is not None
    kept = False
    if moved:
        with open(moved, "rb") as f:
            kept = f.read() == before
    actual['resumed and stopped: earlier results'] = (
        'only in the working directory' if kept and not in_output else
        'in the output directory' if in_output else 'lost')

    if moved:
        os.rename(moved, jobs.data_file(1))
    jobs.write_input("resume")
    exit_code = jobs.run(1)
    actual['stopped, then resumed'] = (exit_code, jobs.histories(1))

    jobs.stop(2, "first")
    actual['first, stopped: earlier results'] = 'deleted' if jobs.data(2) is None else 'in the output directory'
    return actual


def stopped_after_batch(gzip):
    jobs = Run("batch_gzip" if gzip else "batch_text", gzip, voxels=30)
    jobs.write_input("first")
    jobs.run(1)
    histories = 10**6
    moved = jobs.stop(1, "resume", after_batch=True, histories=histories)
    if moved:
        os.rename(moved, jobs.data_file(1))
    jobs.write_input("resume")
    exit_code = jobs.run(1)
    in_batches = jobs.histories(1) - 2*N_HISTORIES
    right = in_batches > 0 and in_batches % (histories//N_BATCHES) == 0
    return {'stopped after a batch, then resumed' + (", gzip" if gzip else ""): (
        exit_code, 'histories of both runs and of the batches' if right else jobs.histories(1))}


def files_kept():
    actual = {}
    jobs = Run("analyzed")
    jobs.run_all("first")
    before = jobs.all_data()
    exit_codes = jobs.run_all("analyze")
    actual['analyzed'] = (exit_codes, not_changed(before, jobs.all_data()))

    # the results are combined by a run that is not one of the jobs: the jobs
    # find nothing to combine, so their exit codes do not matter here
    jobs = Run("combined")
    jobs.run_all("first")
    before = jobs.all_data()
    jobs.run_all("combine")
    actual['combined'] = not_changed(before, jobs.all_data())

    jobs = Run("damaged")
    jobs.run_all("first")
    with open(jobs.data_file(1), "wb") as f:
        f.write(b"not a number\n")
    before = jobs.data(1)
    jobs.write_input("resume")
    exit_code = jobs.run(1)
    actual['file cannot be read'] = ('job stops' if exit_code else 'job runs',
                                     not_changed(before, jobs.data(1)))
    return actual


def clean_up():
    remove(NAME + "_*")
    remove("egsrun_*_" + NAME + "_*")


def compare_results(egslst, inp_name):

    actual = {}
    clean_up()
    try:
        with ThreadPoolExecutor() as pool:
            doses = pool.submit(one_run)
            parts = [pool.submit(resumed, doses, False), pool.submit(resumed, doses, True),
                     pool.submit(stopped), pool.submit(files_kept),
                     pool.submit(stopped_after_batch, False), pool.submit(stopped_after_batch, True)]
            for part in parts:
                actual.update(part.result())
    finally:
        clean_up()

    return actual == EXPECTED, actual, EXPECTED
