# Copies the probes of rounds 17 to 19 here, each round in its folder, and writes expected.json:
# what ANALYZER reports on each, alone and in a project beside an unrelated unit.
# The programs of probes/byval depend on how the target passes a structure by value: they are judged
# as x86-64 lowers them, as on the machine of the campaign.
# usage: collect.py ANALYZER OUT.json
import glob, json, os, re, shutil, sys
from concurrent.futures import ThreadPoolExecutor
here = os.path.dirname(os.path.abspath(__file__)); P = os.path.dirname(os.path.dirname(here))
sys.path.insert(0, here); import analyze
FROM = {'r17': ['r17/probes', 'r17/probes2', 'r17/fixtures'], 'r17c': ['r17c/hugo', 'r17c/probes', 'r17c/probes2'],
        'r18': ['r18/hugo', 'r18/probes'],
        'r19': ['r19/hugo'] + ['r19/probes' + s for s in ('', '-red', '-unknown', '-index', '-strict', '-roots', '-counter')],
        'idioms': ['r19/probes-idioms'], 'addon': ['r19/probes-flags', 'r19/probes-ways'],
        'helpers': ['r19/probes-helpers', 'r19/probes-before', 'r19/probes-elsewhere'], 'byval': ['r19/probes-byval', 'r19/probes-byval-elsewhere'],
        'frames': ['r19/probes-dropped', 'r19/probes-creator', 'r19/probes-frames-kept'], 'model': ['r19/probes-model/' + s for s in ('lost', 'new', 'missed', 'reduced')],
        'reach': ['r19/probes-reach', 'r19/probes-reach2', 'r19/probes-own', 'r19/probes-places', 'r19/probes-holders', 'r19/tests-frames2/rejected'],
        'review': ['r19/probes-refill', 'r19/probes-setjmp', 'r19/probes-runtime'],
        'cxx': ['r19/probes-cxxlock'],
        'heap': ['r19/probes-heap']}
out = here + '/probes'; shutil.rmtree(out, ignore_errors=True)
for folder, sources in FROM.items():
    os.makedirs(f'{out}/{folder}')
    for source in sources:
        for f in sorted(glob.glob(f'{P}/{source}/*.c') + glob.glob(f'{P}/{source}/*.cpp')):
            name = re.sub('^review-', 'review_', os.path.basename(f))
            if os.path.exists(f'{out}/{folder}/{name}'):
                if open(f).read() == open(f'{out}/{folder}/{name}').read(): continue
                name = os.path.basename(source) + '-' + name
            text = open(f).read()
            assert not re.search(r'/Users/|hugo|payet|gmail', text, re.I), f
            open(f'{out}/{folder}/{name}', 'w').write(text)
shutil.copy(P + '/r17/project/src/unrelated.c', here + '/unrelated.c')
files = sorted(os.path.relpath(f, here) for f in glob.glob(out + '/**/*.c*', recursive=True))
def one(f):
    extra = ['--target=x86_64-apple-macosx13'] if '/byval/' in f else []
    return (analyze.diagnostics(sys.argv[1], f'{here}/{f}', extra=extra),
            analyze.diagnostics(sys.argv[1], [f'{here}/{f}', here + '/unrelated.c'], True, extra=extra))
with ThreadPoolExecutor(2) as pool:
    got = dict(zip(files, pool.map(one, files)))
json.dump({f: {'alone': a, 'project': p} for f, (a, p) in got.items()}, open(sys.argv[2], 'w'), indent=0)
bad = [f for f, (a, p) in got.items() if any(x.startswith('ERR') for x in a + p)]
print(len(files), 'probes;', sum(a != p for a, p in got.values()), 'differ in a project; errors:', bad)
