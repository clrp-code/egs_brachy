"""

A test of the metadata that are written beside each 3ddose file.

There must be a valid JSON file for each dose file, with the normalization of
the dose and what is needed to repeat the simulation. The simulation recycles
particles, so that the number of effective histories is not the number of
histories, and has a dose scaling factor.

"""

import hashlib
import json
import os
import re

EGSINP = "dose_metadata.egsinp"
TIME_LIMIT_S_PER_MHZ = 3/2993. # s / MHz

N_HISTORIES = 20000
N_SOURCES = 12
N_RECYCLE = 2

EXPECTED = {
    'files': [('.phantom.3ddose.gz', 'tracklength'), ('.phantom.edep.3ddose.gz', 'energy deposition')],
    'dose files exist': True,
    'units': ['Gy per effective history per source']*2,
    'scaling factors': [2.5, 2.5],
    'histories': [N_HISTORIES]*2,
    'effective histories': [N_HISTORIES*N_SOURCES*N_RECYCLE]*2,
    'effective histories in the log': N_HISTORIES*N_SOURCES*N_RECYCLE,
    'sources': [N_SOURCES]*2,
    'seeds': ['28 29']*2,
    'input checksums agree': True,
    'photon cross sections': ['xcom']*2,
    'times recycled': [N_RECYCLE]*2,
    'phantom': [(27, [-0.75, 0.75], {'WATER_0.998': {'voxels': 27, 'density / (g/cm^3)': 0.998}})]*2,
    'voxels with dose': [27]*2,
    'maximum doses agree with the log': True,
}


def compare_results(egslst, inp_name):

    metadata = []
    for extension in ('.phantom.json', '.phantom.edep.json'):
        with open(inp_name + extension) as f:
            metadata.append(json.load(f))
    doses = [m['dose'] for m in metadata]

    with open(inp_name + '.egsinp', 'rb') as f:
        checksum = hashlib.sha256(f.read()).hexdigest()

    log_max_doses = [float(d) for d in re.findall(r"^\s*Max dose\s*=\s*(\S+)", egslst, re.M)]
    max_doses = [d['maximum dose'] for d in doses]

    in_log = re.search(r"^Effective histories\s*=\s*(\S+)", egslst, re.M)

    actual = {
        'files': [(d['file'].replace(inp_name, '', 1), d['scoring']) for d in doses],
        'dose files exist': all(os.path.exists(d['file']) for d in doses),
        'units': [d['unit before scaling'] for d in doses],
        'scaling factors': [d['dose scaling factor'] for d in doses],
        'histories': [m['simulation']['histories'] for m in metadata],
        'effective histories': [d['effective histories'] for d in doses],
        'effective histories in the log': float(in_log.group(1)) if in_log else None,
        'sources': [d['number of sources'] for d in doses],
        'seeds': [m['random number generator']['initial seeds'] for m in metadata],
        'input checksums agree': all(m['simulation']['input file SHA-256'] == checksum for m in metadata),
        'photon cross sections': [m['transport parameters']['Photon cross sections'] for m in metadata],
        'times recycled': [m['variance reduction']['times recycled'] for m in metadata],
        'phantom': [(m['phantom']['voxels'], m['phantom']['x range / cm'], m['phantom']['media']) for m in metadata],
        'voxels with dose': [d['voxels with dose'] for d in doses],
        'maximum doses agree with the log': len(log_max_doses) == 2 and all(
            abs(d1/d2 - 1) < 1e-4 for d1, d2 in zip(log_max_doses, max_doses)),
    }

    return actual == EXPECTED, actual, EXPECTED
