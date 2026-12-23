"""

Range rejection of electrons that start in a source.

Electrons of 50 keV start at the centre of a silver core with a radius of
0.002 cm, which is more than their range. The dose in the phantom is from the
bremsstrahlung and fluorescent photons. By default, range rejection is on
outside of the sources and off inside them, so the electrons must be followed.
No electron is followed in the phantom, so the doses must be exactly those of
a run without any range rejection.

egs_brachy set the range rejection only when a particle entered a region. An
electron that started in the source after a particle had ended in the phantom
was subject to the setting of the phantom, and was discarded with the photons
that it would have produced: nearly all of the dose was lost.

"""

import os

from eb_tests.utils import read3ddose, doses_of_changed_input

EGSINP = "range_rejection_in_source.egsinp"

DOSE_FILE = ".phantom.3ddose"
MAX_UNCERTAINTY = 0.1 # relative

EXPECTED = {"doses": "equal", "max uncertainty": MAX_UNCERTAINTY}


def compare_results(egslst, inp_name):

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()

    default = read3ddose(inp_name + DOSE_FILE)
    code, text, without = doses_of_changed_input(
        inp, inp_name + "_without", [("global range rejection = yes", "global range rejection = no")], DOSE_FILE)
    if without is None:
        return False, "the run without range rejection failed:\n" + text[-2000:], EXPECTED

    actual = {"default": (default["doses"], default["uncs"]),
              "without range rejection": (without["doses"], without["uncs"])}

    passed = default["doses"] == without["doses"] and 0 < default["uncs"][0] < MAX_UNCERTAINTY

    return passed, actual, EXPECTED
