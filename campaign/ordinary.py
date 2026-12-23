# Correct C programs of ordinary shapes, drawn from their axes: every alert on one is false. For each analyzer,
# how many programs have one; and for each pair asked, the programs one alone has an alert on.
# usage: ordinary.py FIRST LAST OUT NAME=BINARY... (compares the last with the first)
import json, os, random, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

FLOWS = os.environ.get('FLOWS')
def program(seed):
    r = random.Random(seed); c = r.choice
    ax = dict(store=c(['static', 'static', 'extern', 'local', 'local', 'heap', 'static_ptr', 'array_static', 'array_local']),
              order=c(['first', 'middle', 'last']), arg=c(['null', 'task', 'task', 'other', 'count']),
              write=c(['none', 'field', 'field', 'name', 'locked', 'inner', 'several']), extra=c(['none', 'none', 'self', 'list', 'mutex', 'name', 'pointer']),
              where=c(['main', 'main', 'helpers', 'start', 'run', 'extern_helpers']), unknown=c(['none', 'none', 'none', 'thread', 'main', 'printf']),
              two=c(['no', 'no', 'same_entry', 'other_entry', 'second_handle']), local_id=c([False, False, False, True]), read=c(['shared', 'field', 'both']), attr=c([False, False, False, True]), check=c([False, True]),
              loop=c(['no', 'no', 'no', 'for', 'flag', 'do', 'forever', 'calls']), library=c(['no', 'no', 'no', 'memset', 'strings', 'clock', 'format']),
              cond=c([False, False, False, True]), current=c([False, False, True]))
    # Drawn apart, so that the other axes keep their values: how the thread fills an array of its task.
    ax['walk'] = random.Random(seed * 13 + 3).choice(['no', 'no', 'index', 'moving', 'helper', 'choice', 'copy'])
    if FLOWS: ax['where'] = c(['restart', 'twice', 'nested', 'returns', 'saved', 'serve', 'phases'])
    if ax['store'] == 'extern' and ax['unknown'] in ('thread', 'main'): ax['unknown'] = 'none'  # what it does to the object is not known
    A = ax['store'].startswith('array'); n = 3
    if ax['two'] == 'second_handle' and A: ax['two'] = 'no'
    if A and ax['two'] != 'no': ax['two'] = 'no'
    if A or ax['store'] in ('heap',): ax['current'] = False
    if A and ax['loop'] != 'calls': ax['loop'] = 'no'
    if ax['loop'] == 'calls': ax['where'] = 'run'
    fields = ['int count;', 'int seen;']
    fields += {'self': ['struct Task* self;'], 'list': ['struct Link waiting;'], 'mutex': ['pthread_mutex_t lock;'], 'name': ['const char* name;', 'char label[8];'], 'pointer': ['int* target;'], 'none': []}[ax['extra']]
    if ax['write'] == 'inner': fields.append('struct { int a; int b; } inner;')
    if ax['library'] in ('strings', 'format'): fields.append('char text[16];')
    if ax['library'] == 'clock': fields.append('struct timespec since;')
    if ax['cond']: fields += ['pthread_cond_t ready;', 'pthread_mutex_t ready_lock;', 'int is_ready;']
    if ax['walk'] != 'no': fields += ['char buffer[16];', 'int slots[4];']
    h = 'pthread_t thread;'; h2 = ['pthread_t second;'] if ax['two'] == 'second_handle' else []
    fields = [h] + h2 + fields if ax['order'] == 'first' else fields + [h] + h2 if ax['order'] == 'last' else fields[:1] + [h] + fields[1:] + h2
    o = ['#include <pthread.h>', '#include <stdio.h>', '#include <stdlib.h>', '#include <string.h>', '#include <time.h>', '', 'struct Link { struct Link* next; struct Link* previous; };', 'struct Task', '{'] + ['    ' + f for f in fields] + ['};', '', 'void elsewhere(void);']
    static = ax['store'] in ('static', 'extern', 'static_ptr', 'array_static')
    if ax['store'] == 'static': o.append('static struct Task task;')
    if ax['store'] == 'extern': o.append('struct Task task;')
    if ax['store'] == 'static_ptr': o += ['static struct Task storage;', 'static struct Task* const holder = &storage;']
    if ax['store'] == 'array_static': o.append(f'static struct Task tasks[{n}];')
    if ax['current']: o.append('static struct Task* current;')
    o += [f'static int shared{"[%d]" % n if A else ""};', 'static int other;', 'static int total;', 'static int total_length;', 'static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;', '']
    if ax['walk'] == 'helper': o += ['static void fill(int* one, int n)', '{', '    for (int i = 0; i < n; ++i)', '        one[i] = i;', '}', '', 'static void clear(char* at)', '{', '    while (*at != 0)', '        *at++ = 0;', '}', '']
    # The object, as each side writes it.
    byname = {'static': 'task.', 'extern': 'task.', 'static_ptr': 'storage.'}.get(ax['store'])
    arg = ax['arg']
    if A: arg = 'task'
    if arg == 'null' and byname is None and ax['write'] in ('field', 'inner', 'several', 'name'): arg = 'task'
    mine = 'task->' if arg == 'task' else byname
    if ax['write'] == 'name' and byname: mine = byname
    def body(name, var):
        b = [f'static void* {name}(void* argument)', '{']
        if arg == 'task': b.append('    struct Task* task = argument;' if not (byname == 'task.' and mine == 'task.') else '    struct Task* handed = argument;\n    (void)handed;')
        elif arg == 'count' and var == 'shared': b.append('    int step = argument != NULL ? *(int*)argument : 1;')
        else: b.append('    (void)argument;')
        if ax['unknown'] == 'thread': b.append('    elsewhere();')
        if ax['unknown'] == 'printf': b.append('    printf("running\\n");')
        w = ax['write']
        if mine is None: w = 'locked' if w != 'none' else w
        if w in ('field', 'name'): b.append(f'    {mine}count += 1;')
        if w == 'inner': b.append(f'    {mine}inner.b = 4;')
        if w == 'several': b += [f'    {mine}count = 2;', f'    {mine}seen = {mine}count + 1;']
        if w == 'locked': b += ['    pthread_mutex_lock(&guard);', '    total += 1;', '    pthread_mutex_unlock(&guard);']
        if ax['extra'] == 'mutex' and mine: b += [f'    pthread_mutex_lock(&{mine}lock);', f'    {mine}seen = 5;', f'    pthread_mutex_unlock(&{mine}lock);']
        if ax['extra'] == 'list' and mine: b += [f'    if ({mine}waiting.next != &{mine}waiting)', '        return NULL;']
        if ax['extra'] == 'self' and mine: b += [f'    if ({mine}self == NULL)', '        return NULL;']
        if ax['extra'] == 'pointer' and mine: b += [f'    if ({mine}target != NULL)', f'        *{mine}target = 6;']
        if ax['extra'] == 'name' and mine: b.append(f'    printf("%s\\n", {mine}name);')
        if ax['cond'] and mine: b += [f'    pthread_mutex_lock(&{mine}ready_lock);', f'    {mine}is_ready = 1;', f'    pthread_cond_signal(&{mine}ready);', f'    pthread_mutex_unlock(&{mine}ready_lock);']
        if ax['library'] == 'strings' and mine: b.append(f'    total_length = (int)strlen({mine}text);')
        if ax['library'] == 'format' and mine: b.append(f'    printf("%s\\n", {mine}text);')
        if ax['library'] == 'clock' and mine: b.append(f'    clock_gettime(CLOCK_MONOTONIC, &{mine}since);')
        if ax['current'] and arg != 'task': b.append('    if (current == NULL)\n        return NULL;')
        if ax['walk'] != 'no' and mine: b.append('    ' + {'index': f'for (int i = 0; i < 4; ++i)\n        {mine}slots[i] = i;', 'moving': f'char* at = {mine}buffer;\n    for (int i = 0; i < 15; ++i)\n        *at++ = 1;', 'helper': f'fill({mine}slots, 4);\n    clear({mine}buffer);', 'choice': f'int* one = other ? &{mine}count : &{mine}seen;\n    *one += 1;', 'copy': f'memcpy({mine}buffer, "worker", 7);'}[ax['walk']])
        if A: b.append('    shared[task - TASKS] = 1;'.replace('TASKS', 'tasks') if ax['store'] == 'array_static' else '    shared[task->seen] = 1;')
        else: b.append(f'    {var} += {"step" if arg == "count" and var == "shared" else "1"};')
        b += ['    return NULL;', '}', '']
        return b
    o += body('work', 'shared')
    if ax['two'] in ('same_entry', 'other_entry', 'second_handle'):
        o += ['static int apart;', 'static void* rest(void* argument)', '{', '    (void)argument;', '    apart += 1;', '    return NULL;', '}', '']
    if ax['where'] == 'serve': o += ['static int beside_count;', 'static void* beside_work(void* argument)', '{', '    (void)argument;', '    beside_count += 1;', '    return NULL;', '}', '']
    # Creation and join.
    p = 'task->' if ax['store'] in ('heap',) else 'holder->' if ax['store'] == 'static_ptr' else 'task.'
    obj = 'task' if ax['store'] == 'heap' else 'holder' if ax['store'] == 'static_ptr' else '&task'
    if A: p, obj = 'tasks[i].', '&tasks[i]'
    if arg == 'count': handed = '&other' if not (ax['write'] == 'none' and False) else 'NULL'
    else: handed = {'null': 'NULL', 'task': obj, 'other': '&other'}[arg]
    def prepare(p, obj):
        b = [f'memset({obj}, 0, sizeof *({obj}));'] if ax['library'] == 'memset' else []
        if ax['library'] == 'strings': b.append(f'strcpy({p}text, "worker");')
        if ax['library'] == 'format': b.append(f'snprintf({p}text, sizeof {p}text, "%d", other);')
        if ax['cond']: b += [f'pthread_cond_init(&{p}ready, NULL);', f'pthread_mutex_init(&{p}ready_lock, NULL);', f'{p}is_ready = 0;']
        if ax['current']: b.append(f'current = {obj};')
        b += [f'{p}count = 0;', f'{p}seen = {"i" if A and ax["store"] == "array_local" else 0};']
        if ax['extra'] == 'self': b.append(f'{p}self = {obj};')
        if ax['extra'] == 'list': b += [f'{p}waiting.next = &{p}waiting;', f'{p}waiting.previous = &{p}waiting;']
        if ax['extra'] == 'mutex': b.append(f'pthread_mutex_init(&{p}lock, NULL);')
        if ax['extra'] == 'name': b += [f'{p}name = "worker";', f'{p}label[0] = 0;']
        if ax['extra'] == 'pointer': b.append(f'{p}target = NULL;')
        return b
    def create(p, handed):
        a = 'NULL'; b = []
        if ax['attr']: b += ['pthread_attr_t attributes;', 'pthread_attr_init(&attributes);']; a = '&attributes'
        call = f'pthread_create(&{p}thread, {a}, work, {handed})'
        b += [f'if ({call} != 0)', '    abort();'] if ax['check'] else [call + ';']
        if ax['two'] == 'second_handle': b.append(f'pthread_create(&{p}second, NULL, rest, NULL);')
        return b
    def join(p):
        b = []
        if ax['local_id'] and not A: b += [f'pthread_t started = {p}thread;', 'pthread_join(started, NULL);']
        else: b.append(f'pthread_join({p}thread, NULL);')
        if ax['two'] == 'second_handle': b.append(f'pthread_join({p}second, NULL);')
        return b
    where = ax['where']
    if ax['unknown'] == 'main': pass
    ind = lambda b, k=1: ['    ' * k + x for l in b for x in l.split('\n')]
    loop = lambda b: ['for (int i = 0; i < %d; ++i)' % n, '{'] + ind(b) + ['}'] if A else b
    head = []
    if ax['store'] == 'local': head = ['struct Task task;']
    if ax['store'] == 'array_local': head = [f'struct Task tasks[{n}];']
    if ax['store'] == 'heap': head = ['struct Task* task = malloc(sizeof *task);', 'if (task == NULL)', '    return 1;']
    main = list(head)
    if where in ('restart', 'twice', 'nested', 'returns', 'saved', 'serve', 'phases'):
        S = 'static '; q = 'one->'; hd = 'one' if arg == 'task' else handed; mk = create(q, hd); jn = join(q)
        two = ax['two'] == 'second_handle'
        if where in ('returns', 'saved') and two: mk = [l for l in mk if 'second' not in l]; jn = [l for l in jn if 'second' not in l]
        if where == 'saved': o += ['static pthread_t saved;', '']
        o += [f'{S}{"pthread_t" if where == "returns" else "void"} start(struct Task* one)', '{'] + ind(mk + (['return one->thread;'] if where == 'returns' else ['saved = one->thread;'] if where == 'saved' else [])) + ['}', '']
        o += [f'{S}void stop(struct Task* one)', '{'] + ind(jn) + ['}', '']
        if where in ('restart', 'phases'): o += [f'{S}void {where}(struct Task* one)', '{'] + ind({'restart': ['start(one);', 'stop(one);', 'start(one);'], 'phases': ['start(one);', 'stop(one);', 'start(one);', 'stop(one);']}[where]) + ['}', '']
        if where == 'nested': o += [f'{S}void launch(struct Task* one)', '{', '    start(one);', '}', '']
        if where == 'serve': o += [f'{S}void serve(struct Task* one)', '{', '    start(one);', '    pthread_t mine;', '    pthread_create(&mine, NULL, beside_work, NULL);', '    pthread_join(mine, NULL);', '    stop(one);', '}', '']
        main += loop(prepare(p, obj) + {'restart': [f'restart({obj});'], 'twice': [f'start({obj});', f'stop({obj});', f'start({obj});'], 'nested': [f'launch({obj});'], 'returns': [f'{"started[i]" if A else "pthread_t started"} = start({obj});'], 'saved': [f'start({obj});'] + ([f'pthread_join(saved, NULL);'] if True else []), 'serve': [f'serve({obj});'], 'phases': [f'phases({obj});']}[where])
        if A and where == 'returns': main.insert(len(head), f'pthread_t started[{n}];')
    elif where in ('helpers', 'start', 'extern_helpers'):
        S = '' if where == 'extern_helpers' else 'static '
        q = 'one->'; hd = 'one' if arg == 'task' else handed
        o += [f'{S}void start(struct Task* one)', '{'] + ind(create(q, hd)) + ['}', '']
        main += loop(prepare(p, obj) + [f'start({obj});'])
        if where != 'start': o += [f'{S}void stop(struct Task* one)', '{'] + ind(join(q)) + ['}', '']
    else: main += loop(prepare(p, obj) + create(p, handed))
    if ax['two'] in ('same_entry', 'other_entry'): main += ['pthread_t beside;', 'pthread_create(&beside, NULL, rest, NULL);']
    if ax['unknown'] == 'main': main.append('elsewhere();')
    if ax['cond'] and not A: main += [f'pthread_mutex_lock(&{p}ready_lock);', f'while (!{p}is_ready)', f'    pthread_cond_wait(&{p}ready, &{p}ready_lock);', f'pthread_mutex_unlock(&{p}ready_lock);'] if mine else []
    if where in ('restart', 'twice', 'nested'): main += loop([f'stop({obj});'])
    elif where == 'returns': main += loop([f'pthread_join({"started[i]" if A else "started"}, NULL);'])
    elif where in ('saved', 'serve', 'phases'): pass
    else: main += loop([f'stop({obj});'] if where in ('helpers', 'extern_helpers') else join(p))
    if ax['two'] in ('same_entry', 'other_entry'): main.append('pthread_join(beside, NULL);')
    if ax['loop'] in ('for', 'flag', 'do', 'forever'):
        body_, main = main[len(head):], list(head)
        open_, close = {'for': (['for (int round = 0; round < 3; ++round)', '{'], ['}']), 'flag': (['int again = 1;', 'while (again)', '{'], ['    again = shared < 5;', '}']),
                        'do': (['do', '{'], ['} while (shared < 5);']), 'forever': (['for (;;)', '{'], ['    if (shared > 5)', '        break;', '}'])}[ax['loop']]
        main += open_ + ind(body_) + close
    main.append('int result = 0;')
    if ax['read'] in ('shared', 'both'): main += (['for (int i = 0; i < %d; ++i)' % n, '    result += shared[i];'] if A else ['result += shared;'])
    if ax['read'] in ('field', 'both') and not A: main.append(f'result += {p}count;')
    if ax['store'] == 'heap': main.append('free(task);')
    if where == 'run':
        o += ['static int run(void)', '{'] + ind(main + ['return result;']) + ['}', '', 'int main(void)', '{', '    return run()%s;' % (' + run()' if ax['loop'] == 'calls' else ''), '}']
    else: o += ['int main(void)', '{'] + ind(main + ['return result;']) + ['}']
    return ax, '\n'.join(o) + '\n'

if __name__ == '__main__':
    first, last, out = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3]; B = [a.split('=') for a in sys.argv[4:]]
    os.makedirs(out, exist_ok=True)
    def look(seed):
        ax, text = program(seed); f = f'{out}/o{seed}.c'; open(f, 'w').write(text); got = {}
        for n, b in B:
            try:
                x = subprocess.run(['nice', '-n', '10', b, f, '--analyze', '--format=json', '--fail-on=none'], capture_output=True, text=True, timeout=60)
                def at(l): l = l.get('location', l); return f"{l.get('function')}:{l.get('startLine') or l.get('line')}"
                got[n] = {d['ruleId'][:9] + '@' + '~'.join(sorted([at(d['location'])] + [at(y) for y in d.get('relatedLocations', [])])) for d in json.loads(x.stdout)['diagnostics']}
            except Exception as e: got[n] = None
        return seed, ax, got
    total = {n: 0 for n, _ in B}; new = []; gone = clean = 0; errors = 0; a, z = B[0][0], B[-1][0]
    with ThreadPoolExecutor(int(os.environ.get('JOBS', 2))) as pool:
        for seed, ax, got in pool.map(look, range(first, last)):
            if any(v is None for v in got.values()): errors += 1; print('ERROR', seed, flush=True); continue
            for n in total: total[n] += bool(got[n])
            if got[z] - got[a]: new.append((seed, ax, sorted(got[z] - got[a]))); clean += not got[a]; print('NEW' if not got[a] else 'ELSEWHERE', seed, ' '.join(sorted(got[z] - got[a])), '|', ' '.join(f'{k}={v}' for k, v in ax.items()), flush=True)
            elif got[a] - got[z]: gone += 1
            if not got[z] - got[a]: os.remove(f'{out}/o{seed}.c')
    print(last - first, 'programs; with a false alert:', total, f'; {z} has one {a} has not on {len(new)}, {clean} of them without any on {a}; only fewer on {gone}; errors {errors}')
