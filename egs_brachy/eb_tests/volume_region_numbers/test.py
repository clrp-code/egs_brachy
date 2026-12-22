"""

Region numbers in the inputs that give the volumes of a phantom.

The phantom is a CD geometry whose regions are 0, 2 and 3. The volumes are
given in a 'phantom region volumes' block, or in a volume correction file. A
region number that is not one of the phantom or is given twice must stop the
simulation, as must a file for a phantom that does not exist. A region without
a volume gets no dose, and a warning.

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

UNUSED = "region 1 is a number that egs++ leaves unused in this phantom."
OUTSIDE = "region 4 is not in the phantom, whose regions are 0 to 3."
NEGATIVE = "region -1 is not in the phantom, whose regions are 0 to 3."
TWICE = "region 2 is given more than once."


def compare_results(egslst, inp_name):

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()
    name = inp_name + "_changed"
    volcor = name + "_volumes.volcor"

    def block_stops(numbers, message, volumes="40, 16"):
        return stops_with(inp, name, [(NUMBERS, "region numbers = %s\n" % numbers),
                                      (VOLUMES, "region volumes = %s\n" % volumes)], message)

    def with_file(records, phantom="partition"):
        """changes that add a volume correction file to the input"""
        with open(volcor, "w") as f:
            f.write("%d\n" % len(records) + "".join("%d %g 0\n" % r for r in records))
        path = "$EGS_HOME/egs_brachy/" + volcor
        return [(BLOCK, BLOCK + FILE_BLOCK % (phantom, path))]

    try:
        code, text, _ = run_changed_input(inp, name, with_file([(3, 16)]))
        actual = {
            "missing volume, warning": "The phantom 'partition' has 1 region(s) without a volume: 3\n" in egslst,
            "block, unused region": block_stops("0, 1", UNUSED),
            "block, region outside": block_stops("0, 4", OUTSIDE),
            "block, negative region": block_stops("0, -1", NEGATIVE),
            "block, region twice": block_stops("2, 2", TWICE),
            "block, negative volume": block_stops("0, 2", "A volume must be 0 or more", "40, -16"),
            "file, right": code == 0 and "without a volume" not in text,
            "file, unused region": stops_with(inp, name, with_file([(0, 40), (1, 16)]), UNUSED),
            "file, region outside": stops_with(inp, name, with_file([(0, 40), (4, 16)]), OUTSIDE),
            "file, region twice": stops_with(inp, name, with_file([(2, 16), (2, 16)]), TWICE),
            "file, unknown phantom": stops_with(inp, name, with_file([(0, 40)], "phantoms"),
                                                "there is no phantom with that name"),
        }
    finally:
        if os.path.exists(volcor):
            os.remove(volcor)

    expected = dict((k, True) for k in actual)

    return actual == expected, actual, expected
