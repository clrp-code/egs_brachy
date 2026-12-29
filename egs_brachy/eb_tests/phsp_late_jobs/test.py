"""

A test of how the phase space files of parallel jobs are combined when the
combined file is the only one with the particles of some jobs, because their
files were deleted (delete job files after combining = yes).

Jobs 1 and 3 of three jobs are run first, and job 3 combines them. Job 2 is run
after that. Its files are then the only ones left. When the results are combined
again, its particles must be added to the combined file, whatever the access
mode. They used to be left out for good in append mode. In write mode the
combined file was replaced by those of the late job, and the particles of the
other jobs were lost. The results are then combined:

- with `delete job files after combining = no`: the files of job 2 are kept
- with `yes`, and once more: this must not change the combined file
- after the three jobs were run again with other random numbers: their particles
  are added to the file in append mode, and replace it in write mode
- after this run was done again with the same random numbers and four jobs, so
  with fewer histories in each: in append mode, the particles of jobs 1 to 3 are
  in the file already

One particle of job 2 has a direction perpendicular to the z axis. The IAEA
routines lose the sign of its w, which is 0, when they copy it. It must be
recognized all the same: otherwise the file of job 2 would be added each time.

A run that is not parallel comes first, so that in append mode the file also has
particles from before. The metadata must always have the histories and particles
of the header.

No particle may be lost or counted twice either if, before the results are
combined with those of job 2:

- the list of the jobs in the combined file is lost: in write mode it is then not
  known if the particles of the other jobs are in the combined file
- the combined file is damaged, or its header is empty. A run that is not
  parallel must not write to this file either
- the file of job 2 is not complete
- the process that combined the results was stopped before it was done
- the disk is full
- two processes combine the results at the same time
- another run writes to the combined file: the results are combined once it is done
- the combined file cannot be locked: the file of job 2 is then not deleted

In the last test, the last of 35 jobs waits for the others, which end one after
the other. It combines the results each time, and the phase space files once all
the jobs have ended. The particles of the jobs that ended late used to be left
out. To save time, the files of the other jobs are copies of those of job 1.

"""

import glob
import json
import os
import re
import shutil
import signal
import struct
import time
from subprocess import DEVNULL, Popen

EGSINP = "phsp_late_jobs.egsinp"

N_HISTORIES = 3000 # ncase of the test input
LATE_INP = "eb_test_run_plate"
WAIT_INP = "eb_test_run_pwait"
N_JOBS_WAIT = 35
TIMEOUT_S = 600

DELETE = "delete job files after combining = yes"
INTERVALS = "interval wait time = 10\n    number of intervals = 1\n"

N, JOB = N_HISTORIES, N_HISTORIES//3

RECORD_LENGTH = 29 # bytes of a particle
N_HORIZONTAL = 10 # index of the particle of job 2 with w = 0

PHSP_EXTENSIONS = [".phsp.IAEAheader", ".phsp.IAEAphsp", ".phsp.jobs"]

