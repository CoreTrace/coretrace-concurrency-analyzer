# Compares the full diagnostics of two analyzers on every concurrency fixture of a tree.
# usage: corpus.py A B TREE JOBS (ROOTS: the directories of TREE)
import json, subprocess, sys, glob, os
from concurrent.futures import ThreadPoolExecutor
A, B, tree, jobs = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4])
files = sorted(f for root in os.environ.get('ROOTS', 'tests/fixtures/concurrency tests/fixtures/concurrency-cxx20').split()
               for f in glob.glob(f'{tree}/{root}/**/*.c*', recursive=True) if f.endswith(('.c', '.cpp')))
def run(binary, f):
    args = [binary, f, '--analyze', '--format=json', '--fail-on=none'] + (['--compile-arg=-std=c++20'] if f.endswith('.cpp') else [])
    r = subprocess.run(args, capture_output=True, text=True, timeout=600)
    try: d = json.loads(r.stdout)['diagnostics']
    except Exception: return ('ERR', r.returncode)
    return tuple(sorted(json.dumps({k: x.get(k) for k in ('ruleId', 'location', 'relatedLocations', 'message')}, sort_keys=True) for x in d))
same = differ = errors = 0
def short(x): x = json.loads(x); return f"{x['ruleId']}@{x['location'].get('function')}:{x['location'].get('startLine')}"
with ThreadPoolExecutor(jobs) as pool:
    for f, a, b in pool.map(lambda f: (f, run(A, f), run(B, f)), files):
        name = os.path.relpath(f, tree)
        if 'ERR' in (a[:1] + b[:1]): errors += 1; print(f'ERROR {name}')
        elif a == b: same += 1
        else: differ += 1; print(f'DIFF {name}: A={len(a)} {sorted(map(short, a))} B={len(b)} {sorted(map(short, b))}')
print(f'files={len(files)} same={same} differ={differ} errors={errors}')
