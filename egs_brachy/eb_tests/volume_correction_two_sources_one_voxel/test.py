"""

A test of the source volume correction for a voxel that holds two sources
whose total volume is larger than the bounding shape of the correction.  The
corrected volume and its uncertainty are compared with their expected values.

"""

import math

EGSINP = "vc_two_sources.egsinp"
TIME_LIMIT_S_PER_MHZ = 1 / 2993.# s / MHz

R_SOURCE = 0.2
R_BOUND = 0.21
DENSITY = 1E8

V_SOURCE = 4/3.*math.pi*R_SOURCE**3
V_BOUND = 4/3.*math.pi*R_BOUND**3
V_EXPECTED = 1 - 2*V_SOURCE

# each point lands in the voxel twice or not at all
P_IN = (R_SOURCE/R_BOUND)**3
UNC_EXPECTED = V_BOUND/V_EXPECTED*math.sqrt(4*P_IN*(1 - P_IN)/(DENSITY*V_BOUND))

expected = {"phantom_reg_7_vol": V_EXPECTED, "phantom_reg_7_unc": UNC_EXPECTED}
tolerance = {"phantom_reg_7_vol": 0.001, "phantom_reg_7_unc": 0.05}


def approx_equal(a, b, eps):
    # written so that a nan fails the comparison
    return a > 0 and b > 0 and abs(math.log(a) - math.log(b)) <= eps


def read_volcor(phant, inp_name):
    """Corrected volume and uncertainty of the regions listed in a volume
    correction file"""

    vols = {}
    with open("%s.%s.volcor" % (inp_name, phant)) as f:
        next(f)
        for line in f:
            reg, vol, unc = line.split()
            vols[int(reg)] = (float(vol), float(unc))
    return vols


def compare_results(egslst, inp_name):

    vol, unc = read_volcor("phantom", inp_name).get(7, (1., 0.))
    actual = {"phantom_reg_7_vol": vol, "phantom_reg_7_unc": unc}

    all_close = True
    for k, v in sorted(expected.items()):
        if not approx_equal(actual[k], v, tolerance[k]):
            print(("Comparison failed for %s: Actual=%E Expected=%E" % (k, actual[k], v)))
            all_close = False

    return all_close, actual, expected
