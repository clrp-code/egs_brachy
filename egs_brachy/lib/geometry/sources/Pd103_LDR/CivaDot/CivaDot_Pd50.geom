# seed name: Pd103- CivaDot, 50% Pd loading

# Data of this source model for the calculation of its TG-43 parameters
# (lengths in cm). egs_brachy does not use them. The CivaDot is a disk
# shielded on one side: theta = 0 is the unshielded direction (+z), the
# reference point is at (1 cm, 0 degrees), and the geometry function is that
# of a point source (Rivard, Brachytherapy 16, 421-432, 2017).
:start tg43 data:
    source type = point
    active length = 0
    source radius = 0.139
    source zmin = -0.019
    source zmax = 0.0596
    orientation = positive
    energy range = low
    reference angle = 0
    reference radius = 1
:stop tg43 data:

#  This file is part of the egs_brachy package to be used with EGSnrc
#
#  egs_brachy is free software: you can redistribute it and/or modify it
#  under the terms of the GNU Affero General Public License as published
#  by the Free Software Foundation, either version 3 of the License, or
#  (at your option) any later version.
#
#  egs_brachy is distributed in the hope that it will be useful, but
#  WITHOUT ANY WARRANTY; without even the implied warranty of
#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
#  Affero General Public License for more details:
#  <http://www.gnu.org/licenses/>.
#
# CivaDot (CivaTech Oncology), the element of the CivaSheet, in the geometry
# of M J Rivard, Brachytherapy 16 (2017) 421-432, with 50% Pd, the loading
# of Aima et al. (Med. Phys. 42, 7144, 2015; Med. Phys. 45, 3848, 2018).
# CivaDot_Pd35.geom is the same model with the 35% Pd of Rivard. The README
# of this directory gives the sources of every dimension and the conversion
# to the origin of Aima et al.
#
# Origin: the centre of the gold disk, on the axis of symmetry (Rivard).
# The unshielded (hot) side is towards +z, the gold disk towards -z.
#
#   z (cm)                        r < 0.020  0.030  0.0925  0.1265  0.139
#   0.0471 to  0.0596  membrane   polymer base
#   0.0145 to  0.0471  plastic    plastic disk                      | base
#   0.0082 to  0.0145  Pd well, upper step (r 0.020)  plastic       | base
#   0.0025 to  0.0082  Pd well, lower step (r 0.030)  plastic       | base
#  -0.0025 to  0.0025  gold disk (r 0.0925)           plastic       | base
#  -0.0065 to -0.0025  epoxy seal (r 0.0925)          plastic       | base
#  -0.0190 to -0.0065  membrane   polymer base
#
# Media: polymer base H7C5O3 (1.20 g/cm3), plastic disk C12H10O3 (1.30),
# epoxy C64H95N3O18 (1.06), gold Au (19.32; 19.3 in Rivard), and the Pd well
# PD(50)_C64H95N3O18(50) (1.9987).

:start geometry definition:

    :start geometry:
        name = civadot
        library = egs_cones
        type = EGS_ConeStack
        axis = 0 0 -0.019 0 0 1

        # bottom membrane of the polymer base
        :start layer:
            thickness = 0.0125
            top radii = 0.139
            bottom radii = 0.139
            media = H7C5O3
        :stop layer:

        # epoxy seal behind the gold disk, flush with the plastic disk
        :start layer:
            thickness = 0.004
            top radii = 0.0925 0.1265 0.139
            bottom radii = 0.0925 0.1265 0.139
            media = C64H95N3O18 C12H10O3 H7C5O3
        :stop layer:

        # gold disk
        :start layer:
            thickness = 0.005
            top radii = 0.0925 0.1265 0.139
            bottom radii = 0.0925 0.1265 0.139
            media = Au C12H10O3 H7C5O3
        :stop layer:

        # Pd well, lower step
        :start layer:
            thickness = 0.0057
            top radii = 0.030 0.1265 0.139
            bottom radii = 0.030 0.1265 0.139
            media = PD(50)_C64H95N3O18(50) C12H10O3 H7C5O3
        :stop layer:

        # Pd well, upper step
        :start layer:
            thickness = 0.0063
            top radii = 0.020 0.1265 0.139
            bottom radii = 0.020 0.1265 0.139
            media = PD(50)_C64H95N3O18(50) C12H10O3 H7C5O3
        :stop layer:

        # plastic disk above the well
        :start layer:
            thickness = 0.0326
            top radii = 0.1265 0.139
            bottom radii = 0.1265 0.139
            media = C12H10O3 H7C5O3
        :stop layer:

        # top membrane of the polymer base
        :start layer:
            thickness = 0.0125
            top radii = 0.139
            bottom radii = 0.139
            media = H7C5O3
        :stop layer:

    :stop geometry:

    simulation geometry = civadot

:stop geometry definition:
