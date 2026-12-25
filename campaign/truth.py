# Programs whose first line says whether a race is real ("// Truth: 1" or "0"), a file or a folder of units each: who
# misses races, who invents some. usage: truth.py FOLDER NAME=BINARY...   (STD: the C++ standard, c++20 if unset; ARGS: more arguments for C++; SYMBOL: what a race must name)
import collections, glob, json, os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
folder = os.path.abspath(sys.argv[1]); versions = [a.split('=', 1) for a in sys.argv[2:]]; std = os.environ.get('STD', 'c++20')
def reported(binary, item):
    with tempfile.TemporaryDirectory() as t:
        if os.path.isdir(item):
            units = sorted(os.path.basename(f) for f in glob.glob(item + '/*.c*'))
            json.dump([{'directory': item, 'file': u, 'command': (f'clang++-20 -std={std}' if u.endswith('.cpp') else 'clang-20') + f' -w -c {u}'} for u in units], open(t + '/compile_commands.json', 'w'))
            command = [binary, f'--compile-commands={t}/compile_commands.json', '--no-cache']
        else: command = [binary, item] + ([f'--compile-arg=-std={std}'] + [f'--compile-arg={a}' for a in os.environ.get('ARGS', '').split()] if item.endswith('.cpp') else []) + ['--compile-arg=-w']
        try: found = json.loads(subprocess.run(command + ['--analyze', '--format=json', '--fail-on=none'], capture_output=True, text=True, cwd=t, timeout=120).stdout)['diagnostics']
        except Exception: return None
    return None if any(d['ruleId'].startswith('Compiler') for d in found) else sum(d['ruleId'] == 'DataRaceGlobal' and os.environ.get('SYMBOL', '') in json.dumps(d) for d in found)
def look(item):
    first = sorted(glob.glob(item + '/*.c*'))[0] if os.path.isdir(item) else item
    return item, re.search(r'Truth: (\d+)', open(first).readline()).group(1) != '0', [reported(b, item) for _, b in versions]
items = sorted(glob.glob(folder + '/*.c') + glob.glob(folder + '/*.cpp') + [d.rstrip('/') for d in glob.glob(folder + '/*/')])
tally = [collections.Counter() for _ in versions]
with ThreadPoolExecutor(int(os.environ.get('JOBS', '2'))) as pool:
    for item, race, counts in pool.map(look, items):
        verdicts = ['broken' if n is None else 'missed' if race and not n else 'invented' if n and not race else 'right' for n in counts]
        for t, v in zip(tally, verdicts): t[v] += 1
        if verdicts[-1] != 'right' or len(set(verdicts)) > 1: print(os.path.basename(item).ljust(44), 'race' if race else 'none', ' '.join(f'{n}:{v}({c})' for (n, _), v, c in zip(versions, verdicts, counts)))
print(os.path.basename(folder), len(items), 'programs', '; '.join(f'{n} {dict(t)}' for (n, _), t in zip(versions, tally)))
