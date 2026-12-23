#!/usr/bin/env python3
"""
Mean excitation energies (I-values) for the media in material.dat.

Why this exists
---------------
Since EGSnrc v2026 the I-value of a medium defined by mass fractions is the
Bragg sum of the elemental I-values for the elements from Ne up (the elements
up to F take their ICRU Report 37 values in compounds). Before v2026 every
medium with more than one element got the ICRU Report 37 treatment for
compounds: special values for H, C, N, O, F and Cl, and 1.13 times the
elemental value for the other elements. The v2026 behaviour is right for alloys and other mixtures of free
elements, but not for compounds and tissues, whose elements are chemically
bound and which are usually only known by their mass fractions.

material.dat therefore gives an explicit "ivalue" (in MeV) to every compound,
tissue and gas, equal to the ICRU 37 value, and none to the alloys and
mixtures listed in MIXTURES below, which take the v2026 value.

A few media carry a tabulated I-value instead (TABULATED below): liquid water,
graphite and air have the ICRU Report 90 values, and nine media that used to
be defined by a NIST density correction file keep the value of that file.

Pure elements have no ivalue line: EGSnrc uses the same elemental I-values as
the NIST density correction files, and it calculates the density-effect
correction itself. No medium uses a density correction file any more.

Usage
-----
    material_ivalues.py --check   compare material.dat with the rule (default)
    material_ivalues.py --list    print the I-value of every medium
    material_ivalues.py --write   add or update the ivalue lines in material.dat

When you add a medium to material.dat: if it is a compound or tissue, run
--write; if it is an alloy or a mixture of free elements, add its name to
MIXTURES. The egs_brachy test suite runs the check.
"""

import argparse
import math
import os
import re
import sys

MATERIAL_DAT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "material.dat")

# Media that are alloys or mixtures of free elements. They get no ivalue line
# and take the I-value EGSnrc calculates (no 13% increase).
MIXTURES = {
    "Au80Cu20",
    "DENSIMET_D176",
    "IPlant_active",
    "Ir70Pt30",
    "KOVAR",
    "MODULAY",
    "MODULAY_BEBIG",
    # Pd in an epoxy. EGSnrc gives the Pd its elemental value and the H, C, N
    # and O of the epoxy their values in compounds, which is what is wanted.
    "PD(35)_C64H95N3O18(65)",
    "PD(50)_C64H95N3O18(50)",
    "PD(70)_C64H95N3O18(30)",
    "Pt70Ir30",
    "Pt75Ir25",
    "Pt90Ir10",
    "SS_AISI301",
    "SS_AISI301_p5.6",
    "SS_AISI304",
    "SS_AISI304_p5.6",
    "SS_AISI304_p7.9",
    "SS_AISI316L",
    "SS_AISI316L_JPC",
    "SS_AISI316L_p5.0",
    "SS_AISI316L_p6.9",
    "SS_AISI316L_p7.8",
    "SS_AISI316L_p8.02",
    "SS_AISI316L_rho4.81",
    "SS_AISI321",
    "SS_AISI_p7.8",
    "SS_EYE_PLAQUE",
    "SS_PROBE_RHO8.0",
    "SS_SUS316_p8.02",
    "Ti10W90",
    "Ti44.4Ni55.6",
    "Ti6Al4V_ELI",
    "Ti_grade2",
}

# Media whose I-value is a tabulated one, not the result of the rule, in eV.
TABULATED = {
    # ICRU Report 90: liquid water 78 eV (was 75 eV), graphite 81 eV (was 78 eV).
    # For graphite, ICRU 90 also asks for the crystal density, 2.265 g/cm3, in
    # the density-effect correction, which is the density of Graphite2.26.
    "WATER_0.998": "78.0",
    "WATER_1.000": "78.0",
    "Graphite2.26": "81.0",
    # ICRU Report 90: dry air 85.7 eV (unchanged from ICRU 37). The rule gives
    # 86.1 to 86.2 eV. The humid air media take the same value: the water
    # vapour in them would lower it by about 0.1 eV only.
    "AIR_TG43": "85.7",
    "AIR_TG43_LD": "85.7",
    "AIR_TG43_Dry": "85.7",
    "AIR_PHANT": "85.7",
    "AIR_0.0012": "85.7",
    # The value of the NIST density correction file that defined the medium
    # before (ICRU 37 and ICRU 44 data). The composition and density are from
    # the same file.
    "AgI": "543.548",
    "PMMA": "74.0",
    "ADIPOSE2_WW86": "64.78",
    "CORTICAL_BONE_WW86": "111.972",
    "GLAND2_WW86": "70.294",
    "GLAND2_WW98": "70.294",
    "LUNG_BLOODFILLED_WW86": "75.166",
    "MUSCLE2_WW86": "74.621",
    "HEART_BLOODFILLED_WW86": "74.811",
}

# Element symbols, elemental I-values (eV) and atomic weights, as in the PEGS4
# tables of EGSnrc (ASYMT, ITBL, WATBL), Z = 1 to 100.
SYMBOLS = [
    "H", "HE", "LI", "BE", "B", "C", "N", "O", "F", "NE", "NA", "MG", "AL", "SI", "P",
    "S", "CL", "AR", "K", "CA", "SC", "TI", "V", "CR", "MN", "FE", "CO", "NI", "CU",
    "ZN", "GA", "GE", "AS", "SE", "BR", "KR", "RB", "SR", "Y", "ZR", "NB", "MO", "TC",
    "RU", "RH", "PD", "AG", "CD", "IN", "SN", "SB", "TE", "I", "XE", "CS", "BA", "LA",
    "CE", "PR", "ND", "PM", "SM", "EU", "GD", "TB", "DY", "HO", "ER", "TM", "YB", "LU",
    "HF", "TA", "W", "RE", "OS", "IR", "PT", "AU", "HG", "TL", "PB", "BI", "PO", "AT",
    "RN", "FR", "RA", "AC", "TH", "PA", "U", "NP", "PU", "AM", "CM", "BK", "CF", "ES",
    "FM",
]

I_ELEMENT = [
    19.2, 41.8, 40.0, 63.7, 76.0, 78.0, 82.0, 95.0, 115.0, 137.0, 149.0, 156.0, 166.0,
    173.0, 173.0, 180.0, 174.0, 188.0, 190.0, 191.0, 216.0, 233.0, 245.0, 257.0, 272.0,
    286.0, 297.0, 311.0, 322.0, 330.0, 334.0, 350.0, 347.0, 348.0, 357.0, 352.0, 363.0,
    366.0, 379.0, 393.0, 417.0, 424.0, 428.0, 441.0, 449.0, 470.0, 470.0, 469.0, 488.0,
    488.0, 487.0, 485.0, 491.0, 482.0, 488.0, 491.0, 501.0, 523.0, 535.0, 546.0, 560.0,
    574.0, 580.0, 591.0, 614.0, 628.0, 650.0, 658.0, 674.0, 684.0, 694.0, 705.0, 718.0,
    727.0, 736.0, 746.0, 757.0, 790.0, 790.0, 800.0, 810.0, 823.0, 823.0, 830.0, 825.0,
    794.0, 827.0, 826.0, 841.0, 847.0, 878.0, 890.0, 902.0, 921.0, 934.0, 939.0, 952.0,
    966.0, 980.0, 994.0,
]

ATOMIC_WEIGHT = [
    1.00797, 4.0026, 6.939, 9.0122, 10.811, 12.01115, 14.0067, 15.9994, 18.9984, 20.183,
    22.9898, 24.312, 26.9815, 28.088, 30.9738, 32.064, 35.453, 39.948, 39.102, 40.08,
    44.956, 47.9, 50.942, 51.998, 54.938, 55.847, 58.9332, 58.71, 63.54, 65.37, 69.72,
    72.59, 74.9216, 78.96, 79.808, 83.8, 85.47, 87.62, 88.905, 91.22, 92.906, 95.94,
    99.0, 101.07, 102.905, 106.4, 107.87, 112.4, 114.82, 118.69, 121.75, 127.6,
    126.9044, 131.3, 132.905, 137.34, 138.91, 140.12, 140.907, 144.24, 147.0, 150.35,
    151.98, 157.25, 158.924, 162.5, 164.93, 167.26, 168.934, 173.04, 174.97, 178.49,
    180.948, 183.85, 186.2, 190.2, 192.2, 195.08, 196.987, 200.59, 204.37, 207.19,
    208.98, 210.0, 210.0, 222.0, 223.0, 226.0, 227.0, 232.036, 231.0, 238.03, 237.0,
    242.0, 243.0, 247.0, 247.0, 248.0, 254.0, 253.0,
]

