# The programs of ordinary.py as C++ writes them: std::mutex, std::condition_variable, guards, new; the handles
# stay pthread_t. Every alert is false. usage: ordinary_cxx.py FIRST LAST OUT NAME=BINARY... (FLOWS=1 as there)
import json, os, random, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
here = os.path.dirname(os.path.abspath(__file__)); args = sys.argv[1:]; sys.argv = ['ordinary.py', '1', '0', '/tmp/none-ordinary', 'x=y']
src = open(here + '/ordinary.py').read(); exec(src[:src.index("if __name__ == '__main__'")] if "if __name__ == '__main__'" in src else src[:src.index('\nfirst')])
def cxx(seed):
    ax, t = program(seed)[:2] if isinstance(program(seed), tuple) else ({}, program(seed)); r = random.Random(seed * 7 + 1)
    t = '\n'.join(t) if isinstance(t, list) else t
    t = t.replace('#include <pthread.h>', '#include <condition_variable>\n#include <mutex>\n#include <pthread.h>')
    t = re.sub(r'static pthread_mutex_t (\w+) = PTHREAD_MUTEX_INITIALIZER;', r'static std::mutex \1;', t)
    t = re.sub(r'\bpthread_mutex_t\b', 'std::mutex', t); t = re.sub(r'\bpthread_cond_t\b', 'std::condition_variable', t)
    t = re.sub(r'([ \t]*)pthread_mutex_lock\(&([\w.>\-\[\]]+)\);\n([ \t]*while \(![^\n]*\n)[ \t]*pthread_cond_wait\(&([\w.>\-\[\]]+), &[\w.>\-\[\]]+\);\n[ \t]*pthread_mutex_unlock\(&[\w.>\-\[\]]+\);', r'\1{\n\1std::unique_lock<std::mutex> held(\2);\n\3\1    \4.wait(held);\n\1}', t)
    if r.random() < 0.5: t = re.sub(r'([ \t]*)pthread_mutex_lock\(&([\w.>\-\[\]]+)\);\n((?:(?!pthread_mutex)[^\n]*\n)*?)[ \t]*pthread_mutex_unlock\(&\2\);', r'\1{\n\1std::lock_guard<std::mutex> held(\2);\n\3\1}', t)
    t = re.sub(r'pthread_mutex_lock\(&([\w.>\-\[\]]+)\);', r'\1.lock();', t); t = re.sub(r'pthread_mutex_unlock\(&([\w.>\-\[\]]+)\);', r'\1.unlock();', t)
    t = re.sub(r'[ \t]*pthread_(mutex|cond)_(init|destroy)\([^;]*;\n', '', t); t = re.sub(r'pthread_cond_signal\(&([\w.>\-\[\]]+)\);', r'\1.notify_one();', t)
    t = re.sub(r'[ \t]*memset\([^;]*;\n', '', t); t = re.sub(r'(struct Task\* \w+ = )argument;', r'\1static_cast<struct Task*>(argument);', t)
    t = re.sub(r'malloc\(sizeof \*?\(?\w+\)?\)', 'new Task()', t); t = re.sub(r'\bfree\((\w+)\);', r'delete \1;', t)
    # Texts as strings, two times out of three.
    if r.random() < 0.66:
        P = r'([\w.>\-\[\]]*?)'
        t = t.replace('#include <stdio.h>', '#include <stdio.h>\n#include <string>').replace('char text[16];', 'std::string text;').replace('const char* name;', 'std::string name;')
        t = re.sub(r'strcpy\(' + P + r'text, ("[^"]*")\);', r'\1text = \2;', t); t = re.sub(r'snprintf\(' + P + r'text, sizeof [^,]*, "%d", (\w+)\);', r'\1text = std::to_string(\2);', t)
        t = re.sub(r'strlen\(' + P + r'text\)', r'\1text.size()', t); t = re.sub(r'printf\("%s\\n", ' + P + r'text\)', r'printf("%s\\n", \1text.c_str())', t); t = re.sub(r'printf\("%s\\n", ' + P + r'name\)', r'printf("%s\\n", \1name.c_str())', t)
    return ax, t
# What threads do with the C++ library, on objects of their own: in four programs out of five, one or two of these.
LIB = ['std::cout << "done " << 1 << std::endl;', 'std::vector<int> some{3, 1, 2}; std::sort(some.begin(), some.end()); std::cout << some.front() << "\\n";', 'std::map<std::string, int> seen; seen["a"] += 1; std::cout << seen.size() << "\\n";',
       'std::ostringstream line; line << 1 << "a"; std::cout << line.str() << "\\n";', 'const auto box = std::make_unique<int>(3); *box += 1;', 'const std::function<int(int)> step = [](int one) { return one + 1; }; static_cast<void>(step(1));',
       'std::string word = "a"; word += "b"; word.append(3, word[0]); std::cout << word.substr(1) << "\\n";', 'const auto both = std::make_shared<std::pair<int, std::string>>(1, "a"); std::cout << both->second << "\\n";', 'std::this_thread::sleep_for(std::chrono::milliseconds(1));',
       'std::unordered_map<int, int> table; table.emplace(1, 2); for (const auto& [key, value] : table) std::cout << key + value << "\\n";', 'std::queue<int> jobs; jobs.push(1); while (!jobs.empty()) jobs.pop();']
plain = cxx
def cxx(seed):
    ax, t = plain(seed); r = random.Random(seed * 11 + 5)
    if os.environ.get('LIBRARY', '1') == '0' or r.random() < 0.2: return ax, t
    said = ' '.join('{ ' + one + ' }' for one in r.sample(LIB, r.choice((1, 1, 2))))
    if r.random() < 0.5: t = re.sub(r'printf\("%[sd]\\n", ([^;]+)\);', r'std::cout << \1 << "\\n";', t)
    # Before the last return of each thread's function.
    parts = re.split(r'(?m)^((?:static )?void\* ?\w+\(void\* \w+\)\n\{\n)', t); done = parts[0]
    for head, body in zip(parts[1::2], parts[2::2]):
        end = body.index('\n}\n'); at = body.rfind('    return ', 0, end); done += head + (body[:at] + '    ' + said + '\n' + body[at:] if at >= 0 else body)
    return ax, ''.join(f'#include <{i}>\n' for i in ('algorithm', 'chrono', 'functional', 'iostream', 'map', 'memory', 'queue', 'sstream', 'string', 'thread', 'unordered_map', 'utility', 'vector')) + done
first, last, out = int(args[0]), int(args[1]), args[2]; B = dict(a.split('=') for a in args[3:]); os.makedirs(out, exist_ok=True); names = list(B)
def alerts(b, f):
    p = subprocess.run(['nice', '-n', '10', b, f, '--analyze', '--format=json', '--fail-on=none', '--compile-arg=-std=c++20', '--compile-arg=-w'] + ['--compile-arg=' + a for a in os.environ.get('EXTRA', '').split()], capture_output=True, text=True, timeout=60)
    ds = json.loads(p.stdout)['diagnostics']
    def at(l): l = l.get('location', l); return f"{l.get('function')}:{l.get('startLine') or l.get('line')}"
    if any(d['ruleId'].startswith('Compiler') for d in ds): return None
    return {d['ruleId'][:9] + '@' + '~'.join(sorted([at(d['location'])] + [at(x) for x in d.get('relatedLocations', [])])) for d in ds}
def one(seed):
    ax, t = cxx(seed); f = f'{out}/{seed}.cpp'; open(f, 'w').write(t); return seed, ax, {n: alerts(b, f) for n, b in B.items()}
count = {n: 0 for n in names}; new = elsewhere = fewer = broken = 0
with ThreadPoolExecutor(int(os.environ.get("JOBS", "2"))) as pool:
    for seed, ax, got in pool.map(one, range(first, last)):
        if any(v is None for v in got.values()): broken += 1; print('BROKEN', seed, flush=True); continue
        for n in names: count[n] += bool(got[n])
        a, z = got[names[0]], got[names[-1]]
        if z - a: new += not a; elsewhere += 1; print('NEW' if not a else 'ELSEWHERE', seed, ' '.join(sorted(z - a))[:300], '|', ax, flush=True)
        elif a - z: fewer += 1
print(last - first, 'programs;', broken, 'do not compile; with a false alert:', count, ';', names[-1], 'has one', names[0], 'has not on', elsewhere, ',', new, 'without any on', names[0], '; only fewer on', fewer)
