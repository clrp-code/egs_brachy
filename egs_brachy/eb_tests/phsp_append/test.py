"""

A test of the phase space scoring access modes, restarts and the deletion of
the phase space files of parallel jobs.

The test input scores a phase space in append mode. The number of original
histories in the header of the file must follow what the file holds:

- appending to a file that does not exist creates it,
- a second run appends its particles and adds its histories,
- a restarted run (calculation = restart) does the same,
- a parallel run with `delete job files after combining = yes` adds the
  particles and histories of its jobs to the combined file and deletes the
  files of the jobs.

The metadata file of the phase space must have the same histories and particles
as the header after each of these runs. After the parallel run, it must also
hold the metadata of the three runs before it, and the metadata files of the jobs
must be deleted with their phase spaces.

If the files of the jobs are kept, which is the default, a second parallel run
appends to them, and the combined file is written again from them. Its metadata
must have the number of particles from the first run and the metadata of the
first run, also when the results are combined again. The jobs are run one after
the other for this, so that the last one always combines them all. If the
metadata file of a job is missing, the list of the jobs in the combined file still
has the number of its particles from the first run. Without the list, neither is
known.

For the parallel run, the results are combined again with calculation =
combine once all the jobs have ended, since the job that combines the results
at the end of a parallel run does not wait for the others to move their
output to the output directory.

"""

import glob
import json
import os
import re
from subprocess import PIPE, Popen

from eb_tests.parallel import run_parallel_jobs

EGSINP = "phsp_append.egsinp"

N_JOBS = 3
N_HISTORIES = 30000 # ncase of the test input
APPEND_INP = "eb_test_run_pappend"
HEADER_EXT = ".IAEAheader"
TIMEOUT_S = 600

NCASE = "ncase = %d" % N_HISTORIES
ACCESS = "access mode = append"

EXPECTED = {
    'new_file_histories': N_HISTORIES,
    'appended_histories': 2*N_HISTORIES,
    'restarted_histories': 3*N_HISTORIES,
    'parallel_histories': 4*N_HISTORIES,
    'particles_increase': True,
    'job_files_left': 0,
    'metadata_agree': [True]*4,
    'runs_in_metadata': 4,
    'kept_job_files': {
        'histories': [N_HISTORIES] + [2*N_HISTORIES]*4,
        'metadata_agree': [True]*5,
        'particles_before': ["none"] + ["those of the first run"]*3 + [None],
        'runs_in_metadata': [1, 2, 2, 2, 1],
    },
}


def cleanup():
    for f in glob.glob(APPEND_INP+"*"):
        try:
            os.remove(f)
        except OSError:
            pass


def run(args=""):
    command = "egs_brachy -i %s %s" % (APPEND_INP, args)
    return Popen(command, shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE, close_fds=True)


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


def read_metadata():
    try:
        with open(APPEND_INP + ".phsp.json") as f:
            return json.load(f)
    except IOError:
        return {}


def metadata_agree():
    """Whether the metadata have the histories and particles of the header"""
    phase_space = read_metadata().get("phase space", {})
    header = read_header(APPEND_INP + ".phsp" + HEADER_EXT)
    return (phase_space.get("original histories"), phase_space.get("particles")) == header


def runs_in_metadata():
    """The number of runs that the metadata of the phase space hold"""
    n, metadata = 0, read_metadata()
    while metadata:
        n += 1
        metadata = metadata["phase space"].get("metadata before this run")
    return n


def write_input(inp, calculation=None, delete=False):
    if calculation:
        inp = inp.replace(NCASE, "%s\n    calculation = %s" % (NCASE, calculation))
    if delete:
        inp = inp.replace(ACCESS, "%s\n        delete job files after combining = yes" % ACCESS)
    with open(APPEND_INP+".egsinp", "w") as f:
        f.write(inp)


def parallel_runs_with_kept_job_files(inp):
    """Run the input twice as parallel jobs that append to their files, combine
    the results again, without the metadata file of a job, and without the list
    of the jobs"""

    cleanup()
    combined = APPEND_INP + ".phsp" + HEADER_EXT
    actual = {'histories': [], 'metadata_agree': [], 'particles_before': [], 'runs_in_metadata': []}
    first = None

    for step in ("run", "run", "combine", "without the metadata of a job", "without the list"):
        if step == "run":
            write_input(inp)
            for job in range(1, N_JOBS + 1):
                run("-P %d -j %d -u" % (N_JOBS, job)).communicate(timeout=TIMEOUT_S)
        else:
            if step == "without the metadata of a job":
                os.remove(APPEND_INP + "_w1.phsp.json")
            elif step == "without the list":
                os.remove(APPEND_INP + ".phsp.jobs")
            write_input(inp, calculation="combine")
            run().communicate(timeout=TIMEOUT_S)

        histories, particles = read_header(combined)
        first = first or particles
        before = read_metadata().get("phase space", {}).get("particles before this run", "missing")
        actual['histories'].append(histories)
        actual['metadata_agree'].append(metadata_agree())
        actual['particles_before'].append({0: "none", first: "those of the first run"}.get(before, before))
        actual['runs_in_metadata'].append(runs_in_metadata())

    return actual


def compare_results(egslst, inp_name):

    with open("eb_test_run.egsinp") as f:
        inp = f.read()

    combined = APPEND_INP + ".phsp" + HEADER_EXT
    actual = {}
    particles = []
    agree = []

    try:
        cleanup()

        write_input(inp)
        run().communicate(timeout=TIMEOUT_S)
        actual['new_file_histories'], n = read_header(combined)
        particles.append(n)
        agree.append(metadata_agree())

        run().communicate(timeout=TIMEOUT_S)
        actual['appended_histories'], n = read_header(combined)
        particles.append(n)
        agree.append(metadata_agree())

        write_input(inp, calculation="restart")
        run().communicate(timeout=TIMEOUT_S)
        actual['restarted_histories'], n = read_header(combined)
        particles.append(n)
        agree.append(metadata_agree())

        write_input(inp, delete=True)
        run_parallel_jobs(APPEND_INP, N_JOBS, timeout=TIMEOUT_S)

        write_input(inp, calculation="combine", delete=True)
        run().communicate(timeout=TIMEOUT_S)
        actual['parallel_histories'], n = read_header(combined)
        particles.append(n)
        agree.append(metadata_agree())

        actual['particles_increase'] = all(a < b for a, b in zip([0] + particles, particles))
        actual['job_files_left'] = len(glob.glob("%s_w*.phsp.*" % APPEND_INP))
        actual['metadata_agree'] = agree
        actual['runs_in_metadata'] = runs_in_metadata()

        actual['kept_job_files'] = parallel_runs_with_kept_job_files(inp)
    finally:
        cleanup()

    return actual == EXPECTED, actual, EXPECTED
