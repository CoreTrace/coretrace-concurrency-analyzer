# Correct C programs of two units, drawn from their axes and analysed as projects: every alert on one is false.
# usage: projects.py FIRST LAST OUT NAME=BINARY... (compares the last with the first)
import json, os, random, shutil, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
def program(seed):
    r = random.Random(seed); c = r.choice
    ax = dict(store=c(['extern', 'extern', 'static', 'local', 'heap', 'handle']), order=c(['first', 'middle', 'last']), arg=c(['null', 'task', 'other']),
              work=c(['a', 'b']), start=c(['main', 'a', 'b']), stop=c(['main', 'b']), step=c(['none', 'own', 'name', 'given', 'field', 'reads', 'locked']), extra=c(['none', 'none', 'self', 'list', 'text', 'current']), read=c(['shared', 'field']), init=c(['main', 'b']))
    if ax['store'] in ('static', 'local', 'heap', 'handle') and ax['step'] in ('name', 'reads'): ax['step'] = 'given' if ax['store'] != 'handle' else 'own'
    if ax['store'] == 'handle': ax.update(arg='null' if ax['arg'] == 'task' else ax['arg'], start='main', stop='main', extra='none', read='shared', init='main'); ax['step'] = ax['step'] if ax['step'] in ('none', 'own', 'locked') else 'own'
    if ax['step'] in ('given', 'field') and not (ax['arg'] == 'task' or ax['store'] == 'extern' or (ax['store'] == 'static' and ax['work'] == 'a')): ax['step'] = 'own'
    if ax['extra'] == 'current' and ax['store'] == 'heap': ax['extra'] = 'none'
    if ax['order'] == 'first': F = ['pthread_t thread;', 'int count;', 'int seen;']
    elif ax['order'] == 'last': F = ['int count;', 'int seen;', 'pthread_t thread;']
    else: F = ['int count;', 'pthread_t thread;', 'int seen;']
    F += {'self': ['struct Task* self;'], 'list': ['struct Link waiting;'], 'text': ['char text[16];']}.get(ax['extra'], [])
    head = ['#include <pthread.h>', '#include <stdio.h>', '#include <stdlib.h>', '#include <string.h>', '', 'struct Link { struct Link* next; struct Link* previous; };', 'struct Task', '{'] + ['    ' + f for f in F] + ['};', '', 'extern int shared;', 'extern pthread_mutex_t guard;', 'extern int total;', 'extern int other;', 'void* work(void* argument);', 'void step(void);', 'void step_on(struct Task* one);', 'void step_field(int* field);', 'void start(struct Task* one);', 'void stop(struct Task* one);', 'void prepare(struct Task* one);']
    if ax['store'] == 'extern': head.append('extern struct Task task;')
    if ax['store'] == 'handle': head.append('extern pthread_t handle;')
    if ax['extra'] == 'current': head.append('extern struct Task* current;')
    head.append('')
    A = []; B = ['static int hidden;', '']
    if ax['store'] == 'extern': A.append('struct Task task;')
    if ax['store'] == 'static': A.append('static struct Task task;')
    if ax['store'] == 'handle': A.append('pthread_t handle;')
    if ax['extra'] == 'current': A.append('struct Task* current;')
    A += ['int shared;', 'pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;', 'int total;', 'int other;', '']
    ptr = 'mine' if ax['arg'] == 'task' else '&task' if ax['store'] == 'extern' or (ax['store'] == 'static' and ax['work'] == 'a') else None
    W = ['void* work(void* argument)', '{'] + (['    struct Task* mine = argument;', '    (void)mine;'] if ax['arg'] == 'task' else ['    (void)argument;'])
    if ax['step'] in ('own', 'name', 'reads', 'locked'): W.append('    step();')
    if ax['step'] == 'given': W.append(f'    step_on({ptr});')
    if ax['step'] == 'field': W.append(f'    step_field(&({ptr})->count);')
    if ax['extra'] == 'text' and ptr: W.append(f'    printf("%s\\n", ({ptr})->text);')
    if ax['extra'] == 'self' and ptr: W += [f'    if (({ptr})->self == NULL)', '        return NULL;']
    if ax['extra'] == 'list' and ptr: W += [f'    if (({ptr})->waiting.next != &({ptr})->waiting)', '        return NULL;']
    if ax['extra'] == 'current': W += ['    if (current == NULL)', '        return NULL;', '    current->seen = 4;']
    W += ['    shared += 1;', '    return NULL;', '}', '']
    (A if ax['work'] == 'a' else B).extend(W)
    if ax['step'] in ('own', 'name', 'reads', 'locked'): B += ['void step(void)', '{'] + {'own': ['    hidden += 1;'], 'name': ['    task.count += 1;'], 'reads': ['    hidden = task.count;'], 'locked': ['    pthread_mutex_lock(&guard);', '    total += 1;', '    pthread_mutex_unlock(&guard);']}[ax['step']] + ['}', '']
    if ax['step'] == 'given': B += ['void step_on(struct Task* one)', '{', '    one->count += 1;', '}', '']
    if ax['step'] == 'field': B += ['void step_field(int* field)', '{', '    *field += 1;', '}', '']
    h = {'null': 'NULL', 'other': '&other'}.get(ax['arg'])
    S = ['void start(struct Task* one)', '{', f'    pthread_create(&one->thread, NULL, work, {h or "one"});', '}', '']
    if ax['start'] != 'main': (A if ax['start'] == 'a' else B).extend(S)
    if ax['stop'] != 'main': B += ['void stop(struct Task* one)', '{', '    pthread_join(one->thread, NULL);', '}', '']
    I = lambda p, o: [f'{p}count = 0;', f'{p}seen = 0;'] + {'self': [f'{p}self = {o};'], 'list': [f'{p}waiting.next = &{p}waiting;', f'{p}waiting.previous = &{p}waiting;'], 'text': [f'strcpy({p}text, "worker");']}.get(ax['extra'], [])
    if ax['init'] == 'b': B += ['void prepare(struct Task* one)', '{'] + ['    ' + l for l in I('one->', 'one')] + ['}', '']
    M = ['int main(void)', '{']; p, o = 'task.', '&task'
    if ax['store'] == 'local': M.append('    struct Task task;')
    if ax['store'] == 'heap': M += ['    struct Task* task = malloc(sizeof *task);', '    if (task == NULL)', '        return 1;']; p, o = 'task->', 'task'
    if ax['store'] == 'handle': M += [f'    pthread_create(&handle, NULL, work, {h});', '    pthread_join(handle, NULL);', '    return shared;', '}']; return ax, head + A + M, head + B
    M += ['    ' + l for l in (I(p, o) if ax['init'] == 'main' else [f'prepare({o});'])]
    if ax['extra'] == 'current': M.append(f'    current = {o};')
    M.append(f'    start({o});' if ax['start'] != 'main' else f'    pthread_create(&{p}thread, NULL, work, {h or o});')
    M.append(f'    stop({o});' if ax['stop'] != 'main' else f'    pthread_join({p}thread, NULL);')
    M += ['    int result = %s;' % ('shared' if ax['read'] == 'shared' else p + 'count')] + (['    free(task);'] if ax['store'] == 'heap' else []) + ['    return result;', '}']
    return ax, head + A + M, head + B
if __name__ == '__main__':
    first, last, out = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3]; V = [a.split('=') for a in sys.argv[4:]]; os.makedirs(out, exist_ok=True)
    def look(seed):
        ax, a, b = program(seed); d = f'{out}/p{seed}'; os.makedirs(d, exist_ok=True); open(d + '/a.c', 'w').write('\n'.join(a) + '\n'); open(d + '/b.c', 'w').write('\n'.join(b) + '\n')
        json.dump([{'file': f'{d}/{u}', 'directory': d, 'arguments': ['clang', '-c', f'{d}/{u}']} for u in ('a.c', 'b.c')], open(d + '/compile_commands.json', 'w')); got = {}
        for n, x in V:
            try:
                q = subprocess.run(['nice', '-n', '10', x, f'--compile-commands={d}/compile_commands.json', '--no-cache', '--format=json', '--fail-on=none'], capture_output=True, text=True, timeout=90)
                def at(l): l = l.get('location', l); return f"{l.get('function')}:{l.get('startLine') or l.get('line')}"
                got[n] = {k['ruleId'][:9] + '@' + '~'.join(sorted([at(k['location'])] + [at(y) for y in k.get('relatedLocations', [])])) for k in json.loads(q.stdout)['diagnostics']}
            except Exception: got[n] = None
        return seed, ax, got, d
    total = {n: 0 for n, _ in V}; n_new = clean = gone = errors = 0; y, z = V[0][0], V[-1][0]
    with ThreadPoolExecutor(int(os.environ.get('JOBS', 2))) as pool:
        for seed, ax, got, d in pool.map(look, range(first, last)):
            if any(v is None for v in got.values()): errors += 1; print('ERROR', seed, flush=True); continue
            for n in total: total[n] += bool(got[n])
            if got[z] - got[y]: n_new += 1; clean += not got[y]; print('NEW' if not got[y] else 'ELSEWHERE', seed, ' '.join(sorted(got[z] - got[y])), '|', ' '.join(f'{k}={v}' for k, v in ax.items()), flush=True)
            else: gone += bool(got[y] - got[z]); shutil.rmtree(d)
    print(last - first, 'projects; with a false alert:', total, f'; {z} has one {y} has not on {n_new}, {clean} of them without any on {y}; only fewer on {gone}; errors {errors}')
