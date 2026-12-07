"""

A test of the egs_brachy voxel ray volume correction ('method = voxel rays').

Two nested rectilinear phantoms are partly covered by a spherical source, a
thin slab and a ball that sticks out of the inner phantom (see vr.egsinp). The
corrected volume of every voxel is compared with its analytical value, using
the uncertainty egs_brachy reports for it.

"""

import math

EGSINP = "vr.egsinp"
TIME_LIMIT_S_PER_MHZ = 1 / 2993.# s / MHz

BALL_R = 0.45
BALL_C = (1.03, 0.07, -0.04)
SOURCE_R = 0.1
SLAB_HALF_WIDTH = 0.6
SLAB_Z = (0.70, 0.72)

# (lowest plane, voxel size, voxels per side)
PHANTOMS = {
    "outer": (-2., 0.5, 8),
    "inner": (-1., 0.2, 10),
}

# a voxel covered by more than this fraction has its volume set to zero
COVERED_THRESHOLD = 0.999

# accuracy of the numerical integration in ball_fraction
NUMERICAL_TOL = 2E-4

# a voxel covered by less than this fraction may be left uncorrected
MISSED_TOL = 1E-3

# uncertainty on the covered fraction of a voxel close to fully covered
COVERED_SIGMA = 5E-4

MAX_SIGMAS = 5
MAX_RMS_SIGMAS = 1.5


def ball_fraction(lo, size):
    """Fraction of the voxel with lowest corner lo that the ball covers, by
    integrating the length of the ball along z over the x-y face"""

    cx, cy, cz = BALL_C
    for c, l in zip(BALL_C, lo):
        if l > c + BALL_R or l + size < c - BALL_R:
            return 0.

    n = 80
    total = 0.
    for ix in range(n):
        x = lo[0] + (ix + 0.5)*size/n - cx
        for iy in range(n):
            y = lo[1] + (iy + 0.5)*size/n - cy
            h2 = BALL_R**2 - x*x - y*y
            if h2 <= 0:
                continue
            h = math.sqrt(h2)
            total += max(0., min(lo[2] + size, cz + h) - max(lo[2], cz - h))
    return total/(n*n*size)


def expected_fractions(phant):
    """Covered fraction of every voxel of a phantom, by region number"""

    start, size, n = PHANTOMS[phant]
    fracs = {}
    for k in range(n):
        for j in range(n):
            for i in range(n):
                lo = (start + i*size, start + j*size, start + k*size)
                hi = tuple(l + size for l in lo)
                frac = ball_fraction(lo, size)

                if phant == "outer":
                    # the part of outer that inner occupies
                    if all(l >= -1 - 1E-9 and h <= 1 + 1E-9 for l, h in zip(lo, hi)):
                        frac = 1.
                else:
                    # source: an eighth of it in each voxel around the origin
                    if all(abs(l) < 1E-9 or abs(h) < 1E-9 for l, h in zip(lo, hi)):
                        frac += 4/3.*math.pi*SOURCE_R**3/8/size**3
                    # slab
                    in_xy = all(l >= -SLAB_HALF_WIDTH - 1E-9 and h <= SLAB_HALF_WIDTH + 1E-9
                                for l, h in zip(lo[:2], hi[:2]))
                    if in_xy and lo[2] <= SLAB_Z[0] and hi[2] >= SLAB_Z[1]:
                        frac += (SLAB_Z[1] - SLAB_Z[0])/size

                fracs[i + n*(j + n*k)] = frac
    return fracs


def read_volcor(phant, inp_name):
    """Corrected volume and relative uncertainty of the regions listed in a
    volume correction file"""

    vols = {}
    with open("%s.%s.volcor" % (inp_name, phant)) as f:
        next(f)
        for line in f:
            reg, vol, unc = line.split()
            vols[int(reg)] = (float(vol), float(unc))
    return vols


def compare_results(egslst, inp_name):

    all_ok = True
    actual = {}
    expected = {}

    for phant in sorted(PHANTOMS):

        vox_vol = PHANTOMS[phant][1]**3
        vols = read_volcor(phant, inp_name)

        n_partial = 0
        sum_pull2 = 0
        covered_actual = 0
        covered_expected = 0

        for reg, frac in sorted(expected_fractions(phant).items()):

            vol, rel_unc = vols.get(reg, (vox_vol, 0))
            frac_actual = 1 - vol/vox_vol
            sigma = rel_unc*vol/vox_vol
            covered_actual += frac_actual*vox_vol
            covered_expected += frac*vox_vol

            err = abs(frac_actual - frac)
            within_unc = err <= MAX_SIGMAS*sigma + NUMERICAL_TOL

            if frac <= MISSED_TOL and vol == vox_vol:
                # not covered, or so little that it may go unnoticed
                ok = True
            elif vol == 0:
                # treated as fully covered
                ok = frac >= COVERED_THRESHOLD - MAX_SIGMAS*COVERED_SIGMA
            else:
                ok = within_unc and sigma > 0 and frac < COVERED_THRESHOLD + MAX_SIGMAS*sigma
                if sigma > 0:
                    n_partial += 1
                    sum_pull2 += (max(0, err - NUMERICAL_TOL)/sigma)**2

            if not ok:
                print("Volume comparison failed for %s region %d: covered fraction "
                      "Actual=%.5f +/- %.5f Expected=%.5f" % (phant, reg, frac_actual, sigma, frac))
                all_ok = False

        rms_pull = math.sqrt(sum_pull2/n_partial) if n_partial else float("inf")
        if rms_pull > MAX_RMS_SIGMAS:
            print("Reported uncertainties too small for %s: rms error is %.2f sigma" % (phant, rms_pull))
            all_ok = False

        actual["%s covered volume" % phant] = "%.4f" % covered_actual
        expected["%s covered volume" % phant] = "%.4f" % covered_expected
        actual["%s rms error / sigma" % phant] = "%.2f" % rms_pull
        expected["%s rms error / sigma" % phant] = "<= %.1f" % MAX_RMS_SIGMAS

    return all_ok, actual, expected
