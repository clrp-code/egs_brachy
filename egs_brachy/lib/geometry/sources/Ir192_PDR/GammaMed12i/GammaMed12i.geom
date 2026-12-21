# seed name: Ir192- GammaMed12i
# air kerma: 1.1585E-13

#  Copyright (C) 2020, Rowan M Thomson and D.W.O. Rogers
#
# This file is part of the egs_brachy package to be used with EGSnrc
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
# If you use this file, please cite
#       M Chamberland, R E P Taylor, D W O Rogers and R M Thomson
#       egs_brachy: a versatile and fast Monte Carlo code for brachytherapy
#       Phys Med Biol 61(2016) 8214 -- 8231
# and
#       Habib Safigholi, Marc J.P. Chamberland, Randle E.P. Taylor, Martin P. Martinov,
#       D. W. O. Rogers and Rowan M. Thomson,  Update of the CLRP Monte Carlo TG-43
#       parameter database for high-energy brachytherapy sources, Med. Phys. 50 (2023)
#       1928-1941
#
#

# Data of this source model, for the conversion to absolute dose.
# The air kerma per history is the air-kerma strength per history (Gy cm^2),
# for histories sampled from the air kerma spectrum.
:start source data:
    nuclide = Ir-192
    air kerma per history = 1.1585E-13
    air kerma spectrum = Ir192_NNDC_2.6_line.spectrum
:stop source data:

# Data of this source model for the calculation of its TG-43 parameters
# (lengths in cm). egs_brachy does not use them.
# The active length is that of the 2021 calculation of the CLRP TG-43 database.
# The outline (source radius, zmin and zmax) is that of this model and not of
# the configuration of that calculation: it has a source zmax of 0.251 cm, and that of
# 2016 a source radius of 0.045 cm.
:start tg43 data:
    source type = line
    active length = 0.05
    source radius = 0.055
    source zmin = -6.075
    source zmax = 0.261
    orientation = positive
    energy range = high
:stop tg43 data:

:start geometry definition:

    :start geometry:

        library = egs_cones
        type    = EGS_ConeStack
        axis    = 0 0 0.261 0 0 -1
        name    = capsule_and_source

        :start layer:
            thickness    = 0.02
            top radii    = 0.0
            bottom radii = 0.055
            media        = SS_AISI316L_p7.8
        :stop layer:

        :start layer:
           thickness    = 0.066
           top radii    = 0.055
           bottom radii = 0.055
           media        = SS_AISI316L_p7.8
        :stop layer:

        :start layer:
           thickness    = 0.01
           top radii    = 0.035 0.055
           bottom radii    = 0.035 0.055
           media        = AIR_TG43 SS_AISI316L_p7.8
        :stop layer:

        :start layer:
           thickness    = 0.14
           top radii    = 0.03 0.035 0.055
           bottom radii = 0.03 0.035 0.055
           media        = Al AIR_TG43 SS_AISI316L_p7.8
        :stop layer:

        :start layer:
           thickness    = 0.05
           top radii    = 0.03 0.035 0.055
           bottom radii = 0.03 0.035 0.055
           media        = Ir70Pt30 AIR_TG43 SS_AISI316L_p7.8
        :stop layer:

        :start layer:
           thickness    = 0.05
           top radii    = 0.055
           bottom radii = 0.055
           media        = SS_AISI316L_p7.8
        :stop layer:

        :start layer:
           thickness    = 6
           top radii    = 0.055
           bottom radii = 0.055
           media        = SS_AISI304_p5.6
        :stop layer:

    :stop geometry:

    simulation geometry = capsule_and_source

:stop geometry definition:
