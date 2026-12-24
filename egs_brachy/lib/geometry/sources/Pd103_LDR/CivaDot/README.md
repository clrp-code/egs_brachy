# CivaDot

The CivaDot (CivaTech Oncology) is the element of the CivaSheet: a Pd-103
disk shielded on one side by a gold disk, so that it irradiates one side
only. The three models of this directory differ only in the Pd loading of the
active region:

| File | Pd loading | Medium of the active region | Density (g/cm³) |
|---|---|---|---|
| `CivaDot_Pd35.geom` | 35% by mass, the nominal loading of Rivard (2017) | `PD(35)_C64H95N3O18(65)` | 1.599 |
| `CivaDot_Pd50.geom` | 50% by mass, the loading of Aima et al. (2015, 2018) | `PD(50)_C64H95N3O18(50)` | 1.9987 |
| `CivaDot_Pd70.geom` | 70% by mass | `PD(70)_C64H95N3O18(30)` | 2.9988 |

All use `CivaDot.shape` (the active region) and `boundary.shape`.

Rivard gives the density at 35% only, 1.599 g/cm³. The densities at 50% and 70%
are those of Pd (12.02 g/cm³) and epoxy combined by volume. The density of the
epoxy, 1.09 g/cm³, is the one that gives 1.599 g/cm³ at 35% with this rule. With
the 1.06 g/cm³ that Rivard gives for the epoxy of the seal, the density at 70%
would be 2.930 g/cm³, 2.3% lower.

Rivard's data cover 65% and 80%, but not 70%. The model at 70% assumes that
the loading is by mass, that the well has the same size and is full, and that
the Pd is spread evenly in the same epoxy.

## Coordinates and TG-43 conventions

The origin is the centre of the gold disk, on the axis of symmetry, as in
Rivard (2017), who chose it because the gold disk is what is seen on CT. The
unshielded (hot) side is towards +z. The TG-43 parameters are given with the
polar angle measured from +z: θ = 0° is the unshielded direction and θ = 180°
the shielded one. The reference point is (1 cm, 0°), the geometry function is
that of a point source, and the air-kerma strength is scored on the +z axis
(`lib/geometry/phantoms/sk_10cm_*_zpos.geom`), as it is measured with the
NIST wide-angle free-air chamber. The `tg43 data` block of each model says
so, and tg43_tools reads it.

## Geometry

The model is a stack of coaxial layers (`EGS_ConeStack`), from the shielded
side to the unshielded side:

| z (cm) | Thickness (cm) | Layer | Inner radii (cm) and media |
|---|---|---|---|
| −0.0190 to −0.0065 | 0.0125 | bottom membrane of the base | polymer, r < 0.139 |
| −0.0065 to −0.0025 | 0.0040 | epoxy seal | epoxy r < 0.0925; plastic to 0.1265; polymer to 0.139 |
| −0.0025 to 0.0025 | 0.0050 | gold disk | gold r < 0.0925; plastic to 0.1265; polymer to 0.139 |
| 0.0025 to 0.0082 | 0.0057 | Pd well, lower step | Pd r < 0.030; plastic to 0.1265; polymer to 0.139 |
| 0.0082 to 0.0145 | 0.0063 | Pd well, upper step | Pd r < 0.020; plastic to 0.1265; polymer to 0.139 |
| 0.0145 to 0.0471 | 0.0326 | plastic disk | plastic r < 0.1265; polymer to 0.139 |
| 0.0471 to 0.0596 | 0.0125 | top membrane of the base | polymer, r < 0.139 |

Media (from `lib/media/material.dat`): polymer base H7C5O3, 1.20 g/cm³;
plastic disk C12H10O3, 1.30 g/cm³; epoxy C64H95N3O18, 1.06 g/cm³; gold Au,
19.32 g/cm³ (19.3 in Rivard).

### Where each dimension comes from

Rivard (2017) states, from the average of ten manufactured CivaDots:

- the plastic disk is 0.0536 cm high and 0.253 cm in diameter;
- the gold disk is 0.005 cm thick and 0.185 cm in diameter;
- the Pd fills a depression of 2.4 × 10⁻⁵ cm³ that is 0.012 cm deep, covered
  by the gold disk, and sealed with epoxy flush with the plastic disk;
- the CivaDot sits in the polymer base, 0.0125 cm thick on each side, for an
  overall height of 0.0786 cm and a diameter of 0.278 cm;
- the centre of mass of the Pd is 0.007 cm from the centre of the gold disk.

The text does not give the shape of the depression or the thickness of the
epoxy seal. They were measured on Fig. 1 of the paper, whose scale bar gives
3480 pixels per cm; the measured plastic disk (0.2532 cm) and gold disk
(0.1853 cm) agree with the stated diameters to 0.2%:

- the depression has two steps, of radii 0.030 cm (the lower, against the
  gold) and 0.020 cm (the upper). Their heights, 0.0057 and 0.0063 cm, are
  the ones that give both the stated depth (0.012 cm) and the stated volume
  (2.40 × 10⁻⁵ cm³); the figure gives 0.0053 and 0.0063 cm. With them the
  centre of mass of the Pd is 0.0073 cm from the centre of the gold disk, as
  Rivard says;
- the epoxy seal is 0.0040 cm thick (0.0037 cm on the figure; 0.0536 −
  0.005 − 0.012 − 0.0326 cm with the plastic above the well taken as the
  rest of the disk, 0.0326 cm, 0.0330 cm on the figure). Its radius is not
  shown: it is taken as that of the gold disk, the recess the gold sits in,
  so that the seal is flush with the plastic around it.

### Earlier models

Three earlier models of the CivaDot exist at the CLRP. None was in the
egs_brachy library, and this one replaces them:

- the `egs_kerma` inputs of 2023 (`civadot-model/`), and Habib Safigholi's
  first egs_brachy model `CivaDots.geom` (2020), use the dimensions of
  Aima et al. (2015). Those are half of Rivard's: Aima et al. give a capsule
  of 1.265 mm diameter, a gold disk of 0.925 mm and a Pd region of 0.20 mm,
  where Rivard gives 2.53, 1.85 and 0.40 mm. Aima's values appear to be
  radii; the `egs_kerma` inputs read them so, Habib's model as diameters;
- Habib's `CivaDots_Rivard.geom` (2020) follows Rivard, with a two-step
  well of radii 0.035 and 0.020 cm and heights 0.0045 and 0.005 cm
  (0.0095 cm deep, not 0.012 cm, and 2.36 × 10⁻⁵ cm³), and an epoxy layer
  across the whole plastic disk. Its shape samples the active region on the
  curved surfaces of the two steps only (`egs_circle` with an inner radius
  equal to the radius), not in their volume.

## The origin of Aima et al.

Aima et al. (2015, 2018) put the origin at the bottom of the Pd region: the
face of the active region that is towards the unshielded side, on the axis.
In this model that point is at z = +0.0145 cm. A point at (x, y, z) in
their coordinates is at (x, y, z + 0.0145 cm) in these. Their reference
point, 1 cm from their origin on the axis, is therefore at 1.0145 cm here.

The distance between the two origins depends on the dimensions. It is
0.0145 cm with Rivard's, as in this model. For their own source, Aima et al.
(2018) give 0.0125 cm from the centre of the gold disk to their origin, so
that is the shift to use to convert their published data. Two other values
exist: Aima et al. (2015) give 0.01 cm, and the `egs_kerma` input has
0.0105 cm.

## References

- M J Rivard, A directional ¹⁰³Pd brachytherapy device: dosimetric
  characterization and practical aspects for clinical use, Brachytherapy 16,
  421–432 (2017), doi:10.1016/j.brachy.2016.11.011. Its Supplementary File 1
  gives Λ, g(r) and F(r, θ) for 20, 35, 50, 65 and 80% Pd.
- M Aima, J L Reed, L A DeWerd and W S Culberson, Air-kerma strength
  determination of a new directional ¹⁰³Pd source, Med. Phys. 42, 7144–7152
  (2015), doi:10.1118/1.4935409.
- M Aima, L A DeWerd, M G Mitch, C G Hammer and W S Culberson, Dosimetric
  characterization of a new directional low-dose rate brachytherapy source,
  Med. Phys. 45, 3848–3860 (2018), doi:10.1002/mp.12994.
