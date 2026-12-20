# seed name: Co60- Ralston_type-1
# air kerma: 4.1893E-13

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
    nuclide = Co-60
    air kerma per history = 4.1893E-13
    air kerma spectrum = bareco60_line.spectrum
:stop source data:

# Data of this source model for the calculation of its TG-43 parameters
# (lengths in cm), from the 2021 calculation of the CLRP TG-43 database.
# egs_brachy does not use them.
# The active length is that of the calculation and of the page of the
# source in the database. It is not the length of the radioactivity of the
# model, which is in two pellets, each 0.1 cm long, centred on z = -0.5 and
# +0.5 cm (1.1 cm from end to end); which length the line-source geometry
# function of this source should have is an open question.
:start tg43 data:
    source type = line
    active length = 0.11
    source radius = 0.15
    source zmin = -1.65
    source zmax = 0.85
    orientation = positive
    energy range = high
    electron transport = yes
:stop tg43 data:

:start geometry definition:

    :start geometry:
        name = the_planes    
        library = egs_planes
        type = EGS_Zplanes
        positions = -1.65 0.70 0.8500
    :stop geometry:

    :start geometry:
        name = end_cap
        library = egs_spheres
        midpoint = 0 0 0.7
        type = EGS_cSpheres
        radii = 0.15
        :start media input:
            media = SS_SUS316_p8.02
        :stop media input:
    :stop geometry:

    :start geometry:
        name    = cladding_and_source
        library = egs_cones
        type    = EGS_ConeStack 
        axis    = 0 0 -1.65  0 0 1

        :start layer:
            thickness = 0.8
            top radii = 0.15
            bottom radii = 0.15
            media = SS_SUS316_p8.02
        :stop layer:
        
        :start layer:
            thickness = 0.3
            top radii = 0.05 0.075 0.15
            bottom radii = 0.05 0.075 0.15
            media = SS_SUS316_p8.02 , AIR_TG43, SS_SUS316_p8.02
        :stop layer:

        :start layer:
            thickness = 0.1
            top radii = 0.05 0.075 0.15
            bottom radii = 0.05 0.075 0.15
            media = Co , AIR_TG43, SS_SUS316_p8.02
        :stop layer:
 
        :start layer:
            thickness = 0.9
            top radii = 0.05 0.075 0.15
            bottom radii = 0.05 0.075 0.15
            media = SS_SUS316_p8.02, AIR_TG43, SS_SUS316_p8.02
        :stop layer:
		
		 :start layer:
            thickness = 0.1
            top radii = 0.05 0.075 0.15
            bottom radii = 0.05 0.075 0.15
            media =  Co , AIR_TG43, SS_SUS316_p8.02
        :stop layer:
		
		:start layer:
            thickness = 0.15
            top radii = 0.15
            bottom radii = 0.15
            media = SS_SUS316_p8.02 
        :stop layer:
      
    :stop geometry:

	:start geometry:
		name = the_source
		library = egs_cdgeometry
		base geometry = the_planes
		set geometry = 0 cladding_and_source
		set geometry = 1 end_cap
	:stop geometry:

    simulation geometry = the_source

:stop geometry definition:
