"""

A test of the metadata files of all the kinds of output files, and of the
option to turn them off.

The input writes every kind of file. Each one but the egsdat file must have a
valid JSON file beside it that says what the file is, with the same description
of the simulation. The metadata of dose files are checked further in the
dose_metadata test.

The simulation is then run again with the same name:

- the phase space is appended to: its metadata must hold those of the run before,
- with `output metadata files = no`, no metadata file may be written, and those of
  the earlier runs must be gone, since they do not describe the new files. A JSON
  file that is not from egs_brachy must be left alone, and so must the metadata of
  a file that is still there because the new one is gzipped,
- with the metadata files on again, the phase space has particles whose metadata
  are not known,
- in a "volume correction only" run, the volume correction file must have its
  metadata as well.

"""

import hashlib
import json
import os
from subprocess import PIPE, Popen

EGSINP = "output_metadata.egsinp"
TIMEOUT_S = 600

INP = "eb_test_run_metadata"
N_HISTORIES = 20000
OPTIONS = ":start scoring options:\n"

# extension of the output file, that of its metadata file, and its kind
FILES = [
    (".phantom.3ddose", ".phantom.json", "dose"),
    (".phantom.edep.3ddose", ".phantom.edep.json", "dose"),
    (".phantom.to.3ddose", ".phantom.to.json", "dose"),
    (".phantom.pr.3ddose", ".phantom.pr.json", "dose"),
    (".phantom.ss.3ddose", ".phantom.ss.json", "dose"),
    (".phantom.ms.3ddose", ".phantom.ms.json", "dose"),
    (".phantom.egsphant.gz", ".phantom.egsphant.json", "egsphant"),
    (".phantom.voxels", ".phantom.voxels.json", "voxel info"),
    (".phantom.volcor", ".phantom.volcor.json", "volume correction file"),
    (".surfcount.agr", ".surfcount.agr.json", "spectrum"),
    (".for_source.spectrum", ".for_source.spectrum.json", "spectrum"),
    (".fluence.csv", ".fluence.csv.json", "spectrum"),
    (".energy_fluence.csv", ".energy_fluence.csv.json", "spectrum"),
    (".phsp.IAEAphsp", ".phsp.json", "phase space"),
    (".pinit", ".pinit.json", "initial particle positions"),
]
# the egsdat file is written without a metadata file
DATA = sorted([f[0] for f in FILES] + [".egsdat"])
METADATA = sorted(f[1] for f in FILES)

# files that egs_brachy does not write itself, and the header of the phase space
OTHER = [".egsinp", ".mederr", ".phsp.IAEAheader"]

NOT_OURS = '{"mine": true}\n'

EXPECTED = {
    'metadata files': METADATA,
    'output files': DATA,
    'wrong metadata': [],
    'spectrum types': ['surface count', 'energy weighted surface', 'fluence in region', 'energy fluence in region'],
    'spectrum units': ['1/MeV', None, '1/(cm^2 MeV) per effective history per source',
                       'MeV/(cm^2 MeV) per effective history per source'],
    'fluence spectrum': (0.04, 50, 'phantom', 13, 0.125),
    'spectrum bins': 50,
    'corrected voxels in the file': 1,
    'corrected voxels': 1,
    'volume correction': ('correct', 'random points', '33 97'),
    'initial positions': (10, 10),
    'histories of the phase space': [N_HISTORIES, 2*N_HISTORIES, 5*N_HISTORIES],
    'particles before each run': True,
    'metadata before the first run': 'none',
    'metadata before the second run are those of the first': True,
    'metadata before the last run': None,
    'files without metadata': (DATA, ['.phantom.voxels.json']),
    'file that is not ours is kept': True,
    'metadata of a file that is still there are kept': True,
    'volume correction only': ('volume correction only', 0, 1),
}


def run(inp, name=INP):
    with open(name + ".egsinp", "w") as f:
        f.write(inp)
    p = Popen("egs_brachy -i " + name, shell=True, stdin=PIPE, stdout=PIPE, stderr=PIPE)
    p.communicate(timeout=TIMEOUT_S)


def files_of(name=INP):
    """The extensions of the output files and those of the metadata files"""
    extensions = sorted(f[len(name):] for f in os.listdir(".") if f.startswith(name + "."))
    return ([e for e in extensions if not e.endswith(".json") and e not in OTHER],
            [e for e in extensions if e.endswith(".json")])


def read_metadata(extension, name=INP):
    with open(name + extension) as f:
        return json.load(f)


