# seed name: I125- STM_1251
# air kerma: 4.05109E-14

# Data of this source model, for the conversion to absolute dose.
# The air kerma per history is the air-kerma strength per history (Gy cm^2),
# for histories sampled from the air kerma spectrum.
# Calculated with this model in January 2027 (statistical uncertainty 0.03%).
# The value before, 3.51032E-14, was that of a model with a gold rod of
# 0.018 cm radius. That is the diameter of the rod: Kirov and Williamson,
# Med. Phys. 29, 262 (2002).
:start source data:
    nuclide = I-125
    air kerma per history = 4.05109E-14
    air kerma spectrum = I125_NCRP_line.spectrum
:stop source data:

# Data of this source model for the calculation of its TG-43 parameters
# (lengths in cm), from the 2019 calculation of the CLRP TG-43 database.
# egs_brachy does not use them.
# The active length is that of the page of the source in the database and
# of the 2019 calculation; the 2016 calculation had 0.381 cm.
:start tg43 data:
    source type = line
    active length = 0.382
    source radius = 0.0405
    source zmin = -0.2275
    source zmax = 0.2275
    orientation = positive
    energy range = low
:stop tg43 data:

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
:start geometry definition:

    :start geometry:
        name    = the_seed
        library = egs_cones
        type    = EGS_ConeStack
        axis    = 0 0 -0.2275 0 0 1

        :start layer:
            thickness = 0.013   # Habib Note: Ti end Cap thick
            top radii = 0.0405
            bottom radii = 0.0405
            media = Ti
        :stop layer:
    
        :start layer:
            thickness = 0.0235583    # Habib Note: Air gap thickness between the Ti end cap and active layer
            top radii = 0.0325 0.0405
            bottom radii = 0.0325 0.0405
            media = AIR_TG43, Ti
        :stop layer:

        :start layer:
            thickness = 0.0000017   # hABIB nOTE : I active layer
            top radii = 0.0259417 0.0325 0.0405
            bottom radii = 0.0259417 0.0325 0.0405
            media = I, AIR_TG43, Ti
        :stop layer:

        :start layer:
            thickness = 0.00025    # Habib note : Cu underlayer thickness
            top radii = 0.02594 0.0259417 0.0325 0.0405
            bottom radii = 0.02594 0.0259417 0.0325 0.0405
            media = Cu, I, AIR_TG43, Ti
        :stop layer:

        :start layer:
            thickness = 0.00019    # Habib Note : Ni substrate layer
            top radii = 0.02569 0.02594 0.0259417 0.0325 0.0405
            bottom radii = 0.02569 0.02594 0.0259417 0.0325 0.0405
            media = Ni, Cu, I, AIR_TG43, Ti
        :stop layer:
		
 # Habib Note: AU and AL thickness- The Correct Au radi= 0.01805 cm while the correct one is 0.01805 cm
 # which is by mistake considered as Diameter in all new and old CLRP data and related publication 
 
        :start layer: 
		
            thickness = 0.381    
			top radii    = 0.009 0.0255 0.02569 0.02594 0.0259417 0.0325 0.0405 
			bottom radii = 0.009 0.0255 0.02569 0.02594 0.0259417 0.0325 0.0405 
            media = Au, Al, Ni, Cu, I, AIR_TG43, Ti 
			
        :stop layer:
 
        :start layer:
            thickness = 0.00019
            top radii = 0.02569 0.02594 0.0259417 0.0325 0.0405
            bottom radii = 0.02569 0.02594 0.0259417 0.0325 0.0405
            media = Ni, Cu, I, AIR_TG43, Ti
        :stop layer:

        :start layer:
            thickness = 0.00025
            top radii = 0.02594 0.0259417 0.0325 0.0405
            bottom radii = 0.02594 0.0259417 0.0325 0.0405
            media = Cu, I, AIR_TG43, Ti
        :stop layer:

        :start layer:
            thickness = 0.0000017
            top radii = 0.0259417 0.0325 0.0405
            bottom radii = 0.0259417 0.0325 0.0405
            media = I, AIR_TG43, Ti
        :stop layer:

        :start layer:
            thickness = 0.0235583
            top radii = 0.0325 0.0405
            bottom radii = 0.0325 0.0405
            media = AIR_TG43, Ti
        :stop layer:

        :start layer:
            thickness = 0.013
            top radii = 0.0405
            bottom radii = 0.0405
            media = Ti
        :stop layer:

    :stop geometry:

    simulation geometry = the_seed

:stop geometry definition:
