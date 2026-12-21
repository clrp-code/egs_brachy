# seed name: Ir192- BEBIG_wire_0.5cm
# air kerma: 1.21787E-13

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
    air kerma per history = 1.21787E-13
    air kerma spectrum = Ir192_NNDC_2.6_line.spectrum
:stop source data:

# Data of this source model for the calculation of its TG-43 parameters
# (lengths in cm). egs_brachy does not use them.
# The active length and the outline (source radius, zmin and zmax) are those
# of this model: the configuration of the calculation of the CLRP TG-43
# database was not found for the 0.5 cm wire, only that of the 1 cm wire.
:start tg43 data:
    source type = line
    active length = 0.5
    source radius = 0.015
    source zmin = -0.25
    source zmax = 0.25
    orientation = positive
    energy range = high
:stop tg43 data:

:start geometry definition:

    :start geometry:
        name = the_seed
        library = egs_rz
        radii = 0.005 0.015
        z-planes = -0.25 0.25
        :start media input:
           media = Pt75Ir25 Pt
           set medium = 0 0
           set medium = 1 1
        :stop media input:
    :stop geometry:

    simulation geometry = the_seed

:stop geometry definition:
