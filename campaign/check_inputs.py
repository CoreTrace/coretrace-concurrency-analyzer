# Holds an analyzer to what EXPECTED says of every probe, alone and in a project beside an unrelated unit.
# usage: check_inputs.py ANALYZER JOBS [EXPECTED]
import json, os, sys
from concurrent.futures import ThreadPoolExecutor
here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, here); import analyze
binary, jobs = sys.argv[1], int(sys.argv[2])
expected = json.load(open(here + '/' + (sys.argv[3] if len(sys.argv) > 3 else 'expected.json')))
def one(f):
    return analyze.diagnostics(binary, f'{here}/{f}'), analyze.diagnostics(binary, [f'{here}/{f}', here + '/unrelated.c'], True)
bad = 0
with ThreadPoolExecutor(jobs) as pool:
    for f, (alone, project) in zip(expected, pool.map(one, expected)):
        for how, got in (('alone', alone), ('project', project)):
            if got != expected[f][how]:
                bad += 1; print('DIFF', f, how, 'expected', expected[f][how], 'got', got)
print(f'{len(expected)} probes, alone and in a project: {bad} differences')
sys.exit(bad > 0)
