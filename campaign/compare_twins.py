# usage: compare_twins.py BIN DIR=TWINS...: the (rule, line) of every alert on each program and on its
# twin of the same name; prints those that differ and the tally.
import json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
P = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
NAMES = {'main': 'report-ids', 'c87': 'proto84-c87fd02', 'p106': 'proto106-invariants', 'p114': 'proto114-exact', 'p115': 'proto115-helpers', 'p116': 'proto116-first-run', 'addon': 'precision11'}
binary = sys.argv[1]; path = binary if '/' in binary else f"{P}/bin/{NAMES.get(binary, binary)}"
def alerts(f):
    r = subprocess.run(['nice', '-n', '10', path, f, '--analyze', '--format=json', '--fail-on=none'], capture_output=True, text=True)
    try: ds = json.loads(r.stdout)['diagnostics']
    except Exception: return ['ERR ' + (r.stderr or r.stdout)[-200:]]
    return sorted(f"{d['ruleId'][:8]}:{d['location'].get('startLine')}" for d in ds)
jobs = []
for pair in sys.argv[2:]:
    a, b = pair.split('=')
    jobs += [(os.path.join(a, n), os.path.join(b, n)) for n in sorted(os.listdir(b)) if n.endswith('.c')]
with ThreadPoolExecutor(int(os.environ.get('JOBS', '2'))) as pool:
    got = list(pool.map(lambda j: (alerts(j[0]), alerts(j[1])), jobs))
same = 0
for (a, b), (x, y) in zip(jobs, got):
    if x == y: same += 1; continue
    gone, more = list(x), []
    for v in y:
        if v in gone: gone.remove(v)
        else: more.append(v)
    print(f"{os.path.basename(b)[:92]:93} {len(x)} -> {len(y)}  +{' '.join(more) or '-'}  -{' '.join(gone) or '-'}")
print(f"{binary}: {len(jobs)} programs, {same} the same, {len(jobs) - same} differ")
