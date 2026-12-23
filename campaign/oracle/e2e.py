# End to end: random control flow around one call that starts and joins a thread whose handle an
# earlier run may have replaced. The interpreter counts the runs of that call over many inputs:
# at most one, no race; two, one race; three or more, three. Usage:
#   e2e.py ANALYZER ORACLE FIRST LAST DIR [--shape run|start|direct|helper|returned|returning]
# FIRST may be a list of seeds, a,b,c, whatever LAST is.
# direct, helper: each run starts a writer, in main or in a helper, none joined: one run races with
# main's read, two with each other too. returned, returning: a helper returns the identifier of the
# writer it starts, called or creating at each run, and only the last one is joined: one run, no
# race; two, both races.
# HELPED=1 moves the body of main two calls down, each made once: the same runs, the same races.
# FEWER: a race an execution shows is not reported. MORE: more than any execution tried shows.
import json, os, random, re, subprocess, sys, threading
from concurrent.futures import ThreadPoolExecutor
here = os.path.dirname(os.path.abspath(__file__))
analyzer, oracle, first, last, out = sys.argv[1:6]
shape = sys.argv[7] if len(sys.argv) > 7 else 'run'
CLANG = os.environ.get('CLANG', '/opt/homebrew/opt/llvm@20/bin/clang')
os.makedirs(out, exist_ok=True)
sys.argv = ['gen_c.py', '0', '0']
exec(open(here + '/gen_c.py').read().split("print('int use")[0])
HEAD = '''#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
struct Task { pthread_t thread; pthread_t spare; struct Task* self; };
static int shared; static struct Task task; static struct Task other;
static int input(void) { return getchar() & 3; }
static int wide(void) { return (getchar() << 8) | getchar(); }
static void* idle(void* argument) { (void)argument; return NULL; }
static void* writer(void* argument) { struct Task* held = argument; held->thread = held->spare; shared += 1; return NULL; }
static int run(void)
{
    struct Task* previous = task.self;
    task.self = &task;
    if (previous != NULL)
        previous->self = &other;
    pthread_create(&task.self->thread, NULL, writer, &other);
    pthread_join(task.self->thread, NULL);
    return shared;
}
'''
OTHER = '''#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
static int shared; static pthread_t handle;
static int input(void) { return getchar() & 3; }
static int wide(void) { return (getchar() << 8) | getchar(); }
static void* idle(void* argument) { (void)argument; return NULL; }
static void* writer(void* argument) { (void)argument; shared += 1; return NULL; }
'''
BEGIN = {'direct': '', 'returning': '',
         'helper': 'static void begin(void) { pthread_create(&handle, NULL, writer, NULL); }\n',
         'returned': 'static pthread_t begin(void) { pthread_t id; pthread_create(&id, NULL, writer, NULL); return id; }\n'}
def other(text):
    # A run of use() as the shape makes it; its value, where the program keeps it, is nothing new.
    run = {'direct': 'pthread_create(&handle, NULL, writer, NULL)', 'helper': 'begin()',
           'returned': 'last = begin()',
           'returning': 'pthread_create(&id, NULL, writer, NULL), result = id'}[shape]
    leave = {'direct': 'return shared;', 'helper': 'return shared;',
             'returned': '{ pthread_join(last, NULL); return shared; }', 'returning': 'return result;'}[shape]
    text = re.sub(r'(?<![&|] )use\(\);', run + ';', text.replace('seen += use();', 'use();')).replace('use()', f'({run}, input())')
    text = text.replace('return;', leave).replace('(void)seen; }', '(void)seen; ' + leave + ' }')
    head = 'int main(int a, char** argv) { (void)argv; int b = wide();'
    if shape == 'returning':
        text = text.replace('void f0(int a, int b) {', 'static pthread_t begin(int a, int b) { pthread_t id; pthread_t result;')
        text += '\n' + head + ' pthread_t last = begin(a, b); pthread_join(last, NULL); return shared; }'
    else:
        text = text.replace('void f0(int a, int b) {', head + (' pthread_t last;' if shape == 'returned' else ''))
    return OTHER + BEGIN[shape] + text + '\n'
