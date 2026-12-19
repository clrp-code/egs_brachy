"""
Smoke tests of the library: every example input and every source model must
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

include file = $EGS_HOME/egs_brachy/lib/transport/{transport}
"""

SOURCE_GEOMS = sorted(glob.glob(os.path.join(SOURCES_DIR, "*", "*", "*.geom")))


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
    run_text(sandbox, text, tmp_path)
    dose = read3ddose("eb_test_run.smoke_phantom.3ddose")
    assert max(dose["doses"]) > 0, "no dose was scored outside of the source"
