"""

A test of the conversion to absolute dose for a permanent implant, and of the
inputs that must stop the simulation.

The source model has no 'source data' block, so the air kerma per history and
the half-life are given in the 'absolute dose' block. The factor applied to
the doses must be (S_K / s_K) * tau, with S_K = 0.5 U, s_K = 5.0E-14 Gy cm^2
and tau the mean life for a half-life of 60 d.

Each of the other inputs is this one with a few changes. Those of MUST_STOP
must stop before any history is run, with a message that names what is missing
or inconsistent. Those of MUST_RUN must run.

Several of them use a source model of the library (OncoSeed 6711), whose
air kerma per history holds for the spectrum I125_NCRP_line.spectrum. The
spectrum of the simulation source must have the contents of that file,
whatever its name is, and must be the spectrum that is sampled.

"""

import json
import math
import os
import shutil
import tempfile

from eb_tests.utils import runs_with, stops_with, values_close

EGSINP = "absolute_dose_permanent.egsinp"

FACTOR = 0.5*0.01/5.0E-14*(60*24/math.log(2))

BLOCK_END = "    :stop absolute dose:"
KERMA = "        air kerma per history = 5.0E-14\n"
HALF_LIFE = "        half-life = 60 d\n"
SPECTRUM = "spectrum file = $EGS_HOME/egs_brachy/lib/spectra/I125_TG43.spectrum"
SPECTRUM_TYPE = "type = tabulated spectrum"
LIBRARY_6711 = "lib/geometry/sources/I125_LDR/OncoSeed_6711/"
TEST_6702 = "eb_tests/test_geoms/6702/"

# the library model in place of the test model, without the values of the block
USE_6711 = [
    (TEST_6702 + "6702.geom", LIBRARY_6711 + "OncoSeed_6711.geom"),
    (TEST_6702 + "6702.shape", LIBRARY_6711 + "OncoSeed_6711.shape"),
    (TEST_6702 + "boundary.shape", LIBRARY_6711 + "boundary.shape"),
    (KERMA, ""),
    (HALF_LIFE, ""),
]

# a second source geometry, far from the phantom, with or without a 'source
# data' block. It is placed in the simulation geometry, since egs_brachy stops
# for a source geometry that is not.
SECOND_GEOMETRY = """    :start geometry:
        library = egs_spheres
        name = other_source
        midpoint = 0 0 10
        radii = 0.01
        %s
        :start media input:
            media = WATER_0.998
        :stop media input:
    :stop geometry:

    :start geometry:
        library = egs_gunion
        name = with_other_source
        geometries = phantom_w_source other_source
    :stop geometry:

    source geometries = seed other_source"""


def second_geometry(block):
    """the changes to the input that add the second source geometry"""
    return [
        ("    source geometries = seed", SECOND_GEOMETRY % block),
        ("simulation geometry = phantom_w_source", "simulation geometry = with_other_source"),
    ]


def inside(name, geometry):
    """input for a transformed geometry with the geometry defined inside it"""
    return """    :start geometry:
        library = egs_gtransformed
        name = %s
        :start transformation:
            translation = 0 0 0
        :stop transformation:
%s    :stop geometry:
""" % (name, geometry)


def second_geometry_inside(block):
    """the changes of second_geometry, with the second source geometry defined
    inside a transformed geometry"""
    second = SECOND_GEOMETRY % block
    start = second.index("    :start geometry:")
    end = second.index("    :stop geometry:\n") + len("    :stop geometry:\n")
    changed = (second[:start] + inside("wrapped", second[start:end]) + second[end:]).replace(
        "geometries = phantom_w_source other_source", "geometries = phantom_w_source wrapped")
    return [("    source geometries = seed", changed)] + second_geometry(block)[1:]


def second_geometry_in_lattice(block):
    """the changes of second_geometry, with the second source geometry defined
    inside the 'subgeometry' block of a lattice"""
    second = SECOND_GEOMETRY % block
    start = second.index("    :start geometry:")
    end = second.index("    :stop geometry:\n") + len("    :stop geometry:\n")
    lattice = """    :start geometry:
        library = egs_spheres
        name = around_lattice
        midpoint = 0 0 10
        radii = 1
        :start media input:
            media = WATER_0.998
        :stop media input:
    :stop geometry:

    :start geometry:
        library = egs_lattice
        name = lattice
        base geometry = around_lattice
        :start subgeometry:
%s        :stop subgeometry:
        subgeometry index = 0
        spacing = 0.5
    :stop geometry:
""" % second[start:end]
    changed = (second[:start] + lattice + second[end:]).replace(
        "geometries = phantom_w_source other_source", "geometries = phantom_w_source lattice")
    return [("    source geometries = seed", changed)] + second_geometry(block)[1:]


