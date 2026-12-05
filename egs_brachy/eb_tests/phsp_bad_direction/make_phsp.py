#!/usr/bin/env python3
"""Recreate bad_direction.phsp from the phase space of the phsp_run test.

Run from the eb_tests/phsp_bad_direction directory:

    python3 make_phsp.py

The first N records of ../phsp_run/phsp_run_gen.phsp are copied and their
directions made unusable, in turn:

    u = NaN            read back as (nan, nan, 0)
    u = 1e20           read back as (0, 0, 0)
    u = v = NaN        read back as (nan, nan, 0)

Record layout (29 bytes, little endian): particle type (1 byte), then E, x, y,
z, u, v and the weight as 4-byte floats. w is not stored; the IAEA routines
compute it from u and v.
"""
import re
import struct

N = 1000
RECORD_LENGTH = 29
SRC = "../phsp_run/phsp_run_gen.phsp"
DST = "bad_direction.phsp"

nan = struct.pack("<f", float("nan"))
big = struct.pack("<f", 1e20)

with open(SRC + ".IAEAphsp", "rb") as f:
    data = f.read(N*RECORD_LENGTH)

records = []
for k in range(N):
    rec = bytearray(data[k*RECORD_LENGTH:(k + 1)*RECORD_LENGTH])
    if k % 3 == 0:
        rec[17:21] = nan
    elif k % 3 == 1:
        rec[17:21] = big
    else:
        rec[17:21] = nan
        rec[21:25] = nan
    records.append(bytes(rec))

with open(DST + ".IAEAphsp", "wb") as f:
    f.write(b"".join(records))


def set_value(header, key, value):
    return re.sub(r"(\$%s:\n)[^\n]*" % key, lambda m: m.group(1) + str(value), header)


with open(SRC + ".IAEAheader") as f:
    header = f.read()

header = set_value(header, "CHECKSUM", N*RECORD_LENGTH)
for key in ("ORIG_HISTORIES", "PARTICLES", "PHOTONS"):
    header = set_value(header, key, N)
header = re.sub(
    r"\n\s*\d+(\s+1\s+1\s+[\d.]+\s+[\d.]+\s+[\d.]+\s+PHOTONS)",
    lambda m: "\n%17d" % N + m.group(1),
    header,
)

with open(DST + ".IAEAheader", "w") as f:
    f.write(header)