def program(seed):
    global R
    R = random.Random(seed)
    if shape == 'start':
        g = F('g0', None); body = g.emit(); caller = F('f0', 'g0')
        for _ in range(50):
            text = caller.emit()
            if text.count('g0(') >= 1: break
            caller = F('f0', 'g0')
        where = body
    else:
        text = F('f0', None).emit(); body = ''; where = text
    uses = [m.start() for m in re.finditer(r'use\(\)', where)]
    if not uses or (shape == 'start' and 'g0(' not in text): return None
    keep = R.choice(uses)
    where = where[:keep] + 'USE()' + where[keep + 5:]
    where = where.replace('use()', 'input()').replace('USE()', 'use()')
    if shape == 'start': body, text = where, text.replace('use()', 'input()')
    else: text = where
    return body, text
MAIN = 'int main(int a, char** argv) {'
THROUGH = '''static int enter(int a, char** argv) { return serve(a, argv); }
int main(int a, char** argv) { return enter(a, argv); }
'''
# The generator draws from one global state: one program at a time, so a seed gives one program.
making = threading.Lock()
def one(seed):
    with making: made = program(seed)
    if made is None: return None
    body, text = made
    base = f'{out}/{seed}'
    with open(base + '-count.c', 'w') as f: f.write('int use(void); int input(void);\n' + body + '\n' + text + '\n')
    r = subprocess.run([CLANG, '-w', '-O0', '-S', '-emit-llvm', '-o', base + '.ll', base + '-count.c'], capture_output=True, text=True)
    if r.returncode: return ('clang', seed, r.stderr[:200])
    counted = subprocess.run([oracle, base + '.ll', '--max'], capture_output=True, text=True).stdout
    # Runs in a whole run of f0: the most seen in one run of the function holding the call is not
    # enough when that function is called several times, so the start shape is only compared below.
    m = re.search(r'TOTAL (\d+)', counted)
    runs = int(m.group(1)) if m else int(re.search(r'MAX \S+ (\d+)', counted).group(1))
    bound = re.search(r'MAX \S+ \d+ (\S+)', counted).group(1)
    if shape not in ('run', 'start'):
        source = other(text)
    main = text.replace('void f0(int a, int b) {', 'int main(int a, char** argv) { (void)argv; int b = wide(); pthread_create(&other.spare, NULL, idle, NULL);')
    main = main.replace('return;', 'return 0;').replace('(void)seen; }', '(void)seen; return 0; }')
    if shape in ('run', 'start'): source = HEAD + body.replace('use()', 'run()') + '\n' + main.replace('use()', 'run()') + '\n'
    if 'HELPED' in os.environ:
        assert source.count(MAIN) == 1, seed
        source = source.replace(MAIN, MAIN.replace('int main', 'static int serve')) + THROUGH
    with open(base + '.c', 'w') as f: f.write(source)
    r = subprocess.run([analyzer, base + '.c', '--analyze', '--format=json', '--fail-on=none'], capture_output=True, text=True)
    try: ds = json.loads(r.stdout)['diagnostics']
    except Exception: return ('analyzer', seed, (r.stderr or r.stdout)[-200:])
    if any(d['ruleId'] == 'CompilerDiagnostic' for d in ds): return ('analyzer', seed, 'does not compile')
    races = sum(d['ruleId'].startswith('DataRace') for d in ds)
    truth = 0 if runs <= 1 else 1 if runs == 2 else 3
    if shape in ('direct', 'helper'): truth = min(runs, 2)
    if shape in ('returned', 'returning'): truth = 0 if runs <= 1 else 2
    kind = 'EQUAL' if races == truth else 'FEWER' if races < truth else 'MORE'
    if kind == 'EQUAL':
        for e in ('.c', '-count.c', '.ll'): os.unlink(base + e)
    else: os.unlink(base + '.ll')
    return (kind, seed, f'runs={runs} bound={bound} races={races} expected={truth}')
tally = {}
with ThreadPoolExecutor(int(os.environ.get('JOBS', '2'))) as pool:
    for r in pool.map(one, map(int, first.split(',')) if ',' in first else range(int(first), int(last) + 1)):
        if r is None: continue
        tally[r[0]] = tally.get(r[0], 0) + 1
        if r[0] != 'EQUAL' and (r[0] != 'MORE' or '-v' in os.environ.get('E2E', '')): print(*r)
        with open(out + '/log', 'a') as f: f.write(' '.join(map(str, r)) + '\n')
print(tally)
