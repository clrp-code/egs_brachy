## 0 <= r <= 40 cm, -40 cm <= z <= 40 cm
## The 0.5 mm grid of 80cmx80cm_r101x0.5mm_z203x0.5mm_rz_water.geom (r and |z|
## up to 5.075 cm, first shell 0.025 cm in radius), with 0.01 cm shells for
## 0.025 <= r <= 0.375 cm, at all z. The numbers in the name of the file count
## all the shells and slabs.
##
## For the anisotropy function of high-energy sources from 1 to 5 cm. Seen along
## its axis, a long and thin source attenuates its own photons within 1 to 2
## degrees: 0.03 to 0.07 cm from the axis at 2 cm and 0.05 to 0.10 cm at 3 cm,
## within the first two or three shells of the 0.5 mm grid. At 1 cm, the phantom
## for distances up to 1 cm is the better one: here, the point at 1 degree
## (r = 0.017 cm) is in the first shell.
##
## The first shell is not refined, because a smaller one needs more histories
## for the same uncertainty on the axis.

:start geometry definition:

    :start geometry:

        name = rz_80cmx80cm_r131xz205_0.5mm_0.1mm-axis_water
        library = egs_rz

        number of shells = 1, 35, 94, 1
        shell thickness =  0.025, 0.01, 0.05, 34.925

        first plane = -40.
        number of slabs = 1, 203, 1
        slab thickness  = 34.925, 0.05, 34.925

        :start media input:
            media = WATER_0.998
        :stop media input:

    :stop geometry:

    simulation geometry = rz_80cmx80cm_r131xz205_0.5mm_0.1mm-axis_water

:stop geometry definition:
