# Random C++20 programs in which the address of a task goes through a chain of holders, each wrapped in the next: containers,
# records, smart pointers, iterators, views, functions, lambdas, copies by algorithms. The thread goes back along the chain and
# replaces its own handle (a race) or counts (none). Every analyzer named is asked, and what each misses or invents is told.
# usage: chains.py FIRST LAST OUT name=bin...   (JOBS jobs; ARGS: compiler arguments)
import collections, json, os, random, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
INC = ['algorithm', 'any', 'array', 'deque', 'functional', 'iterator', 'list', 'map', 'memory', 'numeric', 'optional', 'pthread.h', 'queue', 'set', 'span', 'string', 'tuple', 'unordered_map', 'utility', 'variant', 'vector']
class Chain:
    """What holds the address so far: `type`, how to read it, `lvalue` when it may be written there."""
    def __init__(self, r): self.r, self.n, self.type, self.pointer, self.read, self.lvalue, self.top, self.put = r, 0, 'Task*', True, '&task', False, [], []
    def name(self, stem): self.n += 1; return f'{stem}{self.n}'
    def step(self):
        e, r = self.read, self.r; n = self.name('h'); T = f'T{n}'; top, put = self.top.append, self.put.append
        top(f'using {T} = {self.type};'); pointer = self.pointer
        kinds = ['vector', 'emplace', 'braces', 'list', 'deque', 'map', 'hashed', 'array', 'plain_array', 'pair', 'tuple', 'optional', 'box', 'heap_box', 'boxes', 'heap_boxes', 'unique', 'shared', 'any', 'variant', 'queue', 'function', 'function_object', 'lambda',
                 'fill', 'copy', 'copy_to_array', 'transform', 'swap', 'exchange', 'iterator', 'span', 'registry', 'template_box', 'derived', 'method', 'tie', 'moved', 'inserted', 'back_inserter', 'reverse', 'variable', 'by_reference', 'by_pointer', 'for_each', 'replace', 'accumulate', 'inner_vector', 'resized', 'structured']
        if self.lvalue: kinds += ['address', 'reference', 'wrapper', 'alias'] * 2
        if pointer: kinds += ['set', 'key', 'atomic', 'untyped']
        k = r.choice(kinds); new, read, lv = T, f'{n}[0]', True
        if k == 'vector': top(f'static std::vector<{T}> {n};'); put(f'{n}.push_back({e});')
        elif k == 'emplace': top(f'static std::vector<{T}> {n};'); put(f'{n}.emplace_back({e});'); read = f'{n}.back()'
        elif k == 'braces': top(f'static std::vector<{T}> {n};'); put(f'{n} = {{{e}, {e}}};'); read = f'{n}.at(1)'
        elif k == 'list': top(f'static std::list<{T}> {n};'); put(f'{n}.push_front({e});'); read = f'{n}.front()'
        elif k == 'deque': top(f'static std::deque<{T}> {n};'); put(f'{n}.push_back({e});')
        elif k == 'map': top(f'static std::map<int, {T}> {n};'); put(f'{n}.emplace(1, {e});'); read = f'{n}.at(1)'
        elif k == 'hashed': top(f'static std::unordered_map<int, {T}> {n};'); put(f'{n}.insert({{1, {e}}});'); read = f'{n}.find(1)->second'
        elif k == 'array': top(f'static std::array<{T}, 2> {n};'); put(f'{n}[1] = {e};'); read = f'{n}[1]'
        elif k == 'plain_array': top(f'static {T} {n}[2];'); put(f'{n}[1] = {e};'); read = f'{n}[1]'
        elif k == 'pair': top(f'static std::pair<int, {T}> {n};'); put(f'{n} = std::make_pair(1, {e});'); read = f'{n}.second'
        elif k == 'tuple': top(f'static std::tuple<{T}, int> {n};'); put(f'{n} = std::make_tuple({e}, 1);'); read = f'std::get<0>({n})'
        elif k == 'optional': top(f'static std::optional<{T}> {n};'); put(f'{n} = {e};'); read = f'(*{n})'
        elif k == 'box': top(f'struct B{n} {{ int number = 0; {T} held{{}}; }}; static B{n} {n};'); put(f'{n}.held = {e};'); read = f'{n}.held'
        elif k == 'heap_box': top(f'struct B{n} {{ int number; {T} held; }}; static B{n}* {n};'); put(f'{n} = new B{n}{{1, {e}}};'); read = f'{n}->held'
        elif k == 'boxes': top(f'struct B{n} {{ int number; {T} held; }}; static std::vector<B{n}> {n};'); put(f'{n}.push_back({{1, {e}}});'); read = f'{n}[0].held'
        elif k == 'heap_boxes': top(f'struct B{n} {{ int number; {T} held; }}; static std::vector<B{n}*> {n};'); put(f'{n}.push_back(new B{n}{{1, {e}}});'); read = f'{n}[0]->held'
        elif k == 'unique': top(f'static std::unique_ptr<{T}> {n};'); put(f'{n} = std::make_unique<{T}>({T}({e}));'); read = f'(*{n})'
        elif k == 'shared': top(f'static std::shared_ptr<{T}> {n};'); put(f'{n} = std::make_shared<{T}>({T}({e}));'); read = f'(*{n})'
        elif k == 'any': top(f'static std::any {n};'); put(f'{n} = {T}({e});'); read = f'std::any_cast<{T}&>({n})'
        elif k == 'variant': top(f'static std::variant<int, {T}> {n};'); put(f'{n} = {T}({e});'); read = f'std::get<1>({n})'
        elif k == 'queue': top(f'static std::queue<{T}> {n};'); put(f'{n}.push({e});'); read = f'{n}.front()'
        elif k == 'function': top(f'static {T} {n}() {{ return {e}; }}'); read, lv = f'{n}()', False
        elif k == 'function_object': top(f'static std::function<{T}()> {n};'); put(f'{n} = [held = {T}({e})] {{ return held; }};'); read, lv = f'{n}()', False
        elif k == 'lambda': top(f'static const auto {n} = [] {{ return {T}({e}); }};'); read, lv = f'{n}()', False
        elif k == 'fill': top(f'static std::vector<{T}> {n}(2);'); put(f'std::fill({n}.begin(), {n}.end(), {T}({e}));'); read = f'{n}[1]'
        elif k == 'copy': top(f'static std::vector<{T}> from{n}, {n}(1);'); put(f'from{n}.push_back({e}); std::copy(from{n}.begin(), from{n}.end(), {n}.begin());')
        elif k == 'copy_to_array': top(f'static std::vector<{T}> from{n}; static {T} {n}[1];'); put(f'from{n}.push_back({e}); std::copy_n(from{n}.begin(), 1, {n});')
        elif k == 'transform': top(f'static std::vector<{T}> from{n}, {n}(1);'); put(f'from{n}.push_back({e}); std::transform(from{n}.begin(), from{n}.end(), {n}.begin(), []({T} each) {{ return each; }});')
        elif k == 'swap': top(f'static {T} {n}{{}};'); put(f'{T} other{n} = {e}; std::swap({n}, other{n});'); read = n
        elif k == 'exchange': top(f'static {T} {n}{{}};'); put(f'std::exchange({n}, {T}({e}));'); read = n
        elif k == 'iterator': top(f'static std::vector<{T}> list{n}(1); static std::vector<{T}>::iterator {n};'); put(f'{n} = list{n}.begin(); *{n} = {e};'); read = r.choice([f'(*{n})', f'list{n}[0]'])
        elif k == 'span': top(f'static {T} array{n}[2]; static std::span<{T}> {n}(array{n});'); put(f'{n}[1] = {e};'); read = r.choice([f'{n}[1]', f'array{n}[1]'])
        elif k == 'registry': top(f'static std::vector<{T}>& {n}() {{ static std::vector<{T}> kept; return kept; }}'); put(f'{n}().push_back({e});'); read = f'{n}()[0]'
        elif k == 'template_box': top(f'template <class T> struct S{n} {{ T value{{}}; T& get() {{ return value; }} void set(T one) {{ value = one; }} }}; static S{n}<{T}> {n};'); put(f'{n}.set({e});'); read = f'{n}.get()'
        elif k == 'derived': top(f'struct F{n} {{ long first = 0; }}; struct M{n} {{ {T} held{{}}; }}; struct D{n} : F{n}, M{n} {{ int last = 0; }}; static D{n} whole{n}; static M{n}* {n} = &whole{n};'); put(f'whole{n}.held = {e};'); read = f'{n}->held'
        elif k == 'method': top(f'class C{n} {{ std::vector<{T}> list; public: void add({T} one) {{ list.push_back(one); }} {T}& last() {{ return list.back(); }} }}; static C{n} {n};'); put(f'{n}.add({e});'); read = f'{n}.last()'
        elif k == 'tie': top(f'static {T} {n}{{}}; static int number{n};'); put(f'std::tie({n}, number{n}) = std::make_tuple({T}({e}), 1);'); read = n
        elif k == 'moved': top(f'static std::vector<{T}> {n};'); put(f'std::vector<{T}> made{n}(1, {e}); {n} = std::move(made{n});')
        elif k == 'inserted': top(f'static std::vector<{T}> from{n}, {n};'); put(f'from{n}.push_back({e}); {n}.insert({n}.end(), from{n}.begin(), from{n}.end());')
        elif k == 'back_inserter': top(f'static std::list<{T}> from{n}; static std::vector<{T}> {n};'); put(f'from{n}.push_back({e}); std::copy(from{n}.begin(), from{n}.end(), std::back_inserter({n}));')
        elif k == 'reverse': top(f'static std::vector<{T}> from{n}, {n}(1);'); put(f'from{n}.push_back({e}); std::reverse_copy(from{n}.begin(), from{n}.end(), {n}.begin());')
        elif k == 'variable': top(f'static {T} {n}{{}};'); put(f'{n} = {e};'); read = n
        elif k == 'by_reference': top(f'static {T} {n}{{}}; static void set{n}({T}& to, {T} one) {{ to = one; }}'); put(f'set{n}({n}, {e});'); read = n
        elif k == 'by_pointer': top(f'static {T} {n}{{}}; static void set{n}({T}* to, const {T}& one) {{ *to = one; }}'); put(f'set{n}(&{n}, {e});'); read = n
        elif k == 'for_each': top(f'static std::vector<{T}> from{n}, {n};'); put(f'from{n}.push_back({e}); std::for_each(from{n}.begin(), from{n}.end(), []({T}& each) {{ {n}.push_back(each); }});')
        elif k == 'replace': top(f'static std::vector<{T}> {n}(1);'); put(f'std::generate({n}.begin(), {n}.end(), [] {{ return {T}({e}); }});')
        elif k == 'accumulate': top(f'static std::vector<{T}> from{n}(1); static {T} {n}{{}};'); put(f'from{n}[0] = {e}; {n} = std::accumulate(from{n}.begin(), from{n}.end(), {T}{{}}, []({T}, {T} each) {{ return each; }});'); read = n
        elif k == 'inner_vector': top(f'static std::vector<std::vector<{T}>> {n}(1);'); put(f'{n}[0].push_back({e});'); read = f'{n}[0][0]'
        elif k == 'resized': top(f'static std::vector<{T}> {n};'); put(f'{n}.resize(2, {e});'); read = f'{n}[1]'
        elif k == 'structured': top(f'struct B{n} {{ int number; {T} held; }}; static {T} {n}{{}};'); put(f'auto [number{n}, held{n}] = B{n}{{1, {e}}}; (void)number{n}; {n} = held{n};'); read = n
        elif k == 'address': new = T + '*'; top(f'static {new} {n};'); put(f'{n} = &{e};'); self.type, self.read, self.lvalue = T, f'(*{n})', True; return k
        elif k == 'reference': top(f'static {T}& {n}() {{ return {e}; }}'); read = f'{n}()'
        elif k == 'wrapper': top(f'static std::vector<std::reference_wrapper<{T}>> {n};'); put(f'{n}.push_back({e});'); read = f'{n}[0].get()'
        elif k == 'alias': top(f'static std::shared_ptr<{T}> {n};'); put(f'{n} = std::shared_ptr<{T}>(std::make_shared<int>(1), &{e});'); read = f'(*{n})'
        elif k == 'set': top(f'static std::set<{T}> {n};'); put(f'{n}.insert({e});'); read, lv = f'(*{n}.begin())', False
        elif k == 'key': top(f'static std::map<{T}, int> {n};'); put(f'{n}[{e}] = 1;'); read, lv = f'{n}.begin()->first', False
        elif k == 'atomic': self.top.insert(0, '#include <atomic>'); top(f'static std::atomic<{T}> {n};'); put(f'{n}.store({e});'); read, lv = f'{n}.load()', False
        elif k == 'untyped': top(f'static std::vector<void*> {n};'); put(f'{n}.push_back({e});'); read, lv = f'static_cast<{T}>({n}[0])', False
        self.type, self.read, self.lvalue = new, read, lv; return k
