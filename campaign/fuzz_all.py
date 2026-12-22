# The oracle on every kind of generated program, seeds shared between JOBS processes.
# usage: fuzz_all.py ORACLE JOBS OUT [SCALE]
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
here = os.path.dirname(os.path.abspath(__file__)); oracle, jobs, out = sys.argv[1], int(sys.argv[2]), sys.argv[3]
scale = float(sys.argv[4]) if len(sys.argv) > 4 else 1
KINDS = [('loops', '', 'loops', 400, 400), ('c', '', 'c', 400, 300), ('c-hot', 'HOT', 'c', 300, 300), ('c-narrow', 'NARROW', 'c', 400, 300),
         ('ir', '', 'ir', 300, 300), ('ir-narrow', 'NARROW', 'ir', 300, 300)]
def one(job):
    name, env, kind, first, last, count = job
    r = subprocess.run(['sh', here + '/oracle/fuzz.sh', oracle, str(first), str(last), str(count), f'{out}/{name}-{first}', kind],
                       capture_output=True, text=True, env={**os.environ, **({env: '1'} if env else {})})
    return name, r.stdout + r.stderr
bad = 0
for name, env, kind, seeds, count in KINDS:
    seeds = max(jobs, int(seeds * scale)); step = max(1, seeds // (jobs * 4))
    chunks = [(name, env, kind, s, min(s + step, 1000 + seeds) - 1, count) for s in range(1000, 1000 + seeds, step)]
    total = {}
    with ThreadPoolExecutor(jobs) as pool:
        for _, text in pool.map(one, chunks):
            *failed, last = text.strip().split('\n')
            for line in failed: print(name, line)
            for k, v in re.findall(r'(\S+)=(\d+)', last): total[k] = total.get(k, 0) + int(v)
    bad += total.get('failures', 1)
    print(f'{name}: {seeds} seeds of {count} functions:', ' '.join(f'{k}={v}' for k, v in sorted(total.items())), flush=True)
sys.exit(bad > 0)
