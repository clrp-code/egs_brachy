"""

A test of the check for unknown inputs, which stops the simulation by default.

The input has a misspelled input in a geometry (checked against the
description that the egs_spheres library provides), in an input block of
egs_brachy, as the title of a block and as the title of a shape block, an input
that is in the wrong block, and a geometry that is defined inside of an envelope,
which does not read it. egs_brachy must report these six, give the closest known
name or the block that the input is valid in, report nothing else, and stop before
the simulation starts.

"""
import re

EGSINP = "strict_input.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'stopped': True,
    'unknown': [
        "'Source ECUT' in 'scoring options' (valid in 'MC transport parameter')",
        "'radi' in 'geometry definition' > 'geometry' (phantom) (closest known name: 'radii')",
        "'split bremsstrahlung photons' in 'variance reduction' (closest known name: 'split brem photons')",
        "input block 'geometry' in 'geometry definition' > 'geometry' (phantom_w_source) (valid in 'geometry definition')",
        "input block 'sorce shape' in 'source definition' > 'source' (point_source)",
        "input block 'spectrum scorring' in 'scoring options' (closest known name: 'spectrum scoring')",
    ],
}


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'stopped': "Simulation stopped: the input file has 6 unknown input(s)" in egslst,
        'unknown': sorted(line.strip() for line in re.findall(r"^    (?:input block )?'.*' in '.*$", egslst, re.M)),
    }

    return actual == EXPECTED, actual, EXPECTED
