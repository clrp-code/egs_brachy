# Spectra for egs_brachy #

Spectra of radionuclides used in brachytherapy, for the `spectrum` block of
an egs++ source. All are photon spectra except that of Rh-106.

## Recommended spectra

| Radionuclide | File | Origin |
|---|---|---|
| Co-60 | `bareco60_line.spectrum` | LNHB, the two main gamma lines (see the end of this file) |
| Pd-103 | `Pd103_NNDC_2.6_line.spectrum` | NNDC, NuDat 2.6 |
| I-125 | `I125_NCRP_line.spectrum` | NCRP Report 58 |
| Cs-131 | `Cs131_NNDC_2.6_line.spectrum` | NNDC, NuDat 2.6 |
| Cs-137 | `Cs137_NNDC_2.6_line.spectrum` | NNDC, NuDat 2.6 |
| Yb-169 | `Yb169_NNDC_2.6_line.spectrum` | NNDC, NuDat 2.6 |
| Ir-192 | `Ir192_NNDC_2.6_line.spectrum` | NNDC, NuDat 2.6 |
| Rh-106 | `Rh106_ICRU72_line.spectrum` | ICRU Report 72, Table A.3. Beta spectrum, for a source of electrons (`charge = -1`) |

The photon spectra are those of the CLRP TG-43 database (version 2): Safigholi
et al., Med. Phys. 47 (2020) 4656-4669 for Pd-103, I-125 and Cs-131, and
Safigholi et al., Med. Phys. 50 (2023) 1928-1941 for the other photon
emitters. The air kerma per history of every source model in
`lib/geometry/sources` was calculated with the recommended spectrum of its
radionuclide, which the `source data` block of the model names. Co-60 is the
exception, for now: its spectrum was corrected after these calculations (see
the end of this file).

The other files (`I125_TG43.spectrum`, `Pd103_TG43.spectrum`,
`Ir192_NNDC.spectrum`, `Ir192_bare_1993.spectrum`) are older or alternative
spectra. They are not the ones of the database.

The Rh-106 file is a continuous spectrum and not a line spectrum, in spite of
its name. It has the beta particles of Rh-106 only: not its photons, and not
the beta particles of Ru-106, which have less than 40 keV. Before version
2027, all energies were one step (88.5 keV) too high, with a mean of 1.50 MeV,
and were sampled as 40 separate energies. The file now has the 41 points of the
table, from 0 to the endpoint energy of 3.54 MeV. The mean is 1.418 MeV, and
1.415 MeV in the data of LNHB.

## The spectrum sets what a history is

A history of egs_brachy is one particle sampled from the spectrum: a photon, or
an electron for the Rh-106 file. The
intensities of the spectrum are normalised to one when it is read, so every
quantity "per history" is per photon of that spectrum, not per decay. The
number of photons per decay is different for each spectrum file, because the
files do not hold the same lines.

Lines of a few keV are the main difference. `Pd103_NNDC_2.6_line.spectrum` has
a line at 2.7 keV that is 10% of its photons, and
`Ir192_NNDC_2.6_line.spectrum` has L x-ray lines near 9 keV that are 2.3% of
its photons. These photons are absorbed in the source, so they add nothing to
the dose or to the air kerma outside of it, but each one is a history. The
older files do not have these lines, and so their doses and air kermas per
history are higher.

The table gives the air kerma per history of one source model with another
spectrum, relative to the same calculation with the recommended spectrum
(egs_brachy calculations in the air-kerma geometry of the CLRP TG-43 database,
December 2026; uncertainties are statistical, one standard deviation).

| Source model | Spectrum | Air kerma per history, relative to the recommended spectrum |
|---|---|---|
| Pd-103, Best 2335 | `Pd103_TG43.spectrum` | 1.112 ± 0.002 |
| Ir-192, microSelectron-v2 | `Ir192_NNDC.spectrum` | 1.021 ± 0.002 |
| Ir-192, microSelectron-v2 | `Ir192_bare_1993.spectrum` | 0.995 ± 0.002 |
| I-125, OncoSeed 6711 | `I125_TG43.spectrum` | 1.001 ± 0.001 |

The recommended I-125 spectrum is the opposite case. `I125_NCRP_line.spectrum`
has no line at 3.77 keV, which the NNDC evaluation gives 9.3% of the photons
of I-125 (0.149 of 1.5951 per decay). Poher et al., Phys. Med. 107 (2023)
102516, used the NNDC spectrum with that line in TOPAS: their air-kerma
strengths per history for two I-125 seeds are 9.5% and 9.6% lower than those
of the CLRP database, and their doses per history in eye plaques differ from
those of egs_brachy by 11% on average, while their dose-rate constants agree
with the database within 2%. Without the line in their spectrum, the doses per
history agree.

What follows from this:

- **Use one spectrum for the dose and for the air kerma.** A ratio of two
  quantities per history from the same spectrum, such as a dose-rate constant,
  does not depend on how many photons the spectrum has per decay.
- **Do not combine a dose per history from one spectrum with an air kerma per
  history from another.** For Pd-103 the dose would be wrong by 11%, and for
  Ir-192 by 2%. This applies to the air kerma per history of the source models
  of the library: it only holds for a dose calculated with the spectrum named
  in the `source data` block of the model.
- **Do not compare doses per history between spectra, or with another code,**
  unless the spectra have the same lines.
- **With `egs_radionuclide_source` a history is a decay,** so the air kerma
  per history of the library does not apply at all.

Spectra with different lines also change the results in a second, smaller way:
the relative intensities of the photons that do leave the source are not the
same, and this changes the dose-rate constant and the other TG-43 parameters
slightly. The table above does not separate the two effects.

## The Co-60 spectrum

`bareco60_line.spectrum` has the energies and the photons per decay of the
evaluation of R. G. Helmer (2006) in the Table de Radionucléides of LNHB
(http://www.lnhb.fr/nuclides/Co-60_tables.pdf): 1173.228(3) keV, 0.9985(3), and
1332.492(4) keV, 0.999826(6). The energies are those of Helmer and van der
Leun, Nucl. Instrum. Methods A 450 (2000) 35-70.

Before version 2027, the energies were 1.176 and 1.335 MeV, about 0.2% too
high. These are the upper edges of the two bins with photons in
`bareco60.spectrum` of EGSnrc, a histogram with the same title. Those bins are
1 keV wide and do not contain the energies of the lines. They probably come from
`co60.spectrum` of EGSnrc (Rogers et al., 1987), in which the lines are in bins
of 10 keV with upper edges at 1.175 and 1.335 MeV.

The air kerma per history of the Co-60 source models is still that of the old
energies, until the next version of the CLRP TG-43 database. With the new
energies, the dose and the air kerma per history are about 0.15% lower, so
doses in Gy that use the air kerma per history of these models are about 0.15%
too low until then. To avoid this, give your own `air kerma per history`,
calculated with the new spectrum, in the `absolute dose` block.