# ICRU 37 values (eV) for elements in compounds: condensed phase, gas.
I_IN_COMPOUND = {
    1: (19.2, 19.2),
    6: (81.0, 70.0),
    7: (82.0, 82.0),
    8: (106.0, 97.0),
    9: (112.0, 112.0),
    17: (180.0, 180.0),
}
COMPOUND_FACTOR = 1.13

# an ivalue line must agree with the rule to this many eV
TOLERANCE_EV = 0.011


def atomic_number(symbol):
    return SYMBOLS.index(symbol.strip().upper()) + 1


def parse_material_dat(path=MATERIAL_DAT):
    """Return a list of media: dicts with name, the keys of the block, and the
    line numbers (0-based) of the block and of each key."""
    media = []
    cur = None
    with open(path) as f:
        lines = f.read().split("\n")
    for n, raw in enumerate(lines):
        line = raw.split("#", 1)[0].strip()
        if "=" not in line:
            continue
        key, value = [x.strip() for x in line.split("=", 1)]
        key = key.lower()
        if key == "medium":
            cur = {"name": value, "keys": {}, "lines": {}, "start": n}
            media.append(cur)
        elif cur is not None:
            cur["keys"][key] = value
            cur["lines"][key] = n
    return media, lines


def composition(medium):
    """Return [(Z, relative number of atoms)], or None if the medium has no
    composition of its own (density correction file)."""
    k = medium["keys"]
    if "elements" not in k:
        return None
    zs = [atomic_number(s) for s in k["elements"].split(",") if s.strip()]
    if len(zs) == 1:
        atoms = [1.0]
    elif "number of atoms" in k:
        atoms = [float(x) for x in k["number of atoms"].split(",") if x.strip()]
    elif "mass fractions" in k:
        fractions = [float(x) for x in k["mass fractions"].split(",") if x.strip()]
        atoms = [w / ATOMIC_WEIGHT[z - 1] for w, z in zip(fractions, zs)]
    else:
        return None
    if len(atoms) != len(zs):
        raise ValueError("%s: %d elements but %d amounts" % (medium["name"], len(zs), len(atoms)))
    return list(zip(zs, atoms))


def is_gas(medium):
    return float(medium["keys"].get("gas pressure", 0) or 0) != 0.0


def bragg(comp, i_of_z):
    electrons = sum(n * z for z, n in comp)
    return math.exp(sum(n * z * math.log(i_of_z(z)) for z, n in comp) / electrons)


def i_compound(medium):
    """I-value in eV by the ICRU 37 rule for compounds (EGSnrc before v2026)."""
    comp = composition(medium)
    if len(comp) == 1:
        return I_ELEMENT[comp[0][0] - 1]
    gas = 1 if is_gas(medium) else 0

    def i_of_z(z):
        if z in I_IN_COMPOUND:
            return I_IN_COMPOUND[z][gas]
        return COMPOUND_FACTOR * I_ELEMENT[z - 1]

    return bragg(comp, i_of_z)


def kind(medium):
    """density file, element, mixture or compound."""
    if "density correction file" in medium["keys"]:
        return "density file"
    comp = composition(medium)
    if comp is None:
        raise ValueError("%s: no composition and no density correction file" % medium["name"])
    if len(comp) == 1:
        return "element"
    if medium["name"] in MIXTURES:
        return "mixture"
    return "compound"


def ivalue_ev(medium):
    """The ivalue given in material.dat, in eV, or None."""
    v = medium["keys"].get("ivalue")
    return None if v is None else float(v) * 1e6


def expected_ivalue(medium):
    """The I-value in eV a medium should state, as the text written in
    material.dat, or None if it should have no ivalue line."""
    if medium["name"] in TABULATED:
        return TABULATED[medium["name"]]
    if kind(medium) == "compound":
        return "%.2f" % i_compound(medium)
    return None


def format_ivalue(medium):
    return "ivalue = %se-6" % expected_ivalue(medium)


def check(path=MATERIAL_DAT):
    """Return a list of problems (strings); empty if material.dat is consistent."""
    media, _ = parse_material_dat(path)
    names = {m["name"] for m in media}
    problems = []
    for name in sorted(MIXTURES - names):
        problems.append("%s is listed in MIXTURES but is not in material.dat" % name)
    for name in sorted(set(TABULATED) - names):
        problems.append("%s is listed in TABULATED but is not in material.dat" % name)
    for m in media:
        try:
            k = kind(m)
        except ValueError as e:
            problems.append(str(e))
            continue
        given = ivalue_ev(m)
        if m["name"] in TABULATED and given is None:
            problems.append("%s has no ivalue; it should have '%s'" % (m["name"], format_ivalue(m)))
        elif expected_ivalue(m) is not None:
            want = float(expected_ivalue(m))
            if given is None:
                problems.append(
                    "%s has no ivalue. If it is a compound or tissue add '%s' "
                    "(or run material_ivalues.py --write); if it is an alloy or a "
                    "mixture of free elements add it to MIXTURES." % (m["name"], format_ivalue(m))
                )
            elif abs(given - want) > TOLERANCE_EV:
                problems.append(
                    "%s: ivalue is %.2f eV but should be %.2f eV "
                    "(run material_ivalues.py --write)" % (m["name"], given, want)
                )
        elif given is not None:
            problems.append("%s is a %s and should not have an ivalue" % (m["name"], k))
    return problems


def write(path=MATERIAL_DAT):
    """Add or update the ivalue line of every compound and tabulated medium.
    Returns the number of lines added or changed."""
    media, lines = parse_material_dat(path)
    edits = []  # (line number, replace?, text)
    for m in media:
        if expected_ivalue(m) is None:
            continue
        text = format_ivalue(m)
        if "ivalue" in m["lines"]:
            n = m["lines"]["ivalue"]
            if lines[n].strip() != text:
                edits.append((n, True, text))
        else:
            after = m["lines"].get("number of atoms", m["lines"].get("mass fractions", m["lines"]["elements"]))
            edits.append((after + 1, False, text))
    for n, replace, text in sorted(edits, reverse=True):
        if replace:
            lines[n] = text
        else:
            lines.insert(n, text)
    if edits:
        with open(path, "w") as f:
            f.write("\n".join(lines))
    return len(edits)


def listing(path=MATERIAL_DAT):
    media, _ = parse_material_dat(path)
    out = []
    for m in media:
        k = kind(m)
        if k == "density file":
            out.append("%-28s %-12s (from %s)" % (m["name"], k, m["keys"]["density correction file"]))
        elif expected_ivalue(m) is not None:
            source = "tabulated" if m["name"] in TABULATED else "ICRU 37 rule"
            out.append("%-28s %-12s %8.2f eV (ivalue, %s)" % (m["name"], k, float(expected_ivalue(m)), source))
        else:
            out.append("%-28s %-12s calculated by EGSnrc" % (m["name"], k))
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    g = p.add_mutually_exclusive_group()
    g.add_argument("--check", action="store_true", help="check material.dat (default)")
    g.add_argument("--list", action="store_true", help="print the I-value of every medium")
    g.add_argument("--write", action="store_true", help="add or update the ivalue lines")
    p.add_argument("file", nargs="?", default=MATERIAL_DAT, help="material file (default: material.dat here)")
    a = p.parse_args()
    if a.list:
        print("\n".join(listing(a.file)))
        return 0
    if a.write:
        print("%d ivalue line(s) added or changed in %s" % (write(a.file), a.file))
    problems = check(a.file)
    for msg in problems:
        print(msg)
    if not problems:
        print("material.dat I-values are consistent")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
