"""

Seeds that touch each other end to end and side by side, and one that is
rotated. The shape of the source volume correction has the size of the seed, so
that it holds the whole source at each location. egs_brachy must not warn that
a part of the source is outside the shape.

"""

import re

EGSINP = "source_inside_shape.egsinp"
TIME_LIMIT_S_PER_MHZ = 3/2993. # s / MHz

EXPECTED_OUTSIDE = {}


def compare_results(egslst, inp_name):

    # one line for each source geometry that is partly outside the shape
    outside = {name: float(distance) for name, distance in
               re.findall(r"^    '(\S+)', up to (\S+) cm outside$", egslst, re.M)}
    actual = {
        "corrected": "Volume of Source " in egslst,
        "warnings": egslst.count("the shape of the source volume correction does not hold all"),
        "outside": outside,
    }
    expected = {"corrected": True, "warnings": 0, "outside": EXPECTED_OUTSIDE}
    return actual == expected, actual, expected