def problems(checksum):
    """What is wrong in the metadata files of the first run"""

    wrong = []
    simulation = read_metadata(".phantom.json")['simulation']
    for data, extension, kind in FILES:
        metadata = read_metadata(extension)
        about = metadata.get(kind, {})
        checks = {
            'format': metadata['format'] == "egs_brachy %s metadata" % kind,
            'file': about.get('file') == INP + data,
            'content': kind == "dose" or bool(about.get('content')),
            'phantom': ('phantom' in metadata) == data.startswith(".phantom."),
            'simulation': metadata['simulation'] == simulation,
            'checksum': metadata['simulation']['input file SHA-256'] == checksum,
            'histories': metadata['simulation']['histories'] == N_HISTORIES,
            'code': metadata['code']['application'] == "egs_brachy",
        }
        wrong += [(extension, check) for check, ok in checks.items() if not ok]
    return wrong


def n_lines(extension):
    with open(INP + extension) as f:
        return len(f.read().splitlines())


def compare_results(egslst, inp_name):

    with open(inp_name + ".egsinp") as f:
        inp = f.read()
    actual = {}

    run(inp)
    actual['output files'], actual['metadata files'] = files_of()
    actual['wrong metadata'] = problems(hashlib.sha256(inp.encode()).hexdigest())

    spectra = [read_metadata(f[1])['spectrum'] for f in FILES if f[2] == "spectrum"]
    actual['spectrum types'] = [s['type'] for s in spectra]
    actual['spectrum units'] = [s.get('unit') for s in spectra]
    actual['fluence spectrum'] = tuple(spectra[2][key] for key in (
        'maximum energy / MeV', 'number of bins', 'geometry', 'region', 'region volume / cm^3'))
    actual['spectrum bins'] = n_lines(".fluence.csv") - 1

    volcor = read_metadata(".phantom.volcor.json")
    with open(INP + ".phantom.volcor") as f:
        actual['corrected voxels in the file'] = int(f.readline())
    actual['corrected voxels'] = volcor['volume correction file']['voxels']
    source_correction = volcor['volume correction']['source']
    actual['volume correction'] = (source_correction['correction type'], source_correction['method'],
                                   source_correction['random number generator']['initial seeds'])

    actual['initial positions'] = (
        read_metadata(".pinit.json")['initial particle positions']['positions'], n_lines(".pinit"))

    # the phase space is appended to
    first = read_metadata(".phsp.json")
    run(inp)
    second = read_metadata(".phsp.json")

    # without metadata files
    with open(INP + ".phantom.voxels.json", "w") as f:
        f.write(NOT_OURS)
    no_metadata = inp.replace(OPTIONS, OPTIONS + "    output metadata files = no\n")
    run(no_metadata.replace(OPTIONS, OPTIONS + "    dose file format = gzip\n"))
    actual['metadata of a file that is still there are kept'] = (
        os.path.exists(INP + ".phantom.3ddose.gz")
        and read_metadata(".phantom.json")['dose']['file'] == INP + ".phantom.3ddose")
    for f in os.listdir("."):
        if f.startswith(INP + ".") and f.endswith(".3ddose.gz"):
            os.remove(f)
    run(no_metadata)
    actual['files without metadata'] = files_of()
    with open(INP + ".phantom.voxels.json") as f:
        actual['file that is not ours is kept'] = f.read() == NOT_OURS

    run(inp)
    last = read_metadata(".phsp.json")

    phase_spaces = [m['phase space'] for m in (first, second, last)]
    actual['histories of the phase space'] = [p['original histories'] for p in phase_spaces]
    before = [p['particles before this run'] for p in phase_spaces]
    n = first['phase space']['particles']
    actual['particles before each run'] = before[0] == 0 and before[1] == n and before[2] > before[1]
    actual['metadata before the first run'] = phase_spaces[0].get('metadata before this run', 'none')
    actual['metadata before the second run are those of the first'] = (
        phase_spaces[1].get('metadata before this run') == first)
    actual['metadata before the last run'] = phase_spaces[2].get('metadata before this run', 'none')

    vc_only = INP + "_vc"
    run(inp.replace("run mode = normal", "run mode = volume correction only"), vc_only)
    volcor = read_metadata(".phantom.volcor.json", vc_only)
    actual['volume correction only'] = (volcor['simulation']['run mode'], volcor['simulation']['histories'],
                                        volcor['volume correction file']['voxels'])

    return actual == EXPECTED, actual, EXPECTED
