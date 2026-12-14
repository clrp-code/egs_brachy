"""

A test of the start-up check of the source cutoffs against the production
thresholds AE and AP.

The media definition of the input gives no AE or AP, so they default to
`Global ECUT` (1.512 MeV) and `Global PCUT` (0.005 MeV). `Source ECUT` (0.512
MeV) and `Source PCUT` (0.001 MeV) are both lower. Electrons in the source
would be transported below the start of the cross section data, which hangs
the run or stops it on negative step errors, and photons would be transported
on cross sections read from outside the data.

egs_brachy must stop before the simulation starts and report both cutoffs,
with the values to use to fix the input.

The same geometry with AE and AP set explicitly is the flu_cutoff test, which
must run.

"""

EGSINP = "source_cutoff_below_threshold.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'ecut_reported': True,
    'ecut_fix': True,
    'pcut_reported': True,
    'pcut_fix': True,
    'stopped': True,
}


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'ecut_reported': "Source ECUT is below the electron production threshold AE" in egslst,
        'ecut_fix': "set `ae` in the media definition to 0.512 or lower" in egslst,
        'pcut_reported': "Source PCUT is below the photon production threshold AP" in egslst,
        'pcut_fix': "set `ap` in the media definition to 0.001 or lower" in egslst,
        'stopped': "Simulation stopped: a source cutoff is below a production threshold" in egslst,
    }

    return actual == EXPECTED, actual, EXPECTED
