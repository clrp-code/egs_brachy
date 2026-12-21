# seed name: I125- Braquibac
# air kerma: 3.49892E-14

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
#       Habib Safigholi, Marc J.P. Chamberland, Randle E.P. Taylor,
#       Christian H. Allen, Martin P. Martinov, D. W. O. Rogers and Rowan
#       M. Thomson,  Update of the CLRP TG-43 parameter database for
#       low-energy brachytherapy sources, Med. Phys. 47 (2020) 4656-4669
#
#

# Data of this source model, for the conversion to absolute dose.
# The air kerma per history is the air-kerma strength per history (Gy cm^2),
# for histories sampled from the air kerma spectrum.
:start source data:
    nuclide = I-125
    air kerma per history = 3.49892E-14
    air kerma spectrum = I125_NCRP_line.spectrum
:stop source data:

# Data of this source model for the calculation of its TG-43 parameters
# (lengths in cm), from the 2019 calculation of the CLRP TG-43 database.
# egs_brachy does not use them.
# The radius is that of the end spheres of the model; the calculation had
# the 0.03895 cm of the tube between them.
:start tg43 data:
    source type = line
    active length = 0.307
    source radius = 0.039
    source zmin = -0.234
    source zmax = 0.234
    orientation = positive
    energy range = low
:stop tg43 data:

:start geometry definition:
    :start geometry:
        name = sph_end_cap_1
        library = egs_spheres
        type = EGS_cSpheres
        midpoint = 0 0  -0.195
        radii = 0.039

        :start media input:
            media = Ti
            set medium = 0 0
        :stop media input:
    :stop geometry:

    :start geometry:
        name    = source_and_cladding
        library = egs_cones
        type    = EGS_ConeStack
        axis    = 0 0 -0.195   0 0 1

        :start layer:
            thickness    = 0.0415
		 
		     top radii    = 0.02995 0.03895    
             bottom radii = 0.02995 0.03895
            media        = AIR_TG43 Ti
        :stop layer:

        :start layer:
            thickness    = 0.0001

		     top radii    = 0.025 0.02995 0.03895  
			 bottom radii = 0.025 0.02995 0.03895
            media        = AgClAgI AIR_TG43 Ti
        :stop layer:

        :start layer:
           thickness    = 0.3068
 
		   top radii    = 0.0249 0.025 0.02995 0.03895
		   bottom radii = 0.0249 0.025 0.02995 0.03895
           media        = Ag AgClAgI AIR_TG43 Ti
        :stop layer:

        :start layer:
            thickness    = 0.0001

			top radii    = 0.025 0.02995 0.03895
			bottom radii = 0.025 0.02995 0.03895
            media        = AgClAgI AIR_TG43 Ti
        :stop layer:

        :start layer:
            thickness    = 0.0415

			top radii    = 0.02995 0.03895
            bottom radii = 0.02995 0.03895
            media        = AIR_TG43 Ti
        :stop layer:

    :stop geometry:

    :start geometry:
        name = sph_end_cap_2
        library = egs_spheres
        type = EGS_cSpheres
        midpoint = 0 0 0.195
        radii = 0.039

        :start media input:
            media = Ti
            set medium = 0 0
        :stop media input:
    :stop geometry:

    :start geometry:
        name = the_seed
        library = egs_gunion
        geometries = source_and_cladding sph_end_cap_1 sph_end_cap_2
    :stop geometry:

    simulation geometry = the_seed
:stop geometry definition:
