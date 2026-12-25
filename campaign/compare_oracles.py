# Two oracles, each around a version of the run counts, on the same generated functions: what they print must be the same.
# usage: compare_oracles.py BEFORE NOW JOBS OUT FIRST LAST
import collections, os, pathlib, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
here = pathlib.Path(__file__).resolve().parent
before, now, jobs, out, first, last = sys.argv[1], sys.argv[2], int(sys.argv[3]), pathlib.Path(sys.argv[4]), int(sys.argv[5]), int(sys.argv[6])
out.mkdir(parents=True, exist_ok=True)
KINDS = [('c-ways', 'WAYS', 'c', 300), ('loops', '', 'loops', 400), ('c', '', 'c', 300), ('c-hot', 'HOT', 'c', 300),
         ('c-narrow', 'NARROW', 'c', 300), ('ir', '', 'ir', 300), ('ir-narrow', 'NARROW', 'ir', 300)]
def one(job):
    (name, env, kind, count), seed = job
    ll = out / f'{name}-{seed}.ll'
    source = subprocess.run([sys.executable, str(here / f'oracle/gen_{kind}.py'), str(seed), str(count)], capture_output=True, text=True,
                            check=True, env={**os.environ, **({env: '1'} if env else {})}).stdout
    if kind == 'c':
        ll.with_suffix('.c').write_text(source)
        subprocess.run([os.environ.get('CLANG', 'clang-20'), '-w', '-O0', '-fno-discard-value-names', '-S', '-emit-llvm', '-o', str(ll), str(ll.with_suffix('.c'))], check=True)
        ll.with_suffix('.c').unlink()
    else: ll.write_text(source)
    said = [collections.Counter(subprocess.run([oracle, str(ll), '--max'], capture_output=True, text=True).stdout.splitlines()) for oracle in (before, now)]
    lost, found = said[0] - said[1], said[1] - said[0]
    # A block out of every cycle that never runs was told so, and is now said to run once at most.
    never = sum(n for line, n in lost.items() if line.endswith(' 0 0'))
    same = all(line.endswith(' 0 0') for line in lost) and collections.Counter({line[:-1] + '1': n for line, n in lost.items()}) == found
    if same: ll.unlink()
    return name, count, same, never, [*lost][:3] + [*found][:3]
tally = {}
with ThreadPoolExecutor(jobs) as pool:
    for name, count, same, never, lines in pool.map(one, [(k, s) for k in KINDS for s in range(first, last + 1)]):
        t = tally.setdefault(name, [0, 0, 0, 0]); t[0] += 1; t[1] += count; t[2] += not same; t[3] += never
        if not same: print('DIFF', name, lines, flush=True)
for name, (seeds, functions, differ, never) in tally.items():
    print(f'{name}: {seeds} seeds, {functions} functions, {differ} seeds told apart; {never} blocks out of any cycle no longer said never to run')
sys.exit(any(t[2] for t in tally.values()))
