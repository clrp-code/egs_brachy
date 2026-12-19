"""

A test of the start-up check of the muen data against the energies of the
source.

The tracklength estimator reads the mass energy absorption coefficient of the
medium at the energy of the photon, at every photon step and without a check
of the range of the data. The data of the library end at 1.5 MeV. With a
source of higher energies, the coefficient of a photon above 1.5 MeV would be
read from past the end of the data.

The source of the input has photons of 1.6 to 2 MeV: egs_brachy must stop
before the simulation starts and say what the two energies are and what to
change. The same input must run when the source stays within the data (1 to
1.5 MeV), and when the dose is scored from the energy deposited, which does
not use the muen data.

"""

EGSINP = "muen_energy_range.egsinp"

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'energies_reported': True,
    'fix_reported': True,
    'runs_within_the_data': True,
    'runs_with_energy_deposition': True,
}


def compare_results(egslst, inp_name):

    from eb_tests.utils import run_changed_input, runs_with

    with open(inp_name + '.egsinp') as f:
        inp = f.read()

    within = [("range = 1.6 2.0", "range = 1.0 1.5")]
    deposition = [
        ("score tracklength dose = yes", "score tracklength dose = no"),
        ("score energy deposition = no", "score energy deposition = yes"),
    ]

    # no tracklength dose file is written by this one
    code, text, _ = run_changed_input(inp, inp_name + "_edep", deposition)

    actual = {
        'finished': "Finished simulation" in egslst,
        'energies_reported': (
            "The source has energies up to 2 MeV and the muen data of AIR_TG43 end at 1.5 MeV" in egslst
        ),
        'fix_reported': "score energy deposition = yes" in egslst,
        'runs_within_the_data': runs_with(inp, inp_name + "_within", within, "Finished simulation"),
        'runs_with_energy_deposition': code == 0 and "Finished simulation" in text,
    }

    return actual == EXPECTED, actual, EXPECTED
