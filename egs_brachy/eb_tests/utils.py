import re


def extract_all_doses(egslst):
    """return all regions and doses from egslst file, sorted by region
    number. This may include doses from more than one phantom"""

    # regex to match scientific notation +[+-]?(?:0|[1-9]\d*)(?:\.\d*)?(?:[eE][+\-]?\d+)
    sci_not = r"[+-]?(?:0|[1-9]\d*)(?:\.\d*)?(?:[eE][+\-]?\d+)"

    r = re.compile(r"""\s+(\d+)                               # region number
            \s+\d+                                            # medium number
            \s+{sci_not}\({sci_not}\)\s+\+\/\-\s+\d+\.\d+%    # volume, correction and error
            \s+({sci_not})\s+\+\/\-\s+(\d+\.\d+)%             # tlen dose and unc
            \s+\(.*\)
            \s+({sci_not})\s+\+\/\-\s+(\d+\.\d+)%             # edep dose and unc
    """.format(sci_not=sci_not), re.X)

    return sorted(r.findall(egslst), key=lambda row: (int(row[0]),) + row[1:])

def values_close(a, b, max_percent_diff=0.001):
    if a == 0:
        return values_close_abs(a, b, max_percent_diff)
    return abs((a-b)/a) < max_percent_diff


def values_close_abs(a, b, max_diff=0.001):
    return abs(a-b) < max_diff

def read_csv_spectrum(fname):
    energies = []
    counts = []
    unc = []

    with open(fname, "r") as f:
        f.readline()  # skip header
        for line in f:
            e, c, u = list(map(float, line.strip().split(",")))
            energies.append(e)
            counts.append(c)
            unc.append(u)

    return energies, counts, unc


def doses_approx_equal(d1, d1_unc, d2, d2_unc, max_percent_diff=None, compare_unc=True, max_unc_percent_diff=None):
    if max_percent_diff is None:
        max_percent_diff = max(d1_unc, d2_unc)

    if max_unc_percent_diff is None:
        max_unc_percent_diff = 0.005

    vc = values_close(d1, d2, max_percent_diff)
    if compare_unc:
        uc = values_close_abs(d1_unc, d2_unc, max_unc_percent_diff)
    else:
        uc = True

    return vc and uc


def read3ddose(fname):

    with open(fname, 'r') as f:
        dat = f.readlines()

    nx, ny, nz = list(map(int, dat[0].strip().split()))
    xbounds = list(map(float, dat[1].strip().split()))
    ybounds = list(map(float, dat[2].strip().split()))
    zbounds = list(map(float, dat[3].strip().split()))
    doses = list(map(float, dat[4].strip().split()))
    uncs = list(map(float, dat[5].strip().split()))

    return {
        'nx': nx,
        'ny': ny,
        'nz': nz,
        'xbounds': xbounds,
        'ybounds': ybounds,
        'zbounds': zbounds,
        'doses': doses,
        'uncs': uncs,
    }


def differences_3ddose_files(f1, f2, n_sigma):
    """Compare two 3ddose files voxel by voxel, against their uncertainties.

    Returns a list with one line of text for each voxel in which the doses
    differ by more than n_sigma standard deviations (the uncertainties of the
    two doses added in quadrature), or in which a dose or an uncertainty is not
    a finite number. The list is empty when the files agree."""

    import math

    d1 = read3ddose(f1)
    d2 = read3ddose(f2)

    for k in ('xbounds', 'ybounds', 'zbounds'):
        if len(d1[k]) != len(d2[k]) or not all(values_close(b1, b2) for b1, b2 in zip(d1[k], d2[k])):
            return ["%s are different" % k]

    if len(d1['doses']) != len(d2['doses']):
        return ["Number of voxels differ: %d vs %d" % (len(d1['doses']), len(d2['doses']))]

    different = []
    for voxel, (a, a_unc, b, b_unc) in enumerate(zip(d1['doses'], d1['uncs'], d2['doses'], d2['uncs'])):
        sigma = ((a*a_unc)**2 + (b*b_unc)**2)**0.5
        if not math.isfinite(sigma) or abs(a - b) > n_sigma*sigma:
            ratio = "%+.2f%%" % (100*(b/a - 1)) if a != 0 else "n/a"
            nsig = "inf" if sigma == 0 else "%.1f" % (abs(a - b)/sigma)
            different.append("voxel %d: %.5G +/- %.2f%% vs %.5G +/- %.2f%% (%s, %s standard deviations)" % (
                voxel, a, 100*a_unc, b, 100*b_unc, ratio, nsig))

    return different


def compare_3ddose_files(f1, f2, max_percent_diff=None):

    d1 =  read3ddose(f1)
    d2 =  read3ddose(f2)

    bounds_keys = ('xbounds', 'ybounds', 'zbounds',)
    for k in bounds_keys:
        if len(d1[k]) != len(d2[k]):
            print((k, " have different lengths"))
            return False
        bounds_close = all([values_close(b1,b2) for b1,b2 in zip(d1[k], d2[k])])
        if not bounds_close:
            print((k, " are different"))
            return False

    if len(d1['doses']) != len(d2['doses']):
        print(("Number of voxels differ: %d vs %d" % (len(d1['doses']), len(d2['doses']))))
        return False

    doses_and_uncs = list(zip(d1['doses'], d1['uncs'], d2['doses'], d2['uncs']))

    doses_close = all([doses_approx_equal(d1, d1u, d2, d2u, max_percent_diff=max_percent_diff, compare_unc=False)
                        for d1, d1u, d2, d2u in doses_and_uncs])

    return doses_close



def doses_of_changed_input(inp, name, changes, ext='.phantom.3ddose'):
    """Run egs_brachy, in the current directory, on the input text inp after
    each (old, new) of changes is applied to it. Returns the exit code, the
    output and the contents of the dose file with the extension ext, as
    returned by read3ddose, or None if it was not written. The files of the
    run, and the working directory that a stopped run leaves behind, are
    removed."""

    import glob
    import os
    import shutil
    from subprocess import PIPE, Popen

    for old, new in changes:
        if inp.count(old) < 1:
            raise ValueError("'%s' is not in the input" % old)
        inp = inp.replace(old, new)
    try:
        with open(name + '.egsinp', 'w') as f:
            f.write(inp)
        p = Popen('egs_brachy -i ' + name, shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE)
        out, err = p.communicate(timeout=600)
        text = out.decode('utf-8', 'replace') + err.decode('utf-8', 'replace')
        if p.returncode != 0:
            # shown by pytest when the test fails
            print("--- end of the output of the run %s, which stopped ---\n%s"
                  % (name, "\n".join(text.splitlines()[-40:])))
        doses = read3ddose(name + ext) if os.path.exists(name + ext) else None
        return p.returncode, text, doses
    finally:
        for f in glob.glob(name + '.*'):
            os.remove(f)
        for d in glob.glob('egsrun_*_%s_*' % name):
            shutil.rmtree(d)


def run_changed_input(inp, name, changes):
    """Run the changed input. Returns the exit code, the output and whether a
    dose file was written."""

    code, text, doses = doses_of_changed_input(inp, name, changes)
    return code, text, doses is not None


def stops_with(inp, name, changes, message):
    """True if the changed input stops with the message and writes no dose"""
    code, text, dose_written = run_changed_input(inp, name, changes)
    return code != 0 and message in text and not dose_written


def runs_with(inp, name, changes, message):
    """True if the changed input runs to the end, with the message in its output"""
    code, text, dose_written = run_changed_input(inp, name, changes)
    return code == 0 and message in text and dose_written
