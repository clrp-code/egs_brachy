# seed name: Pd103- Prospera_Med3633
# air kerma: 8.0819E-14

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
    nuclide = Pd-103
    air kerma per history = 8.0819E-14
    air kerma spectrum = Pd103_NNDC_2.6_line.spectrum
:stop source data:

# Data of this source model for the calculation of its TG-43 parameters
# (lengths in cm), from the 2019 calculation of the CLRP TG-43 database.
# egs_brachy does not use them.
# The active length is that of the page of the source in the database and
# of the tables; one configuration file of the 2019 calculation had
# 0.417 cm.
:start tg43 data:
    source type = line
    active length = 0.42
    source radius = 0.04
    source zmin = -0.235
    source zmax = 0.235
    orientation = positive
    energy range = low
:stop tg43 data:

:start geometry definition:

    :start geometry:
        name = cladding_cyl
        library = egs_rz 
        radii =  0.035,0.040    # Dimensions are from TG43U1 consensus data which is the last published paper for this source, at this time 2019. 
		# 0.0355,0.0405         # From M.J. Rivard, MedPhys,28, 629-637-2001
		# 		
        z-planes = -0.1945, 0.1945
        :start media input:
            media = AIR_TG43, Ti
            set medium = 1 1
        :stop media input:
    :stop geometry:

    :start geometry:
        library = egs_spheres
        name = base_end_sphere_outer
        type = EGS_cSpheres
        radii = 0.040     # # From M.J. Rivard etal, Med.Phys.,31,633-674,2004  and/or  Li et al study MedPhys, 27, 1108-1112, 2000
		      # 0.0405    # From M.J. Rivard, MedPhys,28, 629-637-2001

        :start media input:
            media = WATER_0.998 Ti
            set medium = 1 1
        :stop media input:
    :stop geometry:

    :start geometry:
        library = egs_spheres
        name = base_end_sphere_inner
        type = EGS_cSpheres
        radii = 0.0350
		# 0.0355 

        :start media input:
            media = AIR_TG43
        :stop media input:
    :stop geometry:

    :start geometry:
        name = outer_end_1
        library = egs_gtransformed
        my geometry = base_end_sphere_outer
        :start transformation:
            translation =  0, 0, -0.1950
			# 0, 0, -0.1945
        :stop transformation:
    :stop geometry:

    :start geometry:
        name = outer_end_2
        library = egs_gtransformed
        my geometry = base_end_sphere_outer
        :start transformation:
            translation = 0, 0, 0.1950
			# 0, 0, 0.1945
        :stop transformation:
    :stop geometry:

    :start geometry:
        name = inner_end_1
        library = egs_gtransformed
        my geometry = base_end_sphere_inner
        :start transformation:
            translation = 0, 0, -0.1900
			# 0, 0, -0.1895
        :stop transformation:
    :stop geometry:

    :start geometry:
        name = inner_end_2
        library = egs_gtransformed
        my geometry = base_end_sphere_inner
        :start transformation:
            translation = 0, 0, 0.1900
			# 0, 0, 0.1895
        :stop transformation:
    :stop geometry:


    :start geometry:
        library = egs_spheres
        name = base_source
        type = EGS_cSpheres
        radii = 0.025  # From M.J. Rivard etal, Update of AAPM Task Group No.43 Report: A revised AAPM protocol for brachytherapy dose calculations, Med.Phys.,31,633-674,2004
		      # 0.028  # From M.J. Rivard, MedPhys,28, 629-637-2001

        :start media input:
            media = SdVBC24H24
        :stop media input:
    :stop geometry:

    :start geometry:
        library = egs_spheres
        name = base_marker
        type = EGS_cSpheres
        radii = 0.025
		# 0.028

        :start media input:
            media = Au80Cu20
        :stop media input:
    :stop geometry:

    :start geometry:
        name = source_1
        library = egs_gtransformed
        my geometry = base_source
        :start transformation:
            translation = 0, 0, -0.185
			# 0, 0, -0.1807
			# 
        :stop transformation:
    :stop geometry:

    :start geometry:
        name = source_2
        library = egs_gtransformed
        my geometry = base_source
        :start transformation:
            translation = 0, 0, -0.111 
			# 0, 0, -0.1084
			# 
        :stop transformation:
    :stop geometry:

    :start geometry:
        name = marker_1
        library = egs_gtransformed
        my geometry = base_marker
        :start transformation:
            translation = 0 , 0, -0.037   # To be consistent with the leff=4.2 mm which is the distance from edge to edge of the radioactive sphere
			# 0, 0, -0.0361  # default run
			# 
        :stop transformation:
    :stop geometry:

    :start geometry:
        name = marker_2
        library = egs_gtransformed
        my geometry = base_marker
        :start transformation:
            translation = 0, 0, 0.037
			# 0 , 0, 0.0361
			# 
        :stop transformation:
    :stop geometry:

    :start geometry:
        name = source_3
        library = egs_gtransformed
        my geometry = base_source
        :start transformation:
            translation = 0, 0, 0.111
 			# 0, 0, 0.1084
			# 
        :stop transformation:
    :stop geometry:

    :start geometry:
        name = source_4
        library = egs_gtransformed
        my geometry = base_source
        :start transformation:
            translation = 0, 0, 0.185
			# 0, 0, 0.1807
			#
        :stop transformation:
    :stop geometry:

    :start geometry:
        library = egs_gunion
        name = seed
        geometries = source_1 source_2 marker_1 marker_2 source_3 source_4 inner_end_1 inner_end_2 cladding_cyl outer_end_1 outer_end_2
    :stop geometry:

    simulation geometry = seed

:stop geometry definition:
