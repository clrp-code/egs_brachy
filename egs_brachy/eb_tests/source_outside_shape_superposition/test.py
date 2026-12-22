"""

Superposition with a seed in a sleeve that is listed in `source geometries` as
one geometry. The shape of the source volume correction only holds the seed. The
sleeves at the two source locations overlap, so that each reaches into the shape
of the other. egs_brachy must warn that the shape does not hold the source.

"""

import re

EGSINP = "source_outside_shape_superposition.egsinp"
TIME_LIMIT_S_PER_MHZ = 3/2993. # s / MHz

# source geometries and how far they reach outside the shape in cm
EXPECTED_OUTSIDE = {"model": 0.03}


def compare_results(egslst, inp_name):

    # one line for each source geometry that is partly outside the shape
    outside = {name: float(distance) for name, distance in
               re.findall(r"^    '(\S+)', up to (\S+) cm outside$", egslst, re.M)}
    actual = {
        "corrected": "Volume of Source " in egslst,
        "warnings": egslst.count("the shape of the source volume correction does not hold all"),
        "outside": outside,
    }
    expected = {"corrected": True, "warnings": 1, "outside": EXPECTED_OUTSIDE}
    return actual == expected, actual, expected