# a source with its own block, and a part of it that is defined inside it and
# is also listed
SOURCE_WITH_PART = """    :start geometry:
        library = egs_gtransformed
        name = seed
        :start transformation:
            translation = 0 0 0
        :stop transformation:
        :start source data:
            nuclide = I-125
            air kerma per history = 4.0E-14
            air kerma spectrum = I125_NCRP_line.spectrum
        :stop source data:
        :start geometry:
            library = egs_glib
            name = part_of_seed
            include file = $EGS_HOME/egs_brachy/%s
        :stop geometry:
    :stop geometry:
""" % (TEST_6702 + "6702.geom")

SEED_6702 = """    :start geometry:
        library = egs_glib
        name = seed
        include file = $EGS_HOME/egs_brachy/%s
    :stop geometry:
""" % (TEST_6702 + "6702.geom")

SEED = """    :start geometry:
        library = egs_glib
        name = seed
        include file = $EGS_HOME/egs_brachy/%s
    :stop geometry:
""" % (LIBRARY_6711 + "OncoSeed_6711.geom")

OTHER_BLOCK = """:start source data:
            nuclide = I-125
            air kerma per history = 4.0E-14
            air kerma spectrum = I125_NCRP_line.spectrum
        :stop source data:"""


def must_stop(spectra):
    """name: (changes to the input as (old, new), text that the message must have)"""

    ncrp = "spectrum file = $EGS_HOME/egs_brachy/lib/spectra/I125_NCRP_line.spectrum"
    return {
        'source model without source data': (
            [(KERMA, "")],
            "no air kerma per history was found"),
        'no half-life and no nuclide': (
            [(HALF_LIFE, "")],
            "no half-life was found"),
        'spectrum is not that of the source model': (
            USE_6711,
            "which does not have the same contents"),
        'another spectrum in a file with the same name': (
            USE_6711 + [(SPECTRUM, "spectrum file = " + spectra['same name'])],
            "which does not have the same contents"),
        'spectrum file that is not sampled': (
            USE_6711 + [(SPECTRUM, ncrp + "\n            energy = 0.028"),
                        (SPECTRUM_TYPE, "type = monoenergetic")],
            "has a spectrum of type 'monoenergetic'"),
        'source geometry without source data beside one with it': (
            USE_6711 + [(SPECTRUM, ncrp)] + second_geometry(""),
            "'other_source' has none"),
        'source geometries with different source data': (
            USE_6711 + [(SPECTRUM, ncrp)] + second_geometry(OTHER_BLOCK),
            "have different 'source data' blocks"),
        'different source data, one source inside another geometry': (
            USE_6711 + [(SPECTRUM, ncrp)] + second_geometry_inside(OTHER_BLOCK),
            "have different 'source data' blocks"),
        'different source data, one source inside a lattice': (
            USE_6711 + [(SPECTRUM, ncrp)] + second_geometry_in_lattice(OTHER_BLOCK),
            "have different 'source data' blocks"),
        'air kerma per history that is not a number': (
            USE_6711 + [(SPECTRUM, ncrp),
                        (BLOCK_END, "        air kerma per history = invalid\n" + BLOCK_END)],
            "'air kerma per history' is a positive number"),
        'air kerma per history that is not finite': (
            [("air kerma per history = 5.0E-14", "air kerma per history = nan")],
            "'air kerma per history' is a positive number"),
        'air kerma strength that is not finite': (
            [("air kerma strength = 0.5", "air kerma strength = inf")],
            "the 'air kerma strength' input is required and is a positive number"),
        'half-life that is not finite': (
            [("half-life = 60 d", "half-life = nan d")],
            "'half-life' is a positive number"),
        'treatment time that is not finite': (
            [("treatment time = permanent", "treatment time = nan d")],
            "'treatment time' is one of"),
        'factor that is not finite': (
            [("air kerma strength = 0.5", "air kerma strength = 1e300"),
             ("air kerma per history = 5.0E-14", "air kerma per history = 1e-300")],
            "which is not a positive number"),
        'dose scaling factor as well': (
            [(BLOCK_END, BLOCK_END + "\n    dose scaling factor = 2")],
            "both 'dose scaling factor' and an 'absolute dose' block"),
        'scatter dose': (
            [(BLOCK_END, BLOCK_END + "\n    score scatter dose = yes")],
            "cannot be converted to absolute dose"),
        'no air kerma strength': (
            [("        air kerma strength = 0.5\n", "")],
            "the 'air kerma strength' input is required"),
        'no treatment time': (
            [("        treatment time = permanent\n", "")],
            "the 'treatment time' input is required"),
        'treatment time with an unknown unit': (
            [("treatment time = permanent", "treatment time = 30 days")],
            "'treatment time' is one of"),
        'dwell times in normal mode': (
            [("treatment time = permanent", "treatment time = dwell times")],
            "is for the superposition run mode"),
    }


def must_run(spectra):
    """name: (changes to the input as (old, new), text that the log must have)"""

    ncrp = "spectrum file = $EGS_HOME/egs_brachy/lib/spectra/I125_NCRP_line.spectrum"
    return {
        'library model with its spectrum': (
            USE_6711 + [(SPECTRUM, ncrp)],
            "from the 'source data' block of geometry 'seed'"),
        'same spectrum in a file with another name': (
            USE_6711 + [(SPECTRUM, "spectrum file = " + spectra['other name'])],
            "from the 'source data' block of geometry 'seed'"),
        'library model inside another geometry': (
            USE_6711 + [(SPECTRUM, ncrp),
                        (SEED, inside("moved_seed", SEED)),
                        ("inscribed geometry name = seed", "inscribed geometry name = moved_seed")],
            "from the 'source data' block of geometry 'seed'"),
        'part of a source listed as well': (
            [(KERMA, ""), (HALF_LIFE, ""), (SPECTRUM, ncrp),
             (SEED_6702, SOURCE_WITH_PART),
             ("    source geometries = seed", "    source geometries = seed part_of_seed")],
            "from the 'source data' block of geometry 'seed'"),
        'own values with source geometries that differ': (
            USE_6711[:3] + second_geometry(OTHER_BLOCK),
            "from the 'air kerma per history' input"),
    }


EXPECTED = {
    'factor': FACTOR,
    'treatment': 'permanent',
    'air-kerma strength per history from': "'air kerma per history' input",
    'half-life from': "'half-life' input",
    'unit': 'Gy',
    'stopped with the right message': dict((name, True) for name in must_stop({'same name': ''})),
    'ran': dict((name, True) for name in must_run({'other name': ''})),
}


def make_spectra(directory):
    """Two files: the library spectrum under another name, and another spectrum
    under the name of the library spectrum"""

    library = os.path.join(os.environ['EGS_HOME'], 'egs_brachy', 'lib', 'spectra', 'I125_NCRP_line.spectrum')
    with open(library) as f:
        lines = f.readlines()

    other_name = os.path.join(directory, 'copy.spectrum')
    with open(other_name, 'w') as f:
        f.writelines(["A copy with another title\n"] + lines[1:])

    # the last line with half of its probability
    energy, probability = lines[-1].replace(',', ' ').split()
    same_name = os.path.join(directory, 'I125_NCRP_line.spectrum')
    with open(same_name, 'w') as f:
        f.writelines(lines[:-1] + ["%s, %.6g\n" % (energy, float(probability)/2)])

    return {'other name': other_name, 'same name': same_name}


def compare_results(egslst, inp_name):

    with open(inp_name + '.phantom.json') as f:
        conversion = json.load(f)['simulation']['absolute dose']

    with open(inp_name + '.egsinp') as f:
        inp = f.read()

    actual = dict((key, conversion[key]) for key in EXPECTED if key in conversion)

    directory = tempfile.mkdtemp()
    try:
        spectra = make_spectra(directory)
        actual['stopped with the right message'] = dict(
            (name, stops_with(inp, '%s_stop_%d' % (inp_name, i), changes, message))
            for i, (name, (changes, message)) in enumerate(sorted(must_stop(spectra).items())))
        actual['ran'] = dict(
            (name, runs_with(inp, '%s_run_%d' % (inp_name, i), changes, message))
            for i, (name, (changes, message)) in enumerate(sorted(must_run(spectra).items())))
    finally:
        shutil.rmtree(directory)

    passed = True
    for key, expected in EXPECTED.items():
        if isinstance(expected, float):
            ok = values_close(expected, actual[key], 1e-6)
        else:
            ok = actual[key] == expected
        if not ok:
            print("%s: actual = %s, expected = %s" % (key, actual[key], expected))
            passed = False

    return passed, actual, EXPECTED
