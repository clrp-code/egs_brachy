"""
Smoke tests of the library: every example input, source model, phantom, eye
plaque, spectrum, transport parameter file and file of source positions must
load and run a few histories to the end. No dose is compared with a reference;
these tests catch files that no longer load, paths that no longer exist and
inputs that the checker of unknown inputs rejects.
"""

import glob
import os
import re

import pytest

from eb_tests.utils import read3ddose

SUITE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIB_DIR = os.path.join(SUITE_DIR, "lib")
SOURCES_DIR = os.path.join(LIB_DIR, "geometry", "sources")

N_HISTORIES = 1000

NCASE_RE = re.compile(r"^(\s*ncase\s*=\s*)\S+", re.M)


def relative(path):
    return os.path.relpath(path, LIB_DIR).replace(os.sep, "/")


def last_lines(text, n):
    return "\n".join(text.splitlines()[-n:])


def run_text(sandbox, text, tmp_path, name="eb_test_run", args=()):
    """Run egs_brachy on the input text and check that it ran to the end"""
    egsinp = os.path.join(str(tmp_path), "input.egsinp")
    with open(egsinp, "w") as f:
        f.write(text)
    code, out, err = sandbox.run(egsinp, name=name, args=args)
    assert "layer ignored" not in (out + err), "A geometry or shape layer was ignored in " + name
    assert code == 0 and "Finished simulation" in out, (
        "The simulation did not finish (exit code %s).\n"
        "--- end of the output ---\n%s\n--- end of the error output ---\n%s"
        % (code, last_lines(out, 15), last_lines(err, 15)))
    return out


# --- examples -------------------------------------------------------------

EXAMPLES_DIR = os.path.join(LIB_DIR, "examples")

EXAMPLES = sorted(
    glob.glob(os.path.join(EXAMPLES_DIR, "*.egsinp"))
    + glob.glob(os.path.join(LIB_DIR, "geometry", "eye_plaques", "*", "*.egsinp"))
)

# examples that need command line arguments, as their header says
EXAMPLE_ARGS = {
    "ex_prostate_permanent_implant_pegs4": ["-p", "brachy_xcom_1.5MeV"],
}

# examples that use a file written by another example, which is run first
EXAMPLE_NEEDS = {
    "ex_hdr_source_with_applicator": "ex_hdr_source_with_applicator_create_volume_correction",
}


# examples whose volume corrections take minutes whatever the number of
# histories: left out of quick runs (-m "not slow")
SLOW_EXAMPLES = {
    "ex_hdr_source_with_applicator",
    "ex_hdr_source_with_applicator_create_volume_correction",
    "ex_PeppaBreastHDR192Ir",
}


def example_name(egsinp):
    return os.path.basename(egsinp)[:-len(".egsinp")]


def example_params():
    return [
        pytest.param(e, id=relative(e), marks=[pytest.mark.slow] if example_name(e) in SLOW_EXAMPLES else [])
        for e in EXAMPLES
    ]


def run_example(sandbox, tmp_path, egsinp):
    """Run an example under its own name, with fewer histories"""
    name = example_name(egsinp)
    with open(egsinp) as f:
        text = f.read()
    text, n = NCASE_RE.subn(r"\g<1>%d" % N_HISTORIES, text)
    assert n == 1, "expected one ncase input in %s" % egsinp
    if "phsp output directory" in text:
        # the example writes a phase space file in lib/phsp
        sandbox.own_copy("phsp")
    run_text(sandbox, text, tmp_path, name=name, args=EXAMPLE_ARGS.get(name, ()))


@pytest.mark.parametrize("egsinp", example_params())
def test_example_runs(egsinp, sandbox, tmp_path):
    needs = EXAMPLE_NEEDS.get(example_name(egsinp))
    if needs:
        run_example(sandbox, tmp_path, os.path.join(EXAMPLES_DIR, needs + ".egsinp"))
    run_example(sandbox, tmp_path, egsinp)


# --- source models ----------------------------------------------------------

# spectrum for the source files that have no source data block
SPECTRUM_OF_DIRECTORY = {
    "Co60_HDR": "bareco60_line.spectrum",
    "Cs131_LDR": "Cs131_NNDC_2.6_line.spectrum",
    "Cs137_LDR": "Cs137_NNDC_2.6_line.spectrum",
    "I125_LDR": "I125_NCRP_line.spectrum",
    "Ir192_HDR": "Ir192_NNDC_2.6_line.spectrum",
    "Ir192_LDR": "Ir192_NNDC_2.6_line.spectrum",
    "Ir192_PDR": "Ir192_NNDC_2.6_line.spectrum",
    "Pd103_LDR": "Pd103_NNDC_2.6_line.spectrum",
    "Yb169_HDR": "Yb169_NNDC_2.6_line.spectrum",
    # not nuclides: any spectrum will do to check that the files load
    "point_source": "I125_NCRP_line.spectrum",
    "xray": "I125_NCRP_line.spectrum",
}

SOURCE_INPUT = """
:start run control:
    ncase = {ncase}
:stop run control:

:start run mode:
    run mode = normal
:stop run mode:

:start media definition:
    AE = 0.512
    UE = 2.012
    AP = 0.001
    UP = 1.500
    material data file = $EGS_HOME/egs_brachy/lib/media/material.dat
:stop media definition:

:start geometry definition:
    :start geometry:
        name = smoke_box
        library = egs_glib
        include file = $EGS_HOME/egs_brachy/lib/geometry/phantoms/30cmx30cmx30cm_box_xyz_water.geom
    :stop geometry:
    :start geometry:
        name = smoke_phantom
        library = egs_glib
        include file = $EGS_HOME/egs_brachy/lib/geometry/phantoms/10.0cmx10.0cmx10.0cm_2mm_xyz_water.geom
    :stop geometry:
    :start geometry:
        name = smoke_source
        library = egs_glib
        include file = $EGS_HOME/egs_brachy/lib/{geom}
    :stop geometry:
    :start geometry:
        name = smoke_phantom_with_source
        library = egs_genvelope
        base geometry = smoke_phantom
        inscribed geometries = smoke_source
    :stop geometry:
    :start geometry:
        name = smoke_final
        library = egs_genvelope
        base geometry = smoke_box
        inscribed geometries = smoke_phantom_with_source
    :stop geometry:
    source geometries = smoke_source
    phantom geometries = smoke_phantom
    simulation geometry = smoke_final
:stop geometry definition:

:start volume correction:
    :start source volume correction:
        correction type = correct
        density of random points (cm^-3) = 1E6
        include file = $EGS_HOME/egs_brachy/lib/{boundary}
    :stop source volume correction:
:stop volume correction:

:start source definition:
    :start source:
        library = egs_isotropic_source
        name = the_source
        charge = 0
        include file = $EGS_HOME/egs_brachy/lib/{shape}
        :start spectrum:
            type = tabulated spectrum
            spectrum file = $EGS_HOME/egs_brachy/lib/spectra/{spectrum}
        :stop spectrum:
    :stop source:
    :start transformations:
        include file = $EGS_HOME/egs_brachy/lib/geometry/transformations/single_seed_at_origin
    :stop transformations:
    simulation source = the_source
:stop source definition:

:start scoring options:
    muen file = $EGS_HOME/egs_brachy/lib/muen/materials_1500keV.muendat
    muen for media = WATER_0.998
:stop scoring options:

# the source is compared with itself after rotations about its axis
:start variance reduction:
    :start particle recycling:
        times to reuse recycled particles = 2
        allow asymmetric source = yes
    :stop particle recycling:
:stop variance reduction:

include file = $EGS_HOME/egs_brachy/lib/transport/{transport}
"""

SOURCE_GEOMS = sorted(glob.glob(os.path.join(SOURCES_DIR, "*", "*", "*.geom")))

# the start of the names of the source models that are not symmetric about
# their axis: a simulation with particle recycling stops, unless it is allowed
ASYMMETRIC_SOURCES = ("CivaString_", "CivaThin_")


def shape_of(geom):
    """The shape file of a source file: the one of the same name, else the
    only one of the directory besides boundary.shape"""
    directory = os.path.dirname(geom)
    same_name = geom[:-len(".geom")] + ".shape"
    if os.path.exists(same_name):
        return same_name
    others = [s for s in glob.glob(os.path.join(directory, "*.shape")) if os.path.basename(s) != "boundary.shape"]
    assert len(others) == 1, "cannot tell which shape file goes with %s: %s" % (geom, others)
    return others[0]


def spectrum_of(geom):
    with open(geom) as f:
        found = re.search(r"^\s*air kerma spectrum\s*=\s*(\S+)", f.read(), re.M)
    if found:
        return found.group(1)
    return SPECTRUM_OF_DIRECTORY[os.path.basename(os.path.dirname(os.path.dirname(geom)))]


@pytest.mark.parametrize("geom", [pytest.param(g, id=relative(g)) for g in SOURCE_GEOMS])
def test_source_model_runs(geom, sandbox, tmp_path):
    nuclide_dir = os.path.basename(os.path.dirname(os.path.dirname(geom)))
    text = SOURCE_INPUT.format(
        ncase=N_HISTORIES,
        geom=relative(geom),
        boundary=relative(os.path.join(os.path.dirname(geom), "boundary.shape")),
        shape=relative(shape_of(geom)),
        spectrum=spectrum_of(geom),
        transport="high_energy_default" if nuclide_dir == "Co60_HDR" else "low_energy_default",
    )
    out = run_text(sandbox, text, tmp_path)
    dose = read3ddose("eb_test_run.smoke_phantom.3ddose")
    assert max(dose["doses"]) > 0, "no dose was scored outside of the source"

    symmetric = re.search(r"Source symmetric about its axis += (\w+)", out)
    model = os.path.basename(os.path.dirname(geom))
    assert symmetric and symmetric.group(1) == ("no" if model.startswith(ASYMMETRIC_SOURCES) else "yes")


# --- phantoms and eye plaques ----------------------------------------------

POINT_SOURCE = "geometry/sources/point_source/sphere"

# The start of an input with a point source of I-125 photons; the geometry
# definition and the position of the source follow.
POINT_SOURCE_INPUT = """
:start run control:
    ncase = {ncase}
:stop run control:

:start run mode:
    run mode = normal
:stop run mode:

:start media definition:
    AE = 0.512
    UE = {ue}
    AP = 0.001
    UP = {up}
    material data file = $EGS_HOME/egs_brachy/lib/media/material.dat
:stop media definition:

:start source definition:
    :start source:
        library = egs_isotropic_source
        name = the_source
        charge = {charge}
        include file = $EGS_HOME/egs_brachy/lib/%(source)s/sphere.shape
        :start spectrum:
            type = tabulated spectrum
            spectrum file = $EGS_HOME/egs_brachy/lib/spectra/{spectrum}
        :stop spectrum:
    :stop source:
    :start transformations:
        {positions}
    :stop transformations:
    simulation source = the_source
:stop source definition:

:start scoring options:
    muen file = $EGS_HOME/egs_brachy/lib/muen/materials_1500keV.muendat
    muen for media = {media}
    {scoring}
:stop scoring options:

include file = $EGS_HOME/egs_brachy/lib/transport/{transport}

:start geometry definition:
    :start geometry:
        name = smoke_source
        library = egs_glib
        include file = $EGS_HOME/egs_brachy/lib/%(source)s/sphere.geom
    :stop geometry:
""" % {"source": POINT_SOURCE}

# the point source inscribed in the geometry {base}, at {positions}
INSCRIBED_SOURCE = """
    :start geometry:
        name = {name}
        library = egs_autoenvelope
        base geometry = {base}
        :start inscribed geometry:
            inscribed geometry name = smoke_source
            :start transformations:
                {positions}
            :stop transformations:
            :start region discovery:
                density of random points (cm^-3) = 1E8
                include file = $EGS_HOME/egs_brachy/lib/%(source)s/boundary.shape
            :stop region discovery:
        :stop inscribed geometry:
    :stop geometry:
""" % {"source": POINT_SOURCE}

# a phantom file with the point source at its centre
PHANTOM_GEOMETRY = """
    :start geometry:
        name = smoke_phantom
        library = egs_glib
        include file = $EGS_HOME/egs_brachy/lib/{geom}
    :stop geometry:
""" + INSCRIBED_SOURCE.format(name="smoke_final", base="smoke_phantom", positions="{positions}") + """
    source geometries = smoke_source
    phantom geometries = smoke_phantom
    simulation geometry = smoke_final
:stop geometry definition:
"""

# an eye plaque file in a water phantom, with the point source 3 cm from
# the centre of the plaque's sphere, outside of the plaque
PLAQUE_GEOMETRY = """
    :start geometry:
        name = smoke_box
        library = egs_glib
        include file = $EGS_HOME/egs_brachy/lib/geometry/phantoms/30cmx30cmx30cm_box_xyz_water.geom
    :stop geometry:
    :start geometry:
        name = smoke_phantom
        library = egs_glib
        include file = $EGS_HOME/egs_brachy/lib/geometry/phantoms/10.0cmx10.0cmx10.0cm_2mm_xyz_water.geom
    :stop geometry:
    :start geometry:
        name = smoke_plaque
        library = egs_glib
        include file = $EGS_HOME/egs_brachy/lib/{geom}
    :stop geometry:
""" + INSCRIBED_SOURCE.format(name="smoke_phantom_with_source", base="smoke_phantom", positions="{positions}") + """
    :start geometry:
        name = smoke_phantom_with_plaque
        library = egs_genvelope
        base geometry = smoke_phantom_with_source
        inscribed geometries = smoke_plaque
    :stop geometry:
    :start geometry:
        name = smoke_final
        library = egs_genvelope
        base geometry = smoke_box
        inscribed geometries = smoke_phantom_with_plaque
    :stop geometry:
    source geometries = smoke_source
    phantom geometries = smoke_phantom
    simulation geometry = smoke_final
:stop geometry definition:
"""

MEDIA_RE = re.compile(r"^\s*media\s*=\s*([^#\n]*)", re.M)


def media_of(geom):
    """The media of a geometry file that have mass energy absorption data"""
    with open(geom, errors="replace") as f:
        names = set(re.split(r"[,\s]+", " ".join(MEDIA_RE.findall(f.read()))))
    with open(os.path.join(LIB_DIR, "muen", "materials_1500keV.muendat"), errors="replace") as f:
        known = f.read()
    return sorted(n for n in names if n and re.search(r"=\s*%s\s*$" % re.escape(n), known, re.M))


def at(position):
    return ":start transformation:\n translation = %s\n :stop transformation:" % position


def positions_of(path):
    return "include file = $EGS_HOME/egs_brachy/lib/%s" % relative(path)


def point_source_input(geometry, positions, ncase=N_HISTORIES, media="WATER_0.998",
                       spectrum="I125_NCRP_line.spectrum", transport="low_energy_default",
                       ue=2.012, up=1.5, charge=0, scoring="", **names):
    """An input with the point source at positions in the geometry"""
    return (
        POINT_SOURCE_INPUT.format(ncase=ncase, positions=positions, media=media,
                                  spectrum=spectrum, transport=transport, ue=ue, up=up,
                                  charge=charge, scoring=scoring)
        + geometry.format(positions=positions, **names)
    )


def params(paths):
    return [pytest.param(p, id=relative(p)) for p in paths]


SMALL_PHANTOM = os.path.join(LIB_DIR, "geometry", "phantoms", "2.0cmx2.0cmx2.0cm_2mm_xyz_water.geom")

PHANTOMS = sorted(glob.glob(os.path.join(LIB_DIR, "geometry", "phantoms", "*.geom")))


@pytest.mark.parametrize("geom", params(PHANTOMS))
def test_phantom_runs(geom, sandbox, tmp_path):
    text = point_source_input(PHANTOM_GEOMETRY, at("0 0 0"), geom=relative(geom),
                              media=" ".join(media_of(geom)))
    run_text(sandbox, text, tmp_path)


PLAQUES = sorted(glob.glob(os.path.join(LIB_DIR, "geometry", "eye_plaques", "*", "*", "*.geom")))
PLAQUES = [p for p in PLAQUES if "transformation" not in os.path.basename(p)]


@pytest.mark.parametrize("geom", params(PLAQUES))
def test_eye_plaque_runs(geom, sandbox, tmp_path):
    text = point_source_input(PLAQUE_GEOMETRY, at("0 0 3"), geom=relative(geom), ncase=5 * N_HISTORIES)
    out = run_text(sandbox, text, tmp_path)
    steps = re.search(r"Steps taken in other objects\s*:\s*(\d+)", out)
    assert steps and int(steps.group(1)) > 0, "no particle went through the plaque"
    dose = read3ddose("eb_test_run.smoke_phantom.3ddose")
    assert max(dose["doses"]) > 0, "no dose was scored in the water"


SPECTRA = sorted(glob.glob(os.path.join(LIB_DIR, "spectra", "*.spectrum")))


# spectra of electrons. Their sources are run as electron sources that score
# the energy deposited: the data of the tracklength estimator end at 1.5 MeV,
# below the 3.54 MeV of Rh-106
BETA_SPECTRA = {"Rh106_ICRU72_line.spectrum"}


