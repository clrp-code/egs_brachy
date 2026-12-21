"""

An egs_glib geometry whose library name is written in capitals. Where the
file system ignores case egs++ loads egs_glib, and egs_brachy must number the
egs_glib geometry as one geometry, without listing the geometries of its
definition, as it does for the usual spelling. Elsewhere egs++ cannot load
the library and stops while it creates the geometries.

"""

import re

EGSINP = "glib_library_capitals.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The run stops where the file system does not ignore case, so the test suite
# must not require it to finish, and passes the error output to
# compare_results as well.
EXPECTS_STOP = True

EXPECTED = {
    'marker': [(7, 9)],
    'definition_listed': False,
}


def compare_results(egslst, inp_name):

    if "Failed to load library" in egslst and "Finished simulation" not in egslst:
        return True, "egs++ did not load the library", "egs++ did not load the library"

    actual = {
        'marker': [(int(first), int(last)) for first, last in
                   re.findall(r"^marker +\| *(\d+) *\| *(\d+) *\|", egslst, re.M)],
        'definition_listed': re.search(r"^marker_[abc] +\|", egslst, re.M) is not None,
    }

    return actual == EXPECTED and "Finished simulation" in egslst, actual, EXPECTED
