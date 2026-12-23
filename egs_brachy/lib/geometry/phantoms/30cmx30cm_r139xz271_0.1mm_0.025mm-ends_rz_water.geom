## 0 <= r <= 15 cm, -15 cm <= z <= 15 cm
## The 0.1 mm grid of 30cmx30cm_r101xz203_0.1mm_rz_water.geom (r and |z| up to
## 1.015 cm, first shell 0.005 cm in radius), refined where the dose near the
## end of a seed changes over less than 0.1 mm:
##   0.0025 cm shells for 0.005 <= r <= 0.125 cm, at all z,
##   0.0025 cm slabs for 0.195 <= |z| <= 0.305 cm.
## The slabs are for sources that end 0.2 to 0.3 cm from the origin, as most
## seeds do. At the ends of other sources, only the shells are finer.
##
## For the anisotropy function of low-energy seeds up to 1 cm. At 0.25 cm the
## points at small angles are a fraction of a millimetre from the end of the
## capsule, and at 0.5 to 1 cm the edge of the shadow of the source core is 0.02
## to 0.05 cm from the axis. The first shell is not refined, because a smaller
## one needs more histories for the same uncertainty on the axis.
##
## The voxels at the surface of a source are up to 16 times smaller than in the
## 0.1 mm grid, so its volume correction needs more random points: 1E10 cm^-3 is
## suggested. With 1E8 cm^-3, the volume of some of these voxels is more than
## 20% off.

:start geometry definition:

    :start geometry:

        name = rz_30cmx30cm_r139xz271_0.1mm_0.025mm-ends_water
        library = egs_rz

        number of shells = 1, 48, 89, 1
        shell thickness =  0.005, 0.0025, 0.01, 13.985

        first plane = -15.
        number of slabs = 1, 71, 44, 39, 44, 71, 1
        slab thickness  = 13.985, 0.01, 0.0025, 0.01, 0.0025, 0.01, 13.985

        :start media input:
            media = WATER_0.998
        :stop media input:

    :stop geometry:

    simulation geometry = rz_30cmx30cm_r139xz271_0.1mm_0.025mm-ends_water

:stop geometry definition:
