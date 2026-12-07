"""

A test for comparing the dose from sources with different source weighting and
recyling on with calculations from when egs_brachy was in a known good state.

Gold standard dose distribution was generated with egs_brachy and
gold_standard.egsinp

"""

import os

from eb_tests.utils import compare_3ddose_files, read3ddose

EGSINP = "variable_w_recycling.egsinp"
TIME_LIMIT_S_PER_MHZ = 15/2993. # s / MHz



def compare_results(egslst, inp_name):

    gold_standard = os.path.join(os.path.dirname(os.path.abspath(__file__)), "gold_standard.3ddose")
    run_doses = inp_name+".phantom.3ddose"

    doses_close = compare_3ddose_files(
        gold_standard, run_doses, max_percent_diff=0.0015)

    return doses_close, read3ddose(run_doses), read3ddose(gold_standard)
