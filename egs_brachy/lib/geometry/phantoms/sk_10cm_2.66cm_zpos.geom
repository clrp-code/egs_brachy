## 2.66x2.66x0.05 cm (WAFAC) voxel at 10 cm on the +z axis (0.05 cm thick along z)
## for scoring the air-kerma strength of a source described from its axis,
## such as a directional source whose reference point is at theta = 0 or 180
## degrees. Same voxel as sk_10cm_2.66cm.geom, which is on the transverse axis.

:start geometry definition:

    :start geometry:

        name = sk_10cm_2.66cm_zpos_voxel
        library = egs_ndgeometry
        type    = EGS_XYZGeometry

        x-planes = -2, -1.33, 1.33, 2
        y-planes = -2, -1.33, 1.33, 2
        z-planes = -1, 1, 10, 10.05

        # We want to score in the 2.66x2.66x0.05 cm (WAFAC) voxel
        # Its region number is given by:
        # ir = ix + nx*iy + nx*ny*iz
        # ir = (1) + (3)*(1) + (3)*(3)*(2) = 22
        :start media input:
            media = vacuum, AIR_TG43
            set medium = 22 1   # set region 22 to AIR_TG43
        :stop media input:

    :stop geometry:

    simulation geometry = sk_10cm_2.66cm_zpos_voxel

:stop geometry definition:
