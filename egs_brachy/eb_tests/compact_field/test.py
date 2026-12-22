"""

A phantom with magnetic field scaling in a CD geometry with 'new indexing
style = 1'. With that indexing style, egs++ in this version gives the first
voxel of the phantom the field scaling of another region, 1 instead of 1.25,
so the simulation must stop.

"""

EGSINP = "compact_field.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz

# The simulation is expected to stop with an error: the test suite passes the
# error output to compare_results along with the standard output.
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'geometry_named': True,
    'field_given': True,
    'fix_given': True,
}


def compare_results(egslst, inp_name):

    actual = {
        'finished': "Finished simulation" in egslst,
        'geometry_named': "the geometry 'partition' uses 'new indexing style'" in egslst,
        'field_given': "gives its region 1 the magnetic field scaling 1\nof another region, instead of 1.25" in egslst,
        'fix_given': "Remove 'new indexing style'" in egslst,
    }

    return actual == EXPECTED, actual, EXPECTED
