# CLRP egs++ brachytherapy source models #

CLRP TG43v2 low-energy seeds

This repository contains geometry model files for 40 low-energy
brachytherapy seeds described and benchmarked in the CLRP TG-43 dosimetry
parameter database. The models are to be used with the open source Monte
Carlo code egs_brachy which is an EGSnrc application available at
https://github.com/clrp-code/egs_brachy.

The CLRP-TG43v2 database is hosted at a Carleton University website
(https://physics.carleton.ca/clrp/egs_brachy/seed_database_v2) 
with DOI   doi.org/10.22215/clrp/tg43v2

If you use geometry models from this site, please cite:

• Habib Safigholi, Marc J.P. Chamberland, Randle E.P. Taylor, Christian H.
Allen, Martin P. Martinov, D. W. O. Rogers and Rowan M. Thomson, Update of
the CLRP TG-43 parameter database for low-energy brachytherapy sources,
Med. Phys. 47 (2020), 4656-4669

and

• M Chamberland, R E P Taylor, D W O Rogers and R M Thomson, egs_brachy: a
versatile and fast Monte Carlo code for brachytherapy Phys Med Biol 61
(2016), 8214-8231

## Files in each source directory

- `<model>.geom`: the source geometry. A `source data` block above the geometry
  definition gives the nuclide, the air-kerma strength per history (Gy cm^2)
  and the spectrum that this value was calculated with. egs_brachy reads the
  block for the conversion to absolute dose; half-lives are in
  `lib/nuclides/half_lives.dat`. The same air kerma per history is also in a
  comment at the top of the file. Models without a `source data` block can be
  used for everything except that conversion. The keys of the block and where
  it goes in a model of your own are described in the egs_brachy documentation
  (section "The source data block").
  A `tg43 data` block below it gives what the calculation of the TG-43
  parameters of the model needs and the geometry does not say by itself: the
  geometry function (`source type`, line or point), the `active length`, the
  outline of the model (`source radius`, `source zmin`, `source zmax`, all in
  cm), the axis that the polar angle is measured from (`orientation`, positive
  or negative z) and the set-up of the calculation (`energy range`, low or
  high). `electron transport = yes` is added for the Co-60 models, whose
  parameters are those of the energy that electrons deposit and not of the
  collision kerma. `reference angle` and `reference radius` can be added for
  a model whose reference point is not at 1 cm on the transverse axis.
  For a model whose radioactivity is in several pellets, the active length
  follows TG-43U1 (Eq. 5): the number of pellets times their centre-to-centre
  spacing, or the length of the radioactivity from end to end when that
  product is longer than the capsule. Three models depart from a strict
  reading of it, each with a comment in its file that gives the size of the
  effect: the Ralston type 1 (Co-60), the Advantage IAPd-103A and the
  PharmaSeed BT-103-3, which all use the end-to-end length. egs_brachy
  accepts the block and does not use it; tg43_tools reads it.
  The values are those of the configuration files of the calculations of the
  CLRP TG-43 database (2016, 2019 for the low-energy update, 2021 for the
  high-energy update), where those files agree with the model: the outline
  must fit inside the box of `boundary.shape`, which encloses the model with a
  margin of 10 um. Where they do not agree (a typing mistake, the radius of
  the core instead of that of the capsule, the file of another model), the
  outline is that of the model itself, and where the calculations differ in
  the active length, it is that of the page of the source in the database,
  with one exception: the EchoSeed 6733 with the 10 um coating has the
  0.302 cm of the coating and of the 2019 tables, where the page gives the
  3.0 mm of the silver rod. The comment above each such block says what was
  taken from where. The active length of `Co60_HDR/Ralston_type-1` (0.11 cm,
  for two pellets that are 1 cm apart) is that of the calculation and is an
  open question.
  egs_brachy checks the names of the inputs of the block and not their
  values; `eb_tests/test_library.py` checks the values of the models of the
  library. Two
  models have no block: `Cs137_LDR/PTR` and the model of
  `Pd103_LDR/OptiSeed_1032P` in water.
- `<model>.shape`: the distribution of radioactivity, for the `:start source:`
  block.
- `boundary.shape`: a box that encloses every model in the directory with a
  10 um margin. Use it as the bounding shape for `egs_autoenvelope` region
  discovery and for source volume corrections. It is a box so that the Sobol
  sequence is used.
- `<model>_wrapped.geom` (some LDR seeds): the same seed inside a 10 um water
  cylinder. Wrappers were a workaround for geometry errors and are no longer
  needed; they are kept so that earlier results can be reproduced. Energy
  deposited in the wrapper is not scored, so without volume correction the dose
  in voxels containing a seed is 1.6-2.9% lower than with the unwrapped model.
