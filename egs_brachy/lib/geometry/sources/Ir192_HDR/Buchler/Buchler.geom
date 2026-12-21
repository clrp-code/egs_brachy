# seed name: Ir192- Buchler
# air kerma: 1.09733E-13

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
# The cable has the effective density of 5.6 g/cm3 given by Ballester et al,
# Phys. Med. Biol. 46 (2001) N79-N90. The model of the CLRP TG-43 databases
# (versions 1 and 2) used 8.0 g/cm3.
#
#

# Data of this source model, for the conversion to absolute dose.
# The air kerma per history is the air-kerma strength per history (Gy cm^2),
# for histories sampled from the air kerma spectrum.
:start source data:
    nuclide = Ir-192
    air kerma per history = 1.09733E-13
    air kerma spectrum = Ir192_NNDC_2.6_line.spectrum
:stop source data:

# Data of this source model for the calculation of its TG-43 parameters
# (lengths in cm), from the 2021 calculation of the CLRP TG-43 database.
# egs_brachy does not use them.
:start tg43 data:
    source type = line
    active length = 0.13
    source radius = 0.08
    source zmin = -6.241
    source zmax = 0.175
    orientation = positive
    energy range = high
:stop tg43 data:

:start geometry definition:

    :start geometry:
        name = the_planes
        library = egs_planes
        type = EGS_Zplanes
        positions = -6.241 0.095 0.175001
    :stop geometry:

    :start geometry:
        name = end_cap
        library = egs_spheres
        midpoint = 0 0 0.095
        type = EGS_cSpheres
        radii = 0.08
        :start media input:
            media = SS_AISI321
        :stop media input:
    :stop geometry:

    :start geometry:
        name    = cladding_and_source
        library = egs_cones
        type    = EGS_ConeStack
        axis    = 0 0 -6.251 0 0 1    

        :start layer:
            thickness = 5.876
            top radii = 0.055
            bottom radii = 0.055
            media = SS_AISI301_p5.6
        :stop layer:
        
        :start layer:
            thickness = 0.134
            top radii = 0.055 0.08
            bottom radii = 0.055 0.08
            media = SS_AISI301_p5.6, SS_AISI321
        :stop layer:

        :start layer:
            thickness = 0.176
            top radii = 0.08
            bottom radii = 0.08
            media = SS_AISI321
        :stop layer:
 
        :start layer:
            thickness = 0.13
            top radii = 0.05 0.06 0.08
            bottom radii = 0.05 0.06 0.08
            media = Ir, AIR_TG43, SS_AISI321
        :stop layer:
                
        :start layer:
            thickness = 0.01
            top radii = 0.06 0.08
            bottom radii = 0.06 0.08
            media = AIR_TG43, SS_AISI321
        :stop layer:
 
        :start layer:
            thickness = 0.03
            top radii = 0.08
            bottom radii = 0.08
            media = SS_AISI321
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
