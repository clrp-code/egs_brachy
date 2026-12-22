"""

A union with priorities 1 3 2, which EGS_UnionGeometry in this version of egs++
applies in the wrong order, inside the geometry definition of an egs_glib
geometry. egs_brachy does not number the regions inside an egs_glib geometry,
but it must still find the union and stop.

"""

EGSINP = "glib_union_priorities.egsinp"
TIME_LIMIT_S_PER_MHZ = 2/2993. # s / MHz
EXPECTS_STOP = True

EXPECTED = {
    'finished': False,
    'union_named': True,
    'fix_given': True,
}


def compare_results(egslst, inp_name):
    actual = {
        'finished': "Finished simulation" in egslst,
        'union_named': "the union geometry 'inner_marker' in the egs_glib geometry 'marker'\nhas 'priorities' that egs++ in this version applies in the wrong order" in egslst,
        'fix_given': "List the geometries from highest to lowest priority in 'geometries' and remove\n'priorities'" in egslst,
    }
    return actual == EXPECTED, actual, EXPECTED
