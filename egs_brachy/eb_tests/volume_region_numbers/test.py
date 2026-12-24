"""

Region numbers in the inputs that give the volumes of a phantom.

The phantom is a CD geometry whose regions are 0, 2 and 3. The volumes are
given in a 'phantom region volumes' block, or in a volume correction file. A
region number that is not one of the phantom or is given twice must stop the
simulation, as must a file for a phantom that does not exist. A region without
a volume gets no dose, and a warning, also when a source volume correction finds
a source in it.

egs_brachy accepted any number, and the region that the volume was meant for
scored no dose, without a message.

"""

import os

from eb_tests.utils import run_changed_input, stops_with

EGSINP = "volume_region_numbers.egsinp"
CHECKS_WARNINGS = True

NUMBERS = "region numbers = 0, 2\n"
VOLUMES = "region volumes = 40, 16\n"
BLOCK = """    :start phantom region volumes:
        phantom name = partition
        region numbers = 0, 2
        region volumes = 40, 16
    :stop phantom region volumes:
"""
FILE_BLOCK = """    :start volume correction from file:
        phantom file = %s %s
    :stop volume correction from file:
"""
NO_SOURCE_CORRECTION = """    :start source volume correction:
        correction type = none
    :stop source volume correction:
"""
SOURCE_CORRECTION = """    :start source volume correction:
        correction type = correct
        density of random points (cm^-3) = 1E7
        :start shape:
            library = egs_sphere_shape
            radius = 0.041
        :stop shape:
    :stop source volume correction:
"""
ALL_BLOCKS = ":start volume correction:\n" + NO_SOURCE_CORRECTION + BLOCK + ":stop volume correction:\n"

UNUSED = "region 1 is a number that egs++ leaves unused in this phantom."
OUTSIDE = "region 4 is not in the phantom, whose regions are 0 to 3."
NEGATIVE = "region -1 is not in the phantom, whose regions are 0 to 3."
TWICE = "region 2 is given more than once."
WITHOUT = "The phantom 'partition' has %d region(s) without a volume: %s\n"


def compare_results(egslst, inp_name):

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()
    name = inp_name + "_changed"
    volcor = name + "_volumes.volcor"

    def given(numbers, volumes="40, 16"):
        """changes to the volumes given in the block"""
        return [(NUMBERS, "region numbers = %s\n" % numbers), (VOLUMES, "region volumes = %s\n" % volumes)]

    def file_block(records, phantom="partition", directory=os.getcwd()):
        """write a volume correction file, and return the input for it"""
        with open(volcor, "w") as f:
            f.write("%d\n" % len(records) + "".join("%d %g 0\n" % r for r in records))
        return FILE_BLOCK % (phantom, directory + "/" + volcor)

    def with_file(*args):
        """changes that add a volume correction file to the block"""
        return [(BLOCK, BLOCK + file_block(*args))]

    def runs(changes, warning):
        code, text, _ = run_changed_input(inp, name, changes)
        return code == 0 and (warning in text if warning else "without a volume" not in text)

    def stops(changes, message):
        return stops_with(inp, name, changes, message)

    try:
        actual = {
            "missing volume, warning": WITHOUT % (1, "3") in egslst,
            "missing volumes, source correction, warning": runs(
                given("2", "16") + [(NO_SOURCE_CORRECTION, SOURCE_CORRECTION)], WITHOUT % (2, "0, 3")),
            "no volumes": stops([(BLOCK, "")], "The volumes of the regions of the phantom 'partition' are missing."),
            "no volume correction block, warning": runs([(ALL_BLOCKS, "")], WITHOUT % (3, "0, 2, 3")),
            "block, unused region": stops(given("0, 1"), UNUSED),
            "block, region outside": stops(given("0, 4"), OUTSIDE),
            "block, negative region": stops(given("0, -1"), NEGATIVE),
            "block, region twice": stops(given("2, 2"), TWICE),
            "block, not an integer": stops(given("0, 2.5"), "'2.5' in 'region numbers' is not an integer."),
            "block, negative volume": stops(given("0, 2", "40, -16"), "A volume must be 0 or more"),
            "file and block": runs(with_file([(3, 16)]), None),
            "file alone, in $EGS_HOME": runs(
                [(BLOCK, file_block([(0, 40), (2, 16), (3, 16)], directory="$EGS_HOME/egs_brachy"))], None),
            # in files that egs_brachy wrote for a region without a volume
            "file, negative volume, warning": runs(with_file([(3, -1)]), WITHOUT % (1, "3")),
            "file, unused region": stops(with_file([(0, 40), (1, 16)]), UNUSED),
            "file, region outside": stops(with_file([(0, 40), (4, 16)]), OUTSIDE),
            "file, region twice": stops(with_file([(2, 16), (2, 16)]), TWICE),
            "file, unknown phantom": stops(with_file([(0, 40)], "phantoms"), "there is no phantom with that name"),
        }
    finally:
        if os.path.exists(volcor):
            os.remove(volcor)

    expected = dict((k, True) for k in actual)

    return actual == expected, actual, expected