@pytest.mark.parametrize("spectrum", params(SPECTRA))
def test_spectrum_runs(spectrum, sandbox, tmp_path):
    name = os.path.basename(spectrum)
    options = {}
    if name in BETA_SPECTRA:
        options = dict(charge=-1, ue=4.512, up=4.0,
                       scoring="score tracklength dose = no\n    score energy deposition = yes")
    text = point_source_input(PHANTOM_GEOMETRY, at("0 0 0"), geom=relative(SMALL_PHANTOM),
                              spectrum=name, transport="high_energy_default", **options)
    run_text(sandbox, text, tmp_path)


def test_rh106_mean_energy():
    """The mean energy of the beta particles of Rh-106 is 1.415 MeV in the data of LNHB"""
    with open(os.path.join(LIB_DIR, "spectra", "Rh106_ICRU72_line.spectrum")) as f:
        lines = [line.split(",") for line in f.readlines()[1:] if line.strip()]
    lines = [[float(x) for x in line] for line in lines]
    (number, _, mode), points = lines[0], lines[1:]
    assert mode == 3 and number == len(points), "a continuous spectrum with all points is expected"
    total = mean = 0
    for (e1, p1), (e2, p2) in zip(points, points[1:]):
        # the probability is linear between two points
        total += (e2 - e1) * (p1 + p2) / 2
        mean += (e2 - e1) * (p1 * (2 * e1 + e2) + p2 * (e1 + 2 * e2)) / 6
    assert mean / total == pytest.approx(1.415, abs=0.01)


# a line of data of a spectrum file: an energy and a probability, as egs++
# reads them (separated by a comma, spaces or tabs)
DATA_LINE_RE = re.compile(r"^\s*[-+]?(\d+\.?\d*|\.\d+)([eE][-+]?\d+)?\s*[,\s]\s*[-+]?(\d+\.?\d*|\.\d+)")


@pytest.mark.parametrize("spectrum", params(SPECTRA))
def test_spectrum_declares_all_its_lines(spectrum):
    """egs++ reads as many lines as the second line of the file declares, and
    silently ignores the rest: a line added without raising the count is
    dropped, as the 497 keV line of Pd-103 was from 2017 to 2026"""
    with open(spectrum) as f:
        lines = f.read().splitlines()
    declared = int(lines[1].split(",")[0])
    data = 0
    while 2 + data < len(lines) and DATA_LINE_RE.match(lines[2 + data]):
        data += 1
    assert data == declared, "%d lines of data, %d declared" % (data, declared)
    # nothing that egs++ would ignore looks like data further down
    later = [line for line in lines[2 + data:] if DATA_LINE_RE.match(line)]
    assert not later, later


TRANSPORT_FILES = sorted(
    f for f in glob.glob(os.path.join(LIB_DIR, "transport", "*")) if os.path.basename(f) != "README"
)


@pytest.mark.parametrize("transport", params(TRANSPORT_FILES))
def test_transport_file_runs(transport, sandbox, tmp_path):
    text = point_source_input(PHANTOM_GEOMETRY, at("0 0 0"), geom=relative(SMALL_PHANTOM),
                              transport=os.path.basename(transport))
    run_text(sandbox, text, tmp_path)


# files of source positions: those of the library, and those of each eye
# plaque (source_transformation..., with or without an extension)
NOT_POSITION_FILES = {
    # positions in the coordinates of a patient's CT, far from the origin:
    # run by the example ex_PeppaBreastHDR192Ir
    "PeppaBreastHDR192Ir_MBDCA-WG_srcPosnRotn",
    # several angles at the same position, only for superposition: run by the
    # example ex_hdr_rotating_shield
    "rotating_shield_5positions_4angles",
    # the inputs of one transformation, not a list of transformations: the
    # first is run by an eye plaque input template
    "COMS16mm_example_pose",
    "COMS16mm_phantom_pose",
}

POSITION_FILES = sorted(
    f for f in
    glob.glob(os.path.join(LIB_DIR, "geometry", "transformations", "**", "*"), recursive=True)
    + glob.glob(os.path.join(LIB_DIR, "geometry", "eye_plaques", "*", "*", "source_tran*"))
    if os.path.isfile(f) and os.path.basename(f) not in NOT_POSITION_FILES
)

LARGE_PHANTOM = os.path.join(LIB_DIR, "geometry", "phantoms", "20.1cmx20.1cmx20.1cm_box_xyz_water.geom")


