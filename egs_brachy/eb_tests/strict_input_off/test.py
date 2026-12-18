"""

A test of the check for unknown inputs with 'strict input = no'.

The input has one unknown input, which egs_brachy must report, and the simulation
must still finish. Its other inputs are valid but easy to take for unknown ones, and
must not be reported: region discovery with a Sobol sequence and with ranmar, the
older name of the base geometry of a dynamic geometry ('my geometry'), and
geometries that are defined inside of another geometry.

"""
import re

EGSINP = "strict_input_off.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The unknown input is reported with a warning: the test suite passes the error
# output to compare_results along with the standard output.
CHECKS_WARNINGS = True

EXPECTED = {
    'finished': True,
    'stopped': False,
    'unknown': [
        "'split bremsstrahlung photons' in 'variance reduction' (closest known name: 'split brem photons')",
    ],
}


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'stopped': "Simulation stopped" in egslst,
        'unknown': sorted(line.strip() for line in re.findall(r"^    (?:input block )?'.*' in '.*$", egslst, re.M)),
    }

    return actual == EXPECTED, actual, EXPECTED
