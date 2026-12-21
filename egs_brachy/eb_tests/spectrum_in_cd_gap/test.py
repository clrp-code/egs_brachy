"""

A fluence spectrum in a geometry of a CD geometry, after base regions without
a geometry, inside another CD geometry. egs++ gives the inner CD geometry one
region for each base region, so the scoring geometry 'lower_box' is region 2
of the simulation geometry. The spectrum must be scored there, with the
volume of 'lower_box', 12 cm^3.

"""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "spectrum_in_cd_gap.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993.


def compare_results(egslst, inp_name):
    expected = {
        "finished": True,
        "lower_box": (2, 2),
        "phantom": (4, 5),
        "spectrum region": 2,
        "spectrum volume": "12",
    }
    actual = {"finished": "Finished simulation" in egslst}
    for name, first, last in re.findall(r"^(lower_box|phantom) +\| *(\d+) *\| *(\d+) *\|", egslst, re.M):
        actual[name] = (int(first), int(last))
    m = re.search(r"^Scoring region \(global\) *: *(\d+)", egslst, re.M)
    actual["spectrum region"] = int(m.group(1)) if m else None
    m = re.search(r"^Region Volume *: *(\S+) cm", egslst, re.M)
    actual["spectrum volume"] = m.group(1) if m else None
    return actual == expected, actual, expected
