"""

Splitting of fluorescent photons with source weights that differ.

Electrons start in the silver core of a small x-ray source, which is at the
centre of each of three voxels. The bremsstrahlung and fluorescent photons are
split, and the particles that leave the source are recycled at the three
positions. The weights of the sources are 1, 1 and 0.9.

egs_brachy splits a fluorescent photon only if it has the full weight of its
history. That was taken as 1, but a history is started with the weight of its
source, or with the mean weight of the sources with recycling. Fluorescent
photons were not split when that is less than 1, and the uncertainties of the
doses were about 1.4 times those of a run with equal weights.

The runs that are compared use the same random numbers and differ in the
weights alone. The uncertainties must be close:

- with recycling, for the weights 1, 1 and 0.9. The dose in the voxel of the
  third source must be 0.9 times that of the run with equal weights, apart from
  the tenth that comes from the other two sources.
- without recycling, for the weights 1, 1 and 0.5, in the voxel of the third
  source.

The uncertainties of the run with equal weights must be those of a run that
splits fluorescent photons: 2.2%, and 3.7% if they are not split.

A weight that is given beyond those of the three sources is not used: the doses
must be the same as without it, with a warning. It used to scale all the doses.

"""

import os

from eb_tests.utils import doses_of_changed_input, read3ddose

EGSINP = "split_unequal_weights.egsinp"

DOSE_FILE = ".phantom.3ddose"
WEIGHTS = "source weights = 1 1 0.9"
EXPECTED = {"uncertainty ratios": "0.9 to 1.1", "dose ratios": "1, 1 and 0.9, within 0.02",
            "largest uncertainty with equal weights": "less than 0.030",
            "uncertainty ratio without recycling": "0.8 to 1.2",
            "surplus weight": {"same doses": True, "warning": True}}


def ratios(a, b):
    return [x/y for x, y in zip(a, b)]


def compare_results(egslst, inp_name):

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()

    start = inp.index("    :start particle recycling:")
    end = inp.index(":stop particle recycling:\n") + len(":stop particle recycling:\n")
    no_recycling = (inp[start:end], "")

    texts, runs = {}, {"unequal": read3ddose(inp_name + DOSE_FILE)}
    for run, changes in (("equal", [(WEIGHTS, "source weights = 1 1 1")]),
                         ("surplus", [(WEIGHTS, "source weights = 1 1 1 5")]),
                         ("equal, no recycling", [no_recycling, (WEIGHTS, "source weights = 1 1 1")]),
                         ("unequal, no recycling", [no_recycling, (WEIGHTS, "source weights = 1 1 0.5")])):
        _, texts[run], runs[run] = doses_of_changed_input(inp, inp_name + "_changed", changes, DOSE_FILE)
        if runs[run] is None:
            return False, "the run '%s' failed:\n%s" % (run, texts[run][-2000:]), EXPECTED

    uncs = ratios(runs["unequal"]["uncs"], runs["equal"]["uncs"])
    doses = ratios(runs["unequal"]["doses"], runs["equal"]["doses"])
    largest = max(runs["equal"]["uncs"])
    no_recycling_unc = ratios(runs["unequal, no recycling"]["uncs"], runs["equal, no recycling"]["uncs"])[2]
    surplus = {"same doses": runs["surplus"]["doses"] == runs["equal"]["doses"],
               "warning": "The 'source weights' input has 4 values" in texts["surplus"]}

    actual = {"uncertainty ratios": uncs, "dose ratios": doses,
              "largest uncertainty with equal weights": largest,
              "uncertainty ratio without recycling": no_recycling_unc,
              "surplus weight": surplus}

    passed = (len(uncs) == 3 and all(0.9 < u < 1.1 for u in uncs) and
              all(abs(d - w) < 0.02 for d, w in zip(doses, (1, 1, 0.9))) and
              largest < 0.030 and 0.8 < no_recycling_unc < 1.2 and all(surplus.values()))

    return passed, actual, EXPECTED