@pytest.mark.parametrize("positions", params(POSITION_FILES))
def test_source_positions_run(positions, sandbox, tmp_path):
    text = point_source_input(PHANTOM_GEOMETRY, positions_of(positions), geom=relative(LARGE_PHANTOM))
    out = run_text(sandbox, text, tmp_path)
    with open(positions, errors="replace") as f:
        expected = len(re.findall(r"^\s*:start transformation:", f.read(), re.M))
    found = re.search(r"# of inscribed geometries\s*=\s*(\d+)", out)
    assert found and int(found.group(1)) == expected, "expected %d sources" % expected


# ---------------------------------------------------------------------------
# The 'tg43 data' block of the source models: egs_brachy only accepts it (the
# test of each model above fails on a key that is not known), so its contents
# are checked here against the model itself.

TG43_BLOCK_RE = re.compile(r":start tg43 data:(.*?):stop tg43 data:", re.S)
TG43_KEYS = ["source type", "active length", "source radius", "source zmin", "source zmax", "orientation",
             "energy range"]
GEOMS_WITH_TG43_DATA = [g for g in SOURCE_GEOMS if ":start tg43 data:" in open(g, errors="replace").read()]


def without_comments(text):
    return re.sub(r"#.*", "", text)


def tg43_data(geom):
    with open(geom, errors="replace") as f:
        block = TG43_BLOCK_RE.search(without_comments(f.read())).group(1)
    return dict((key.strip(), value.strip()) for key, value in
                (line.split("=", 1) for line in block.splitlines() if "=" in line))


def test_some_source_models_have_tg43_data():
    assert len(GEOMS_WITH_TG43_DATA) >= 75


@pytest.mark.parametrize("geom", GEOMS_WITH_TG43_DATA, ids=relative)
def test_tg43_data_agrees_with_the_model(geom):
    data = tg43_data(geom)
    for key in TG43_KEYS:
        assert key in data, "no '%s'" % key
    assert data["source type"] in ("line", "point")
    assert data["orientation"] in ("positive", "negative")
    assert data["energy range"] in ("low", "high")

    radius, zmin, zmax = (float(data[key]) for key in ("source radius", "source zmin", "source zmax"))
    length = float(data["active length"])
    assert radius > 0 and zmin < zmax
    # a point source, such as the CivaDot disk, may have no active length
    assert length > 0 or (data["source type"] == "point" and length == 0)

    # a reference point off the transverse axis is on the z axis, where the
    # air kerma is scored (lib/geometry/phantoms/sk_10cm_*_z*.geom)
    assert float(data.get("reference angle", 90)) in (0, 90, 180)
    assert float(data.get("reference radius", 1)) > 0

    assert length <= zmax - zmin, "the active length is longer than the model"
    low = os.path.relpath(geom, SOURCES_DIR).split(os.sep)[0].split("_")[0] in ("I125", "Pd103", "Cs131")
    assert data["energy range"] == ("low" if low else "high")

    # the database gives Co-60 sources the dose that electrons deposit, and
    # only them (Safigholi et al., Med. Phys. 50, 1928 (2023))
    assert data.get("electron transport", "no") in ("yes", "no")
    cobalt = os.path.relpath(geom, SOURCES_DIR).split(os.sep)[0].split("_")[0] == "Co60"
    assert data.get("electron transport", "no") == ("yes" if cobalt else "no")

    # the box of boundary.shape encloses the largest model of the directory
    # with a margin of 10 um on every side
    directory = os.path.dirname(geom)
    with open(os.path.join(directory, "boundary.shape")) as f:
        text = without_comments(f.read())
    size = [float(x) for x in re.search(r"box size\s*=\s*(\S+)\s+(\S+)\s+(\S+)", text).groups()]
    shift = re.search(r"translation\s*=\s*\S+\s+\S+\s+(\S+)", text)
    centre = float(shift.group(1)) if shift else 0.0
    margin = 0.001
    inside = [size[0] / 2 - margin - radius,
              size[1] / 2 - margin - radius,
              zmin - (centre - size[2] / 2 + margin),
              (centre + size[2] / 2 - margin) - zmax]
    if len(glob.glob(os.path.join(directory, "*.geom"))) == 1:
        # the outline is that of the model: an outline that is smaller would
        # let a parameter be evaluated inside the model
        assert max(abs(x) for x in inside) <= 0.00002, inside
    else:
        # the box is that of another model of the directory, which is larger.
        # This does not catch an outline that is too small by less than the
        # difference between the two models
        assert all(-0.000001 <= x <= 0.0026 for x in inside), inside
