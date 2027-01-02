@anchor egs_brachy_main

[TOC]

\section gen_info General Information

egs_brachy is an egs++ application for rapid brachytherapy calculations for both photon and electron sources.  The current documentation serves as a Technical Reference Manual to complement the egs_brachy user manual (https://clrp-code.github.io/egs_brachy/pdf/egs_brachy_user_manual.pdf) and our initial egs_brachy paper (https://clrp-code.github.io/egs_brachy/pdf/egs_brachy_paper2016.pdf):   MJP Chamberland, REP Taylor, DWO Rogers, and RM Thomson, egs_brachy: a versatile and fast Monte Carlo code for brachytherapy, Phys. Med. Biol. 61, 8214-8231 (2016).  Please cite this paper when egs_brachy is used in publications.

When using source or eye-plaque models from the distributed geometry library, please also cite the relevant CLRP database papers (see [CLRP database references](#clrprefs) below).

egs_brachy was written by [Randle Taylor](http://randlet.com) in collaboration with Marc Chamberland, Dave Rogers, and Rowan Thomson of the [Carleton Laboratory for Radiotherapy Physics](http://www.physics.carleton.ca/clrp/).

For more information please contact:
   - Marc Chamberland (mchamberland@mac.com) -or-
   - Rowan Thomson (rthomson@physics.carleton.ca) -or-
   - Dave Rogers (drogers@physics.carleton.ca)

CLRP also distributes [eb_gui](https://github.com/clrp-code/eb_gui), a Qt-based graphical user
interface for egs_brachy. eb_gui assists with setting up egs_brachy calculations and provides tools
for DICOM conversion and `.3ddose` analysis. Installation instructions and a user guide
(`eb_gui_UserGuide.pdf`) are in the [eb_gui repository](https://github.com/clrp-code/eb_gui).


\section license License

The egs_brachy code (all pieces of code associated with the egs_brachy code system) is copyrighted Rowan Thomson, Dave Rogers, Randle Taylor, and Marc Chamberland. egs_brachy is distributed in the hope that it will be useful, but without any warranty; without even the implied warranty of merchantability or fitness for a particular purpose.  egs_brachy is distributed as free software according to the terms of the GNU Affero General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option), any later version (https://www.gnu.org/licenses/).  (See also section 2 of the User Manual for egs_brachy: https://clrp-code.github.io/egs_brachy/pdf/egs_brachy_user_manual.pdf)

\section installationinstruct Installation instructions (including EGSnrc installation)

egs_brachy requires the CLRP fork of EGSnrc, not the standard NRC distribution.

\subsection installrelease Recommended install (release tarball)

The recommended path uses **eb-setup** release tarballs from the
[EGSnrc_CLRP releases](https://github.com/clrp-code/EGSnrc_CLRP/releases) page.

1. Download `EGSnrc_CLRP-eb-setup-VERSION.tar.gz` (bootstrap installer).
2. Extract and install:

\verbatim
tar -xzf EGSnrc_CLRP-eb-setup-VERSION.tar.gz
cd EGSnrc_CLRP-eb-setup-VERSION
./eb-setup.sh install --egs-home $HOME/egs_home/
\endverbatim

This downloads the full release, installs to `~/EGSnrc_CLRP` (overridable with
`--install-dir`), runs EGSnrc `configure` interactively, syncs egs_brachy to
`$EGS_HOME`, and writes `eb-env.sh`.

3. Day-to-day use:

\verbatim
cd ~/EGSnrc_CLRP
source ./eb-env.sh
./eb-setup.sh check
\endverbatim

To upgrade later, run `./eb-setup.sh update` from the install tree (or
`update --from-tarball PATH` when offline). Run `./eb-setup.sh help` for all
options.

More detail is in the
[egs_brachy user manual](https://clrp-code.github.io/egs_brachy/pdf/egs_brachy_user_manual.pdf).

\subsection installgit Git checkout (developers)

For a git working tree: clone [EGSnrc_CLRP](https://github.com/clrp-code/EGSnrc_CLRP),
check out the `egs_brachy` branch, and initialize submodules (egs_brachy lives at
`HEN_HOUSE/user_codes/egs_brachy`):

\verbatim
git clone https://github.com/clrp-code/EGSnrc_CLRP.git
cd EGSnrc_CLRP
git checkout egs_brachy
git submodule update --init --recursive
./HEN_HOUSE/scripts/configure
\endverbatim

Alternatively, from a bootstrap tarball: `./eb-setup.sh install --git`.

After configure, compile and test if needed:

\verbatim
cd $EGS_HOME/egs_brachy
make
make test
\endverbatim

\section usage Usage

\subsection runcontrol Run Control

egs\_brachy uses the same run control block as other egs++ user codes
with the addition of one extra input `egsdat file format` which you
can use to tell egs\_brachy to output its egsdat file in gzip format.
Using gzip format can result in significantly smaller egsdat file sizes
for simulations with a large number of regions defined. 

\verbatim
:start run control:
    ncase = 10000
    nbatch=1
    geometry error limit = 10
    calculation = first # first or restart or combine or analyze
    egsdat file format = gzip # gzip or text
:stop run control:
\endverbatim

Detailed descriptions of the standard input options are available in [PIRS-898](https://nrc-cnrc.github.io/EGSnrc/doc/pirs898/common.html).

\subsubsection combinejobs Combining parallel jobs

With `calculation = combine`, egs\_brachy adds up the results of the jobs of a
parallel run, which it reads from the files `<output name>_wN.egsdat` (or
`.egsdat.gz`) for job numbers `N` up to 8192. Give the number of jobs on the
command line, for example

\verbatim
egs_brachy -i my_input -P 200
\endverbatim

and, if the first job is not number 1, its number with `-f`.

The results are written even if some jobs have no file, with the histories of
the other jobs only. The log then lists the numbers of the missing jobs. Without
`-P`, jobs missing after the last file cannot be listed, since egs\_brachy does
not know that there were more jobs. With the default run control, a job that
started when no histories were left has no file either: it is listed, but
nothing is missing from the results.

All the files that are found are added, including those of jobs outside the
range given with `-P` and `-f`, such as jobs run later to add histories or files
left by an earlier run with more jobs. The log lists these jobs as well.

If a file is found but cannot be read, no results are written.

\subsubsection resumejobs Resuming parallel jobs

With `calculation = resume` (or `restart`), each job of a parallel run with the
uniform run control (`-u` or `rco type = uniform`) reads its file
`<output name>_wN.egsdat` and adds its part of `ncase` to the histories in it.
Use the same number of jobs as before.

The job that combines the results counts the files in the output directory to
know which jobs have finished. A job therefore moves its file to its working
directory, `egsrun_*`, until it ends. If the job is stopped, its results are
there: before the job is resumed again, move the file back to the output
directory. If the job writes a phase space in append mode, the phase space file
can have particles that are not in its header. The job then stops with a message
that gives the size to cut the file to.

A job that has not started yet still has its earlier file in the output
directory, and counts as finished. If the last job ends before this, the combined
results have the earlier results of that job. Combine the results again once all
the jobs have ended, see \ref combinejobs.

With `calculation = first`, each job deletes its file of an earlier run when it
starts. With `check jobs completed = no` in the run control block, the files are
neither moved nor deleted at the start of the jobs.

\subsubsection strictinput Unknown inputs

At the start of a simulation, egs\_brachy compares the names in the input file
with the inputs that it knows. If there are unknown ones, such as a misspelled
input or an input in the wrong input block, it lists all of them in the egslst
file and stops before any particle is transported. For example:

\verbatim
The following inputs are not recognized in the input block that they are in:

    'score energy depositon' in 'scoring options' (closest known name: 'score energy deposition')
    'score scatter dose' in 'variance reduction' (valid in 'scoring options')
\endverbatim

To run the simulation without these inputs, set `strict input = no` in the run
control block. They are still listed, and a line near the results at the end of
the egslst file repeats how many there are.

\verbatim
:start run control:
    ncase = 10000
    strict input = no # default is yes
:stop run control:
\endverbatim

Only the names of inputs and input blocks are checked, not their values. Each
geometry, source, shape and ausgab object is compared with the description
that its own library provides; an object from a library without a description is
not checked. `view control` blocks are only used by egs\_view and are accepted
anywhere.

\subsection runmodes Run Modes

There are currently three different run modes available in egs_brachy:

1. 'normal' (default):  a regular simulation. For an example see [eb_tests/seeds_in_xyz/seeds_in_xyz.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/seeds_in_xyz/seeds_in_xyz.egsinp).
2. 'superposition' : This type of simulation requires the used of an
EGS_ASwitchedEnvelope as the simulation geometry. At the start of every
history only a single inscribed geometry will be activated. This allows
you to explore the effects of intersource attenuation by performing TG-43
dose superposition type calculations. For an example see [eb_tests/tg43mode/tg43mode.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/tg43mode/tg43mode.egsinp).
3. 'volume correction only': Just run the volume correction routines, print
the results and then quit. No actual dose calculations will be done, so the number of histories specified in the run control input block (ncase) is ignored. For an example see [eb_tests/volume_correction/vc.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/volume_correction/vc.egsinp).


The run mode is set using a 'run mode' input block:

\verbatim
:start run mode:

    run mode = normal # 'normal', 'superposition', or 'volume correction only'

:stop run mode:
\endverbatim

In simulations with more than a single source, egs_brachy uses the first source
as a particle generator.  That is, all particles are initiated at the location
of the first source and transported until they escape the source geometry. From
there, the particle is moved to the location of the next source before
transport continues (more accurately, a new particle is added to the top of the
stack at the location of the chosen source and the original particle is
killed).

This behaviour can be disabled by setting `single generator = no` in the run
mode block (see [eb_tests/single_generator/single_generator.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/single_generator/single_generator.egsinp)).

\verbatim

:start run mode:
    run mode = normal
    single generator = no
:stop run mode:

\endverbatim

Disabling the single generator (see [eb_tests/single_generator/multiple_generator.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/single_generator/multiple_generator.egsinp)) mode may be slightly faster for some simulations
(there is an extra call to howfar for every particle escaping the source
 geometry in single generator mode). Note that in some situations (particle
 recycling for example) single generator will always be enabled by egs_brachy.

#### A Shield That Rotates

A shield that is at several angles during a treatment, such as a tungsten shield
that rotates about an HDR source, can be simulated in one superposition run. Each
combination of a dwell position and an angle is a source location of its own. See
[ex_hdr_rotating_shield.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/lib/examples/ex_hdr_rotating_shield.egsinp)
for an example with 5 positions and 4 angles.

- Put the source in the shield (for example with an `egs_genvelope`), and place
  the result in the phantom with an EGS_ASwitchedEnvelope. Only one copy is
  present at a time, so copies at the same position, with other angles, do not
  disturb each other.
- Give one transformation for each position and angle, for example
  `rotation = 0, 0, 1.5707963` and `translation = 0, 0, 0.5`. The angles are in
  radians, and the rotation is done first. A positive angle about the z-axis turns
  the +x side of the shield towards -y.
- Use the same transformations, in the same order, for the source. An include file
  that is used in both places avoids differences.
- Give the dwell time at each position and angle as `source weights`.
- List the shield in `source geometries` as well as the source, e.g.
  `source geometries = shielded_source, seed`, and use shapes that enclose the
  shield for the region discovery and for the `source volume correction`. This
  correction only takes the volume of the `source geometries` off that of the
  voxels: without the shield in the list, the dose is too low in the voxels that
  hold a part of the shield. An `extra volume correction` does not replace this,
  since the copies of the shield overlap (see \ref supervc).
- Do not use particle recycling: it rotates the particles, and the source with its
  shield is not symmetric about its axis (see \ref recycling).
- A phase space or a spectrum on the surface of the source is scored where the
  particles leave the shield.
- For absolute doses, give `air kerma per history` and `half-life` in the
  `absolute dose` block, or copy the `source data` block of the source to the
  geometry of the source with its shield (see \ref absdose). The air kerma is that
  of the source without the shield.

The parts of an applicator that do not move belong in the phantom geometry. The
dose is that of the given angles, not of a continuous rotation: use more angles to
see if the difference matters.

\subsection geomspec Geometry Specification

In general, arbitrary egs++ geometries can be included in a simulation
although, for the sake of efficiency, it is expected that EGS_AEnvelope geometries
will be used for most simulations.

There are three egs_brachy specific input keys that are required for the
'geometry definition' input block (in addition to the standard egs++
'simulation geometry' key):

1. 'source geometries' : this key specifies which geometries define the actual
   brachytherapy source object. This may be a single geometry name (e.g. when
       using the `egs_glib` shim to load an externally defined geometry) or a
   list of all the sub-geometries used to compose a single source geometry when
   definining geometries inline.

2. 'phantom geometries': this tells egs_brachy which geometries to score dose
   in (1 or more phantom geometries are required).  Currently 3 geometry types
   are allowed to be used as phantoms:
    1. EGS_XYZGeometry (library egs_ndgeometry, see [eb_tests/seeds_in_xyz/seeds_in_xyz.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/seeds_in_xyz/seeds_in_xyz.egsinp))
    2. EGS_RZGeometry (library egs_rz, see [eb_tests/stepped_source/stepped.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/stepped_source/stepped.egsinp))
    3. EGS_cSpheres (library egs_spheres, see [eb_tests/scatter/scatter.egsinp](../eb_tests/scatter/scatter.egsinp))

   A phantom can be part of another geometry. In a CD geometry (library
   egs_cdgeometry), place it with `set geometry`. The base geometry of a CD
   geometry only divides space into regions, and gives its medium to the regions
   without a geometry of their own: dose is not scored in it. Use a simple base
   geometry, such as a few planes, and not a large phantom: the number of regions
   is that of the base geometry times that of the largest geometry placed in it.

3. 'source envelope geometry':  this input is only required for
   superposition run mode and must name the EGS_ASwitchedEnvelope
   geometry that contains the sources.

A transformed copy of an EGS_XYZGeometry (an `egs_gtransformed` geometry, type EGS_XYZGeometryT) cannot be used as a phantom, because egs++ does not give the volumes of its voxels, and egs_brachy stops when one is requested.
To score dose in a shifted or rotated grid, use the copy in the simulation geometry and list the geometry that it is a copy of in `phantom geometries`:

\verbatim
    :start geometry:
        name = rotated
        library = egs_gtransformed
        my geometry = phantom       # an EGS_XYZGeometry
        :start transformation:
            translation = 0 0 5
            rotation = 0 0.5 0
        :stop transformation:
    :stop geometry:

    phantom geometries = phantom    # not rotated
    simulation geometry = rotated
\endverbatim

The same holds for a phantom that is part of a transformed geometry, or of a geometry that is inscribed with a transformation in an auto envelope. The volume corrections take the transformation into account. The bounds in the dose files and in the output are those of the phantom before the transformation.

When the geometry is transformed, these inputs need the same transformation, because they are in the coordinates of the simulation geometry:

- The locations of the sources. Move them with a `source coordinate transform` block (see \ref srccoord). A simulation that uses a phase space file needs the block as well.
- The shape of the extra volume correction. A sphere is moved with its `midpoint`, a box or a cylinder with a `transformation` block.

These stay as they are, because egs_brachy moves them to the locations of the sources:

- The shape of the source volume correction, which holds a source at the origin.
- The phase space files, which have the particles around a source at the origin.

A phantom should be at one position in the simulation geometry, because
egs_brachy has one volume and one dose for each of its voxels. egs_brachy stops
when copies of a phantom are at several positions, for example:
 - the phantom and a copy of it made with `egs_gtransformed` or a `replica` input,
   both in the simulation geometry
 - a phantom in an auto-envelope with several transformations
 - a phantom in a repeater (`EGS_XYZRepeater`, `EGS_RadialRepeater`) or a lattice
   (`egs_lattice`)

For the dose at each position, define a separate geometry there, and list them all
in `phantom geometries`. For the mean dose in the copies, for example in voxels
placed symmetrically around a source, give the volume of all copies together for
each region of the phantom in a `phantom region volumes` block. egs_brachy then
gives a warning and runs, and the volume corrections do not change these volumes.
The volumes of a lattice that is itself the phantom must also be those of all
copies, because the copies have the same regions.

A geometry in which a spectrum is scored must be at one position. Sources can be
repeated.

egs_brachy does not simulate motion, and stops when the simulation geometry
contains a dynamic geometry (`egs_dynamic_geometry`).

Other phantom geometry types could be added in future provided they implement the
getBound, getNRegDir, and getMass methods of the EGS_BaseGeometry class.

An (abbreviated) example geometry specification might look like:
\verbatim
:start geometry definition:

  # all geometries that are a part of the source
  source geometries = planes, end_cap_1, seed_middle, end_cap_2, seed

  phantom geometries = phantom

  simulation geometry = phantom_w_seeds

  # only required for superposition run mode
  source envelope geometry = phantom_w_seeds

  :start geometry:

      name = phantom
      library = egs_ndgeometry
      type    = EGS_XYZGeometry

      # rest of geom definition

  :stop geometry:

  :start geometry:
      library = egs_planes
      name = planes
      # ...
  :stop geometry:

  :start geometry:
        name = end_cap_1
        #...
  :stop geometry:

  :start geometry:
        name = seed_middle
        #...
  :stop geometry:

  :start geometry:
        name = end_cap_2
        #...
  :stop geometry:

  :start geometry:

      library = egs_cdgeometry
      name = seed
      base geometry = planes
      set geometry = 0 end_cap_1
      set geometry = 1 seed_middle
      set geometry = 2 end_cap_2

  :stop geometry:

  :start geometry:

      library = egs_autoenvelope
      name = phantom_w_seeds
      base geometry = phantom

      :start inscribed geometry:

          inscribed geometry name = seed

          # rest of auto envelope inscribed geom definition

      :stop inscribed geometry:

  :stop geometry:

:stop geometry definition:

\endverbatim

Detailed descriptions of the egs++ geometry classes are available in [PIRS-898](https://nrc-cnrc.github.io/EGSnrc/doc/pirs898/common.html),
including instructions on how to assign media. Note that vacuum can be assigned to a region by using the egs++ built-in name `vacuum`.

\subsubsection regiondiscovery Region discovery and boundary shapes

An `egs_autoenvelope` geometry needs to know which phantom voxels each source
occupies; this is set up by the `region discovery` block of each inscribed
geometry:

\verbatim
:start region discovery:
    action = discover                        # always use discover with egs_brachy
    density of random points (cm^-3) = 1E7   # default 1E8
    superset = yes                           # default yes
    include file = $EGS_HOME/egs_brachy/lib/geometry/sources/I125_LDR/OncoSeed_6711/boundary.shape
:stop region discovery:
\endverbatim

With `superset = yes`, every voxel (or ring, or spherical shell) that the box
around the bounding shape touches is registered at each source location, so no
voxel holding part of a source can be missed, however thin that part. This is
done for `EGS_XYZGeometry`, `EGS_RZ` and `EGS_cSpheres` base geometries and for
any base geometry with at most 64 regions. For other base geometries, including
transformed XYZ phantoms, discovery relies on the random points alone. The log
reports which method was used.

The bounding shape must enclose the whole source model;
`egs_autoenvelope` warns at start-up if it does not. Every
`boundary.shape` file in `lib/geometry/sources/` is a box enclosing the models
in its directory with a 10 um margin. Prefer box shapes: the Sobol sequence is
only used for box shapes.

A box, a cylinder, a sphere or a point is given with the library of the shape,
here and in every other `shape` block:

| Shape    | Library                        | Before v2027      |
|----------|--------------------------------|-------------------|
| box      | `library = egs_box_shape`      | `type = box`      |
| cylinder | `library = egs_cylinder_shape` | `type = cylinder` |
| sphere   | `library = egs_sphere_shape`   | `type = sphere`   |
| point    | `library = egs_point_shape`    | `type = point`    |

The other inputs of the shapes are the same. Input files with `type` still work
and give the same results; egs++ prints a message about the new input, once for
each type of shape. Input files with these libraries need egs\_brachy v2027 or
later.

\subsubsection geomerrors Geometry errors

A geometry error (for example
`EGS_CDGeometry::howfar: ireg<0, but position appears inside`) means that a geometry was asked for the distance to enter it
from a point already inside it; the particle then crosses that geometry as if
it were the surrounding medium. Earlier versions had three common causes:
source surfaces coinciding with voxel boundaries, catheter walls or internal
planes of the source model; voxels holding a thin sliver of a source being
missed by region discovery; and library `boundary.shape` files that did not
enclose their source. All three are addressed by the current egs++ geometry
libraries and source library (see above). In a test set of 407 clinical
arrangements and the TG-43 coaxial phantoms of all library sources, no geometry
error occurred.

A geometry error therefore points to a problem with the input: a user-defined
bounding shape that does not enclose the source, a base geometry not covered by
the superset with too low a density of random points, sources intersecting
each other in `normal` run mode (for example overlapping HDR dwell positions;
use `superposition` mode), or sources intersecting another structure. The
`geometry error limit` in the run control block defaults to 0, which stops the
run at the first error. Keep it while setting up; for long production runs a
small limit (for example 10) avoids losing a run to a single rare event.
Investigate any non-zero count rather than raising the limit.

To see the last geometry steps before each error, add
`store geometry steps = yes` to the run control block and run the simulation
again. The steps are not stored by default, because storing them slows down
every simulation by a few percent.

The `_wrapped.geom` models in some source directories place the seed inside a
10 um water cylinder. They were a workaround for geometry errors and are no
longer needed; use the unwrapped models for new work. The wrapper is part of
the source, so energy deposited in it is not scored: without volume
correction, dose in voxels containing a seed is 1.6-2.9% lower than with the
unwrapped model, with no difference beyond 5 mm.


\subsubsection ctdata Using CT data to create phantoms

Using the `egs_glib` geometry library you can construct an `EGS_XYZGeometry`
using a `.egsphant` file like so:

\verbatim

:start geometry:
    library = egs_glib
    type = egsphant
    name = my_egsphant_geom
    egsphant file = /path/to/some/egsphant/file
    density file = /path/to/density/file
:stop geometry:

\endverbatim

The egsphant file may either be a typical .egsphant text file or gzipped .egsphant.gz file, and the latter compressed format is often advantageous in terms of memory)  The density file indicates to egs_brachy the nominal density of each medium in the egsphant (voxel-by-voxel densities are defined in the egsphant file), and currently egs_brachy can read these data from a (a) material.dat file, (b) pegs4 data file, or (c) a simple text file of the format:

\verbatim

MEDIUM=WATER
RHO=1.000
MEDIUM=AIR
RHO=1.2E-3

\endverbatim


*Note the egs_glib geometry library in the main EGSnrc repository does not currently
contain support for egsphant files.  The egs_glib contained in the egs_brachy git branch is
customized to include support for egsphant files.*

It is also possible to use the egs_ndgeometry library to contstruct an `EGS_XYZGeometry`
using a `.egsphant` file like so:

\verbatim

:start geometry:

    library = egs_ndgeometry
    type =  EGS_XYZGeometry
    name = my_egsphant_geom
    egsphant file = /path/to/some/egsphant/file
    ct ramp = /path/to/ramp/file.ramp

:stop geometry:

\endverbatim

See the `egs_ndgeometry` documentation for details about the format
of the ct ramp file.  Note, however, that the egs_ndgeometry approach assumes that there is no overlap in voxel mass densities for different media in the egsphant, i.e., each medium has a distinct and non-overlapping range of mass densities.  This is often *not* the case for brachytherapy phantoms, and so using the `egs_glib` geometry with `.egsphant` files (gzip format) is recommended.

\subsubsection geomlib The geometry library

The geometry library (see [The Geometry Library](#libgeom) below) consists of useful phantom geometries (
[lib/geometry/phantoms](lib/geometry/phantoms)), source geometries and radioactivity
distributions [lib/geometry/sources](lib/geometry/sources),
eye plaques [lib/geometry/eye_plaques](lib/geometry/eye_plaques) and sets of transformations
[lib/geometry/transformations/](lib/geometry/transformations/).

\subsubsection sourcedata The source data block

A source model can carry the data that egs\_brachy needs to convert doses to
absolute dose (see \ref absdose) in a `source data` block. The block is read
only when the egsinp file has an `absolute dose` block. It has no effect on
the geometry or on any other simulation, and a source model without it works
as before.

\verbatim
:start source data:
    nuclide = Ir-192
    air kerma per history = 1.1514E-13
    air kerma spectrum = Ir192_NNDC_2.6_line.spectrum
:stop source data:
\endverbatim

| Key | Meaning | If it is absent |
|-----|---------|-----------------|
| `nuclide` | The radionuclide, e.g. `Ir-192`. It selects the half-life in the half-life file. Case, spaces and hyphens are ignored, so `ir192` and `Ir 192` are the same nuclide | `half-life` must be given in the `absolute dose` block |
| `air kerma per history` | The air-kerma strength per history of this source model, in Gy cm^2 | `air kerma per history` must be given in the `absolute dose` block |
| `air kerma spectrum` | The spectrum file that the air kerma per history was calculated with: the name of a file in `lib/spectra`, or a path (which can start with `$EGS_HOME`). The contents of this file, other than its title line, are compared with those of the spectrum file of the simulation source. The names of the two files do not matter | The simulation stops, because the value cannot be checked against the spectrum in use, unless `air kerma per history` is given in the `absolute dose` block |

Where the block goes:

- In a `.geom` file that is included in an `egs_glib` geometry, it goes
  *beside* the `:start geometry definition:` block, before or after it, and
  not inside it. All source models of the library have it there. The contents
  of the included file become part of the `egs_glib` geometry block of the
  egsinp file, which is where egs\_brachy looks for it.
- For a source that is defined in the egsinp file itself, it goes directly
  inside the `:start geometry:` block of the source, with any geometry
  library.

In both cases the geometry must be named in `source geometries`, which is how
egs\_brachy finds the block: nothing else is added to the egsinp file. The
geometry can be defined inside the block of another geometry, such as an
`egs_gtransformed` or a CD geometry. Name the geometry that has the block, not
the one around it.

The conversion reads one source model. If several source geometries are
named, each of them must have the block and the blocks must be the same;
otherwise the simulation stops, because the values of one geometry may not
hold for the others. This is the case for a source built from several
geometries in the egsinp file, and for a simulation with two source models.
A source geometry that is defined inside another one with the block is a part
of that source, and does not need a block.
Giving `air kerma per history` and `half-life` in the `absolute dose` block
takes the place of the blocks; the values are then yours to get right for
every source.

For your own source model, calculate the air kerma per history with that
model and the spectrum that you will use for the dose calculation, and name
that spectrum in the block (see
[lib/spectra/README.md](lib/spectra/README.md) for why the value does not
carry over to another spectrum).

The half-life file, by default `lib/nuclides/half_lives.dat`, has one nuclide
per line: its name, the half-life, and the unit (`s`, `min`, `h`, `d` or
`y`). Anything else on the line, and anything after a `#`, is ignored. To use
other values, copy the file, edit it and give its path as `half-life file` in
the `absolute dose` block, or give `half-life` there.

\subsubsection clrprefs CLRP database references

When using geometries from the distributed library, please cite the relevant CLRP database publications.

**Source models** ([lib/geometry/sources](lib/geometry/sources)): dose-rate constants and TG-43 parameters are tabulated in the CLRP TG-43 parameter database version 2 papers.  Air-kerma strength per history factors are recorded in the `source data` block of each source `.geom` file (see \ref sourcedata), and on the `# air kerma:` line at its top (see \ref absdose and the [user manual](https://clrp-code.github.io/egs_brachy/pdf/egs_brachy_user_manual.pdf)).

- Low-energy ($^{103}$Pd, $^{125}$I, $^{131}$Cs) sources: Safigholi H, Chamberland MJP, Taylor REP, Allen CH, Martinov MP, Rogers DWO, Thomson RM, Update of the CLRP TG-43 parameter database for low-energy brachytherapy sources, Med. Phys. **47**, 4656-4669 (2020). https://doi.org/10.1002/mp.14249 ([pdf](https://clrp-code.github.io/egs_brachy/pdf/clrp_tg43_le_2020.pdf))
- High-energy ($^{169}$Yb, $^{192}$Ir, $^{137}$Cs, $^{60}$Co) sources: Safigholi H, Chamberland MJP, Taylor REP, Martinov MP, Rogers DWO, Thomson RM, Update of the CLRP Monte Carlo TG-43 parameter database for high-energy brachytherapy sources, Med. Phys. **50**, 1928-1941 (2023). https://doi.org/10.1002/mp.16176 ([pdf](https://clrp-code.github.io/egs_brachy/pdf/clrp_tg43_he_2023.pdf))

Database: https://physics.carleton.ca/clrp/egs_brachy/seed_database_v2

**Eye plaques** ([lib/geometry/eye_plaques](lib/geometry/eye_plaques)):

- Safigholi H, Parsons Z, Deering SG, Thomson RM, Update of the CLRP eye plaque brachytherapy database for photon-emitting sources, Med. Phys. **48**, 3373-3383 (2021). https://doi.org/10.1002/mp.14844 ([pdf](https://clrp-code.github.io/egs_brachy/pdf/clrp_eye_plaque_2021.pdf))

Database: https://physics.carleton.ca/clrp/eye_plaque_v2 (DOI http://doi.org/10.22215/clrp/EPv2)


\subsection scoringopts Scoring options

The 'scoring options' input block currently has the following keys:

- 'muen file': path to the file containing the muen data required for the
   simulation.  See the MuenDataParser class for more information about the
   format of this file. The data must reach the highest energy of the source:
   with a source of higher energies (the data of the library end at 1.5 MeV),
   the simulation stops before it starts. Such a source needs a muen file that
   covers its energies, or `score tracklength dose = no` with
   `score energy deposition = yes`. With a source of positrons, the
   photons from annihilation can have more energy than the source: 0.511 MeV for
   positrons that stop, and up to 0.77 MeV more than the source for annihilation in
   flight. Up to twice the highest energy of the data, the coefficient is
   extrapolated, and a warning in the log of each job gives the number of photon
   steps and the highest energy (combined and analyzed results do not repeat it).
   The simulation stops at a photon above that, or below the lowest energy of the
   data. The energy `UP` of the media should cover the annihilation photons too.
- 'muen for media': (Optional) a list of the materials that muen data is required for.
   Dose will be set to 0 for any phantom media that don't have muen data
   available. (Can be used instead of or in conjunction with `muen for medium`).

- 'muen for medium': (Optional) one or more input blocks which specify the muen dataset
   to be used for a given transport medium.  (Can be used instead of or in conjunction
   with `muen for media`) This allows you to, for example, transport particles in tissue
   but score in water with notation Dw,m according to the conventions of TG-186.

\verbatim
    :start muen for medium:
        transport medium = TISSUE
        scoring medium = WATER
    :stop muen for medium:
\endverbatim

- 'score tracklength dose' : (Optional) Controls whether dose using a tracklength
    estimator is scored in the phantom geometries. The choices are 'yes' (default) or
   'no'.

- 'score energy deposition' : (Optional) Controls whether dose from particle
  interactions is scored in the phantom geometries. The choices are 'yes' or
  'no' (default). See
  [eb_tests/brem_cyl/brem_cyl.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/brem_cyl/brem_cyl.egsinp) for an
  example

- 'score scatter dose' : (Optional) Controls whether scatter dose (normalized
  to total radiant energy) is scored in the phantom geometries, as per the primary/scatter dose separation formalism (PSS)
  of [Russel et al.](https://doi.org/10.1118/1.1949767). The choices are 'yes' or 'no' (default). The formalism is intendend for single source characterization.
  This option should only be used for single source simulations without recycling and with particles initialized
  within the source (i.e., not from a phase-space source).
  See [eb_tests/scatter/scatter.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/scatter/scatter.egsinp) for an example.

- 'spectrum scoring': (Optional) zero or more input blocks specifying spectra
  to score (described below). See
  [eb_tests/spec_absolute/spec_absolute.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/spec_absolute/spec_absolute.egsinp),
  [eb_tests/spec_eflu/spec_eflu.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/spec_eflu/spec_eflu.egsinp), and
  [eb_tests/spec_vox/spec_vox.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/spec_vox/spec_vox.egsinp) for
  examples.

- 'phsp scoring': (Optional) zero or one input block specifying whether to
  score a phase space on the external surface of the source (e.g., on the capsule of brachytherapy seeds). See
  [eb_tests/phsp_scoring/phsp_score.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/phsp_scoring/phsp_score.egsinp)
    for an example.

- 'dose file format': (Optional) Controls whether 3dddose files are
   written as text or gzipped text files. Options are 'text' (default) and 'gzip'.

- 'output egsphant files': (Optional) Controls whether egsphant files are
   created for scoring phantoms. Options are 'no' (default) and 'yes'.

- 'egsphant file format': (Optional) Controls whether egsphant files are
   written as text or gzipped text files. Options are 'text' (default) and 'gzip'.

- 'output voxel info files': (Optional) Controls whether voxel info files are
  created for scoring phantoms. Options are 'no' (default) and 'yes'. See below
  for a description of these files. See
  [eb_tests/volume_correction/vc.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/volume_correction/vc.egsinp) for
  an example.

- 'voxel info file format': (Optional) Controls whether voxel info
    files are written in text (default) or gzip format

- 'output volume correction files for phantoms': (Optional) Controls which phantoms
    will have volume correction files created.

- 'volume correction file format': (Optional) Controls whether volume correction
    files are written in text (default) or gzip format

- 'record initial particle positions': (Optional) If this is set to a number N,
   where N > 0, then the first N initial particle positions will be written to
   a .pinit file. You can use this file to visualize the initial particle positions
   using gnuplot for example.

- 'output metadata files': (Optional) Controls whether a small JSON file is
   written beside each output file, to say what the file is and how it was
   generated. Options are 'yes' (default) and 'no'. See \ref metadatafiles
   below.

- 'current result phantom region': (Optional) Controls which phantom region is
  used for displaying results at the end of each batch and/or terminating the
  calculation if the required statistical uncertainty is reached. Defaults to
  region 0 of the first phantom object.  Currently the result of the
  tracklength dose scoring is always used. See
  [eb_tests/brem_cyl/brem_cyl.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/brem_cyl/brem_cyl.egsinp) for an
  example.

- 'dose scaling factor': (Optional) Allows you to scale all dose files output by
   egs_brachy by a constant factor.

- 'absolute dose': (Optional) An input block that converts the doses to
   absolute doses in Gy. See \ref absdose below.

A sample 'scoring options' block looks like this:
\verbatim

:start scoring options:

    score tracklength dose = yes # 'yes' (default) or 'no'
    score energy deposition = no # 'no'  (default) or 'yes'
    score scatter dose = yes     # 'no'  (default) or 'yes'
    muen file = $EGS_HOME/egs_brachy/lib/muen/materials_1500keV.muendat
    muen for media = WATER_0.998, AIR_TG43

    dose file format = gzip # text or gzip

    output egsphant files = yes
    egsphant file format = gzip

    output voxel info files = no
    voxel info file format = text # text or gzip

    output volume correction files for phantoms = phantom1, phantom2
    volume correction file format = gzip # text or gzip

    output metadata files = yes # 'yes' (default) or 'no'

    current result phantom region = phantom 123  # phant name and reg number

    dose scaling factor = 1

    :start spectrum scoring:
        type = surface count
        particle type = photon
        minimum energy = 0.001
        maximum energy = 0.040
        number of bins = 100
        output format = xmgr
    :stop spectrum scoring:

    :start phsp scoring:
        phsp output directory = $EGS_HOME/egs_brachy/
        access mode = write
        print header = no
        kill after scoring = yes
    :stop phsp scoring:

:stop scoring options:

\endverbatim

\subsubsection vcfiles Volume correction files

If one or more phantoms are specfied in 'output volume correction files for
phantoms' then egs\_brachy will output a file containing region numbers and the
corrected volumes for any regions which has had its volume corrected.

File mode is specified with the 'volume correction file format' input and can either
be 'text' or 'gzip'.

These volume correction files allow you to precompute volume corrections for a
given geometry arrangement and can then be used in conjunction with the 'volume
correction from file' volume correction option.  This can be particularly
useful when running a simulation in parallel.  A single job in "volume
correction only" mode can be run to initially calculate the volume corrections
and then the parallel jobs can use the precomputed volume corrections values
eliminating the redundant calculation of volume corrections by every job in
your parallel run.

The input file
[eb_tests/volume_correction/vc.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/volume_correction/vc.egsinp)
    demonstrates this feature.

Note that the initial seeds of the random number generator used for the purpose of
volume correction or seed discovery are not automatically incremented between jobs when running
in parallel. Thus, each parallel job will calculate the exact same volume corrections because
they use the same initial seeeds. This is the expected and desired behavior.

\subsubsection specscoring Spectrum Scoring Options

egs\_brachy can currently score four different type of spectra:

1. Absolute counts of particles escaping the external surface of the source. For brachytherapy seeds distributed with egs\_brachy, this corresponds to the encapsulation of the source. (See [eb_tests/spec_absolute/spec_absolute.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/spec_absolute/spec_absolute.egsinp))
2. Energy weighted spectra of particles on the surface of the source (See [eb_tests/spec_eflu/spec_eflu.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/spec_eflu/spec_eflu.egsinp))
3. Photon energy fluence in a single geometry region (See [eb_tests/spec_vox/spec_vox.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/spec_vox/spec_vox.egsinp))
4. Photon fluence in a single geometry region.

To score a spectrum, add one or more 'spectrum scoring' input blocks to the
'scoring options' block (you may add an arbitrary number of 'spectrum scoring'
blocks.)

**Note that for the 'fluence in region' and 'energy fluence in region' spectrum types, it is essential that
the scoring region has no other overlapping geometries.**

The two spectra on the surface of the source are per MeV, and divided by their
total over the energy range. The two spectra in a region are per MeV and per
cm^2. Like the doses, they are per effective history *per source* (see
\ref dosenorm), i.e. they are multiplied by the number of sources. The dose
scaling factor and the conversion to absolute dose do not apply to them.

With a phase space source, the default maximum energy is 0.05% above the one in
the header of the file, which IAEA phase space files give with only 4 significant
digits. To set the maximum energy yourself, use a value above the energy of the
highest line, not the rounded one from the header or the log.

A maximum energy that is not above the minimum energy stops the run.

Spectrum scoring input options are explained below.

\verbatim

:start scoring options:

    ...


    :start spectrum scoring:
        type = surface count # surface count, energy weighted surface, energy fluence in region, fluence in region
        particle type = photon # photon, electron, positron
        minimum energy = 0.001 # defaults to 0.001MeV
        maximum energy = 1.00 # defaults to max energy of source
        number of bins = 1000  # defaults to 100
        output format = xmgr # xmgr (default), csv, egsnrc

        file extension = my_spectrum # (optional)

        # egsnrc 'output format' only
        egsnrc format mode = 0 # 0, 1, 2

        # 'energy fluence in region' mode only
        geometry  = your_geom_name
        scoring region = 10 # region of specified geometry to score fluence in (defaults to 0 )

    :stop spectrum scoring:

:stop scoring options:

\endverbatim


\subsubsection phspscoring Phase Space Scoring Options

egs\_brachy has the ability to score an IAEA format phase space file of all
particles escaping the source geometry.  This phase space can then be used as a
particle source in future simulations with the eb_iaeaphsp_source source type
(see Phase Space Source section below).

To enable this option you need to add a `phsp scoring` block to the `scoring
options` input section. The `phsp scoring` block has the following inputs:

1. 'phsp output directory': (Optional) Controls where the .IAEAheader & .IAEAphsp files
   are written to. Defaults to the directory the other output files of the run
   are written to, in `$EGS_HOME/egs_brachy`.

2. 'access mode': (Optional) Controls whether egs_brachy should write to a new file or
   append to an existing phsp file. Options are `write` and `append` (default).
   Appending to a file that does not exist creates it.  The number of original
   histories in the header follows the particles in the file: a run that
   appends adds its histories to those already in the header, including when a
   run is restarted (`calculation = restart`).  With `write`, a restarted run
   starts a new file holding only the particles and histories of the restart.
   A phase space scored with variance reduction by a version of egs\_brachy
   that did not record which particles belong to the same history (see Phase
   Space Sources) cannot be appended to: the run stops when it scores its first
   particle.  It also stops if the size of the file does not match its header,
   for example because a run that wrote to it was stopped.

3. 'kill after scoring': (Optional) Controls whether the weight of scored
   particles should be set to 0 which will increase the speed of phase space
   file generation.  Options are `yes` and `no` (default).

4. 'boundary step': (Optional) Since egs\_brachy scores phsp particles on the
   surface of a source, you may find that when you use a phsp source,
   particles get stuck at the geometry boundary when they are initialized. To
   combat this, before scoring a phsp particle egs\_brachy propagates the particle
   a small distance forward along its current direction of travel before writing it
   to the phase space file. By default this value is 1E-4 cm but you can make
   it smaller or larger if necessary.

5. 'print header': (Optional) Controls whether the iaea_print_header function
   is called during the outputResults. Options are `yes` and `no` (default).

6. 'delete job files after combining': (Optional) In a parallel run, controls
   whether the phase space files of the jobs are deleted once they have been
   combined into a single file (see Parallel runs below). Options are `yes` and
   `no` (default).

A complete phsp scoring block looks like:

\verbatim

    :start phsp scoring:
        phsp output directory = $EGS_HOME/egs_brachy/
        access mode = write
        print header = no
        kill after scoring = yes
        boundary step = 1E-6
    :stop phsp scoring:

\endverbatim

See
[eb_tests/phsp_scoring/phsp_score.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/phsp_scoring/phsp_score.egsinp)
for an example of scoring a phase space and
[eb_tests/phsp_run/phsp_run.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/phsp_run/phsp_run.egsinp) for an
example of running a phase space source.

#### Parallel runs

A phase space can be scored in a parallel run.  Each job writes its own file,
`<output name>_wN.phsp.IAEAheader/.IAEAphsp` for job `N` (the output name is
that of the input file unless another is given with `-o`), with its own number
of original histories.  When the results of the jobs are combined (by the last
job of the run, or by a run with `calculation = combine`), the particles of the
job files are copied to a single file, `<output name>.phsp.IAEAheader/.IAEAphsp`,
whose header holds the sum of the original histories of the jobs.  Use this
combined file as the source of later simulations.  The files are in the
`phsp output directory` or, by default, with the other output files of the run.

- By default the job files are kept, so the phase space takes twice the disk
  space.  With `delete job files after combining = yes`, they are deleted once
  the combined file holds their particles.
- With `access mode = append`, the particles of later runs with the same output
  name are added to those of the earlier runs.  If the job files are kept, the
  jobs also add them to their own files.
- With `access mode = write`, the combined file holds the particles of the jobs
  whose results are combined, and no others.  The new particles of a job replace
  its earlier ones.
- The job that combines the results at the end of a parallel run does not wait
  for the other jobs to finish writing their output.  If a job is left out
  (the list of combined files is printed in the log), combine the results
  again with `calculation = combine`.  This adds the particles of that job to
  the combined file, also if the files of the other jobs were deleted.
- With the uniform run control (`-u`, or `rco type = uniform`), the last job
  waits for the others.  If some of them end after it has combined the results, it
  combines the phase space files once more, when all the jobs have ended or at
  its last check.
- `<output name>.phsp.jobs`, beside the combined file, is the list of the jobs
  whose particles are in it.  Keep the two together: once the job files are
  deleted, nothing else tells which jobs are in the combined file.  A combined
  file from an earlier version of egs_brachy has no list.
- The particles of a job file are only added if they are not in the combined
  file.  It is therefore safe to combine the results more than once.  Note that a
  job that is run again with the same random number seeds writes the same
  particles, which are not added.
- Only one run at a time writes to the combined file: the others wait for it.
  This includes a run that is not parallel and has the same output name.  While a
  run writes to the file, there is a file `<output name>.phsp_combining.lock`.  A
  run that is stopped can leave this file, which then has no effect.  Some file
  systems of clusters do not support this.  The log then has a warning, and the
  job files are not deleted.
- A combined file that can be the only one with the particles of some jobs is
  not replaced.  This is the case if it is damaged, or if it has no list and
  there is no file of some of the jobs.  The log then says what to do, and all
  the files are left as they are.
- A relative `phsp output directory` is relative to the directory the jobs are
  started from: start all the jobs, and any later `calculation = combine`,
  from the same directory, or give an absolute path.
- Only the files of the jobs whose results are combined are used.  If the
  phase space file of one of these jobs is missing, or is not complete, a warning
  is printed and its particles and histories are left out of the combined file,
  which remains correctly normalized.  An incomplete file is not deleted.
- Do not concatenate job files by hand: the number of original histories in
  the header would be wrong, and with it the normalization of doses calculated
  from the file.

A phase space file can also be *used* as the source of a parallel run (see
\ref phspsources).


\subsection sourcedef Source definition

The `source definition` block for egs_brachy consists of 3 parts:

1. a standard egs++ `source` block which defines what the base particle source
   and spectrum will be (typically for brachy calculations this will be an
       isotropic  source).
2. a `transformations` input block which contains one or more
   EGS_AffineTransform input blocks to tell egs_brachy the location of all
   particle sources (this will usually be identical to the `inscribed geometry
       -> transformations` block for an egs_autoenvelope geometry and hence an
       external file and an `include file` directive should probably be used.)
3. a `simulation source` input item which is set to the name of the source
   defined in 1.
4. an optional `source weights` input item which is a list of relative
   statistical weights for each source. This input is described below in the
    `Variable source weights` section.


An example `source definition` block is shown below for a 6702 seed:
\verbatim

:start source definition:

  :start source:

      library = egs_isotropic_source
      name = 6702_spheres
      charge = 0

      # three spherical shell sources for 6702 Source
      :start shape:

          library = egs_shape_collection

          :start shape:
              library = egs_spherical_shell
              inner radius = 0.0299
              outer radius = 0.03
              midpoint = 0, 0, -0.11
          :stop shape:

          :start shape:
              library = egs_spherical_shell
              inner radius = 0.0299
              outer radius = 0.03
              midpoint = 0, 0, 0
          :stop shape:

          :start shape:
              library = egs_spherical_shell
              inner radius = 0.0299
              outer radius = 0.03
              midpoint = 0, 0, 0.11
          :stop shape:

          probabilities = 1 1 1

      :stop shape:

      :start spectrum:
          type = tabulated spectrum
          spectrum file = $HEN_HOUSE/spectra/I125_TG43.spectrum
      :stop spectrum:

  :stop source:

  :start transformations :
      :start transformation:
          translation = -2,-2,-2
      :stop transformation:
      :start transformation:
          translation = -2,-2,-1
      :stop transformation:

      # more transformations...

  :stop transformations:

  simulation source = 6702_spheres

:stop source definition:

\endverbatim

\subsubsection srccoord Source coordinate transform

The optional `source coordinate transform` block maps all source locations
from the coordinate system used by the `transformations` block into the
simulation coordinate system. This is useful when source placements are
defined in a local frame (for example, seed positions relative to an eye
plaque) and a separate transform places the plaque in the simulation.

The block contains exactly one standard egs++ `:start transformation:` input.
At initialization, egs\_brachy composes this transform with each entry from
`transformations` so that the world source location is
\f$ T_{\mathrm{world},i} = T_{\mathrm{coord}} \cdot T_{\mathrm{seed},i} \f$.
This matches the geometry workflow where `egs_gtransformed` wraps an
`egs_autoenvelope` containing transformed seeds.

An example for an eye plaque simulation is distributed with egs\_brachy as
[COMS16mm-I125-6711-hetero-splitTransforms.egsinp](lib/geometry/eye_plaques/sample%20eye%20plaque%20input%20template%20%20files/COMS16mm-I125-6711-hetero-splitTransforms.egsinp).
Local seed placements come from
[COMS16mm](lib/geometry/transformations/eye_plaques/COMS16mm); the shared
applicator pose is in
[COMS16mm_example_pose](lib/geometry/transformations/eye_plaques/COMS16mm_example_pose)
(referenced from both the outer `egs_gtransformed` wrapper and
`source coordinate transform`). For setups in which the autoenvelope base
geometry is the untransformed plaque, the pose file can instead be
[COMS16mm_phantom_pose](lib/geometry/transformations/eye_plaques/COMS16mm_phantom_pose).

\verbatim

:start source definition:

  :start source:
      library = egs_isotropic_source
      name = 6711
      ...
  :stop source:

  :start transformations:
      include file = $EGS_HOME/egs_brachy/lib/geometry/transformations/eye_plaques/COMS16mm
  :stop transformations:

  :start source coordinate transform:
      :start transformation:
          include file = $EGS_HOME/egs_brachy/lib/geometry/transformations/eye_plaques/COMS16mm_example_pose
      :stop transformation:
  :stop source coordinate transform:

  simulation source = 6711

:stop source definition:

\endverbatim

The existing `transformations` block is unchanged and remains required for
backward compatibility. Do not use `egs_transformed_source` for this
workflow; egs\_brachy applies source placements from the `transformations`
block after sampling the base source.

The intended workflow uses the same two-level transform structure in both
the geometry definition and the source definition. Seed positions relative
to an applicator (for example, an eye plaque) are listed once, typically
via the same `include file` in both places. In the geometry block, an
`egs_autoenvelope` inscribes each seed in the applicator using those local
transforms. An outer `egs_gtransformed` wrapper around the autoenvelope
assembly then applies the applicator pose in the simulation frame (see
[COMS16mm-I125-6711-hetero-splitTransforms.egsinp](lib/geometry/eye_plaques/sample%20eye%20plaque%20input%20template%20%20files/COMS16mm-I125-6711-hetero-splitTransforms.egsinp)
for a worked example). In the source definition, the `transformations` block
lists the same local seed placements, while `source coordinate transform`
carries the same affine transform as the outer `egs_gtransformed` wrapper.
The per-seed geometry inscriptions and the source `transformations` entries
must agree; the outer `egs_gtransformed` and `source coordinate transform`
blocks must agree with each other.

A regression test in `eb_tests/source_coordinate_transform/` verifies that
composed transforms reproduce the `seeds_in_xyz` gold-standard dose. When a
coordinate transform is applied, egs\_brachy reports it under
`egs_brachy Source Information` in the run log.

\subsubsection overlap Checking for overlapping sources

egs\_brachy can optionally run a Monte Carlo calculation (similar to volume
    correction routines) to try to determine if any sources are overlapping. To
run this check at the beginning of your simulation add a `source overlap check`
input block to the the `source definition` section.  

A sample `source overlap check` block looks like:

\startverbatim

    :start source overlap check:

        check source overlaps = yes  # yes or no (default)

        warning mode = fatal  # fatal (default) or warning. 
                              # fatal kills the simulation, warning allows it to continue but prints a warning

        density of random points (cm^-3) = 1E6  # density of points to use for checking for overlap

        # bounding shape to use for generating random points around source
        # (the library boundary.shape files are enclosing boxes)
        :start shape:
            library = egs_box_shape
            box size = 0.082 0.082 0.452
        :stop shape:

    :stop source overlap check:

\endverbatim

\subsubsection varweight Variable source weighting

In order to simulate sources with different activity levels you can add a
`source weights` input to the `source definition` section.  For example, if you
have a simualtion with two sources, the first of which has three times the
activity of the second, you would set the following source input:

\verbatim

:start source definition:

  :start source:

      library = egs_point_source
      name = pt_source
      charge = 0
      position = 0 0 0

      :start spectrum:
          type = tabulated spectrum
          spectrum file = $HEN_HOUSE/spectra/I125_TG43.spectrum
      :stop spectrum:

  :stop source:

  :start transformations :
      :start transformation:
          translation = 0 0 -1
      :stop transformation:
      :start transformation:
          translation = 0 0 1
      :stop transformation:
  :stop transformations:

  simulation source = pt_source

  source weights = 3 1 # give source at (0, 0, -1) three times the weight of source 2

:stop source definition:

\endverbatim

egs_brachy uses these weights to assign the initial statistical weight of the
particles originating in a source.  With particle recycling (see \ref
recycling), every history is used at all the sources: it is started with the
mean weight of the sources, and each copy of a particle gets the weight of the
source that it is placed at.  The `superposition` run mode is different: the
copies stay at the active source and have its weight.  If the `source weights`
input is missing all sources are given equal weighting.  If the number of inputs
for source weights is less than the number of sources, the missing inputs will be
assumed to be 1.  If there are more weights than sources, the surplus weights are
not used and egs_brachy prints a warning.  See
[eb_tests/variable_activity/variable.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/variable_activity/variable.egsinp)
for an example.

When the `superposition` run mode is used, the `source weights` input
represents relative dwell times (e.g. for a stepped Ir192 HDR source) rather
than different activity levels.  See
[eb_tests/stepped_source/stepped.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/stepped_source/stepped.egsinp)
    for an example of this feature.


\subsubsection phspsources Phase Space Sources

Using an IAEA phase space source in egs_brachy is just a matter of
setting the `source` input block to use the eb_iaeaphsp_source type like so:


\verbatim

:start source definition:

    :start source:
        library = eb_iaeaphsp_source
        name = 6702
        header file = $EGS_HOME/egs_brachy/iaea.phsp.IAEAheader
    :stop source:

    :start transformations :
        include file = $EGS_HOME/egs_brachy/lib/geometry/transformations/125seeds_1cm_grid
    :stop transformations:

    simulation source = 6702

:stop source definition:

\endverbatim

See the eb_iaeaphsp_source documenation for more information on the inputs and
[eb_tests/phsp_run/phsp_run.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/phsp_run/phsp_run.egsinp) input file
for an example of this feature.

Doses calculated with a phase space source are normalized to the number of
original histories that created the file, scaled by the fraction of the file
that was read (see \ref dosenorm).  This relies on the number of original
histories recorded in the IAEA header, which egs\_brachy writes when it scores
a phase space.  egs\_brachy applies this normalization to the
`eb_iaeaphsp_source`, `iaea_phsp_source` and `egs_phsp_source` libraries.

In a parallel run, the phase space file is divided between the jobs so that no
two jobs read the same particles: the file is split in as many parts as there
are chunks of histories (job control file run control, the default) or jobs
(uniform run control, `-u`), and each job reports the records it uses
(`EB_IAEASource: using phsp records ... to ...`).  If a job needs more
particles than its part of the file holds, it restarts from the first record of
its part and prints a message; the particles are then reused and the
statistical uncertainties are underestimated unless particle recycling is used.
With the job control file run control, if the number of histories is not a
multiple of the number of chunks (jobs times chunks per job, 10 by default),
the histories left over are run from the last part of the file, which is then
read by two chunks.  Choose a number of histories that is a multiple of the
number of chunks to avoid this.

A restarted run (`calculation = restart`) continues from the record at which
the earlier run stopped, so that it does not use the same particles again.  In
a parallel run with the job control file run control, each chunk of a
restarted run continues in its part of the file (`EB_IAEASource: restarted
run, starting from record ...`).  The uniform run control (`-u`) does not
restart runs: it starts a fresh simulation.

Particles written to a phase space by the same history are correlated, most of
all when the phase space is scored with bremsstrahlung splitting or cross
section enhancement (e.g. around a miniature x-ray tube), where one electron
writes many photons.  egs\_brachy flags the first particle written from each
history, and `eb_iaeaphsp_source` (like `iaea_phsp_source`) delivers the
particles of a history together, so that uncertainties are calculated from the
independent histories.  These are the original histories that the particles read
from the file stand for, including those that wrote no particle to it.  Their
number is printed as `Independent histories` at the end of the run.  If a run
reads only a small part of the file, the uncertainties are too large in regions
where a large part of the particles score, e.g. in a large voxel near the source:
they include the variation of the number of particles per original history, which
is known from the whole file.

Phase space files scored by earlier versions of
egs\_brachy do not record which particles belong together when they hold
particles with a weight below 1: `eb_iaeaphsp_source` then treats every
particle as an independent history and warns that uncertainties are
underestimated (by a factor of 2 to 4 in a test with photons split 100 times
scored in large voxels).  Doses are not affected.  Score such a phase space
again to obtain correct uncertainties, and do not use it with
`iaea_phsp_source`, which would lump its split particles into far too few
histories.  The number of
histories reported as `current case` at the end of a run using a phase space
source is the number of histories delivered, not the number of particles read.

It should be noted that phase space sources are treated slightly differently
than other source types when particle recycling is enabled. This is discussed
below in the particle recycling section.


\subsection transport Transport Parameters

egs_brachy has a couple of extra optional transport parameters.

1. `Fluorescent Photon Cutoff` which will kill all fluorescent photons with
   energy less than or equal to the cutoff energy.
\verbatim

:start MC transport parameter:

    Global ECUT                    = 1.512
    Global PCUT                    = 0.001
    # ...
    Fluorescent Photon Cutoff      = 0.005 # kill all flu. photons with E <= 5keV

:stop MC transport parameter:

\endverbatim

2. `Source ECUT` & `Source PCUT` these two transport parameters allow you to
   set ECUT and PCUT to different values within the source compared to elsewhere. This is required
   for x-ray source simulations (see e.g.
       [eb_tests/brem_cyl/brem_cyl.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/brem_cyl/brem_cyl.egsinp)).

\verbatim

:start MC transport parameter:

    Global ECUT                    = 1.512
    Global PCUT                    = 0.001
    Source ECUT                    = 0.512
    Source PCUT                    = 0.001

:stop MC transport parameter:
\endverbatim

   The source cutoffs must not be lower than the production thresholds AE and AP of
   the media, because the cross section data of a medium start at AE and AP. egs_brachy
   stops with an error at start-up otherwise. When the media are defined in the input
   file and the media definition gives no `ae` or `ap`, EGSnrc sets them to `Global ECUT`
   and `Global PCUT`. An input with a source cutoff below the global one must therefore
   set `ae` (or `ap`) explicitly in the media definition, as the linked `brem_cyl.egsinp`
   does:

\verbatim

:start media definition:

    AE = 0.512
    AP = 0.001
    ...

:stop media definition:
\endverbatim

   With a PEGS4 data file, AE and AP are those of the data file.

\subsection varreduction Variance Reduction

\subsubsection recycling Particle Recycling

egs_brachy has the ability to reuse particles which escape from the source
geometry an arbitrary number of times. With particle recycling enabled,
egs_brachy detects (in ausgab) when a particle is escaping the source, and then
adds Nrecycle new particles to the top of the stack at the location of
each source in the simulation.

This can increase the efficiency of a
simulation where only a fraction of particles are escaping the source geometry
(since particles which don't escape the source geometry are 'wasted' because
 they don't contribute to dose in the phantom).

In order to enable source particle recycling you must include a `particle recycling`
block in the `variance reduction` block.

\verbatim


:start variance reduction:
    :start particle recycling:
        times to reuse recycled particles = 10
        rotate recycled particles = yes
    :stop particle recycling:
:stop variance reduction:

\endverbatim

If `rotate recycled particles` is set to yes, each particle will be rotated
by an arbitrary angle about the z-axis prior to being reused. (If
`times to reuse recycled particles` is greater than 1, particle rotation is
enforced).

The rotation is only right for a source that is symmetric about its z-axis. The
particles are rotated and the source is not: with a source that has a shield on
one side, for example, the dose is an average over all angles of the shield.
egs_brachy therefore compares the source geometries with themselves after
rotations by random angles, with 10 000 random straight paths through them at
the first source location. If more than 1% of the paths have another length in one
of the media, by more than 0.003 cm, the source is not symmetric and the simulation
stops. The log has the result (`Source symmetric about its axis`). A source that is
not at the same place as its geometry also gives this result: the transformations
in the `source definition` and those of the source geometry have to be the same.
Otherwise, there are three ways to go on:

- For the dose of the source as it is placed, recycle without rotation:
  `times to reuse recycled particles = 1` and `rotate recycled particles = no`. With
  one source, or in superposition mode, this is the same as no recycling.
- If the source itself is symmetric, and is in a shield or an applicator that is
  not, only list the source in `source geometries`. The particles are recycled
  where they leave these geometries for the first time, so before they reach the
  shield, and they can be rotated. The shield or the applicator then needs an
  `extra volume correction`. Do not do this for a shield that moves with the source
  if the source locations are closer together than the shield is long (see
  \ref supervc).
- For the average over all angles, for example for sources whose angle in the
  patient is not known, add `allow asymmetric source = yes` to the
  `particle recycling` block. The simulation then runs, with a warning.

In the source library, the CivaString and CivaThin models are not symmetric about
their axis. The test is only of the geometry: a distribution of activity, or a
phase space, that is not symmetric about the axis is not detected.

The results of an earlier simulation can still be continued, combined and analyzed
if the source is not symmetric. There is only a warning then. Do not change the
`particle recycling` block for this: the dose is normalized with the number of
times that the particles are reused in the input.

Examples of particle recycling may be seen in the following test files:
[eb_tests/phsp_run/phsp_run.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/phsp_run/phsp_run.egsinp),
[eb_tests/recycling/recycling.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/recycling/recycling.egsinp),
[eb_tests/tg43mode_recycle/tg43mode_recycling.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/tg43mode_recycle/tg43mode_recycling.egsinp),
[eb_tests/variable_w_recycling/variable_w_recycling.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/variable_w_recycling/variable_w_recycling.egsinp),
[eb_tests/recycling_asymmetric_source/recycling_asymmetric_source.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/recycling_asymmetric_source/recycling_asymmetric_source.egsinp).


#### Particle Recycling with PHSP Sources

Phase space particles are scored once they've already escaped the source and
therefore particles from a phsp source will be initiated outside of sources.
Because of this phsp particles never escape the source and trigger the
recycling routines in ausgab.  Instead, at the beginning of each history a
single particle is retrieved from the phase space file and then NRecycle copies
of the particle are made and placed at the location of all the sources (so the
    history starts with NRecyle\*NSource particles on the stack rather than
    just a single particle).

#### Particle Recycling and Superposition Mode

Currently when running in superposition mode recycled particles are only
generated for the currently active source rather than all source locations (
    i.e. when a particle escapes a source only `Nrecycle` particles are created
    rather than `Nrecycle*Nsource`). The particles are generated at the first source
location, with only the source of that location present.

\subsubsection rangerejection Range Rejection

Range rejection is enabled outside of sources and disabled within
sources by default in egs_brachy. The default maximum range rejection
energy is set to 2.511 MeV (including rest mass). In other words, by
default range rejection is applied to electrons in the phantom with
kinetic energy lower than 2 MeV.  To enable or disable range rejection
within sources, or outside of sources, use the `source range rejection`
and `global range rejection` inputs, respectively.

Range rejection within a source also discards the bremsstrahlung and
fluorescence that the discarded electrons would make in it. On the other hand, in a
simulation with electron transport, following these electrons can take most of
the computing time: some Ir-192 simulations with a small phantom are several
times faster with `source range rejection = yes`. The setting to use depends on
the source:

- For a source that emits photons, such as Ir-192 or Co-60, turn it on. Only the
  electrons that cannot leave their region are discarded, and the photons that
  they would make add little to the dose: about 0.1% for an Ir-192 HDR source.
- For x-ray sources, whose photons are made by electrons in the target, keep it
  off.
- For sources that emit electrons, such as beta eye plaques, keep it off. The
  dose within the range of the electrons is the same with it on, but part of the
  bremsstrahlung dose beyond is lost.

It makes no difference for simulations that do not follow electrons in the
source, such as those with the `low_energy_default` and `high_energy_default`
files of `lib/transport`.

The `source range rejection max energy` and `global range rejection max
energy` inputs are used to set the maximum energy of electrons (in MeV,
    including rest mass) to use range rejection with.

\verbatim

:start variance reduction:
    global range rejection = yes
    global range rejection max energy = 0.611
    source range rejection = yes
    source range rejection max energy = 0.516
:stop variance reduction:

\endverbatim


\subsubsection photonwalk Photon Walk

With `photon walk = yes`, a photon goes straight to its next interaction through
all the voxels on the way, instead of taking a step for each voxel. The
tracklength dose is scored in each of these voxels. This is not an approximation:
the free path and the interactions are sampled as before, with the same random
numbers. It makes simulations with many small voxels faster: in rz phantoms with
voxels of 0.1 mm, about 4 to 5 times for photons only, and about 2 times for Co-60
with electron transport; in xyz and spherical phantoms with voxels of 0.1 to 1 mm,
2 to 4 times and 1.6 to 1.7 times.

The walk changes only the CPU time: the variance for a given number of histories
stays the same. The input is in the `variance reduction` block with the other
options that make simulations more efficient.

\verbatim

:start variance reduction:
    photon walk = yes
:stop variance reduction:

\endverbatim

The default is `no`. The simulation stops, and says why, if it does not have
all of the following:

- `run mode = normal`, one phantom and one source location;
- a phantom of one medium, without density scaling, and with nothing in it except
  the source geometries: `egs_rz`, `EGS_XYZGeometry`, or `egs_spheres` with the
  center at the origin;
- a source volume correction whose shape is a box, a cylinder or a sphere that
  holds everything listed in `source geometries`: photons take normal steps in
  and around it;
- `score tracklength dose = yes`, without extra scoring regions, spectra, phase
  space scoring or ausgab objects;
- no moving geometries or sources.

The simulation also stops if it finds a part of the source geometries outside the
shape. It looks at a million points or more at the start, and where photons go
during the run. A small part that is away from the shape can be missed: in a
phantom of 30 cm, one of 1 mm radius was not found in a million histories. Check
that the shape holds the whole source.

Without electron transport, the doses are the same as with `photon walk = no`,
except for rounding in a few voxels. With electron transport, rounding changes
the random numbers that the electrons use, so the doses agree within their
uncertainties. The step counts of photons in the output are lower.

\subsubsection bremsplit Bremsstrahlung Splitting

To enable brem splitting in egs_brachy set  the `split brem photons` input to
something greater than 1 in the `variance reduction` block.

\verbatim

:start variance reduction:
    split brem photons = 100
:stop variance reduction:

\endverbatim

See [eb_tests/brem_cyl/brem_cyl.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/brem_cyl/brem_cyl.egsinp) for
an input file that uses brem splitting.

\subsubsection bcse Bremsstrahlung Cross Section Enhancement

To enable bremsstrahlung cross section enhancement in egs_brachy add a
`bcse medium` input item in the `variance reduction` block.  The format
of the input is `medium_name enhancement_factor`.

\verbatim

:start variance reduction:
    split brem photons = 100
    bcse medium =  Ti10W90 100
:stop variance reduction:

\endverbatim

\subsubsection russianroulette Russian Roulette

Russian roulette is activated automatically when BCSE is used, and
`russian roulette = no` does not turn it off in that case. With brem splitting
alone it is off by default, and can be turned on with the `russian roulette`
input in the `variance reduction` block.

\verbatim

:start variance reduction:
    split brem photons = 100
    russian roulette = yes
:stop variance reduction:

\endverbatim

Each charged particle set in motion by a photon interaction then survives with
a probability of 1/(splitting number × BCSE factor), and the weight of the
survivors is increased to compensate. This affects the efficiency of the
simulation, not the expected dose. It is mainly useful when the dose of
interest comes from the split photons, as in miniature x-ray tubes.

\subsection voxvc Voxel volume correction details

egs_brachy has three methods available for doing voxel volume correction
calculations in rectilinear, cylindrical and spherical geometries.  There is a
'fast' method that uses the same technique described in the egs_autoenvelope
documentation and a more general purpose routine which can be used for larger
volumes with multiple overlapping phantom geometries. For rectilinear phantoms
the general purpose routine can trace rays along the voxel rows instead of
sampling random points (see \ref voxrayvc), which is much faster for large
objects such as applicators and eye plaques. In addition to those two
methods, corrected voxel volumes can be precomputed (either manually or by
egs\_brachy) and read from a file. Finally, there is a fourth method,
`phantom region volumes` that can be used to specify manually calcualted
voxel volumes in the input file for other geometry types (e.g. conical
 geometries).

See [eb_tests/volume_correction/vc.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/volume_correction/vc.egsinp) for
examples of the fast & general volume correction methods.

\subsubsection coverthresh Total coverage threshold

Volume correction uses Monte Carlo sampling to estimate how much of each phantom
voxel remains available for dose scoring after subtracting overlapping geometry
(sources, applicators, etc.). For voxels that are almost entirely occupied, the
tiny uncorrected volume that remains can produce dose values with very large
statistical uncertainties.

The optional input `total coverage threshold %` controls when a voxel is treated
as fully covered and its corrected volume set to zero (so no dose is scored there).
If the estimated uncorrected fraction of the nominal voxel volume is at most
`(100 - threshold)` percent, the voxel is zeroed. With the default `99.9`, voxels
with 0.1% or less of their nominal volume remaining are zeroed; with `98`, voxels
with 2% or less remaining are zeroed. A lower threshold is sometimes used for
complex applicators such as eye plaques, where slightly more aggressive zeroing
avoids unreliable dose in thin voxels at geometry boundaries.

This input may appear in either `:start source volume correction:` or
`:start extra volume correction:` blocks. Values may be given as a percentage
(`99.9`, `98`) or as a fraction between 0 and 1. If omitted, egs_brachy uses
99.9%.

See [vc.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/volume_correction/vc.egsinp)
for a test input with a non-default threshold on an `extra volume correction`
block, and the eye-plaque template
[BEBIG16mm-hetero-I125-S06_3rdSeedActive-.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/lib/geometry/eye_plaques/sample%20eye%20plaque%20input%20template%20%20files/BEBIG16mm-hetero-I125-S06_3rdSeedActive-.egsinp)
for a clinical geometry example using `98`.

\verbatim

:start volume correction:

    :start extra volume correction:

        correction type = correct
        density of random points (cm^-3) = 1E8
        total coverage threshold % = 98   # zero voxels with <= 2% uncorrected volume

        :start shape:
            library = egs_box_shape
            box size = 4
        :stop shape:

    :stop extra volume correction:

:stop volume correction:

\endverbatim

\subsubsection sourcevc Fast voxel volume corrections for sources

The input block for this type of volume correction looks like:

\verbatim

:start volume correction:

    :start source volume correction:

        correction type = correct # optional: none(default), correct, zero dose
        density of random points (cm^-3) = 1E7 # optional random point sampling density defaults to 1E8

        total coverage threshold % = 99.9 # optional level of voxel coverage before it is considered totally covered
                                          # if a voxel is more than 99.9% (default) covered then it's volume is set to 0

        # shape which encloses the whole source: a box, so that Sobol is used
        # (the library boundary.shape files are such boxes)
        :start shape:
            library = egs_box_shape
            box size = 0.082 0.082 0.452
        :stop shape:

        # optional rng definition
        :start rng definition:
            type = sobol
            initial seed = 1234
        :stop rng definition:

        # -or- #
        :start rng definition:
            type = ranmar
            initial seeds = two integers
        :stop rng definition:

    :stop source volume correction:

:stop volume correction:
\endverbatim

The shape must hold everything that is listed in `source geometries`, placed as
it is at the first source location. If a sleeve or a coating is added to a source
of the library and listed there, the `boundary.shape` file of the source is too
small, and a larger shape is needed. The random points are only sampled inside
the shape, so that the parts of the source outside of it are not taken off the
voxel volumes. The volumes of the voxels that hold them are then too large, and
their doses too low. egs\_brachy looks for such parts before the correction, and
gives a warning with the names of the geometries and how far they reach outside
the shape. This is done for a box, a cylinder (without a `phi range`) and a
sphere, and does not change the results of the run.

\subsubsection genvc General purpose volume corrections

The general purpose algorithm is similar, except any geometry region within
the bounding shape will have its region volume corrected
Currently the shape must be a cylinder, a sphere or a box.

If a source volume correction is also requested, the sources are left to it:
the general purpose correction then only removes what else covers a voxel, and
takes it off the volume the source correction left. A voxel that holds both a
source and part of another object is therefore corrected for both, whether or
not the bounding shape of the general purpose correction contains the source.
If no source volume correction is requested, sources inside the bounding shape
are corrected for by the general purpose correction, as any other object.

The input block for the general purpose volume corrections is shown below:

\verbatim

:start volume correction:

    :start extra volume correction:

        correction type = correct # correct, none, zero dose
        density of random points (cm^-3) = 1E5
        total coverage threshold % = 98   # optional; see #coverthresh (default 99.9)

        # correct volume of region for all geometries within
        # x,y,z = +/- 2cm around origin
        :start shape:

            library = egs_box_shape
            box size = 4

            :start transformation:
                translation = 0 0 0
            :stop transformation:

        :stop shape:

    :stop extra volume correction:

:stop volume correction:

\endverbatim

\subsubsection voxrayvc Voxel ray volume corrections

For phantoms of type EGS_XYZGeometry, the general purpose volume correction can
use rays instead of random points. Rays are traced through the simulation
geometry along the voxel rows, in the x, y and z directions in turn. The parts
of a ray that are not in the phantom are covered, and the covered fraction of
a voxel is the mean covered fraction of the rays that pass through it. A first
pass sorts the voxels into uncovered, fully covered and partly covered, and
only the rows that hold partly covered voxels are traced in detail.

Compared to random points, the position along a ray is integrated exactly and
one ray serves every voxel of its row, so that large objects are corrected in
seconds rather than minutes. For the COMS 16 mm eye plaque template, 8 rays per
voxel edge take about one second and give volumes at least as accurate as
1E9 random points per cm^3, which take about ten minutes.

The method, the uncertainty it reports on the corrected volumes, and its
validation are described in full in report CLRP-26-01: MJP Chamberland, The
voxel ray method for volume correction in egs_brachy, Report CLRP-26-01,
Carleton Laboratory for Radiotherapy Physics, Carleton University, Ottawa,
Canada (2026)
([pdf](https://clrp-code.github.io/egs_brachy/pdf/CLRP-26-01_voxel_rays.pdf)).

The method is selected with `method = voxel rays` in the `extra volume
correction` block:

\verbatim

:start volume correction:

    :start extra volume correction:

        correction type = correct # correct, none, zero dose
        method = voxel rays       # random points (default), voxel rays

        rays per voxel edge = 8   # optional (default 8, at least 2)
        ray subsets = 8           # optional (default 8, between 2 and 8)

        # the voxels this box touches are the ones that get corrected
        :start shape:

            library = egs_box_shape
            box size = 3.7 3.7 14.1

            :start transformation:
                translation = 0 0 0.9
            :stop transformation:

        :stop shape:

        # optional: ranmar seeds for the positions of the rays
        :start rng definition:
            type = ranmar
            initial seeds = two integers
        :stop rng definition:

    :stop extra volume correction:

:stop volume correction:

\endverbatim

- `rays per voxel edge` sets the number of rays: its square per voxel, direction
  and subset. The error on the covered fraction of a partly covered voxel is
  about 0.5% of the voxel volume with 4 and 0.15% with 8, and the time taken
  goes as the square.
- `ray subsets` is the number of independent sets of rays, each with its own
  random offset. The spread between them gives the uncertainty on each
  corrected volume, which is added to the uncertainty on the dose in the same
  way as for random points.
- The bounding shape must be a box. It is placed with a `transformation`
  input and may be rotated; a `midpoint` input is ignored for a box. The box
  only selects the voxels to look at: a voxel it touches is corrected for
  everything that covers it, inside the box or not. Sources in those voxels
  count as covering them, unless a source volume correction is also
  requested: the sources are then left to it, as for random points.
- All phantoms must be of type EGS_XYZGeometry (the voxels do not have to be
  of equal size). For other phantoms use random points.
- A small isolated object can be missed if it fits between the rays of all
  three directions and is more than a voxel away from any other surface. With
  the default 8 rays per voxel edge, this can happen to objects smaller than
  about 1/8 of the voxel size in every dimension, for example a sphere of
  0.1 mm diameter in 1 mm voxels. Wires are found down to a much smaller
  width, but very thin ones can still be missed: in tests with 1 mm voxels and
  the default 8 rays, wires lined up with the grid were all found at a width
  of 0.02 mm, but 17 of 36 were missed at 0.005 mm (report CLRP-26-01). Use
  more rays per voxel edge if such small objects matter.
- The positions of the rays are the same for every job of a parallel run
  unless the seeds are changed, so that all jobs use the same volumes.
- `method = voxel rays` is not available for the `source volume correction`.

See [ex_hdr_source_with_applicator_voxel_rays.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/lib/examples/ex_hdr_source_with_applicator_voxel_rays.egsinp)
for an example with an applicator,
[eb_tests/volume_correction_voxel_rays/vr.egsinp](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/volume_correction_voxel_rays/vr.egsinp)
for a test with nested phantoms, and the eye plaque input templates in
`lib/geometry/eye_plaques`.

\subsubsection vcfile Volume calculations from file

You can also use precomputed volume corrections by using a 'volume correction
from file' input.

The input block specifies one or more 'phantom file' inputs with two strings.
The first string is the name of the phantom to set the volumes for and the second
string is the file to read the volumes from.  egs\_brachy will automatically
determine whether the file is in text or gzip mode.

\verbatim

:start volume correction:

    :start volume correction from file:

        phantom file = phantom1 your_precomputed_phantom1_volumes.volcor
        phantom file = phantom2 your_precomputed_phantom2_volumes.volcor

    :stop volume correction from file:

:stop volume correction:

\endverbatim

To create your own volcor text files, create a text file in the format:

\verbatim

NRECORDS
REG_NUM_1 REG_1_VOLUME REG_1_UNCERTAINTY
REG_NUM_2 REG_2_VOLUME REG_2_UNCERTAINTY
...
REG_NUM_N REG_N_VOLUME REG_N_UNCERTAINTY

\endverbatim

The volumes are in cm^3 and the uncertainties are relative (0.001 is 0.1%); give
0 for a volume that is known exactly. For example the following file:

\verbatim

3
5 0.5 0
13 1.0 0.001
1000 2.5 0.002

\endverbatim

would set regions 5, 13 and 1000 to volumes 0.5 cm^3, 1 cm^3, 2.5 cm^3 of
whichever phantom it was assigned to. The path of the file can contain environment
variables such as `$EGS_HOME`.

The region numbers are those of the regions in the phantom, starting at 0, not
those in the simulation geometry. egs\_brachy stops when a number is not that of
a region of the phantom or is in the file twice, which usually means that the file was
made for another phantom.

\subsubsection supervc Volume corrections in superposition runs

In a superposition run only one source is present in each history. Dose is
scored with the volume that the voxel has in that history: its volume, less the
part taken up by other objects (found by the `extra volume correction`), less
the part that the present source takes from the phantom (found by the `source
volume correction`). A source inside another object, such as an HDR source in
the lumen of a needle, takes nothing from the phantom: include both corrections
for such a geometry. An object that is inscribed in the source envelope
together with the source, such as a sleeve, is only there while its source is;
the `extra volume correction` must reach it at every source location, unless it
is listed in `source geometries` and enclosed by the shape of the `source volume
correction`. List it there if the source locations are closer together than the
object is long. The volumes that egs\_brachy prints, and writes to volume
correction files, have the volume of every source taken off.

Volumes read from a file are taken to be volumes of that kind. If the source
volume correction is run as well, the volume of the absent sources is added to
them for each history. With a file alone, egs\_brachy does not know how much of
a voxel the present source takes up, and uses the full volume of a voxel while
an absent source is listed for it. The doses of voxels that hold parts of
several sources, or of a source and another object, are then not exact: run the
source volume correction as well. The same holds for an `extra volume correction`
without a source volume correction. egs\_brachy prints a warning in both cases if a
source can be in a voxel with a corrected volume. The source volume correction is
not needed when the sources stay outside of the phantom, for example in a needle or
an eye plaque. A volume given in a `phantom region volumes` block is used as given in every history.

The uncertainty of the dose in a voxel includes that of its volume. In a voxel
that holds the sources of several locations, it is the largest of the
uncertainties of the volumes with one source present, which differs from the
printed uncertainty of the volume with every source taken off.

\subsubsection rngvc Random Number Generator for volume corrections

If a box is used as the volume correction shape,
volume corrections will use a Sobol Quasi Random Number Generator by
default. For all other shapes the regular Ranmar RNG will be used (the Sobol
 generator only works for Cartesian coordinate systems). The RNG can
be overridden as show in the example above.

The uncertainty reported on a corrected volume assumes independent random
points. Sobol points cover the shape more evenly, so the volumes converge
faster than that uncertainty suggests: with the Sobol generator the reported
volume uncertainty, and the part of the dose uncertainty that comes from it,
is generally an overestimate. Use the Ranmar generator if the reported
uncertainty needs to describe the actual scatter of the volumes.


\subsubsection vcuser Manually specifying voxel volumes

For calculating dose in phantoms which are not rectilinear, cylindrical, or
spherical you may use `phantom region volumes` blocks to specify the the volume
of one or more regions in a phantom (note, it will also work in e.g.
    rectilinear phantoms, it's just not generally needed). The format of these
blocks is:

\verbatim

:start volume correction:

    :start phantom region volumes:
        phantom name = <phantom_name>
        region numbers = r_1 r_2 ... r_i ... r_N
        region volumes = V_1 V_2 ... V_i ... V_N
    :stop phantom region volumes:

:stop volume correction:

\endverbatim

for example to specify volumes of 0.5cm^3 and 1cm^3 for regions 1 and 3
respectively in a phantom called `my_phantom` you would do:

\verbatim

:start volume correction:

    :start phantom region volumes:
        phantom name = my_phantom
        region numbers = 1 3 
        region volumes = 0.5 1
    :stop phantom region volumes:

:stop volume correction:

\endverbatim

if you try to calculate dose in a geometry type that doesn't support automatic
volume calculations without including a `phantom region volumes` block or a
volume correction file for it, egs\_brachy will print a message and terminate.
Without any `volume correction` block, the simulation runs, with a warning that no
dose is scored in that phantom.

The region numbers are those of the regions in the phantom, starting at 0. egs\_brachy
stops when a number is not that of a region of the phantom or is given twice. A
composite geometry such as a CD geometry can leave some numbers unused; these are
not regions either. In a geometry type that needs its volumes from the input, no
dose is scored in a region without a volume, and a warning lists these regions.

\subsection outputfiles Output files


\subsubsection dosefiles 3ddose files

A 3ddose file will be output for every phantom geometry named in the
`geometry definition -> phantom geometries` input item.  The filename
format of these 3ddose files is `{input_file}_{phantom_name}.3ddose` where
`{input_file}` is replaced with the name of the simulations input file and
`{phantom_name}` is replaced with the name of the phantom.

If `score energy deposition = yes` is set, a second 3ddose file with dose from
interaction scoring will be output to `{input_file}_{phantom_name}.edep.3ddose`
as well.

The 3ddose file format is described in section 6.2 of the [egs\_brachy manual](https://clrp-code.github.io/egs_brachy/pdf/egs_brachy_user_manual.pdf).
By default, the doses are reported in units of Gray per effective history per
source (see \ref dosenorm below). With an `absolute dose` block in the scoring
options (see \ref absdose below), the doses are absolute doses in Gy. A
`dose scaling factor` can also be used to convert the results to absolute dose
as per the section on absolute dose of the egs\_brachy manual.

If `score scatter dose` is enabled, egs\_brachy will score primary, single
scattered and multiple scattered dose (normalized to total radiant energy) and
output them to 3ddose files with the format `{input_file}_{phantom_name}.{pr,ss,ms,to}.3ddose`
The units of the doses are Gray per radiant energy (Gy/R) or simply inverse grams (g^-1).
The radiant energy is the sum of the kinetic energies of all particles that leave the source.

A particle that leaves the source is primary until it interacts outside of the source.
The interactions that count are those of photons and the annihilation of positrons.
Each one counts once: the fluorescent photons that follow a first interaction are single-scattered,
as is the Compton-scattered photon. A Compton event that EGSnrc rejects
(`Bound Compton scattering = On`) leaves the photon as it was, and does not count.
Bremsstrahlung does not count: the photons stay in the category of their electron.
The same holds for the fluorescent photons that follow electron impact ionization.

Note that for voxels with volume corrections, the uncertainty in the 3ddose
file represents the total uncertainty of the calculation which is the error on
the dose calculation added in quadrature to the error on the volume correction
calculation.


\subsubsection absdose Absolute dose

By default the doses are per history, and a relative dose distribution needs
nothing more. With an `absolute dose` block in the scoring options,
egs\_brachy converts the doses of a radionuclide source to absolute doses in
Gy:

\verbatim
:start scoring options:
    :start absolute dose:
        air kerma strength = 0.5      # in U
        treatment time = permanent    # or 'dwell times', or e.g. '30 d'
    :stop absolute dose:
    ...
:stop scoring options:
\endverbatim

Every dose is multiplied by

    (S_K / s_K) * tau * (1 - exp(-T / tau))

where S_K is the air-kerma strength, s_K the air-kerma strength per history of
the source model, tau the mean life of the nuclide (its half-life divided by
ln 2) and T the treatment time. For a permanent implant the last term is 1.

| Input | Meaning |
|-------|---------|
| `air kerma strength` | (Required) The air-kerma strength at the start of the treatment, in U (1 U = 1 cGy cm^2 / h). With several sources, it is that of the source with the largest weight, because doses are per history of that source (see \ref dosenorm) |
| `treatment time` | (Required) `permanent`, `dwell times`, or a number followed by `s`, `min`, `h` or `d` |
| `air kerma per history` | (Optional) s_K in Gy cm^2. By default it is read from the source model |
| `half-life` | (Optional) A number followed by `s`, `min`, `h`, `d` or `y` (days if there is no unit). By default it is read from the half-life file, for the nuclide of the source model |
| `half-life file` | (Optional) By default `$EGS_HOME/egs_brachy/lib/nuclides/half_lives.dat`, with half-lives from NNDC NuDat 3 |

The three kinds of treatment time:

- `permanent`: a permanent implant. Give `source weights` in proportion to the
  air-kerma strengths of the seeds if they differ.
- A time, e.g. `treatment time = 30 d`: a temporary implant in which all
  sources are in place for that time.
- `dwell times`: a stepping source in the superposition run mode. The
  `source weights` of the source definition are then the dwell times in
  seconds, and T is the longest of them. There must be one dwell time for
  each source position, none negative and at least one more than zero. (In
  other simulations, missing source weights are taken as 1; here that would
  invent a dwell time.) The decay of the source between the
  start of the treatment and each dwell is not applied: an Ir-192 source
  decays by 0.007% in 10 minutes. Where that matters, give weights that
  include the decay and use `dose scaling factor`.

The source models of the library carry what the conversion needs in a
`source data` block of their `.geom` file: the nuclide, the air kerma per
history and the spectrum it was calculated with. The block, its keys and where
to put it in your own source model are described in \ref sourcedata. It is
found through the `source geometries` input, so nothing is repeated in the
egsinp file. A source model without the block works as before; it is only
needed for this conversion, and `air kerma per history` and `half-life` can
be given in the `absolute dose` block instead.

The simulation stops before any history is run if the conversion would not be
right:

- The simulation source does not sample a tabulated spectrum with the same
  contents as the file named by `air kerma spectrum`. A spectrum of another
  type, such as `monoenergetic`, stops the simulation even if its input has a
  `spectrum file`. A history is one photon sampled from the spectrum, so
  the air kerma per history only holds for the spectrum it was calculated
  with; see [lib/spectra/README.md](lib/spectra/README.md), where two spectra
  of Pd-103 give values 11% apart. Giving `air kerma per history` in the block
  skips this check; the value must then be one calculated with the source of
  the simulation, e.g. for a phase-space source or `egs_radionuclide_source`.
- `dose scaling factor` is also given, or `score scatter dose` is on (those
  doses are per radiant energy, not per history).
- `dwell times` is used outside the superposition run mode, or the
  `source weights` are not one dwell time for each source position.
- The source geometries do not all have the same `source data`, or only some
  of them have it (see \ref sourcedata).
- A value is missing, is not a number, or is not finite and positive: the
  message says which one and where it is read from. A value given in the
  `absolute dose` block is never replaced by one from the library.

The egslog file lists every term of the conversion and where it was read from.
The metadata file of the dose records them in the `absolute dose` object of
`simulation`, and has `"unit": "Gy"` in `dose`. The same factor applies to the
energy deposition doses. Doses of electronic brachytherapy sources are not
converted by this block.

\subsubsection metadatafiles Metadata files

A small JSON file is written beside each output file of egs\_brachy, except the
egsdat file. It says what the file is, and which simulation and code it comes
from, so that the file can still be understood without its egslst file, also
when it is copied to another directory or used in another simulation. To turn
these files off:

\verbatim
:start scoring options:

    #...
    output metadata files = no

:stop scoring options:
\endverbatim

The metadata file has the name of the output file, without `.gz`, followed by
`.json`. In the name of a dose file, `.json` takes the place of `.3ddose`. For
an input file `my_input.egsinp` and a phantom named `phantom`:

| Output file | Metadata file | Object that describes the file |
|-------------|---------------|--------------------------------|
| `my_input.phantom.3ddose` | `my_input.phantom.json` | `dose` |
| `my_input.phantom.edep.3ddose` (or `to`, `pr`, `ss`, `ms`) | `my_input.phantom.edep.json` | `dose` |
| `my_input.phantom.egsphant` | `my_input.phantom.egsphant.json` | `egsphant` |
| `my_input.phantom.voxels` | `my_input.phantom.voxels.json` | `voxel info` |
| `my_input.phantom.volcor` | `my_input.phantom.volcor.json` | `volume correction file` |
| `my_input.surfcount.agr` (and other spectra) | `my_input.surfcount.agr.json` | `spectrum` |
| `my_input.phsp.IAEAphsp` and `.IAEAheader` | `my_input.phsp.json` | `phase space` |
| `my_input.pinit` | `my_input.pinit.json` | `initial particle positions` |

The metadata are written at the end of the run. The egsdat files, which only
egs\_brachy reads, have none: they hold the input checksums and the code
themselves. The files that egs++ and EGSnrc write, such as the log and particle
tracks, have none either.

Each metadata file starts with its `format`, e.g. `egs_brachy spectrum metadata`.
It is followed by the object in the last column of the table, with the name of
the output file in `file` and, except for doses, what it contains in `content`.
The other members of this object depend on the kind of file:

| Object | Content |
|--------|---------|
| `dose` | the type of scoring, the unit of the dose before the dose scaling factor is applied, the dose scaling factor, `"unit": "Gy"` if the doses are absolute (see \ref absdose), the number of effective histories and of sources (see \ref dosenorm), the maximum dose, the mean uncertainties, and the number of voxels with a volume correction |
| `voxel info` | the normalization of the doses in the file, as in `dose` |
| `volume correction file` | the number of voxels in the file. Of these, the number with a volume set by the input (from a `phantom region volumes` block, or 0 with `correction type = zero dose`), and the number with a volume read from a file |
| `spectrum` | the type of spectrum, the quantity and its unit, the particle, the energy range and the number of bins. For a surface spectrum, also the total number or energy of the particles in that energy range; for a spectrum in a region, the region, its volume and the numbers of effective histories and of sources. A spectrum in the `egsnrc` format has no unit, since a source only uses its relative values |
| `phase space` | the header file, the number of particles and of original histories in the file, the boundary step, whether particles were killed after scoring, the number of job files combined, and what was in the file before the run (see below) |
| `initial particle positions` | the number of positions |

The objects after that describe the phantom, for a file about one, and the
simulation. The simulation is the same in all the files of a run:

| Object | Content |
|--------|---------|
| `phantom` | the name, type, voxels, extent, and the density of each medium. For a phantom that is part of a transformed geometry, also its position in the simulation geometry: a point of the phantom is multiplied by the rotation matrix, then shifted by the translation. `"at more than one position": true` takes its place for a phantom at several positions |
| `simulation` | the input file and its checksums, date (UTC), run mode, source, histories, independent histories (which the uncertainties are calculated with), geometry errors, stuck particles and energy balance, and the terms of the conversion to absolute dose if there is one |
| `transport parameters` | the values in use, including defaults. Energies are in MeV, and Ecut includes the electron rest energy |
| `variance reduction` | the techniques in use and their settings. For recycled particles that are rotated, also if the source was found to be symmetric about its axis |
| `volume correction` | the type, method, settings, CPU time and random number generator of each correction that was calculated, and the names of the files for volumes that were read from files |
| `random number generator` | the type and the initial seeds of the generator of the simulation. The volume corrections have their own |
| `performance` | the CPU time, histories per CPU second and particle steps |
| `code` | the release and the commits of egs\_brachy and EGSnrc\_CLRP, where they are known |
| `results read` | the input checksums and code of results that were read from egsdat files, if there are any (see below) |

Some values need an explanation:

- The maximum dose is the value in the 3ddose file, with the dose scaling
  factor. The uncertainties are relative and include those of the volumes.
- `input file SHA-256` is the checksum of the egsinp file, as given by
  `shasum -a 256` or `sha256sum`. `resolved input SHA-256` is the checksum of
  the input as egs\_brachy reads it, with the contents of its included files
  and without comments and the run control block. It changes if an included
  file does, but not with the number of histories or the `calculation` input,
  so it is the same for parallel jobs and the run that combines them. Data
  files named in the input, such as spectra, are not part of it. The table
  below compares the two.
- The energy started and the energy escaping the sources are those of the
  particles as they are generated in one source. The energy escaping the
  geometry is that of all their copies, so it can be larger in runs with
  several sources or with particle recycling.

| Change | `input file SHA-256` | `resolved input SHA-256` |
|--------|----------------------|--------------------------|
| a comment is edited | changes | same |
| `ncase` is changed, or `calculation = combine` is added | changes | same |
| an included file is edited, e.g. a geometry or transformations | same | changes |
| a source, cutoff, seed or scoring option is changed in the egsinp file | changes | changes |
| a data file that the input names is edited, e.g. a spectrum, `material.dat` or a muen file | same | same |

For example, with Python:

\verbatim
import json
with open("my_input.phantom.json") as f:
    metadata = json.load(f)
print(metadata["dose"]["effective histories"], metadata["dose"]["unit before scaling"])
\endverbatim

The doses in the 3ddose file already include the normalization and the dose
scaling factor.

A run that appends to a phase space does not replace what is known of the
particles that are already in the file: `particles before this run` is their
number, and `metadata before this run` holds the metadata file as it was before
the run. It is `null` if there was no metadata file, or if its number of
particles was not that of the phase space. For a new phase space, `particles
before this run` is 0 and there is no `metadata before this run`. In a parallel
run, both are in the metadata files of the jobs, which append to their own
files. Those of the combined file have the total number, and the metadata of the
combined file that it replaces. Either is `null` if it is not known, e.g. because
the results were first combined without some of the jobs.

With `output metadata files = no`, the metadata file of an earlier run with
the same name is deleted when its output file is written again, because it would
describe a file that no longer exists.

Do not name a phantom `phsp` or `pinit`: the metadata file of its dose would have
the same name as that of the phase space or of the initial particle positions.

For the combined results of a parallel run, `simulation` has the
number of jobs and the total numbers of geometry errors and stuck particles, and
the seeds are in the files of the individual jobs.

A run that combines parallel jobs, or that restarts or analyzes an earlier run,
reads results from egsdat files. The input checksums, settings and code in the
JSON file are then those of the run that writes it, not of the runs that the
results come from. These are in `results read`:

| Member | Content |
|--------|---------|
| `egsdat files` | the number of files read |
| `same input as this run` | whether the resolved input is the same as in this run, so that the settings in the JSON file also apply to the results read |
| `same code as this run` | whether the release and the commits are the same |
| `origins` | the checksums, release and commits of each different input and code that the results come from |

A value of `null` means that this is not known, because an egsdat file was
written by an older version of egs\_brachy, or because the commits are not known.
An egsdat file of an older version has an empty object in `origins`. If the input
or the code differs, there is also a warning in the egslst file. The results are
still combined.

\subsubsection dosenorm Dose normalization

The dose in each voxel is output as

    D = (sum of dose scored in the voxel) x (number of sources) / (effective number of histories)

i.e. in Gray per effective history *per source*.  The number of effective
histories is printed in the `History Information` block at the end of the run.
It is the number of histories that an ab initio simulation (particles started
inside the source) would need to deliver the same number of particles to the
phantom:

| Simulation | Effective number of histories |
|------------|-------------------------------|
| Ab initio | `Nhist` |
| Ab initio with recycling | `Nhist * Nsources * Nrecycle` (`Nhist * Nrecycle` in superposition mode) |
| Phase space source | `Nused * Norig / Nphsp` |
| Phase space source with recycling | the phase space value times `Nsources * Nrecycle` (`Nrecycle` in superposition mode) |

where `Nhist` is the number of histories run, `Nused` is the number of
particles read from a phase space file that holds `Nphsp` particles created
from `Norig` original histories (as recorded in the IAEA header).

**What a history is** depends on the source, and so therefore does the meaning
of "per history":

- for a source sampling a spectrum (e.g. an `egs_isotropic_source` with a
  tabulated spectrum), a history is one sampled particle.  For the photon
  spectra in the library, results are therefore *per photon emitted by the
  radionuclide*, not per disintegration;
- for an `egs_radionuclide_source`, a history is one disintegration, which may
  emit several particles or none.  The number of histories is then not the
  `ncase` input, which counts emitted particles; the number of disintegrations
  is the number of effective histories reported at the end of the run.  For a
  mixture of radionuclides, a disintegration of any of them counts as a
  history;
- for a phase space source, a history is an original history of the simulation
  that created the file (see the table above), whatever source that simulation
  used;
- for an electronic brachytherapy source (miniature x-ray tube), a history is
  one electron started towards the target, also when the simulation is run from
  a phase space file scored around the tube.

A quantity used to convert to absolute dose, such as the air-kerma strength per
history, is only valid together with dose calculations that use the same kind of
history.  For example, an air-kerma strength per history calculated with a
spectrum source must not be combined with doses calculated with an
`egs_radionuclide_source`, but it can be combined with doses calculated from a
phase space file that was generated with the same spectrum source.  The
air-kerma strength per history values in the library `.geom` files were
calculated with the library spectra (for Co-60, with the one before version
2027, see `lib/spectra/README.md`) and are per emitted photon; to use an
`egs_radionuclide_source`, recalculate the air-kerma strength per history with
that source.

**Differences from other EGSnrc applications.**  The normalization above was
chosen for brachytherapy and differs from the one used by the applications
distributed with EGSnrc (egs_chamber, cavity, egs_dose_scoring, DOSXYZnrc,
DOSRZnrc, ...):

1. *Doses are per history, not per unit source fluence.*  Other egs++
   applications divide by `source->getFluence()`.  egs\_brachy divides by the
   number of histories, and only uses `source->getFluence()` for phase space
   sources.  For isotropic and point sources the two are identical.  They
   differ for an `egs_parallel_beam` (fluence = particles per cm^2 of beam
   area) and for an `egs_collimated_source` (fluence = sampled directions divided by
   the square of the source to target distance): multiply an egs\_brachy dose by
   the beam area, or by the squared distance, to compare it with the
   per-fluence result of another application.  (The `brem_cyl` test compares
   with DOSRZnrc using a 1 cm^2 beam, for which the two normalizations
   coincide.)
2. *Doses are per source.*  With `Nsources` sources (or dwell positions), the
   dose is multiplied by `Nsources`.  A code normalizing per history summed
   over all sources would report a dose `Nsources` times smaller.  The
   egs\_brachy convention means that dividing by the air-kerma strength per
   history gives the dose per unit air-kerma strength of *each* source.
3. *Source weights are normalized to the largest weight*, not to their sum or
   mean, so the dose is per history of the source with the highest weight (see
   \ref varweight).
4. *Recycled particles count as histories* in the normalization (table above),
   although the uncertainties are calculated from the independent histories
   only: `Nhist`, or `Nused * Norig / Nphsp` for a phase space source (`Nused`
   if that is larger and the file does not tell which particles belong together).

The `source->getFluence()` value is printed next to the number of effective
histories at the end of the run for reference.

\subsubsection egsphant egsphant file

If the user sets `output egsphant files` to yes in the `scoring options` input block, an
egsphant file will be output for each scoring phantom in the simulation.

\verbatim
:start scoring options:


    #...
    output egsphant files = yes

:stop scoring options:
\endverbatim


\subsubsection voxinfo Voxel info files

If the user sets `output voxel info files` to yes in the `scoring options`
input block, a file with a .voxels extension
(`{input_file}_{phantom_name}.voxels`) will be output that contains region by
region information about every voxel in a phantom. The information currently
includes, region #, corrected volume, uncorrected volume, mass, density,
    medium, dose and uncertainy.

\verbatim
:start scoring options:


    #...
    output voxel info files = yes

:stop scoring options:
\endverbatim


\subsection runsim Running a simulation

egs_brachy uses the standard egs++ `run control` input block to control
the number of histories, batches, geometry erorr limits etc.. Likewise
the standard methods of running EGSnrc user codes from the command line
all apply to egs_brachy (i.e. use `ex`, `exb` or `egs_brachy -i
    input_file [-p pegs_file] [-o output_file] [-s] [-P n -j i]`)


\subsection viewandtracks egs\_view and particle tracks

Simulation geometries and particles tracks can be viewed using the
egs\_view application distributed with EGSnrc. A brief overview of
egs\_view is available in [PIRS-898](https://nrc-cnrc.github.io/EGSnrc/doc/pirs898/group__Geometry.html#geometry_view).
Instructions to generate and visualize particle tracks are available in the [Getting Started with EGSnrc
guide](https://nrc-cnrc.github.io/EGSnrc/).

egs\_view (EGSnrc v2026 and later) also has an input file editor with
autocompletion, tooltips describing each input, and underlining of inputs it
does not recognize. To use it with egs\_brachy, choose `egs_brachy` in the
`Application` menu of the editor tab; the egs\_brachy input blocks are then
known to the editor and `Insert example > Application Specific` inserts a
template of them. Inputs inside the files of `include file` directives are not
checked.


\section runtests Test Suite

egs_brachy comes with a test suite that will allow you to confirm
the code is still performing as expected after making modifications
or updating the egsnrc version.

Geometries required for the tests are either defined within the .egsinp
files or within [eb_tests/test_geoms](https://github.com/clrp-code/egs_brachy/blob/main/egs_brachy/eb_tests/test_geoms).

\subsection setup Setup

The test suite runs with [pytest](https://docs.pytest.org) (Python 3.8 or
later). Install it once, with pytest-xdist if you want to run tests at the
same time:

\verbatim
python3 -m pip install pytest pytest-xdist
\endverbatim

The `egs_brachy` executable must be on your `PATH`, as it is once the EGSnrc
environment is set up (for example with `source eb-env.sh`).

\subsection testsuite Running the test suite

Run the suite from the root egs\_brachy directory, the one that holds
`pytest.ini`:

\verbatim
python3 -m pytest
\endverbatim

after which you should see output like:

\verbatim

~/egs/egsnrc/egs_brachy$ python3 -m pytest
egs_brachy: /home/user/egs/egsnrc/bin/linux/egs_brachy
collected 303 items

eb_tests/test_data_files.py .....                                        [  1%]
eb_tests/test_library.py ............................................... [ 17%]
........................................................................ [ 40%]
........................................................................ [ 64%]
.................................................................        [ 86%]
eb_tests/test_simulations.py ..........................................  [100%]

======================== 303 passed in 207.59s (0:03:27) =======================
~/egs/egsnrc/egs_brachy$
\endverbatim

Besides the simulation tests, which compare results with references, the
suite runs the files of the library for a few histories, to check that they
still load and run to the end (`eb_tests/test_library.py`): every example
input of `lib/examples`, every eye plaque template, and every source model,
phantom, eye plaque, spectrum, transport parameter file and file of source
positions. It also checks the files themselves, without running anything
(`eb_tests/test_data_files.py`): the `:start` and `:stop` delimiters of each
file must match, and each `set medium` input must give a medium of its
`media` list.

Each test runs in a temporary `EGS_HOME` of its own, so the tests write
nothing in your egs\_brachy directory and can run at the same time. Useful
options:

\verbatim
python3 -m pytest -n auto            # one test per processor (pytest-xdist)
python3 -m pytest -m "not slow"      # leave out the long simulations
python3 -m pytest -k seeds_in_xyz    # the tests with seeds_in_xyz in their name
python3 -m pytest -k "Ir192_HDR"     # the source models of that directory
python3 -m pytest -k "spec_"         # spec_absolute, spec_eflu, spec_phsp and spec_vox
python3 -m pytest --durations=10     # also list the ten longest tests
\endverbatim

When a test fails, pytest prints the expected and the actual results, and the
directory that holds the files of the run, which is kept. The time that a
test takes is not checked.

\subsection addingtests Adding a test

A test is a directory of `eb_tests` with an input file and a `test.py` that
defines `EGSINP`, the name of the input file, and `compare_results(egslst,
inp_name)`, which is given the output of the run and the name of the run, and
returns whether the test passed with the actual and the expected results.
The optional settings (`SLOW`, `EXPECTS_STOP`, `CHECKS_WARNINGS`,
`TIMEOUT_S`) are described at the top of `eb_tests/test_simulations.py`.

\subsection curtests A list of the current tests

A list of all the tests currently implemented can be found in the
[egs_brachy tests page](tests.md).

\section library The egs_brachy Library

\subsection libgeom The Geometry Library

For a list of the current geometry objects available in the egs_brachy
library, please see [the geometry library page](geom.md).

\subsection libtransport Transport Parameters

For a list of the current default transport parameter files available in
the egs_brachy library, please see [the transport parameters page](transport.md).

\subsection libspectra Spectra

For a list of the current spectra available in the egs_brachy library,
please see [the spectra page](spectra.md).


\subsection libmedia Media & Muen Data

egs_brachy includes material files for pegsless runs and muen data for
scoring dose in different media using the tracklength estimator. For a
list of the current media available see [here](media.md).


\subsection libexamples Example egsinp files

A suite of input files is distributed with egs_brachy (found in lib/examples).
These provide a good starting point for users new to egs_brachy.


\section makedocs Documentation

This egs_brachy Technical Reference Manual uses doxygen and Python to build its documentation. Documentation
for the egs_brachy library and test suite are generated by a number of Python
scripts located in the `_docs` directory. The Python scripts generate markdown
documents based on the contents of the `lib` and `eb_tests` directory. These
markdown documents are then compiled to HTML by doxygen.

This document (`egs_brachy.md`) and the scripts for generating the library and
test documents are located in `_docs/`. Source PDFs for the user manual and CLRP
database papers live under `_docs/` and are published from the tracked
`docs/pdf/` directory on GitHub Pages.

**Published site:** HTML is built by GitHub Actions on every push to `main` and
deployed to https://clrp-code.github.io/egs_brachy/ . Generated HTML is not
committed to the repository.

**Local preview:** from the `egs_brachy/` application directory run:

```
make docs
```

That writes a gitignored preview under `_site/` at the repository root (open
`_site/index.html`). Optionally `make docs-pdf` also builds the Doxygen LaTeX
technical manual PDF into `_site/pdf/`.

When you change `_docs/` sources, `lib/` content that feeds the geometry library
pages, or files under `docs/pdf/`, commit those sources only — CI regenerates
HTML on merge to `main`.

