"""

A test for comparing egs_brachy scatter dose calculations for an Ir192 sources
with previously calculated values when egs_brachy was in a known good state.

"""

import os

from eb_tests.utils import doses_approx_equal, read3ddose

EGSINP = "scatter.egsinp"
TIME_LIMIT_S_PER_MHZ = 65/2993. # s / MHz
NCOMPARE = 10 # only compare 10 highest doses

# a dose passes if it is within N_SIGMA combined uncertainties of the gold
# standard dose
N_SIGMA = 4

# total, total (scatter scoring), primary, single scatter, multiple scatter
EXTENSIONS = ["", ".to", ".pr", ".ss", ".ms"]


def get_n_highest_dose_indices(doses, n=NCOMPARE):
    """Return the voxel indices of the n highest doses"""
    return sorted(range(len(doses)), key=lambda idx: doses[idx])[-n:]


def compare_results(egslst, inp_name):
    base_gold = os.path.join(os.path.dirname(os.path.abspath(__file__)), "gold%s.3ddose")
    base_eb = inp_name+".phantom%s.3ddose"

    for kind in EXTENSIONS:
        expected = read3ddose(base_gold % kind)
        actual = read3ddose(base_eb % kind)

        if len(actual['doses']) != len(expected['doses']):
            print(("Number of voxels differ for '%s' dose file" % kind))
            return False, (kind, actual['doses']), (kind, expected['doses'])

        # compare the voxels with the highest gold standard doses
        indices = get_n_highest_dose_indices(expected['doses'])
        act_doses = [actual['doses'][i] for i in indices]
        act_unc = [actual['uncs'][i] for i in indices]
        exp_doses = [expected['doses'][i] for i in indices]
        exp_unc = [expected['uncs'][i] for i in indices]

        close = [
            doses_approx_equal(
                e, e_unc, a, a_unc, compare_unc=False,
                max_percent_diff=N_SIGMA * (a_unc**2 + e_unc**2)**0.5,
            )
            for a, a_unc, e, e_unc in zip(act_doses, act_unc, exp_doses, exp_unc)
        ]
        if not all(close):
            diffs = [(a-e)/e*100 for a, e in zip(act_doses, exp_doses)]
            print((kind, diffs))
            return False, (kind, act_doses), (kind, exp_doses)

    return True, [], []
