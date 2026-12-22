"""

A fluence spectrum scored in a transformed copy of an XYZ geometry. A
transformed geometry does not report the volumes of its regions: egs++
answers 1 cm3 for any region. The regions are those of the XYZ geometry, so
egs_brachy must use its volume, 16 cm3. It used the 1 cm3, and the fluence
was 16 times too high (288.08 instead of 18.005 in the 49.8 keV bin).

"""

import re

from eb_tests.utils import extract_all_doses

EGSINP = "spectrum_transformed_copy.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# the regions of each geometry in the simulation geometry, one pair for each
# place it has
expected_placements = {'copy': [(2, 3)]}

# Expected values are {region: (tracklength dose, interaction dose)} in
# Gy/history. The doses are those of the phantom placed once. The
# fluence is from a run with the XYZ geometry itself as the scoring geometry.
expected_doses = {
    0: (1.19721E-14, 1.19932E-14),
    1: (5.07693E-15, 4.89856E-15),
}

# a dose passes if it is within N_SIGMA of the expected dose, where sigma
# is the uncertainty reported by the run being tested
N_SIGMA = 4

# the scoring region in the simulation geometry and its volume in cm^3
expected_spectrum = {"region": 2, "volume": 16.0, "fluence at 49.8 keV": 18.0049}


def compare_results(egslst, inp_name):

    actual = {"finished": "Finished simulation" in egslst, "placements": {}, "doses": {}}
    for name in expected_placements:
        actual["placements"][name] = [
            (int(first), int(last)) for first, last in
            re.findall(r"^%s +\| *(\d+) *\| *(\d+) *\|" % re.escape(name), egslst, re.M)
        ]

    passed = actual["finished"] and actual["placements"] == expected_placements

    spectrum = {}
    m = re.search(r"^Scoring region \(global\)\s*:\s*(\d+)", egslst, re.M)
    spectrum["region"] = int(m.group(1)) if m else None
    m = re.search(r"^Region Volume\s*:\s*(\S+)", egslst, re.M)
    spectrum["volume"] = float(m.group(1)) if m else None
    fluence = None
    try:
        with open(inp_name + ".voxelflu.csv") as f:
            for line in f:
                if line.startswith("4.98000E-02,"):
                    fluence = float(line.split(",")[1])
    except IOError:
        pass
    spectrum["fluence at 49.8 keV"] = fluence
    actual["spectrum"] = spectrum
    passed = passed and spectrum["region"] == 2 and spectrum["volume"] == 16.0
    passed = passed and fluence is not None and abs(fluence - 18.0049) < 0.05*18.0049
    if not passed:
        print("spectrum scoring: %s, expected %s" % (spectrum, expected_spectrum))

    rows = {int(reg): (float(tlen), float(tlen_unc)/100, float(edep), float(edep_unc)/100)
            for reg, tlen, tlen_unc, edep, edep_unc in extract_all_doses(egslst)}
    for region, (exp_tlen, exp_edep) in expected_doses.items():
        tlen, tlen_unc, edep, edep_unc = rows.get(region, (0., 1., 0., 1.))
        actual["doses"][region] = (tlen, edep)
        for kind, dose, unc, exp in (("tlen", tlen, tlen_unc, exp_tlen), ("edep", edep, edep_unc, exp_edep)):
            if not (dose > 0 and abs(dose - exp) <= N_SIGMA*unc*dose):
                print("%s dose comparison failed for region %d: actual %.4E +/- %.2f%%, expected %.4E"
                      % (kind, region, dose, 100*unc, exp))
                passed = False

    expected = {"finished": True, "placements": expected_placements, "doses": expected_doses}
    return passed, actual, expected
