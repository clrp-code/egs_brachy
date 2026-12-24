## 0 <= r <= 15 cm, -15 cm <= z <= 15 cm
## The 0.5 mm grid of 30cmx30cm_r101xz203_0.5mm_rz_water.geom (r and |z| up to
## 5.075 cm, first shell 0.025 cm in radius), with 0.01 cm shells for
## 0.025 <= r <= 0.375 cm, at all z. The numbers in the name of the file count
## all the shells and slabs.
##
## For the anisotropy function of low-energy seeds from 1 to 5 cm. The shadow of
## the source core ends 1 to 3 degrees from the axis: 0.02 to 0.05 cm at 1 cm
## and 0.03 to 0.10 cm at 2 cm, within the first two or three shells of the
## 0.5 mm grid. At 1 cm, the phantom for distances up to 1 cm is the better one:
## here, the point at 1 degree (r = 0.017 cm) is in the first shell.
##
## The first shell is not refined, because a smaller one needs more histories
## for the same uncertainty on the axis. Averaging over it makes the dose on the
## axis too high, by roughly 2% at 2 cm for the Braquibac and the IsoSeed
## I25.S17plus. This was extrapolated from finer shells and is about as
## uncertain as it is large.

:start geometry definition:

    :start geometry:

        name = rz_30cmx30cm_r131xz205_0.5mm_0.1mm-axis_water
        library = egs_rz

        number of shells = 1, 35, 94, 1
        shell thickness =  0.025, 0.01, 0.05, 9.925

        first plane = -15.
        number of slabs = 1, 203, 1
        slab thickness  = 9.925, 0.05, 9.925

        :start media input:
            media = WATER_0.998
        :stop media input:

    :stop geometry:

    simulation geometry = rz_30cmx30cm_r131xz205_0.5mm_0.1mm-axis_water

:stop geometry definition:
