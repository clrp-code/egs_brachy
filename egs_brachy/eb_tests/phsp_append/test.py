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

For the parallel run, the results are combined again with calculation =
combine once all the jobs have ended, since the job that combines the results
at the end of a parallel run does not wait for the others to move their
output to the output directory.

"""

import glob
import os
import re
from subprocess import PIPE, Popen

EGSINP = "phsp_append.egsinp"
TIME_LIMIT_S_PER_MHZ = 20/2993. # s / MHz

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


def write_input(inp, calculation=None, delete=False):
    if calculation:
        inp = inp.replace(NCASE, "%s\n    calculation = %s" % (NCASE, calculation))
    if delete:
        inp = inp.replace(ACCESS, "%s\n        delete job files after combining = yes" % ACCESS)
    with open(APPEND_INP+".egsinp", "w") as f:
        f.write(inp)


def compare_results(egslst, inp_name):

    with open("eb_test_run.egsinp") as f:
        inp = f.read()

    combined = APPEND_INP + ".phsp" + HEADER_EXT
    actual = {}
    particles = []

    try:
        cleanup()

        write_input(inp)
        run().communicate(timeout=TIMEOUT_S)
        actual['new_file_histories'], n = read_header(combined)
        particles.append(n)

        run().communicate(timeout=TIMEOUT_S)
        actual['appended_histories'], n = read_header(combined)
        particles.append(n)

        write_input(inp, calculation="restart")
        run().communicate(timeout=TIMEOUT_S)
        actual['restarted_histories'], n = read_header(combined)
        particles.append(n)

        write_input(inp, delete=True)
        procs = [run("-P %d -j %d" % (N_JOBS, job)) for job in range(1, N_JOBS + 1)]
        for p in procs:
            p.communicate(timeout=TIMEOUT_S)

        write_input(inp, calculation="combine", delete=True)
        run().communicate(timeout=TIMEOUT_S)
        actual['parallel_histories'], n = read_header(combined)
        particles.append(n)

        actual['particles_increase'] = all(a < b for a, b in zip([0] + particles, particles))
        actual['job_files_left'] = len(glob.glob("%s_w*.phsp.*" % APPEND_INP))
    finally:
        cleanup()

    return actual == EXPECTED, actual, EXPECTED