# After each step: the histories, the number of jobs and the number of runs in
# the metadata, and the jobs that have a phase space file
EXPECTED = {
    'append': {
        'first run': (N, None, 1, []),
        'jobs 1 and 3': (N + 2*JOB, 2, 2, []),
        'job 2': (N + 2*JOB, 2, 2, [2]),
        'combine without deleting': (2*N, 3, 2, [2]),
        'combine': (2*N, 3, 2, []),
        'combine again': (2*N, 3, 2, []),
        'run again': (3*N, 3, 3, []),
        'run again with four jobs': (3*N + N//4, 4, 3, [1, 2, 3, 4]), # jobs 1 to 3 are those of the run before
        'late job added once': True,
        'metadata agree': True,
        'list lost': 'late job added',
    },
    'write': {
        'first run': (N, None, 1, []),
        'jobs 1 and 3': (2*JOB, 2, 1, []),
        'job 2': (2*JOB, 2, 1, [2]),
        'combine without deleting': (N, 3, 1, [2]),
        'combine': (N, 3, 1, []),
        'combine again': (N, 3, 1, []),
        'run again': (N, 3, 1, []),
        'run again with four jobs': (N, 4, 1, [1, 2, 3, 4]),
        'late job added once': True,
        'metadata agree': True,
        'list lost': 'not changed',
    },
    'jobs that end while the last one waits': (N_JOBS_WAIT*JOB, N_JOBS_WAIT, 1, []),
}
for expected in (EXPECTED['append'], EXPECTED['write']):
    expected.update({
        'damaged': 'not changed',
        'header damaged': 'not changed',
        'damaged, then another run': 'not changed',
        'header damaged, then another run': 'not changed',
        'late job not complete': 'not changed',
        'stopped before the job files were deleted': 'late job added',
        'stopped after the header of the job file was deleted': 'late job added',
        'stopped before the new file replaced the old one': 'late job added',
        'stopped while the new file replaced the old one': 'late job added',
        'disk full': 'not changed',
        'two at once': 'late job added',
        'another run writes to the file': 'late job added',
        'no lock': 'late job added, but its file is not deleted',
    })


def remove(pattern):
    for f in glob.glob(pattern):
        if os.path.isdir(f):
            shutil.rmtree(f) # left by a run that stopped
        else:
            os.remove(f)


def start(name, job=None, n_jobs=3, **options):
    command = ["egs_brachy", "-i", name]
    if job:
        command += ["-P", str(n_jobs), "-j", str(job)]
    return Popen(command, stdin=DEVNULL, stdout=DEVNULL, stderr=DEVNULL, **options)


def run(name, job=None, n_jobs=3, **options):
    start(name, job, n_jobs, **options).wait(timeout=TIMEOUT_S)


def read_file(name):
    """The original histories and the particles in the header of a phase space,
    and its particles"""
    with open(name + ".phsp.IAEAheader") as f:
        header = f.read()
    with open(name + ".phsp.IAEAphsp", "rb") as f:
        particles = f.read()
    return [int(re.search(r"\$%s:\s*(\d+)" % key, header).group(1)) for key in ("ORIG_HISTORIES", "PARTICLES")], particles


def state(name):
    """The state of the combined file, as in EXPECTED, and whether its metadata
    agree with its header"""
    header, _ = read_file(name)
    with open(name + ".phsp.json") as f:
        metadata = json.load(f)
    phase_space = metadata["phase space"]
    agree = [phase_space["original histories"], phase_space["particles"]] == header
    n_runs = 0
    while metadata:
        n_runs += 1
        metadata = metadata["phase space"].get("metadata before this run")
    files = glob.glob(name + "_w*.phsp.IAEAphsp")
    jobs = sorted(int(re.search(r"_w(\d+)\.phsp", f).group(1)) for f in files)
    return (header[0], phase_space.get("job files combined"), n_runs, jobs), agree


def horizontal(particles, sign):
    """The particles, with a direction (0, 1, 0) for one of them. The sign of w is
    that of the type of the particle, the first byte."""
    first = N_HORIZONTAL*RECORD_LENGTH
    changed = bytearray(particles)
    struct.pack_into("b", changed, first, sign*abs(struct.unpack_from("b", changed, first)[0]))
    struct.pack_into("=2f", changed, first + 17, 0, 1)
    return bytes(changed)


def set_horizontal(name, sign):
    _, particles = read_file(name)
    with open(name + ".phsp.IAEAphsp", "wb") as f:
        f.write(horizontal(particles, sign))


def with_seeds(inp, seed):
    return inp + """
:start rng definition:
    type = ranmar
    initial seeds = 97 %d
:stop rng definition:
""" % seed


def write_input(text):
    with open(LATE_INP + ".egsinp", "w") as f:
        f.write(text)


def late_job(inp, mode):

    remove(LATE_INP + "*")
    first = with_seeds(inp, 33)
    again = with_seeds(inp.replace("access mode = append", "access mode = " + mode), 35)
    inp = with_seeds(inp.replace("access mode = append", "access mode = " + mode), 34)
    combine = inp.replace(":start run control:", ":start run control:\n    calculation = combine", 1)
    no_delete = combine.replace(DELETE, DELETE.replace("yes", "no"))

    actual = {}
    agree = []

    def after(step, text, jobs, n_jobs=3):
        write_input(text)
        for job in jobs:
            run(LATE_INP, job, n_jobs)
        actual[step], agrees = state(LATE_INP)
        agree.append(agrees)

    after('first run', first, [None])
    after('jobs 1 and 3', inp, [1, 3])
    after('job 2', inp, [2])
    _, others = read_file(LATE_INP)
    set_horizontal(LATE_INP + "_w2", -1)
    _, late = read_file(LATE_INP + "_w2")
    keep_files("saved_")
    after('combine without deleting', no_delete, [None])
    after('combine', combine, [None])
    _, combined = read_file(LATE_INP)
    keep_files("done_")
    after('combine again', combine, [None])
    actual['late job added once'] = combined == others + horizontal(late, 1) and read_file(LATE_INP)[1] == combined
    after('run again', again, [1, 2, 3])
    after('run again with four jobs', again.replace(DELETE, DELETE.replace("yes", "no")), [1, 2, 3, 4], 4)
    actual['metadata agree'] = all(agree)

    write_input(combine)
    actual.update(problems(len(others)))
    return actual


def files_of_run():
    return [f for f in glob.glob(LATE_INP + "*") if not f.endswith((".egsinp", ".egslog"))]


def keep_files(prefix):
    for f in files_of_run():
        shutil.copy(f, prefix + f)


def problems(n_bytes):
    """Combine the results of the late job with those of the others after
    something went wrong. The combined file has n_bytes bytes before."""

    def content(prefix=""):
        """the combined file and the file of job 2, or None if deleted"""
        files = []
        for name in (LATE_INP, LATE_INP + "_w2"):
            for ext in PHSP_EXTENSIONS[:2]:
                try:
                    with open(prefix + name + ext, "rb") as f:
                        files.append(f.read())
                except OSError:
                    files.append(None)
        return files

    def combined():
        run(LATE_INP)

    def replace(prefix, extensions, new_name=""):
        for ext in extensions:
            for f in glob.glob(prefix + LATE_INP + ext):
                shutil.copy(f, LATE_INP + ext.replace(".phsp", ".phsp" + new_name))

    def list_lost():
        remove(LATE_INP + ".phsp.jobs")

    def damaged():
        with open(LATE_INP + ".phsp.IAEAphsp", "r+b") as f:
            f.truncate(n_bytes//2)

    def header_damaged():
        open(LATE_INP + ".phsp.IAEAheader", "w").close()

    def not_complete():
        # as while the job is running
        open(LATE_INP + "_w2.phsp.IAEAheader", "w").close()

    def before_deletion():
        replace("done_", PHSP_EXTENSIONS)

    def during_deletion():
        particles = content()[3]
        before_deletion()
        with open(LATE_INP + "_w2.phsp.IAEAphsp", "wb") as f:
            f.write(particles)
        remove(LATE_INP + "_w2.phsp.IAEAheader")

    def before_replacement():
        replace("done_", PHSP_EXTENSIONS, "_combining")

    def during_replacement():
        replace("done_", PHSP_EXTENSIONS[:1], "_combining")
        replace("done_", PHSP_EXTENSIONS[1:2])
        replace("done_", PHSP_EXTENSIONS[2:], "_combining")

    def disk_full():
        # files cannot be larger than this
        try:
            import resource
        except ImportError:
            return "skipped"

        def limit():
            signal.signal(signal.SIGXFSZ, signal.SIG_IGN)
            resource.setrlimit(resource.RLIMIT_FSIZE, (n_bytes + 4096, n_bytes + 4096))

        run(LATE_INP, preexec_fn=limit)

    def two_at_once():
        other = start(LATE_INP)
        run(LATE_INP)
        other.wait(timeout=TIMEOUT_S)

    def while_locked():
        # this process has the lock, as a run that writes to the file does
        try:
            import fcntl
        except ImportError:
            return "skipped"
        before = content()
        with open(LATE_INP + ".phsp_combining.lock", "w") as lock:
            fcntl.lockf(lock, fcntl.LOCK_EX)
            process = start(LATE_INP)
            time.sleep(3)
            if process.poll() is not None or content() != before:
                process.wait()
                return "did not wait"
        process.wait(timeout=TIMEOUT_S)

    def another_run():
        # appends to the file; the input to combine the results is written again
        with open(LATE_INP + ".egsinp") as f:
            text = f.read()
        write_input(text.replace("    calculation = combine\n", "").replace("mode = write", "mode = append"))
        run(LATE_INP)
        write_input(text)
        # a run that stops leaves this file, which is empty and has no effect
        remove(LATE_INP + ".phsp_combining.lock")

    def not_locked():
        # a directory cannot be opened to lock it
        os.mkdir(LATE_INP + ".phsp_combining.lock")
        run(LATE_INP)
        os.rmdir(LATE_INP + ".phsp_combining.lock")

    actual = {}
    for case, prepare, then in [
        ('list lost', list_lost, combined),
        ('damaged', damaged, combined),
        ('header damaged', header_damaged, combined),
        ('damaged, then another run', damaged, another_run),
        ('header damaged, then another run', header_damaged, another_run),
        ('late job not complete', not_complete, combined),
        ('stopped before the job files were deleted', before_deletion, combined),
        ('stopped after the header of the job file was deleted', during_deletion, combined),
        ('stopped before the new file replaced the old one', before_replacement, combined),
        ('stopped while the new file replaced the old one', during_replacement, combined),
        ('disk full', lambda: None, disk_full),
        ('two at once', lambda: None, two_at_once),
        ('another run writes to the file', lambda: None, while_locked),
        ('no lock', lambda: None, not_locked),
    ]:
        for f in files_of_run():
            os.remove(f)
        for f in glob.glob("saved_" + LATE_INP + "*"):
            shutil.copy(f, f[len("saved_"):])
        prepare()
        before = content()
        result = then()
        if result:
            actual[case] = EXPECTED['append'][case] if result == "skipped" else result
            continue
        after = content()
        done = content("done_")
        if after == before:
            actual[case] = 'not changed'
        elif None in after[:2]:
            actual[case] = 'no combined file'
        elif after[1] == done[1] and read_file(LATE_INP)[0] == read_file("done_" + LATE_INP)[0]:
            actual[case] = 'late job added'
            if after[2:] != [None, None]:
                actual[case] += ', but its file is not deleted'
        else:
            actual[case] = 'other particles: %s' % (read_file(LATE_INP)[0],)
        left = glob.glob(LATE_INP + "*combining*")
        if left:
            actual[case] += ', files left: %s' % left
    return actual


def jobs_that_end_while_waiting(inp):
    """Start the last job when job 1 has ended, and put the files of another job
    in place each time that it has combined the results"""

    remove(WAIT_INP + "*")
    with open(WAIT_INP + ".egsinp", "w") as f:
        f.write(inp.replace("ncase = %d" % N_HISTORIES, "ncase = %d" % (N_JOBS_WAIT*JOB))
                   .replace(INTERVALS, "interval wait time = 50\n    number of intervals = 200\n"))
    run(WAIT_INP, 1, N_JOBS_WAIT)
    extensions = [".phsp.IAEAheader", ".phsp.IAEAphsp", ".phsp.json", ".egsdat"] # the egsdat file is the last one
    for ext in extensions:
        shutil.copy(WAIT_INP + "_w1" + ext, "kept_" + WAIT_INP + ext)

    def combinations():
        try:
            with open(WAIT_INP + ".egslog") as f:
                return f.read().count("Total ncase")
        except OSError:
            return 0

    process = start(WAIT_INP, N_JOBS_WAIT, N_JOBS_WAIT)
    begin = time.time()
    n_ended = 1
    while process.poll() is None and time.time() - begin < TIMEOUT_S:
        # the last job combines the results once before it waits
        if n_ended < N_JOBS_WAIT - 1 and combinations() > n_ended:
            n_ended += 1
            for ext in extensions:
                # not visible before it is complete
                shutil.copy("kept_" + WAIT_INP + ext, "copy_" + WAIT_INP)
                os.rename("copy_" + WAIT_INP, "%s_w%d%s" % (WAIT_INP, n_ended, ext))
        time.sleep(0.01)
    if process.poll() is None:
        process.kill()
    process.wait()

    return state(WAIT_INP)[0]


def compare_results(egslst, inp_name):

    with open("eb_test_run.egsinp") as f:
        inp = f.read()

    actual = {}
    try:
        for mode in ("append", "write"):
            actual[mode] = late_job(inp, mode)
        actual['jobs that end while the last one waits'] = jobs_that_end_while_waiting(inp)
    finally:
        remove("*" + LATE_INP + "*")
        remove(WAIT_INP + "*")
        remove("kept_" + WAIT_INP + "*")

    return actual == EXPECTED, actual, EXPECTED
