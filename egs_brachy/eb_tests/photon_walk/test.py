"""

The photon walk: photons cross several voxels of a phantom in one step.

The walk scores the tracklength in each voxel on the way and takes the same
random numbers as the normal steps, one voxel at a time. Without electrons,
the two must give the same dose and uncertainty in each voxel, for the total
dose and for the primary and scatter doses.

The source is dense, is not in the middle of the phantom and covers several
voxels, whose sizes differ: a walk that misses the source, a boundary or a part
of the path changes the dose. The comparison is made for photons of 0.4 MeV in
water, and of 0.06 MeV in calcification, where fluorescent photons and
scattered ones of low energy are followed too, and with particle recycling, all
three in an rz phantom; then in an xyz phantom and in concentric spheres.

The walk cannot be used with all simulations. It must stop, and say why, with
two source locations, without the shape that tells where the source is, with
another type of phantom, with spheres that are not centered at the origin, with
a phantom of two media or with a relative density, with something else than the
source in the phantom, with a part of the source outside
the shape, also if it is diagonal to it (in the three types of phantom), and
when a spectrum is scored.

"""

import os
import re

from eb_tests.utils import doses_of_changed_input, stops_with

EGSINP = "photon_walk.egsinp"

MAX_DIFF = 1E-6 # relative, in each voxel
MIN_VOXELS = 2 # per walk, on average
MIN_WITH_DOSE = {"xyz": 300, "spheres": 9} # voxels, of 336 and 12
MIN_WITH_DOSE_RZ = 50 # of 98: 12 are in the source
KINDS = ("", ".pr", ".ss", ".ms", ".to")
NO_WALK = ("photon walk = yes", "photon walk = no")
RECYCLING = """    :start particle recycling:
        times to reuse recycled particles = 2
        rotate recycled particles = yes
    :stop particle recycling:
"""
SHAPE = re.compile(r":start volume correction:.*:stop volume correction:\n", re.S)
RZ_PHANTOM = """        library = egs_rz
        radii = 0.1 0.25 0.3 0.7 1 2 3
        z-planes = -3 -2 -1.2 -1 -0.6 -0.5 -0.2 0 0.1 0.3 0.5 1 1.1 2 3
"""
XYZ_PHANTOM = """        library = egs_ndgeometry
        type = EGS_XYZGeometry
        x-planes = -3 -1 -0.5 -0.3 0 0.2 0.45 1.1 3
        y-planes = -3 -0.7 -0.1 0.1 0.35 2 3
        z-planes = -3 -1.5 -0.5 0.1 0.3 1 2 3
"""
SPHERES = """        library = egs_spheres
        midpoint = 0 0 0
        radii = 0.05 0.2 0.25 0.5 0.6 0.9 1 1.3 1.7 2 2.5 3
"""
BOX_PHANTOM = """        library = egs_box
        box size = 6
"""
BOX_VOLUME = """    :start phantom region volumes:
        phantom name = phantom
        region numbers = 0
        region volumes = 216
    :stop phantom region volumes:
:stop volume correction:"""
CASES = {
    "water": [],
    "calcification": [("media = WATER_0.998\n        :stop", "media = CALCIFICATION_ICRU46\n        :stop"),
                      ("muen for media = WATER_0.998", "muen for media = CALCIFICATION_ICRU46"),
                      ("energy = 0.4\n", "energy = 0.06\n")],
    "recycling": [("ncase = 100000", "ncase = 30000"),
                  ("score scatter dose = yes", "score scatter dose = no"),
                  ("    photon walk = yes\n", "    photon walk = yes\n" + RECYCLING)],
    "xyz": [(RZ_PHANTOM, XYZ_PHANTOM)],
    "spheres": [(RZ_PHANTOM, SPHERES)],
}

WATER = "            media = WATER_0.998\n"
SPECTRUM = """    :start spectrum scoring:
        type = fluence in region
        particle type = photon
        minimum energy = 0
        maximum energy = 0.5
        number of bins = 5
        geometry = phantom
        scoring region = 1
        output format = csv
    :stop spectrum scoring:
"""
ONE_LOCATION = """        :start transformation:
            translation = 0 0 0
        :stop transformation:
"""
OTHER_GEOMETRY = """    :start geometry:
        name = other
        library = egs_spheres
        midpoint = 0 0 -2
        radii = 0.3
        :start media input:
            media = Ti10W90
        :stop media input:
    :stop geometry:

    :start geometry:
        name = phantom_w_source
"""

