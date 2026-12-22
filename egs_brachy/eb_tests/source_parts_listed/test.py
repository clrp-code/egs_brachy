"""

A seed defined in the input, with all geometries that it is made of listed in
`source geometries`, as the documentation says. The base of the CD geometry
(planes) and the dimensions of the N-dimensional geometry (middle_planes,
middle_cylinders) have no region numbers of their own. egs_brachy must name
them in a warning and run, with the doses of a run that lists only the seed.

"""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "source_parts_listed.egsinp"
TIME_LIMIT_S_PER_MHZ = 3/2993. # s / MHz

# tracklength doses in Gy/history of the same input with
# `source geometries = seed`
EXPECTED_DOSES = [1.69611E-14, 1.1686E-14, 4.78176E-15]

# a dose passes if it is within N_SIGMA of the expected dose, where sigma
# is the uncertainty reported by the run being tested
N_SIGMA = 4


def compare_results(egslst, inp_name):

    expected = {
        "finished": True,
        "without regions": ["planes", "middle_planes", "middle_cylinders"],
        "doses": EXPECTED_DOSES,
    }
    warning = re.search(r"have no region numbers of their own in the\nsimulation geometry 'final': (.*)\.\n", egslst)
    rows = [(float(tlen), float(unc)/100) for _, tlen, unc, _, _ in extract_all_doses(egslst)]
    actual = {
        "finished": "Finished simulation" in egslst,
        "without regions": re.findall(r"'([^']+)'", warning.group(1)) if warning else [],
        "doses": [dose for dose, _ in rows],
    }
    passed = (
        actual["finished"] and actual["without regions"] == expected["without regions"]
        and len(rows) == len(EXPECTED_DOSES)
        and all(dose > 0 and abs(dose - exp) <= N_SIGMA*unc*dose
                for (dose, unc), exp in zip(rows, EXPECTED_DOSES))
    )
    return passed, actual, expected
