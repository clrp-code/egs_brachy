"""
pytest set-up of the egs_brachy test suite.

Each test runs in its own temporary EGS_HOME, which holds an egs_brachy
directory with links to eb_tests and to the directories of lib found beside
this file. The files of a test therefore never meet those of another test, so the
tests can run at the same time (pytest -n auto, with pytest-xdist), and
nothing is written in the real EGS_HOME.

The egs_brachy executable is the one found on the PATH.
"""

import os
import shutil
import subprocess

import pytest

SUITE_DIR = os.path.dirname(os.path.abspath(__file__))
USER_CODE = "egs_brachy"
RUN_NAME = "eb_test_run"

# A run that takes longer than this is stopped and its test fails. A test
# module can set its own TIMEOUT_S.
DEFAULT_TIMEOUT_S = 1800


def pytest_report_header(config):
    return "%s: %s" % (USER_CODE, shutil.which(USER_CODE) or "not found on the PATH")


def link_or_copy(src, dst):
    """Link directory src as dst; copy it where links are not allowed (Windows)"""
    try:
        os.symlink(src, dst, target_is_directory=True)
    except (OSError, NotImplementedError):
        shutil.copytree(src, dst)


class Sandbox:
    """The temporary EGS_HOME of one test"""

    def __init__(self, egs_home):
        self.egs_home = str(egs_home)
        self.app_dir = os.path.join(self.egs_home, USER_CODE)

    def run(self, egsinp, timeout=DEFAULT_TIMEOUT_S, name=RUN_NAME, args=()):
        """Run egs_brachy on a copy of the input file egsinp, named name, in
        the egs_brachy directory, with the extra command line arguments args.
        Returns the exit code, the output and the error output. Both outputs
        are also left in the directory, for a test that fails."""

        shutil.copy(egsinp, os.path.join(self.app_dir, name + ".egsinp"))
        p = subprocess.run(
            [USER_CODE, "-i", name] + list(args),
            cwd=self.app_dir,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            timeout=timeout,
        )
        out = p.stdout.decode("utf-8", "replace")
        err = p.stderr.decode("utf-8", "replace")
        for text, ext in ((out, ".stdout"), (err, ".stderr")):
            with open(os.path.join(self.app_dir, name + ext), "w") as f:
                f.write(text)
        return p.returncode, out, err

    def own_copy(self, name):
        """Replace the link to directory name of lib (phsp, for example) with
        a copy, for a test that writes in it: the files of the library
        itself must not change."""
        dst = os.path.join(self.app_dir, "lib", name)
        if os.path.islink(dst):
            os.remove(dst)
            shutil.copytree(os.path.join(SUITE_DIR, "lib", name), dst)


@pytest.fixture
def sandbox(tmp_path, monkeypatch):
    if shutil.which(USER_CODE) is None:
        pytest.fail(
            "%s is not on the PATH. Build it and set up the EGSnrc environment "
            "(for example, source eb-env.sh) before running the tests." % USER_CODE,
            pytrace=False,
        )

    box = Sandbox(tmp_path)
    os.mkdir(box.app_dir)
    link_or_copy(os.path.join(SUITE_DIR, "eb_tests"), os.path.join(box.app_dir, "eb_tests"))
    # lib is a directory of links, so that a test can replace one of them
    # with a copy that it may write in (see Sandbox.own_copy)
    os.mkdir(os.path.join(box.app_dir, "lib"))
    for name in os.listdir(os.path.join(SUITE_DIR, "lib")):
        src = os.path.join(SUITE_DIR, "lib", name)
        dst = os.path.join(box.app_dir, "lib", name)
        if os.path.isdir(src):
            link_or_copy(src, dst)
        else:
            shutil.copy(src, dst)

    # the tests, and the runs that they start, work in the egs_brachy
    # directory of the temporary EGS_HOME
    monkeypatch.setenv("EGS_HOME", box.egs_home + os.sep)
    monkeypatch.chdir(box.app_dir)
    return box
