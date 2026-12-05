import glob
import os
import re
import shutil
import sys
import traceback
from subprocess import PIPE, Popen

VERBOSE = False
if "-v" in sys.argv:
    VERBOSE = True
    sys.argv.remove("-v")

timing_hard_fail = "--timing-hard-fail" in sys.argv

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
EGS_HOME = os.environ["EGS_HOME"]
EGS_BRACHY = os.path.join(EGS_HOME, "egs_brachy")

USER_CODE = "egs_brachy"
TEST_EGSINP_FILE = "eb_test_run"
TEST_EGSINP_PATH_ROOT = os.path.join(EGS_BRACHY, TEST_EGSINP_FILE)
TEST_EGSINP_PATH = TEST_EGSINP_PATH_ROOT + ".egsinp"


PASS_FMT = "%(pass_fail)s - %(test)s - ran in %(actual_time).3G s/MHz (%(real_time).3G s)"

TIMING_WARN_FMT = """%(pass_fail)s - %(test)s
    Timing: %(timing_pass_fail)s
        Limit: %(time_limit).3G s/MHz
        Actual  : %(actual_time).3G s/MHz
    Results: %(results_pass_fail)s
"""

FAIL_FMT = """%(pass_fail)s - %(test)s
    Timing: %(timing_pass_fail)s
        Limit: %(time_limit).3G s/MHz
        Actual  : %(actual_time).3G s/MHz
    Results: %(results_pass_fail)s
        Expected: %(expected_results)s
        Actual  : %(actual_results)s
"""

cpu_speed_cmd = """grep -i "cpu mhz" /proc/cpuinfo | tail -1 | awk -F ":" '{print $2}'"""

try:

    try:
        CPU_MHZ = float(os.environ["CPU_MHZ"])
        source = "CPU_MHZ env variable"
    except (ValueError, KeyError):
        #stdin, stdout, stderr = os.popen3(cpu_speed_cmd)

        p = Popen(cpu_speed_cmd, shell=True,
                stdin=PIPE, stdout=PIPE, stderr=PIPE, close_fds=True)
        (stdin, stdout, stderr) = (p.stdin, p.stdout, p.stderr)
        CPU_MHZ = float(stdout.read())
        source = "/proc/cpuinfo"

    print(("CPU speed read from %s as %f MHz" % (source, CPU_MHZ)))

except (ValueError, TypeError):
    sys.exit(
        "Unable to determine CPU speed. You must set CPU_MHZ "
        "environment variable before running the test suite."
    )

TIMING_MARGIN = 1.05


def dyn_import(name):
    mod = __import__(name)
    components = name.split('.')
    for comp in components[1:]:
        mod = getattr(mod, comp)
    return mod


def create_egsinp(test_module):
    egsinp = test_module.EGSINP
    path_components = test_module.__name__.split(".") + [egsinp]
    src = os.path.join(SCRIPT_DIR, *path_components)
    shutil.copy(src, TEST_EGSINP_PATH)


def find_cpu_time(egslst):
    try:
        return float(re.findall("Finished simulation.*?CPU time:(.*?)s.*", egslst, re.S)[0])
    except:
        return None


def run_simulation():

    command = "%s -i %s" % (USER_CODE, TEST_EGSINP_FILE)
    p = Popen(command, shell=True, cwd=EGS_BRACHY,
            stdin=PIPE, stdout=PIPE, stderr=PIPE, close_fds=True)
    (stdin, stdout, stderr) = (p.stdin, p.stdout, p.stderr)
    egslst = stdout.read()
    errors = stderr.read()
    if not isinstance(egslst, str):
        egslst = egslst.decode("utf-8")
        errors = errors.decode("utf-8")
    cpu_time = find_cpu_time(egslst) or -1

    return egslst, errors, cpu_time/CPU_MHZ


def cleanup():
    to_clean = glob.glob(TEST_EGSINP_PATH_ROOT+".*")
    for f in to_clean:
        if os.path.dirname(os.path.abspath(f)) != os.path.abspath(EGS_BRACHY):
            continue
        try:
            os.remove(f)
        except PermissionError as e:
            print(e)
            print("{} was not deleted because of a permission error.".format(os.path.basename(f)))


def find_tests():
    if len(sys.argv) > 1:
        test_path = os.path.normpath(sys.argv[1])
        if not os.path.isabs(test_path):
            test_path = os.path.join(SCRIPT_DIR, test_path)
        tests = glob.glob(os.path.join(test_path, "__init__.py"))
    else:
        tests = glob.glob(os.path.join(SCRIPT_DIR, "eb_tests", "*", "__init__.py"))

    rel = os.path.relpath
    return [
        rel(x, SCRIPT_DIR).replace(os.path.join(os.path.sep, "__init__.py"), "").replace(os.path.sep, ".")
        for x in tests
    ]

def check_material_dat_duplicates():
    """
    Open egs_brachy/lib/media/material.dat file and check for duplicates. Returns the number of passed tests.
    """
    print(f"Running test 'run_tests.check_material_dat_duplicates'")
    
    material_dat_path = os.path.join(
        os.path.dirname(os.path.abspath(__file__)),
        "lib",
        "media",
        "material.dat"
    )

    known_materials = []
    duplicates = []
    with open(material_dat_path, 'r') as f:
        for line in f:
            if "medium =" not in line:
                continue
            if line[0] == "#":
                continue
            material_name = line.strip().split()[-1]
            if material_name in known_materials:
                duplicates.append(material_name)
            else:
                known_materials.append(material_name)

    if len(duplicates) > 0:
        print(f"material.dat has duplicates for materials named {duplicates}")
        print(f"FAIL - run_tests.check_material_dat_duplicates")
        return 0
    
    print(f"PASS - run_tests.check_material_dat_duplicates")
    return 1


def check_muendat_duplicates():
    """
    Open egs_brachy/lib/media/material.dat file and check for duplicates. Returns the number of passed tests.
    """
    print(f"Running test 'run_tests.check_muendat_duplicates'")
    
    muendat_path = os.path.join(
        os.path.dirname(os.path.abspath(__file__)),
        "lib",
        "muen",
        "materials_1500keV.muendat"
    )

    known_materials = []
    duplicates = []
    with open(muendat_path, 'r') as f:
        for line in f:
            if "Muen values for medium MEDIUM = " not in line:
                continue
            if line[0] == "#":
                continue
            material_name = line.strip().split()[-1]
            if material_name in known_materials:
                duplicates.append(material_name)
            else:
                known_materials.append(material_name)

    if len(duplicates) > 0:
        print(f"materials_1500keV.muendat has duplicates for materials named {duplicates}")
        print(f"FAIL - run_tests.check_muendat_duplicates")
        return 0
    
    print(f"PASS - run_tests.check_muendat_duplicates")
    return 1

def check_material_dat_ivalues():
    """
    Check that the ivalue of every compound in material.dat matches its composition, and that every
    medium without one is a known alloy or mixture. Returns the number of passed tests.
    """
    print(f"Running test 'run_tests.check_material_dat_ivalues'")

    media_dir = os.path.join(os.path.dirname(os.path.abspath(__file__)), "lib", "media")
    sys.path.insert(0, media_dir)
    try:
        import material_ivalues
        problems = material_ivalues.check(os.path.join(media_dir, "material.dat"))
    except Exception as e:
        problems = [f"could not check the I-values: {e}"]
    finally:
        sys.path.remove(media_dir)

    if len(problems) > 0:
        for problem in problems:
            print(problem)
        print(f"FAIL - run_tests.check_material_dat_ivalues")
        return 0

    print(f"PASS - run_tests.check_material_dat_ivalues")
    return 1


def run_all_tests():

    pass_count = 0
    warn_count = 0

    pass_count += check_material_dat_duplicates()
    pass_count += check_muendat_duplicates()
    pass_count += check_material_dat_ivalues()

    all_tests = find_tests()
    orig_cwd = os.getcwd()
    for t in all_tests:

        print(("Running test '%s'..." % (t,)))
        test_module = dyn_import(t)
        create_egsinp(test_module)

        time_limit = test_module.TIME_LIMIT_S_PER_MHZ

        try:
            egslst, errors, actual_time = run_simulation()
            if VERBOSE:
                print(egslst)
                print(errors)
            if actual_time < 0:
                print("Simulation did not complete. egs_brachy crash likely")
                continue
            os.chdir(EGS_BRACHY)
            results_pass, actual_results, expected_results = test_module.compare_results(egslst, TEST_EGSINP_FILE)
        except:
            print(("Exception while running test '%s'..." % t))
            traceback.print_exc()
            continue
        finally:
            os.chdir(orig_cwd)

        timing_passes = actual_time <= TIMING_MARGIN*time_limit
        if not timing_passes and not timing_hard_fail:
            warn_count += 1

        passes = results_pass and timing_passes if timing_hard_fail else results_pass

        pass_count += int(passes)

        if results_pass and timing_passes:
            fmt = PASS_FMT
        elif results_pass:
            fmt = TIMING_WARN_FMT
        else:
            fmt = FAIL_FMT

        print((fmt % {
            "test": t,
            "pass_fail": ["FAIL", "PASS"][passes],
            "time_limit": time_limit,
            "actual_time": actual_time,
            "real_time": actual_time*CPU_MHZ,
            "timing_pass_fail": ["FAIL", "PASS"][timing_passes],
            "expected_results": expected_results,
            "actual_results": actual_results,
            "results_pass_fail": ["FAIL", "PASS"][results_pass],
        }))

        cleanup()

    print(("="*80))
    print(("Tests finished %d/%d passed with %d warnings" % (pass_count, len(all_tests)+3, warn_count)))

if __name__ == "__main__":
    run_all_tests()
