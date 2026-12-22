"""
With a single generator, a particle that leaves the first source is copied to
every other source. This test checks that the copies are transported in the
medium and at the density of the place they are copied to, and not in those
around the first source.

Four seeds are in a phantom of prostate tissue: one in plain tissue (the first
one), one in a voxel of calcification, one in a slab of adipose tissue and one
in a voxel of prostate tissue that has twice the density. The doses must
agree with those of the same simulation done with one generator per seed
(multiple_generator.egsinp, 2E7 histories), in which nothing is copied:

    gold_standard.3ddose       tracklength dose
    gold_standard.edep.3ddose  energy deposition dose

When the copies are transported in the medium around the first seed, the
tracklength dose is wrong by 6% to 61% in all 27 voxels. When only the
density is not that of the voxel, the tracklength dose changes by less than
3% but the energy deposition dose of the dense voxel is 20% too low: this is
why both doses are compared.
"""

import os

from eb_tests.utils import differences_3ddose_files

EGSINP = "single_generator_media.egsinp"
TIME_LIMIT_S_PER_MHZ = 20/2993. # s / MHz

# A dose passes if it is within N_SIGMA standard deviations of the gold
# standard (uncertainty of this run and of the gold standard added in
# quadrature). The run has uncertainties of 0.2% to 1.1% on the tracklength
# doses and 0.3% to 3% on the energy deposition doses.
N_SIGMA = 5


def compare_results(egslst, inp_name):

    here = os.path.dirname(os.path.abspath(__file__))

    different = []
    for kind, ext in (("tracklength", ".3ddose"), ("energy deposition", ".edep.3ddose")):
        gold_standard = os.path.join(here, "gold_standard" + ext)
        run_doses = inp_name + ".phantom" + ext
        different += ["%s dose, gold standard vs run, %s" % (kind, d)
                      for d in differences_3ddose_files(gold_standard, run_doses, N_SIGMA)]

    return not different, different, "all doses within %d standard deviations of the gold standard" % N_SIGMA
