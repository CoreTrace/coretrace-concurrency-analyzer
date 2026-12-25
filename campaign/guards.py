# For each mutant named, the programs of guards/ that notice it. The answers of the base come first.
# usage: guards.py BUILD TREE OUT JOBS NAME...   (the start of a mutant's name, looked for in every list)
import glob, importlib, os, pathlib, re, sys
from concurrent.futures import ThreadPoolExecutor
here = pathlib.Path(__file__).resolve().parent; sys.path.insert(0, str(here))
import analyze, builder
build, tree, out, jobs, *names = sys.argv[1:]
out = pathlib.Path(out).resolve(); out.mkdir(parents=True, exist_ok=True)
b = builder.Builder(build, tree)
programs = [(os.path.basename(f), f, False) for f in sorted(glob.glob(str(here / 'guards/alone/*')))]
# EXTRA names families of known truth to add.
programs += [(os.path.basename(f), f, False) for family in os.environ.get('EXTRA', '').split() for f in sorted(glob.glob(str(here / f'truth/{family}/*.c*')))]
programs += [(os.path.basename(d), sorted(glob.glob(d + '/*')), True) for d in sorted(glob.glob(str(here / 'guards/projects/*')))]
def answers(binary):
    found = {}
    for name, files, project in programs:
        try: found[name] = analyze.diagnostics(binary, files, project, timeout=120)
        except Exception as error: found[name] = ['ERR ' + type(error).__name__]
    return found
base = answers(os.path.join(os.path.abspath(build), 'coretrace_concurrency_analyzer'))
for name, files, project in programs:
    truth = next(m[1] for f in ([files] if isinstance(files, str) else files) for m in [re.match(r'// Truth: (\d)', open(f).readline())] if m)
    print(f'{name:44} truth {truth} now {analyze.counts(base[name])}', flush=True)
mutants = [m for module in ('mutants', 'mutants_z', 'mutants_y', 'mutants_q', 'mutants_p', 'mutants_k', 'mutants_n')
           for entries in importlib.import_module(module).LISTS.values() for m in entries if m[0].startswith(tuple(names))]
def judge(entry):
    name, rel, old, new = entry; where = out / name; where.mkdir(exist_ok=True)
    source = pathlib.Path(tree, rel).read_text()
    if source.count(old) != 1: return name, 'STALE'
    (where / 'copy.cpp').write_text(source.replace(old, new))
    try: binary = b.link(where / 'analyzer', [b.library(rel, where / 'copy.cpp', where / 'copy.o')])
    except RuntimeError as error: return name, 'BUILD FAILED ' + str(error)[-300:]
    found = answers(binary)
    for f in ('analyzer', 'copy.o'): (where / f).unlink()
    told = [f'{p} {analyze.counts(base[p])} -> {analyze.counts(found[p])}' for p, _, _ in programs if found[p] != base[p]]
    return name, 'noticed by ' + '; '.join(told) if told else 'NOT NOTICED'
print(len(mutants), 'mutants', flush=True)
with ThreadPoolExecutor(int(jobs)) as pool:
    for name, verdict in pool.map(judge, mutants): print(name, verdict, flush=True)
