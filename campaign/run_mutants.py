# Builds each mutant of the given lists of mutants.py around BUILD, a build of TREE, and tells what
# notices it, from the closest to the farthest, stopping at the first stage that does:
#   suite   the fixtures the branch adds since BASE, alone and in a project, and its project programs
#   unit    the unit tests of the run counts
#   corpus  every other concurrency fixture
#   probes  the probes of rounds 17 to 19, alone and in a project
#   truth   the programs of known truth of round 19
# Three inputs that notice it are enough at each.
# MUTANTS names the module of the lists, mutants when left out.
# and, for a mutant of ir_utils.cpp, what the oracle finds in every case: a bound below the runs made.
# usage: run_mutants.py BUILD TREE BASE OUT JOBS LIST...   (a list, or the start of a mutant's name)
import glob, json, os, pathlib, re, subprocess, sys, threading, time
from concurrent.futures import ThreadPoolExecutor
here = pathlib.Path(__file__).resolve().parent; sys.path.insert(0, str(here))
import analyze, builder, importlib
mutants = importlib.import_module(os.environ.get('MUTANTS', 'mutants'))
build, tree, base, out, jobs, *lists = sys.argv[1:]
tree, out = os.path.abspath(tree), pathlib.Path(out).resolve(); out.mkdir(parents=True, exist_ok=True)
b = builder.Builder(build, tree)
added = subprocess.run(['git', '-C', os.environ.get('GIT_TREE', tree), 'diff', '--name-only', '--diff-filter=A', base, os.environ.get('TIP', 'HEAD'), '--', 'tests/fixtures'],
                       capture_output=True, text=True, check=True).stdout.split()
missing = [f for f in added if not os.path.exists(f'{tree}/{f}')]
added = [f'{tree}/{f}' for f in added if f not in missing]
alone = [f for f in added if '/fixtures/concurrency/' in f or '/fixtures/concurrency-cxx20/' in f]
unrelated = str(here / 'unrelated.c')
# FAMILIES names the families of known truth to run, all of them when left out.
FAMILIES = os.environ.get('FAMILIES', ' '.join(os.path.basename(d.rstrip('/')) for d in glob.glob(str(here / 'truth/*/')))).split()
units = [f for f in added if '/fixtures/concurrency-project/' in f and f.endswith(('.c', '.cpp'))]
projects = [[f, *(u for u in units if os.path.dirname(u) == os.path.dirname(f) and not os.path.basename(u).startswith('main'))]
            for f in units if os.path.basename(f).startswith('main')]
corpus = sorted(f for root in ('concurrency', 'concurrency-cxx20') for f in glob.glob(f'{tree}/tests/fixtures/{root}/**/*.c*', recursive=True)
                if f.endswith(('.c', '.cpp')) and f not in set(alone))
probes = sorted(glob.glob(str(here / 'probes/**/*.c*'), recursive=True))
# In a project, the fixtures of handles a later run replaces: those whose runs a project may count otherwise.
replaced = [f for f in alone if re.search(r'replaced_from|goto_cycle|goto_loop|_when_|identifier_returned|_helper_', f)]
STAGES = {'suite': [(f, False) for f in alone] + [([f, unrelated], True) for f in replaced] + [(p, True) for p in projects],
          'corpus': [(f, False) for f in corpus],
          'probes': [(f, False) for f in probes] + [([f, unrelated], True) for f in probes],
          'truth': [(f, False) for f in sorted(glob.glob(str(here / 'truth/*/*.c*'))) if f.split('/')[-2] in FAMILIES] + [(sorted(glob.glob(d + '*.c*')), True) for d in sorted(glob.glob(str(here / 'truth/units') + '/*/')) if 'units' in FAMILIES]}
key = lambda job: json.dumps(job)
analyzer = os.path.join(os.path.abspath(build), 'coretrace_concurrency_analyzer')
cache = out / 'base.json'
if cache.exists(): baseline = json.loads(cache.read_text())
else:
    every = [job for stage in STAGES.values() for job in stage]
    with ThreadPoolExecutor(int(jobs)) as pool:
        baseline = dict(zip(map(key, every), pool.map(lambda job: analyze.diagnostics(analyzer, *job), every)))
    cache.write_text(json.dumps(baseline))
print({k: len(v) for k, v in STAGES.items()}, f'inputs, {len(replaced)} of the suite in a project too, {len(missing)} missing; errors in the base:',
      sum(any(x.startswith('ERR') for x in v) for v in baseline.values()), flush=True)
UNIT = tree + '/tests/unit/test_concurrency_analysis.cpp'
text = open(UNIT).read()
tests = re.findall(r'^\s+(test\w+),$', text[text.index('constexpr Test kTests[] = {'):], flags=re.M)
picked = [(k, n) for k, n in enumerate(tests) if re.match(r'testBlockRuns|testInvariantConditions|testConstantInCall|testPastMerge|testOwnAddress|testWhatACall|testTheStandard|testWhatTheStandard|testCodeInTheLibrary|testTheFunctionsHanded|testPlacesOf', n)]
oracle_object = b.driver(here / 'oracle/oracle.cpp', out / 'oracle.o')
SEEDS = [('loops', {}, 1, 3, 400), ('c', {}, 1, 3, 200), ('c', {'NARROW': '1'}, 1, 3, 200), ('c', {'HOT': '1'}, 1, 3, 200), ('c', {'WAYS': '1'}, 1, 4, 200),
         ('ir', {}, 1, 3, 200), ('ir', {'NARROW': '1'}, 1, 3, 200)]
ready = threading.Lock()
def programs():
    """The oracle's inputs, written once."""
    made = []
    with ready:
        for kind, env, first, last, count in SEEDS:
            for seed in range(first, last + 1):
                ll = out / f"{kind}{''.join(env)}-{seed}.ll"; made.append(ll)
                if ll.exists(): continue
                source = subprocess.run([sys.executable, str(here / f'oracle/gen_{kind}.py'), str(seed), str(count)],
                                        capture_output=True, text=True, check=True, env={**os.environ, **env}).stdout
                if kind != 'c': ll.write_text(source); continue
                ll.with_suffix('.c').write_text(source)
                subprocess.run([os.environ.get('CLANG', 'clang-20'), '-w', '-O0', '-S', '-emit-llvm', '-o', str(ll), str(ll.with_suffix('.c'))], check=True)
    return made
def one(entry):
    started = time.time(); name, rel, old, new = entry
    where = out / name; where.mkdir(exist_ok=True)
    source = pathlib.Path(tree, rel).read_text()
    if source.count(old) != 1: return {'name': name, 'verdict': 'STALE'}
    (where / 'copy.cpp').write_text(source.replace(old, new))
    try:
        obj = b.library(rel, where / 'copy.cpp', where / 'copy.o')
        binary = b.link(where / 'analyzer', [obj]); unit = b.link(where / 'unit', [obj], '')
        oracle = b.link(where / 'oracle', [obj], oracle_object) if rel.endswith('ir_utils.cpp') else None
    except RuntimeError as error:
        return {'name': name, 'verdict': 'BUILD FAILED', 'error': str(error)[-600:]}
    got = {'name': name, 'verdict': 'SURVIVED'}
    for stage in ('suite', 'unit', 'corpus', 'probes', 'truth'):
        if stage == 'unit':
            killers = []
            for k, test in picked:
                try: r = subprocess.run([unit, str(k), '100003'], capture_output=True, text=True, timeout=600)
                except subprocess.TimeoutExpired: killers.append(test + ': timeout'); continue
                if r.returncode != 0:
                    killers.append(test + ': ' + ' / '.join(l[7:] for l in r.stderr.splitlines() if l.startswith('[FAIL]'))[:300] + ('' if r.returncode == 1 else f' (exit {r.returncode})'))
        else:
            killers = []
            for job in STAGES[stage]:
                if len(killers) == 3: break
                try: found = analyze.diagnostics(binary, *job, timeout=120)
                except subprocess.TimeoutExpired: found = ['ERR timeout']
                if found != baseline[key(job)]:
                    first = job[0] if isinstance(job[0], str) else job[0][0]
                    before, after = map(analyze.counts, (baseline[key(job)], found))
                    killers.append(os.path.basename(first) + (' in a project' if job[1] else '') + f' {before} -> {after}')
        if killers:
            got['stage'] = got.get('stage') or stage
            got[stage] = killers
            got['verdict'] = 'KILLED'
        if got['verdict'] == 'KILLED' and stage != 'suite': break
    if oracle:
        unsound = []
        for ll in programs():
            try: r = subprocess.run([oracle, str(ll)], capture_output=True, text=True, timeout=600)
            except subprocess.TimeoutExpired: unsound.append(ll.stem + ': timeout'); break
            if r.returncode != 0: unsound.append(ll.stem + ': ' + (next((l for l in r.stdout.splitlines() if l.startswith('FAIL')), '') or f'exit {r.returncode}')[:140])
        got['oracle'] = unsound
    for f in ('analyzer', 'unit', 'oracle', 'copy.o'): (where / f).exists() and (where / f).unlink()
    got['seconds'] = round(time.time() - started)
    return got
programs()
entries = [e for l in lists for e in mutants.LISTS.get(l) or [m for v in mutants.LISTS.values() for m in v if m[0].startswith(l)]]
# Run again after an interruption, it goes on from the mutants already judged.
judged = out / ('-'.join(lists)[:80] + '.jsonl')
done = {json.loads(line)['name'] for line in judged.read_text().splitlines()} if judged.exists() else set()
print(len(entries), 'mutants,', len(done), 'already judged', flush=True)
entries = [e for e in entries if e[0] not in done]
tally = {}
with ThreadPoolExecutor(int(jobs)) as pool, open(judged, 'a') as log:
    for got in pool.map(one, entries):
        tally[got['verdict']] = tally.get(got['verdict'], 0) + 1
        log.write(json.dumps(got) + '\n'); log.flush()
        print(got['name'], got['verdict'], got.get('error', ''), flush=True)
        for stage in ('suite', 'unit', 'corpus', 'probes', 'truth'):
            if got.get(stage): print(f'    {stage}: {len(got[stage])}:', '; '.join(got[stage][:6]), flush=True)
        if 'oracle' in got: print('    oracle:', '; '.join(got['oracle'][:2]) or 'nothing', flush=True)
print(tally)