# found at the start, right after the line on the input, and not by a photon of the run
DIAGONAL_PART = "= Yes\n\nThis simulation cannot use 'photon walk = yes': a part of the source geometries"

EXPECTED = "the doses of the normal steps, and a stop for each simulation that cannot use the walk"


def refused(inp, name):
    """The simulations that did not stop with the reason."""

    without_shape = SHAPE.sub("", inp)
    diagonal = [("    :start geometry:\n        name = phantom_w_source\n", OTHER_GEOMETRY.replace("0 0 -2", "1.5 0 -2")),
                ("inscribed geometries = source", "inscribed geometries = source other"),
                ("source geometries = source\n", "source geometries = source other\n")]
    cases = {
        "diagonal": (inp, diagonal, DIAGONAL_PART),
        "diagonal_xyz": (inp, [(RZ_PHANTOM, XYZ_PHANTOM)] + diagonal, DIAGONAL_PART),
        "diagonal_spheres": (inp, [(RZ_PHANTOM, SPHERES)] + diagonal, DIAGONAL_PART),
        "two_locations": (inp, [(ONE_LOCATION, ONE_LOCATION + ONE_LOCATION.replace("0 0 0", "0 0 -1.8")),
                                ("score scatter dose = yes", "score scatter dose = no")],
                          "it needs one source location"),
        "no_shape": (without_shape, [], "it needs a source volume correction with a shape"),
        "box": (inp, [(RZ_PHANTOM, BOX_PHANTOM), (":stop volume correction:", BOX_VOLUME)],
                "it needs an rz, xyz or spherical phantom"),
        "off_center": (inp, [(RZ_PHANTOM, SPHERES.replace("midpoint = 0 0 0", "midpoint = 0 0.001 0"))],
                       "the center of a spherical phantom must be at the origin"),
        "other": (inp, [("    :start geometry:\n        name = phantom_w_source\n", OTHER_GEOMETRY),
                        ("inscribed geometries = source", "inscribed geometries = source other")],
                  "is not in 'source geometries'"),
        "two_media": (inp, [(RZ_PHANTOM, XYZ_PHANTOM),
                            (WATER, WATER.replace("0.998\n", "0.998 CALCIFICATION_ICRU46\n            set medium = 5 1\n"))],
                      "of one medium"),
        "density": (inp, [(RZ_PHANTOM, XYZ_PHANTOM), (WATER, WATER + "            set relative density = 5 1.1\n")],
                    "without density scaling"),
        "spectrum": (inp, [(":stop scoring options:", SPECTRUM + ":stop scoring options:")], "it scores a spectrum"),
    }
    return [c for c, (text, changes, reason) in cases.items()
            if not stops_with(text, name + "_" + c, changes, reason)]


def compare_results(egslst, inp_name):

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()

    actual = {}
    passed = True
    for case, changes in CASES.items():
        # scatter dose cannot be scored with recycling
        for kind in KINDS if case != "recycling" else KINDS[:1]:
            ext = ".phantom%s.3ddose" % kind
            runs = [doses_of_changed_input(inp, "%s_%s_%s" % (inp_name, case, name), changes + more, ext)
                    for name, more in (("walk", []), ("steps", [NO_WALK]))]
            if any(doses is None for _, _, doses in runs):
                return False, "a run failed:\n" + "\n".join(text[-1500:] for _, text, _ in runs), EXPECTED
            (_, text, walk), (_, _, steps) = runs

            diff = max(abs(a - b)/max(abs(a), abs(b)) if a != b else 0
                       for what in ("doses", "uncs") for a, b in zip(walk[what], steps[what]))
            with_dose = sum(d > 0 for d in steps["doses"])
            walks, voxels = map(int, re.search(r"Photon walks \(in this job\): (\d+), voxels: (\d+)", text).groups())
            actual[case + (kind or " total")] = {"largest difference": diff, "voxels with dose": with_dose,
                                                 "voxels per walk": voxels/max(walks, 1)}
            passed = (passed and diff < MAX_DIFF and with_dose >= MIN_WITH_DOSE.get(case, MIN_WITH_DOSE_RZ) and walks > 0
                      and voxels >= MIN_VOXELS*walks)

    actual["did not stop"] = refused(inp, inp_name)
    return passed and not actual["did not stop"], actual, EXPECTED
