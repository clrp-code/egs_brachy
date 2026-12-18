# A point source for the absolute_dose_point test.
#
# The air kerma per history is that of a point source in vacuum that emits
# photons of 349.730 and 351.012 keV with equal probability: the mean of
# E * (mu_en/rho)_air / (4 pi) over the two lines, with (mu_en/rho)_air =
# 0.029254 and 0.029296 cm^2/g for AIR_TG43 at those energies in
# lib/muen/materials_1500keV.muendat. A spectrum file needs two lines or more.
# The nuclide only selects a half-life.
:start source data:
    nuclide = Ir-192
    air kerma per history = 1.30775E-13
    air kerma spectrum = $EGS_HOME/egs_brachy/eb_tests/test_geoms/abs_point/two_lines_350keV.spectrum
:stop source data:

:start geometry definition:
    :start geometry:
        library = egs_spheres
        name = point
        midpoint = 0 0 0
        type = EGS_cSpheres
        radii = 0.0001
        :start media input:
            media = AIR_TG43_LD
            set medium = 0 0
        :stop media input:
    :stop geometry:
    simulation geometry = point
:stop geometry definition:
