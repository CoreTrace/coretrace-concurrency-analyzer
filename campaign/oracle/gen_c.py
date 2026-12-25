# Random C functions with counted loops, breaks, gotos, resets, conversions and calls of constants.
# usage: gen_c.py SEED COUNT > file.c; HOT=1 tests the same few values, converted, before breaks;
# NARROW=1 gives the counters every width, converts their reads and raises, and moves the bounds;
# WAYS=1 leaves loops on flags and on several conditions, and bounds them by statics.
import os, random, sys
HOT = 'HOT' in os.environ
NARROW = 'NARROW' in os.environ
WAYS = 'WAYS' in os.environ
seed, count = int(sys.argv[1]), int(sys.argv[2])
R = random.Random(seed)
TYPES = ['int', 'int', 'int', 'unsigned char', 'signed char', '_Bool', 'short', 'long', 'unsigned']
class F:
    def __init__(self, name, callee):
        self.name, self.callee = name, callee
        self.params = [(R.choice(TYPES) if name[0] == 'g' else 'int', v) for v in 'ab']
        self.counters = ['i', 'j', 'k', 'l'][:R.choice([1, 2, 2, 3, 3, 4])]
        self.fixed = [v for _, v in self.params]
        self.decl = []
        for x in range(R.choice([0, 1, 2, 2, 3])):
            v, src = f'n{x}', R.choice(['a', 'b'])
            ty = R.choice(TYPES)
            e = R.choice([src, f'{src} + {R.choice([1, 127, 255, 256])}', f'({R.choice(TYPES)}){src}',
                          f'{src} > {R.choice([0, 1, 2, 255])}'])
            if R.random() < .12:
                self.decl.append(f'union {{ int all; unsigned char low; unsigned short half; }} {v}; {v}.all = {src} + {R.choice([0, 1, 255])};')
                self.fixed += [f'{v}.all', f'{v}.low', f'{v}.half']
            else:
                self.decl.append(f'{ty} {v} = ({ty})({e});'); self.fixed.append(v)
        self.types = {c: R.choice(['int', 'unsigned char', 'signed char', 'short', 'unsigned short', 'unsigned', 'long']) if NARROW else 'int' for c in self.counters}
        self.limits = []
        if NARROW:
            for x in range(R.choice([1, 2])):
                self.decl.append(f'{R.choice(TYPES)} m{x} = {R.choice([1, 1, 2, 2, 3, 256, 257, -1])};'); self.limits.append(f'm{x}')
        self.statics = []
        if WAYS:
            for x in range(R.choice([0, 1, 1, 2])):
                ty = R.choice(TYPES)
                self.decl.append(f'static {ty} s{x} = {R.choice([0, 1, 1, 2, 2, 3])};'); self.statics.append(f's{x}')
                if R.random() < .1: self.decl.append(f'void* p{x} = &s{x}; *({R.choice([ty, "unsigned char"])}*)p{x} = {R.choice([0, 1, 3])};')
        self.pool = []
        self.labels, self.used, self.placed = 0, [], []
        self.depth, self.size = 0, 0
    def value(self):
        v = R.choice(self.fixed)
        for _ in range(R.choice([0, 0, 0, 1, 1, 2])): v = f'({R.choice(TYPES)}){v}'
        return v
    def atom(self):
        k = R.random()
        if k < (.93 if HOT else .62):
            if self.pool and R.random() < (.9 if HOT else .65):
                op, c, base = R.choice(self.pool)
                v = base
                for _ in range(R.choice([0, 1, 1, 2] if HOT else [0, 0, 0, 1, 1, 2])): v = f'({R.choice(TYPES)}){v}'
            else:
                base = R.choice(self.fixed); v = base
                op, c = R.choice(['>', '<', '>=', '<=', '==', '!=']), R.choice([0, 0, 1, 1, 2, 3, 127, 128, 255, 256])
                self.pool.append((op, c, base))
                for _ in range(R.choice([0, 0, 1])): v = f'({R.choice(TYPES)}){v}'
            return R.choice([f'{v} {op} {c}'] * 5 + [v, f'!{v}'])
        if k < .74: return f'{R.choice(self.counters)} {R.choice(["<", ">", "==", "!=", ">="])} {R.choice([0, 1, 2, 3])}'
        if k < .84: return f'seen == {R.choice(["a", "1", "2"])}'
        return f'input() < {R.choice([1, 2, 3])}'
    def cond(self):
        k = R.random()
        if k < .8: return self.atom()
        return f'{self.atom()} {R.choice(["&&", "||"])} {self.atom()}'
    def bound(self):
        if self.statics and R.random() < .4: return R.choice(self.statics)
        if NARROW and R.random() < .5:
            return R.choice(['1ul', '2ul', '1u', '2l', '255', '256', '257', '-1', '-127', '0ul'] + self.limits * 4 + [f'({R.choice(TYPES)}){v}' for v in self.limits])
        return R.choice(['1', '1', '2', '2', '3', '0']) if R.random() < .8 else R.choice([v for v in self.fixed])
    def step(self, c):
        if NARROW and R.random() < .25:
            return R.choice([f'{c} += {R.choice([255, 256, 257, 128, 3, 65535])}', f'{c} = ({R.choice(TYPES)}){c} + {R.choice([1, 1, 2, 255])}',
                             f'{c} = ({R.choice(TYPES)})({c} + 1)'])
        return R.choice([f'++{c}', f'{c} = {c} + 1', f'{c} += 1', f'{c} += 2', f'{c}++'])
    def test(self, c, op):
        """what keeps a loop going: the comparison of its counter, among others at times"""
        t = self.alone(c, op)
        if not WAYS or R.random() < .4: return t
        o = self.atom
        return R.choice([lambda: f'{t} && {o()}', lambda: f'{t} && {o()}', lambda: f'{t} && use()', lambda: f'{o()} && {t}', lambda: f'use() && {t}',
                         lambda: f'{t} && {o()} && {o()}', lambda: f'{o()} && {t} && {o()}', lambda: f'{t} && ({o()} || {o()})', lambda: f'({t} && {o()}) || {o()}',
                         lambda: f'({t} || {o()}) && {o()}', lambda: f'{t} || {o()}', lambda: f'!(!({t}) || {o()})', lambda: f'!!({t})', lambda: f'({t} && {o()}) && {o()}',
                         lambda: f'{t} && ({o()} && {o()})', lambda: f'({t} ? {o()} : 0)'])()
    def flag(self, c, loops, room):
        """a loop left on a flag its body sets"""
        inner = self.block(loops + [c], room)
        v = R.choice([c, c, c, f'({R.choice(TYPES)}){c}']); on = R.choice([1, 1, 1, 2, 3, 256])
        first, stay, sets = R.choice([(0, f'!{v}', on), (0, f'!{v}', on), (1, v, 0), (1, v, 0), (on, v, 0), (0, f'{v} != {on}', on), (0, f'{v} == 0', on), (1, f'!!{v}', 0), (0, f'!{v}', 0)])
        if R.random() < .4: stay += R.choice([' && ', ' && ', ' || ']) + self.atom()
        elif R.random() < .1: stay = f'{self.atom()} && {stay}'
        start = R.choice([f'{c} = {first}; ', f'{c} = {first}; ', ''])
        k = R.random()
        if k < .3: return f'{start}while ({stay}) {{ {inner} {c} = {sets}; }}'
        if k < .5: return f'{start}while ({stay}) {{ {c} = {sets}; {inner} }}'
        if k < .7: return f'for ({start.rstrip("; ") if start else ""}; {stay}; {c} = {sets}) {{ {inner} }}'
        if k < .9: return f'{start}do {{ {R.choice([f"{inner} {c} = {sets};", f"{c} = {sets}; {inner}"])} }} while ({stay});'
        return f'{start}while ({stay}) {{ {inner} if ({self.atom()}) {c} = {sets}; }}'
    def alone(self, c, op):
        """the comparison of a counter staying in its loop"""
        if not NARROW: return f'{c} {op} {self.bound()}'
        v = c
        for _ in range(R.choice([0, 0, 1, 1, 2])): v = f'({R.choice(TYPES)}){v}'
        flip = {'<': '>', '<=': '>=', '!=': '!=', '>': '<', '>=': '<=', '==': '=='}
        return f'{self.bound()} {flip[op]} {v}' if R.random() < .3 else f'{v} {op} {self.bound()}'
    def block(self, loops, room):
        return ' '.join(self.stmt(loops, room - 1) for _ in range(R.choice([1, 1, 2, 2, 3])))
    def stmt(self, loops, room):
        self.size += 1
        k = R.random()
        if HOT and loops and R.random() < .3: return f'if ({self.cond()}) {R.choice(["break", "continue"])};'
        if HOT and loops and R.random() < .1: return f'if ({self.cond()}) {{ if ({self.cond()}) continue; break; }}'
        if room <= 0 or self.size > 26: k = k * .3
        if k < .17: return R.choice(['use();', 'seen += use();'])
        if k < .20 and self.callee:
            args = ', '.join(str(R.choice([0, 1, 2, 3, 255, 256])) if R.random() < .75 else R.choice(self.fixed) for _ in 'ab')
            return f'{self.callee}({args});'
        if k < .215: return f'{R.choice(self.counters)} = {R.choice([0, 0, 0, 1, 2] if not NARROW else [0, 0, 0, 1, 2, 255, 256])};'
        if k < .225: return f'{self.step(R.choice(self.counters))};'
        if k < .275 and loops: return f'if ({self.cond()}) {R.choice(["break", "continue", "break"])};'
        if k < .285: return f'if ({self.cond()}) return;'
        if k < .32:
            if R.random() < .5 or not self.placed:
                l = f'L{self.labels}'; self.labels += 1
                self.used.append(l); return f'if ({self.cond()}) goto {l};'
            return f'if ({self.cond()}) goto {R.choice(self.placed)};'
        if k < .37:
            if self.used:
                l = self.used.pop(R.randrange(len(self.used)))
                while l in self.used: self.used.remove(l)
            else: l = f'L{self.labels}'; self.labels += 1
            self.placed.append(l); return f'{l}: ;'
        if k < .52:
            s = f'if ({self.cond()}) {{ {self.block(loops, room)} }}'
            if R.random() < .45: s += f' else {{ {self.block(loops, room)} }}'
            return s
        if k < .55:
            cases = ' '.join(f'case {c}: {self.stmt(loops, room - 1)} {R.choice(["break;", ""])}' for c in (0, 1))
            return f'switch ({self.value()}) {{ {cases} default: {self.stmt(loops, room - 1)} }}'
        free = [c for c in self.counters if c not in loops] or self.counters
        c = R.choice(free) if R.random() < .93 else R.choice(self.counters)
        if WAYS and R.random() < .35: return self.flag(c, loops, room)
        if WAYS and self.statics and R.random() < .03: return f'{R.choice(self.statics)} = {R.choice([0, 1, 3])};'
        op = R.choice(['<', '<', '<', '<', '<=', '!='])
        inner = self.block(loops + [c], room)
        k = R.random()
        if k < .5:
            init = R.choice([f'{c} = 0', f'{c} = 0', f'{c} = 1', '', ''])
            return f'for ({init}; {self.test(c, op)}; {self.step(c)}) {{ {inner} }}'
        if k < .7:
            body = R.choice([f'{inner} {self.step(c)};', f'{self.step(c)}; {inner}'])
            return R.choice([f'{c} = 0; ', '', f'{c} = 0; ']) + f'while ({self.test(c, op)}) {{ {body} }}'
        if k < .85:
            return R.choice([f'{c} = 0; ', '']) + f'do {{ {inner} {self.step(c)}; }} while ({self.test(c, op)});'
        if k < .92:
            return R.choice([f'{c} = 0; ', '']) + f'do {{ {inner} }} while ({self.test(R.choice(['++' + c, '++' + c, f'({c} += 1)', f'({c} += 2)', c + '++']) if NARROW else '++' + c, op)});'
        if k < .97:
            return R.choice([f'{c} = 0; ', '']) + f'while ({self.cond()} && {self.test(c, op)}) {{ {inner} {self.step(c)}; }}'
        if NARROW and R.random() < .6: return f'for (;;) {{ {inner} if ({self.test("++" + c, R.choice([">=", ">", "=="]))}) break; }}'
        return f'for (;;) {{ if ({self.test(c, R.choice([">=", ">", "=="]))}) break; {inner} {self.step(c)}; }}'
    def emit(self):
        body = [self.stmt([], 4) for _ in range(R.choice([1, 1, 2, 2, 3]))]
        body += [f'{l}: ;' for l in dict.fromkeys(self.used)]
        head = ' '.join([f'{self.types[c]} {c} = {R.choice([0, 0, 0, 0, 1] if not NARROW else [0, 0, 0, 0, 1, 254, 255, 256, 257, 126, 127, -1])};' for c in self.counters] + ['int seen = 0;'] + self.decl)
        ps = ', '.join(f'{t} {v}' for t, v in self.params)
        return f'{"static " if self.name[0] == "g" else ""}void {self.name}({ps}) {{ {head} {" ".join(body)} (void)seen; }}'
print('int use(void); int input(void);')
for x in range(count):
    g = f'g{x}' if R.random() < .45 else None
    if g: print(F(g, None).emit())
    print(F(f'f{x}', g).emit())
