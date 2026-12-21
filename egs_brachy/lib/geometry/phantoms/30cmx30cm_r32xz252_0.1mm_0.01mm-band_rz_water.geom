## 0 <= r <= 15 cm, -15 cm <= z <= 15 cm
## 0.01 cm shells for 0.005 <= r <= 0.305 cm (the first shell is 0.005 cm in radius, as in
## 30cmx30cm_r101xz203_0.1mm_rz_water.geom), and in z:
##   0.01 cm slabs for 0.105 <= |z| <= 0.305 cm,
##   0.001 cm slabs for |z| <= 0.105 cm, centred on z = 0.
##
## For the dose close to a directional source near its transverse plane, where
## a shield ends and the dose falls steeply with the polar angle (by a factor of
## about 3 per degree at 0.15 cm from the CivaDot, at 91 to 92 degrees): a slab
## of 0.001 cm spans 0.4 degrees at 0.15 cm, where a voxel of the 0.1 mm phantom
## spans 3.8 degrees. Beyond 0.3 cm the 0.1 mm phantom resolves that edge.

:start geometry definition:

    :start geometry:

        name = rz_30cmx30cm_r32xz252_0.1mm_0.01mm-band_water
        library = egs_rz

        number of shells = 1, 30, 1
        shell thickness =  0.005, 0.01, 14.695

        first plane = -15.
        number of slabs = 1, 20, 210, 20, 1
        slab thickness  = 14.695, 0.01, 0.001, 0.01, 14.695

        :start media input:
            media = WATER_0.998
        :stop media input:

    :stop geometry:

    simulation geometry = rz_30cmx30cm_r32xz252_0.1mm_0.01mm-band_water

:stop geometry definition:
