"""
Runs every simulation test of the suite: one test per directory of eb_tests
that has a test.py file.

A test directory holds an input file and a test.py with:

    EGSINP           the name of the input file
    compare_results  a function of the output of the run and of the name of
                     the run, which returns (passed, actual, expected)

and optionally:

    SLOW = True             the test is left out of quick runs (-m "not slow")
    EXPECTS_STOP = True     the simulation must stop on an error; the error
                            output is given to compare_results as well
    CHECKS_WARNINGS = True  the simulation finishes, and the error output is
                            given to compare_results as well
    TIMEOUT_S               time after which the run is stopped
"""

import importlib
import os
import pprint

import pytest

from conftest import DEFAULT_TIMEOUT_S, RUN_NAME

TESTS_DIR = os.path.dirname(os.path.abspath(__file__))

TEST_NAMES = sorted(
    name for name in os.listdir(TESTS_DIR)
    if os.path.exists(os.path.join(TESTS_DIR, name, "test.py"))
)


def load(name):
    return importlib.import_module("eb_tests.%s.test" % name)


def params():
    for name in TEST_NAMES:
        marks = [pytest.mark.slow] if getattr(load(name), "SLOW", False) else []
        yield pytest.param(name, marks=marks, id=name)


def last_lines(text, n=30):
    return "\n".join(text.splitlines()[-n:])


@pytest.mark.parametrize("name", list(params()))
def test_simulation(name, sandbox):

    module = load(name)
    egsinp = os.path.join(TESTS_DIR, name, module.EGSINP)
    timeout = getattr(module, "TIMEOUT_S", DEFAULT_TIMEOUT_S)

    code, out, err = sandbox.run(egsinp, timeout)

    expects_stop = getattr(module, "EXPECTS_STOP", False)
    if not expects_stop and "Finished simulation" not in out:
        pytest.fail(
            "The simulation did not finish (exit code %s).\n"
            "--- end of the output ---\n%s\n--- end of the error output ---\n%s"
            % (code, last_lines(out), last_lines(err)),
            pytrace=False,
        )

    # shown by pytest when the test fails
    if err.strip():
        print("--- end of the error output of the run ---\n%s" % last_lines(err))

    if expects_stop or getattr(module, "CHECKS_WARNINGS", False):
        out += err

    passed, actual, expected = module.compare_results(out, RUN_NAME)

    assert passed, "\nExpected:\n%s\nActual:\n%s\nFiles of the run: %s" % (
        pprint.pformat(expected), pprint.pformat(actual), sandbox.app_dir)
