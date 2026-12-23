## 0 <= r <= 40 cm, -40 cm <= z <= 40 cm
## The 0.1 mm grid of 80cmx80cm_r101x0.1mm_z203x0.1mm_rz_water.geom (r and |z|
## up to 1.015 cm, first shell 0.005 cm in radius), with the finer shells and
## slabs of 30cmx30cm_r139xz271_0.1mm_0.025mm-ends_rz_water.geom:
##   0.0025 cm shells for 0.005 <= r <= 0.125 cm, at all z,
##   0.0025 cm slabs for 0.195 <= |z| <= 0.305 cm.
## The slabs are for sources that end 0.2 to 0.3 cm from the origin. Many
## high-energy sources do so at one end only, or at neither (the VariSource and
## the Amersham wire, for example). At their other ends, only the shells are
## finer.
##
## For the anisotropy function of high-energy sources up to 1 cm. The first
## shell is not refined, because a smaller one needs more histories for the same
## uncertainty on the axis.
##
## The voxels at the surface of a source are up to 16 times smaller than in the
## 0.1 mm grid, so its volume correction needs more random points: at least
## 1E9 cm^-3 is suggested.

:start geometry definition:

    :start geometry:

        name = rz_80cmx80cm_r139xz271_0.1mm_0.025mm-ends_water
        library = egs_rz

        number of shells = 1, 48, 89, 1
        shell thickness =  0.005, 0.0025, 0.01, 38.985

        first plane = -40.
        number of slabs = 1, 71, 44, 39, 44, 71, 1
        slab thickness  = 38.985, 0.01, 0.0025, 0.01, 0.0025, 0.01, 38.985

        :start media input:
            media = WATER_0.998
        :stop media input:

    :stop geometry:

    simulation geometry = rz_80cmx80cm_r139xz271_0.1mm_0.025mm-ends_water

:stop geometry definition:
