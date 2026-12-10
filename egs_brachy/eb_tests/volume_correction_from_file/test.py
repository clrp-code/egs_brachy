"""

A test of reading volume corrections from text files ('volume correction from
file').

The corrected volumes of some voxels of two nested phantoms are read from the
text files outer.volcor and inner.volcor of this directory and written out
again (see vf.egsinp). Every record of the two files must come back
unchanged. The files have a record count of two digits and of one digit: the
first character of a text file used to be lost, so that a file of 12 records
was read as one of 2.

"""

import os

EGSINP = "vf.egsinp"
TIME_LIMIT_S_PER_MHZ = 1 / 2993.# s / MHz

PHANTOMS = ["outer", "inner"]

HERE = os.path.dirname(os.path.abspath(__file__))


def read_volcor(path):
    """Number of records announced on the first line of a volume correction
    file, and the corrected volume and uncertainty of the regions listed"""

    vols = {}
    with open(path) as f:
        nrecords = int(next(f))
        for line in f:
            reg, vol, unc = line.split()
            vols[int(reg)] = (float(vol), float(unc))
    return nrecords, vols


def approx_equal(a, b, eps=1E-5):
    return abs(a - b) <= eps*max(abs(a), abs(b))


def compare_results(egslst, inp_name):

    all_ok = True
    actual = {}
    expected = {}

    for phant in PHANTOMS:

        nexpected, vols_expected = read_volcor(os.path.join(HERE, "%s.volcor" % phant))
        nactual, vols_actual = read_volcor("%s.%s.volcor" % (inp_name, phant))

        expected["%s records" % phant] = nexpected
        actual["%s records" % phant] = nactual
        all_ok = all_ok and nactual == nexpected and len(vols_actual) == nexpected

        for reg, (vol, unc) in sorted(vols_expected.items()):
            if reg not in vols_actual:
                print("Volume of %s region %d was not read" % (phant, reg))
                all_ok = False
                continue
            vol_actual, unc_actual = vols_actual[reg]
            if not (approx_equal(vol_actual, vol) and approx_equal(unc_actual, unc)):
                print("Volume comparison failed for %s region %d: Actual=%G +/- %G Expected=%G +/- %G" % (
                    phant, reg, vol_actual, unc_actual, vol, unc))
                all_ok = False

    return all_ok, actual, expected
