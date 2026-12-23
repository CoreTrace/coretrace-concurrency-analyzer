# Seeds of e2e.py whose bound, as an older or mutated ir_utils gives it, is below the runs the
# interpreter counts: those programs show whether the end-to-end bench finds that defect.
# usage: hunt.py ORACLE FIRST LAST DIR > seeds
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
here = os.path.dirname(os.path.abspath(__file__))
mine = sys.argv[1:5]
sys.argv = ['e2e.py', 'none', mine[0], '1', '0', mine[3]]
exec(open(here + '/e2e.py').read().split('tally = {}')[0])
oracle, first, last, out = mine
def look(seed):
    with making: made = program(seed)
    if made is None: return None
    body, text = made
    base = f'{out}/h{seed}'
    with open(base + '.c', 'w') as f: f.write('int use(void); int input(void);\n' + body + '\n' + text + '\n')
    r = subprocess.run([CLANG, '-w', '-O0', '-S', '-emit-llvm', '-o', base + '.ll', base + '.c'], capture_output=True, text=True)
    counted = subprocess.run([oracle, base + '.ll', '--max'], capture_output=True, text=True).stdout if r.returncode == 0 else ''
    os.unlink(base + '.c'); os.path.exists(base + '.ll') and os.unlink(base + '.ll')
    m = re.search(r'MAX \S+ (\d+) (\d+)', counted)
    if m and int(m.group(2)) < int(m.group(1)): return seed, int(m.group(1)), int(m.group(2))
with ThreadPoolExecutor(int(os.environ.get('JOBS', '2'))) as pool:
    for r in pool.map(look, range(int(first), int(last) + 1)):
        if r: print(*r, flush=True)
