# Random programs around the handles of two tasks, through helpers, with their truth: every order in which
# the threads may replace a handle is explored, so that what may still run at a read of shared is known.
# usage: model.py FIRST LAST DIR NAME=ANALYZER... ; FEATURES=recursion,flag,loop,self,mine limits the shapes.
# LOST: a race the first analyzer reports, true, that the last does not. NEW: a false one only the last reports.
# MISSED: a true race neither reports.
import collections, json, os, random, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
first, last, out = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3]
BIN = collections.OrderedDict(a.split('=') for a in sys.argv[4:]); os.makedirs(out, exist_ok=True)
FEATURES = os.environ.get('FEATURES', 'recursion,flag,loop,self,mine').split(',')
ENTRIES = {'plain': None, 'rewriting': ('arg',), 'through_self': ('self',), 'valuing': None}
TEXT = {'plain': '    (void)argument;\n', 'rewriting': '    struct Task* task = argument;\n    task->thread = task->spare;\n',
        'through_self': '    struct Task* task = argument;\n    task->self->thread = task->spare;\n',
        'valuing': '    struct Task* task = argument;\n    task->value = 1;\n'}
class Undefined(Exception): pass
def pick(r, pairs): return r.choices([p[0] for p in pairs], [p[1] for p in pairs])[0]
def program(seed):
    r = random.Random(seed); on = lambda f, p: f in FEATURES and r.random() < p
    n = r.choice((1, 1, 2, 2, 3)); names = [f'f{i}' for i in range(n)]; functions = {}
    def expr(v): return r.choice(v + (['t->self'] if 'self' in FEATURES and r.random() < .3 else []))
    for i, name in enumerate(names):
        body = []
        def one(depth=0):
            k = pick(r, [('create', 5), ('join', 3), ('call', 4 if i + 1 < n else 0), ('self', 1 if 'self' in FEATURES else 0), ('flag', 2 if 'flag' in FEATURES and not depth else 0), ('loop', 1 if 'loop' in FEATURES and not depth else 0)])
            if k == 'create': return ('create', r.choice('tto'), r.choice(list(ENTRIES)), expr(['t', 'o']))
            if k == 'join': return ('join', r.choice('tto'))
            if k == 'call': return ('call', r.choice(names[i + 1:]), expr(['t', 'o']), expr(['t', 'o']), r.choice(('0', '1', 'on')), r.choice((0, 1)))
            if k == 'self': return ('self', r.choice('to'), r.choice('to'))
            if k == 'flag': return ('flag', r.choice((0, 1)), [one(1) for _ in range(r.choice((1, 1, 2)))])
            return ('loop', r.choice((1, 2)), [one(1)])
        functions[name] = dict(rec=(expr(['t', 'o']), expr(['t', 'o'])) if on('recursion', .35) else None, mine=on('mine', .3), body=[one() for _ in range(r.choice((1, 2, 2, 3)))])
    main = [('self', a, r.choice('AB')) for a in 'AB'] if 'self' in FEATURES else []
    main += [('spare', a) for a in 'AB']
    for _ in range(r.choice((1, 2, 2, 3))):
        k = pick(r, [('call', 6), ('create', 1), ('join', 3), ('read', 1)])
        if k == 'call': main.append(('call', r.choice(names), r.choice('AAB'), r.choice('AB'), r.choice('01'), r.choice((0, 1, 2))))
        elif k == 'create': main.append(('create', r.choice('AB'), r.choice(list(ENTRIES)), r.choice('AB')))
        elif k == 'join': main.append(('join', r.choice('AAB')))
        else: main.append(('read',))
    main += [('join', a) for a in 'AB' if r.random() < .6] + [('read',)]
    return functions, main, r.random() < .5
def emit(functions, main, static):
    L = ['#include <pthread.h>', '#include <stddef.h>', 'struct Task { int value; pthread_t thread; pthread_t spare; struct Task* self; };', 'static int shared;',
         'static void* idle(void* argument) { (void)argument; return NULL; }']; at = {}
    for e in ENTRIES:
        L += [f'static void* {e}(void* argument)', '{'] + TEXT[e].rstrip('\n').split('\n') + ['    shared += 1;', '    return NULL;', '}']; at[e] = len(L) - 2
    def put(stmts, ind, amp, mine):
        for s in stmts:
            if s[0] == 'create': L.append(f'{ind}pthread_create(&{amp(s[1])}->thread, NULL, {s[2]}, {amp(s[3])});')
            elif s[0] == 'join': L.append(f'{ind}pthread_join({amp(s[1])}->thread, NULL);')
            elif s[0] == 'self': L.append(f'{ind}{amp(s[1])}->self = {amp(s[2])};')
            elif s[0] == 'spare': L.append(f'{ind}pthread_create(&{s[1]}.spare, NULL, idle, NULL);')
            elif s[0] == 'read': L.append(f'{ind}seen += shared;'); reads.append(len(L))
            elif s[0] == 'call': L.append(f'{ind}{s[1]}({amp(s[2])}, {amp(s[3])}, {s[4]}, {s[5]});')
            elif s[0] == 'flag': L.append(f'{ind}if ({"" if s[1] else "!"}on)'); L.append(ind + '{'); put(s[2], ind + '    ', amp, mine); L.append(ind + '}')
            elif s[0] == 'loop': L.append(f'{ind}for (int i = 0; i < {s[1]}; ++i)'); L.append(ind + '{'); put(s[2], ind + '    ', amp, mine); L.append(ind + '}')
    reads = []
    for name in reversed(list(functions)):
        f = functions[name]; L += [f'static void {name}(struct Task* t, struct Task* o, int on, int depth)', '{', '    (void)o;', '    (void)on;', '    (void)depth;']
        if f['rec']: L += ['    if (depth > 0)', '    {', f'        {name}({f["rec"][0]}, {f["rec"][1]}, on, depth - 1);', '        return;', '    }']
        if f['mine']: L += ['    pthread_t mine;', '    pthread_create(&mine, NULL, idle, NULL);']
        put(f['body'], '    ', lambda v: v, None)
        if f['mine']: L.append('    pthread_join(mine, NULL);')
        L.append('}')
    if static: L += ['static struct Task A;', 'static struct Task B;']
    L += ['int main(void)', '{'] + ([] if static else ['    struct Task A = {0};', '    struct Task B = {0};']) + ['    int seen = 0;']
    put(main, '    ', lambda v: '&' + v if v in 'AB' else v, None)
    # `&A->thread` is not C: main names its own tasks.
    L[:] = [l.replace('&&A->', '&A.').replace('&&B->', '&B.').replace('&A->', 'A.').replace('&B->', 'B.') for l in L]
    L += ['    return seen;', '}']
    return '\n'.join(L) + '\n', at, reads
def flatten(functions, main, reads):
    ops, selfs, lines = [], {'A': None, 'B': None}, iter(reads)
    def value(v, env):
        if v == 't->self':
            if selfs[env['t']] is None: raise Undefined
            return selfs[env['t']]
        return env[v]
    def run(stmts, env, on):
        for s in stmts:
            if len(ops) > 60: raise Undefined
            if s[0] == 'create': ops.append(('create', env[s[1]], s[2], value(s[3], env)))
            elif s[0] == 'join': ops.append(('join', env[s[1]]))
            elif s[0] == 'self': selfs[env[s[1]]] = env[s[2]]; ops.append(('self', env[s[1]], env[s[2]]))
            elif s[0] == 'spare': ops.append(('spare', s[1]))
            elif s[0] == 'read': ops.append(('read', next(lines)))
            elif s[0] == 'call': call(s[1], value(s[2], env), value(s[3], env), on if s[4] == 'on' else int(s[4]), s[5])
            elif s[0] == 'flag':
                if bool(on) == bool(s[1]): run(s[2], env, on)
            elif s[0] == 'loop':
                for _ in range(s[1]): run(s[2], env, on)
    def call(name, t, o, on, depth):
        f = functions[name]
        if f['rec'] and depth > 0:
            env = {'t': t, 'o': o}; return call(name, value(f['rec'][0], env), value(f['rec'][1], env), on, depth - 1)
        run(f['body'], {'t': t, 'o': o}, on)
    run(main, {'A': 'A', 'B': 'B'}, 0); return ops
def truth(ops):
    # A state: what each handle, spare and self holds, and each thread: its entry, task, whether it replaced its handle, whether it ended.
    start = ((('A', None), ('B', None)), (('A', None), ('B', None)), (('A', None), ('B', None)), ())
    states, races = {start}, set()
    def fire(state):
        seen, todo = {state}, [state]
        while todo:
            handles, spares, selfs, threads = todo.pop()
            for i, (e, a, done, ended) in enumerate(threads):
                if ENTRIES.get(e) is None or done or ended: continue
                target = a if ENTRIES[e] == ('arg',) else dict(selfs)[a]
                if target is None: raise Undefined
                h = dict(handles); h[target] = dict(spares)[a]
                s = (tuple(sorted(h.items())), spares, selfs, threads[:i] + ((e, a, True, ended),) + threads[i + 1:])
                if s not in seen: seen.add(s); todo.append(s)
        return seen
    for op in ops:
        after = set()
        for state in set().union(*(fire(s) for s in states)):
            handles, spares, selfs, threads = state
            if op[0] in ('create', 'spare'):
                entry, arg = (op[2], op[3]) if op[0] == 'create' else ('idle', None)
                if entry != 'idle':
                    for (e, _, _, ended) in threads:
                        if e != 'idle' and not ended: races.add(tuple(sorted((e, entry))))
                h, p = dict(handles), dict(spares); (h if op[0] == 'create' else p)[op[1]] = len(threads)
                after.add((tuple(sorted(h.items())), tuple(sorted(p.items())), selfs, threads + ((entry, arg, False, False),)))
            elif op[0] == 'join':
                i = dict(handles)[op[1]]
                if i is None or threads[i][3]: raise Undefined
                e, a, done, _ = threads[i]
                if ENTRIES.get(e) is not None and not done: continue  # it ends once it replaced the handle: another state holds that
                after.add((handles, spares, selfs, threads[:i] + ((e, a, done, True),) + threads[i + 1:]))
            elif op[0] == 'self':
                s = dict(selfs); s[op[1]] = op[2]; after.add((handles, spares, tuple(sorted(s.items())), threads))
            else:
                for (e, _, _, ended) in threads:
                    if e != 'idle' and not ended: races.add((op[1], e))
                after.add(state)
        states = after
        if len(states) > 4000: raise Undefined
        if not states: raise Undefined
    return races
def reported(binary, path, at, reads):
    r = subprocess.run(['nice', '-n', '10', binary, path, '--analyze', '--format=json', '--fail-on=none'], capture_output=True, text=True, timeout=8)
    ds = json.loads(r.stdout)['diagnostics']; found = set(); name = {l: e for e, l in at.items()}
    def line(l): l = l.get('location', l); return l.get('startLine') or l.get('line')
    for d in ds:
        if not d['ruleId'].startswith('DataRace'): continue
        ls = [line(d['location'])] + [line(x) for x in d.get('relatedLocations', [])]; es = [name[l] for l in ls if l in name]
        found |= {(l, e) for l in ls if l in reads for e in es}
        if len(es) > 1: found |= {tuple(sorted((a, b))) for i, a in enumerate(es) for b in es[i + 1:]}
    return found
def one(seed):
    functions, main, static = program(seed)
    text, at, reads = emit(functions, main, static)
    try: t = truth(flatten(functions, main, reads))
    except (Undefined, RecursionError): return None
    path = f'{out}/{seed}.c'; open(path, 'w').write(text)
    try: R = {n: reported(b, path, at, reads) for n, b in BIN.items()}
    except Exception as e: return seed, 'ERROR ' + str(e)[:80], None
    os.unlink(path); return seed, t, (R, text)
if __name__ == '__main__':
    tally = collections.Counter(); names = list(BIN); old, new = names[0], names[-1]
    show = lambda s: ' '.join('~'.join(map(str, p)) for p in sorted(s, key=str)) or '-'
    with ThreadPoolExecutor(int(os.environ.get('JOBS', '2'))) as pool:
        for r in pool.map(one, range(first, last + 1)):
            if r is None: tally['undefined'] += 1; continue
            seed, t, rest = r; tally['programs'] += 1
            if rest is None: print(seed, t); tally['errors'] += 1; continue
            R, text = rest
            for n in names:
                tally[f'{n} missed'] += len(t - R[n]); tally[f'{n} false'] += len(R[n] - t); tally[f'{n} right'] += R[n] == t
            for kind, s in (('LOST', (t & R[old]) - R[new]), ('NEW', R[new] - t - R[old]), ('MISSED', t - R[new] - R[old])):
                if s: tally[kind] += 1; print(kind, seed, show(s), '| truth', show(t), '|', new, show(R[new])); open(f'{out}/{kind}-{seed}.c', 'w').write(text)
    print(dict(tally))
