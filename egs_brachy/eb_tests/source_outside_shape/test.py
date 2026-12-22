"""

A seed in a loose sleeve, with a layer of water between them. The seed and the
sleeve are listed in `source geometries`, but the shape of the source volume
correction only holds the seed. The shape does not touch the sleeve. egs_brachy
must warn that the shape does not hold the sleeve.

"""

import re

EGSINP = "source_outside_shape.egsinp"
TIME_LIMIT_S_PER_MHZ = 3/2993. # s / MHz

# source geometries and how far they reach outside the shape in cm
EXPECTED_OUTSIDE = {"sleeve": 0.029}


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