def program(seed):
    r = random.Random(seed); c = Chain(r); kinds = [c.step() for _ in range(r.choice([1, 2, 2, 3, 3, 4]))]
    race = r.random() < 0.7; field = r.choice(['long', 'int'])
    def text(work, truth):
        return (f'// Truth: {truth}/{truth}\n// {" ".join(kinds)}\n' + ''.join(f'#include <{i}>\n' for i in INC) + f'struct Task {{ {field} count = 0; pthread_t thread{{}}; }};\nstatic Task task;\nstatic int shared;\nstatic pthread_t spare;\n' + '\n'.join(c.top) +
                '\nstatic void* idle(void* argument) { return argument; }\nstatic void* writer(void*)\n{\n    Task* one = ' + c.read + ';\n    ' + work + '\n    shared += 1;\n    return nullptr;\n}\nint main()\n{\n    ' + '\n    '.join(c.put) +
                '\n    pthread_create(&spare, nullptr, idle, nullptr);\n    pthread_create(&task.thread, nullptr, writer, nullptr);\n    pthread_join(task.thread, nullptr);\n    pthread_join(spare, nullptr);\n    return shared;\n}\n')
    return kinds, race, text('one->thread = spare;', 1) if race else text('one->count = 1;', 0)
def main():
    first, last, out = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3]; V = [a.split('=') for a in sys.argv[4:]]; os.makedirs(out, exist_ok=True); extra = os.environ.get('ARGS', '').split()
    def look(seed):
        kinds, race, text = program(seed); f = f'{out}/{seed}.cpp'; open(f, 'w').write(text); got = {}
        for n, b in V:
            r = subprocess.run(['nice', '-n', '10', b, f, '--analyze', '--format=json', '--fail-on=none', '--compile-arg=-w', '--compile-arg=-std=c++20', *extra], capture_output=True, text=True)
            try: ds = json.loads(r.stdout)['diagnostics']
            except Exception: got[n] = None; continue
            got[n] = None if any(d['ruleId'].startswith('Compiler') for d in ds) else sum(d['ruleId'] == 'DataRaceGlobal' and 'shared' in json.dumps(d) for d in ds)
        return seed, kinds, race, got
    T = {n: collections.Counter() for n, _ in V}; last_name = V[-1][0]
    with ThreadPoolExecutor(int(os.environ.get('JOBS', '2'))) as pool:
        for seed, kinds, race, got in pool.map(look, range(first, last)):
            for n, g in got.items(): T[n]['broken' if g is None else 'missed' if race and not g else 'invented' if not race and g else 'right'] += 1
            g = got[last_name]
            if g is None: print('BROKEN', seed, *kinds, flush=True)
            elif race and not g: print('MISSED', seed, *kinds, {n: x for n, x in got.items()}, flush=True)
            elif not race and g: print('INVENTED', seed, *kinds, {n: x for n, x in got.items()}, flush=True)
            else: os.remove(f'{out}/{seed}.cpp')
    print(last - first, 'programs;', '; '.join(f'{n} {dict(c)}' for n, c in T.items()))
if __name__ == '__main__': main()
