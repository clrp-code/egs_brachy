"""
With a single generator, a particle that leaves the first source is copied to
every other source. This test checks that electrons copied to another source
are transported in the medium of the place they are copied to, and not in the
medium around the first source.

Three sources of 1 MeV electrons (plastic cylinders, which most of the
electrons leave) are in three voxels of 1 cm: water (the first source), lung
and bone. The energy deposition doses must agree with those of the same
simulation done with one generator per source (multiple_generator.egsinp,
1.2E6 histories), in which nothing is copied (gold_standard.edep.3ddose).

When the copies are transported in the medium around the first source, the
dose of the lung voxel is 23% too high.
"""

import os

from eb_tests.utils import differences_3ddose_files

EGSINP = "single_generator_electrons.egsinp"
TIME_LIMIT_S_PER_MHZ = 15/2993. # s / MHz

# A dose passes if it is within N_SIGMA standard deviations of the gold
# standard (uncertainty of this run and of the gold standard added in
# quadrature). The run has uncertainties of 0.3% to 0.7%.
N_SIGMA = 5


def compare_results(egslst, inp_name):

    gold_standard = os.path.join(os.path.dirname(os.path.abspath(__file__)), "gold_standard.edep.3ddose")
    run_doses = inp_name + ".phantom.edep.3ddose"

    different = ["energy deposition dose, gold standard vs run, " + d
                 for d in differences_3ddose_files(gold_standard, run_doses, N_SIGMA)]

    return not different, different, "all doses within %d standard deviations of the gold standard" % N_SIGMA
