# The oracle on every kind of generated program for MINUTES, shared evenly between the kinds: each
# takes the seeds from FIRST on, one after the other, and says how many it had the time for.
# usage: fuzz_all.py ORACLE JOBS OUT MINUTES [FIRST]
import itertools, os, re, shutil, subprocess, sys, threading, time
from concurrent.futures import ThreadPoolExecutor
here = os.path.dirname(os.path.abspath(__file__)); oracle, jobs, out, minutes = sys.argv[1], int(sys.argv[2]), sys.argv[3], float(sys.argv[4])
start = int(sys.argv[5]) if len(sys.argv) > 5 else 1000
KINDS = [('c-ways', 'WAYS', 'c', 300), ('loops', '', 'loops', 400), ('c', '', 'c', 300), ('c-hot', 'HOT', 'c', 300),
         ('c-narrow', 'NARROW', 'c', 300), ('ir', '', 'ir', 300), ('ir-narrow', 'NARROW', 'ir', 300)]
bad = 0
for name, env, kind, count in KINDS:
    end = time.time() + 60 * minutes / len(KINDS); seeds, taking, total = itertools.count(start), threading.Lock(), {'seeds': 0}
    def work(_):
        while time.time() < end:
            with taking: seed = next(seeds)
            where = f'{out}/{name}-{seed}'
            r = subprocess.run(['sh', here + '/oracle/fuzz.sh', oracle, str(seed), str(seed), str(count), where, kind],
                               capture_output=True, text=True, env={**os.environ, **({env: '1'} if env else {})})
            *failed, last = (r.stdout + r.stderr).strip().split('\n')
            with taking:
                total['seeds'] += 1
                for line in failed: print(name, line, flush=True)
                for k, v in re.findall(r'(\S+)=(\d+)', last): total[k] = total.get(k, 0) + int(v)
            if not failed: shutil.rmtree(where)
    with ThreadPoolExecutor(jobs) as pool: list(pool.map(work, range(jobs)))
    bad += total.get('failures', 1)
    print(f'{name}: seeds {start}..{start + total.pop("seeds") - 1} of {count} functions:', ' '.join(f'{k}={v}' for k, v in sorted(total.items())), flush=True)
sys.exit(bad > 0)
