"""

A test of a source volume correction and an extra volume correction using
voxel rays acting on the same voxel.  The source's share of the voxel must be
removed once: it must neither be lost when the extra correction is applied, nor removed a second
time for the part of the source inside the extra bounding shape.

"""

import math

EGSINP = "vc_source_rays.egsinp"
TIME_LIMIT_S_PER_MHZ = 1 / 2993.# s / MHz

SOURCE_EIGHTH = 4/3.*math.pi*0.3**3/8
BLOCK = 0.4**3

expected_volumes = dict(("phantom_reg_%d" % reg, 1 - SOURCE_EIGHTH) for reg in range(7))
expected_volumes["phantom_reg_7"] = 1 - SOURCE_EIGHTH - BLOCK

# The rays resolve the block to about 0.2% of the voxel volume with the default
# 8 rays per voxel edge. Losing the source's share, or removing it twice,
# changes the volume of region 7 by 1.4%.
tolerances = dict((k, 0.001) for k in expected_volumes)
tolerances["phantom_reg_7"] = 0.005


def approx_equal(a, b, eps):
    same_sign = a*b >= 0
    return same_sign and abs(math.log(a) - math.log(b)) <= eps


def read_volcor(phant, inp_name):
    """Corrected volumes of the regions listed in a volume correction file"""

    vols = {}
    with open("%s.%s.volcor" % (inp_name, phant)) as f:
        next(f)
        for line in f:
            reg, vol, unc = line.split()
            vols[int(reg)] = float(vol)
    return vols


def compare_results(egslst, inp_name):

    vols = read_volcor("phantom", inp_name)
    actual = dict(("phantom_reg_%d" % reg, vols.get(reg, 1.)) for reg in range(8))

    all_close = True
    for k, v in sorted(expected_volumes.items()):
        if not approx_equal(v, actual[k], tolerances[k]):
            print(("Vol comparison failed for %s: Actual=%E Expected=%E" % (k, actual[k], v)))
            all_close = False

    return all_close, actual, expected_volumes
