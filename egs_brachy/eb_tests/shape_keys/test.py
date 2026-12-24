"""

The two input keys that a shape can be given with: 'library = egs_box_shape' and
the older 'type = box', and the same for a cylinder and a sphere.

The shape of the region discovery and of the source volume correction is given
with each of them in turn. The volume of the shape must be the expected one, the
superset of voxels must be used for the region discovery, and the doses, which
depend on the corrected volumes, must be the same with both keys.

egs_brachy and the auto envelope only looked at 'type': with 'library', the
volume of the shape was not found and the simulation stopped.

"""

import math
import os
import re

from eb_tests.utils import doses_of_changed_input

EGSINP = "shape_keys.egsinp"

BOX_LIBRARY = "library = egs_box_shape\n"
BOX_SIZE = "box size = 0.08 0.08 0.4\n"
SHAPES = {
    "box": (BOX_SIZE, 0.08*0.08*0.4),
    "cylinder": ("radius = 0.04\nheight = 0.4\n", math.pi*0.04**2*0.4),
    "sphere": ("radius = 0.21\n", 4/3.*math.pi*0.21**3),
}


def compare_results(egslst, inp_name):

    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), EGSINP)) as f:
        inp = f.read()

    actual, expected = {}, {}
    for shape, (size, volume) in SHAPES.items():
        doses = {}
        for key, value in (("type", shape), ("library", "egs_%s_shape" % shape)):
            code, text, doses[key] = doses_of_changed_input(
                inp, inp_name + "_changed", [(BOX_LIBRARY, "%s = %s\n" % (key, value)), (BOX_SIZE, size)])
            volumes = [float(v) for v in re.findall(r"Bounding shape volume\s*=\s*(\S+)", text)]
            name = "%s = %s" % (key, value)
            actual[name] = {
                "exit code": code,
                # printed by egs_brachy and by the auto envelope
                "volumes": len(volumes) == 2 and all(abs(v/volume - 1) < 1e-3 for v in volumes),
                "superset": "VolCor: superset region discovery (" in text,
            }
            expected[name] = {"exit code": 0, "volumes": True, "superset": True}
        actual["same doses, " + shape] = doses["type"] is not None and doses["type"] == doses["library"]
        expected["same doses, " + shape] = True

    return actual == expected, actual, expected
