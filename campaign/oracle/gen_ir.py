# Random functions as -O0 IR of arbitrary control flow. usage: gen_ir.py SEED COUNT > file.ll
# NARROW=1 gives the counters every width, converts their reads and raises, and moves the bounds.
import os, random, sys
NARROW = 'NARROW' in os.environ
WIDTH = {'i1': 1, 'i8': 8, 'i16': 16, 'i32': 32, 'i64': 64}
def signed(value, ty):
    value &= (1 << WIDTH[ty]) - 1
    return value - (1 << WIDTH[ty]) if value >> (WIDTH[ty] - 1) else value
seed, count = int(sys.argv[1]), int(sys.argv[2])
R = random.Random(seed)
PRED = ['slt', 'sle', 'sgt', 'sge', 'eq', 'ne', 'ult', 'ule', 'ugt', 'uge']
def dominators(succ):
    n = len(succ); pred = [[] for _ in range(n)]
    for a, ss in enumerate(succ):
        for b in ss: pred[b].append(a)
    dom = [set(range(n)) for _ in range(n)]; dom[0] = {0}
    changed = True
    while changed:
        changed = False
        for b in range(1, n):
            new = set.intersection(*(dom[p] for p in pred[b])) if pred[b] else set(range(n))
            new = new | {b}
            if new != dom[b]: dom[b] = new; changed = True
    return dom
class F:
    def __init__(self, name, callees):
        self.name, self.n, self.t = name, R.choice([3, 4, 5, 6, 7, 8]), 0
        self.counters = ['i', 'j', 'k'][:R.choice([1, 1, 2, 2, 3])]
        self.callees = callees
        self.types = {c: R.choice(['i8', 'i8', 'i16', 'i32', 'i32', 'i64']) if NARROW else 'i32' for c in self.counters}
        self.limits = []
        self.slots = []            # invariant locals: (name, type)
        self.lines = {}
    def tmp(self):
        self.t += 1; return f'%t{self.t}'
    def invariant(self, out):
        """an i32/i8/i1 value every evaluation of which gives the same in a run, or nearly"""
        kind = R.random()
        if kind < .25: return R.choice(['%a', '%b']), 'i32'
        name, ty = R.choice(self.slots)
        read = ty
        if ty == 'i32' and R.random() < .2: read = R.choice(['i8', 'i16'])
        v = self.tmp(); out.append(f'  {v} = load {read}, ptr %{name}, align 1'); return v, read
    def converted(self, out, v, ty):
        width = {'i1': 1, 'i8': 8, 'i16': 16, 'i32': 32, 'i64': 64}
        for _ in range(R.choice([0, 0, 1, 1, 2, 3])):
            to = R.choice([t for t in width if t != ty and t != 'i1'])
            op = 'trunc' if width[to] < width[ty] else R.choice(['sext', 'zext'])
            w = self.tmp(); out.append(f'  {w} = {op} {ty} {v} to {to}'); v, ty = w, to
        return v, ty
    def cast(self, out, v, ty, to):
        if ty == to: return v
        op = 'trunc' if WIDTH[to] < WIDTH[ty] else R.choice(['sext', 'zext'])
        w = self.tmp(); out.append(f'  {w} = {op} {ty} {v} to {to}'); return w
    def raised(self, out, i, by):
        """one step of counter i, through conversions at times: the sum, its type, the value stored"""
        ty = self.types[i]
        v = self.tmp(); out.append(f'  {v} = load {ty}, ptr %{i}')
        wide = R.choice([ty, ty, 'i32', 'i64', 'i8'])
        x = self.cast(out, v, ty, wide)
        s = self.tmp(); out.append(f'  {s} = add {wide} {x}, {signed(by, wide)}')
        back = self.cast(out, s, wide, ty)
        out.append(f'  store {ty} {back}, ptr %{i}')
        return (s, wide) if R.random() < .5 else (back, ty)
    def counted(self, out, c):
        """a comparison of a counter, or of the sum its step stores, with a bound on either side"""
        i = R.choice(self.counters)
        if self.free[i] and R.random() < .35:
            self.free[i] = False
            v, ty = self.raised(out, i, R.choice([1, 1, 1, 2, 3, 255]))
        else:
            ty = self.types[i]; v = self.tmp(); out.append(f'  {v} = load {ty}, ptr %{i}')
        v, ty = self.converted(out, v, ty)
        if self.limits and R.random() < .4:
            m, mt = R.choice(self.limits)
            b = self.tmp(); out.append(f'  {b} = load {mt}, ptr %{m}'); b = self.cast(out, b, mt, ty)
        else: b = str(signed(R.choice([0, 1, 1, 2, 2, 3, 3, 4, 254, 255, 256, 257, -1]), ty))
        x, y = (v, b) if R.random() < .7 else (b, v)
        out.append(f'  {c} = icmp {R.choice(PRED)} {ty} {x}, {y}')
        return c
    def condition(self, out, block):
        kind = R.random()
        c = self.tmp()
        if NARROW and kind < .55: return self.counted(out, c)
        if kind < .55:
            i = R.choice(self.counters)
            if R.random() < .1 and self.reads:
                v = R.choice(self.reads)[1]
            else:
                v = self.tmp(); out.append(f'  {v} = load i32, ptr %{i}')
            if R.random() < .15 and self.fixed_bounds: bound = R.choice(self.fixed_bounds)
            else: bound = str(R.choice([0, 1, 1, 2, 2, 3, 3, 4]))
            if R.random() < .15:
                lim, ty = self.invariant(out)
                bound = lim if ty == 'i32' else bound
            out.append(f'  {c} = icmp {R.choice(PRED[:6] + PRED[:3])} i32 {v}, {bound}')
        elif kind < .92:
            if self.pool and R.random() < .6:
                # a condition seen before, with other conversions at times
                (what, chain, pred, const) = R.choice(self.pool)
            else:
                what = R.choice(['%a', '%b'] + [s for s in self.slots])
                chain = R.randrange(1 << 30)
                pred, const = R.choice(PRED), R.choice([0, 1, 2, 3, 127, 128, 255, 256])
                self.pool.append((what, chain, pred, const))
            if R.random() < .4: chain = R.randrange(1 << 30)
            if isinstance(what, tuple):
                ty = what[1]
                r2 = random.Random(chain ^ 77)
                read = r2.choice(['i8', 'i16']) if ty == 'i32' and r2.random() < .2 else ty
                v = self.tmp(); out.append(f'  {v} = load {read}, ptr %{what[0]}, align 1'); ty = read
            else: v, ty = what, 'i32'
            global R_saved
            keep = R.getstate(); R.seed(chain)
            v, ty = self.converted(out, v, ty)
            R.setstate(keep)
            if ty == 'i1': return v
            width = int(ty[1:]); const &= (1 << width) - 1
            if const >= 1 << (width - 1): const -= 1 << width
            out.append(f'  {c} = icmp {pred} {ty} {v}, {const}')
        else:
            v = self.tmp(); out.append(f'  {v} = call i32 @input()')
            out.append(f'  {c} = icmp slt i32 {v}, {R.choice([1, 2, 3])}')
        return c
    def emit(self):
        n = self.n
        succ = []
        for b in range(n):
            kind = R.random()
            if b == n - 1 or kind < .05: succ.append([])
            elif kind < .35: succ.append([R.randrange(1, n)])
            else:
                # forward more often, so that runs end
                pick = lambda: R.randrange(b + 1, n) if R.random() < .6 else R.randrange(1, n)
                succ.append([pick(), pick()])
        if n > 1 and not succ[0]: succ[0] = [1]
        dom = dominators(succ)
        self.pool, self.reads, self.fixed_bounds = [], [], []
        head = ['  %a.addr = alloca i32', '  store i32 %a, ptr %a.addr']
        for c in self.counters: head.append(f'  %{c} = alloca {self.types[c]}')
        self.slots = [('a.addr', 'i32')]
        for s in range(R.choice([1, 2, 3])):
            ty = R.choice(['i32', 'i8', 'i16'])
            head.append(f'  %s{s} = alloca {ty}')
            v = self.tmp(); head.append(f'  {v} = add i32 {R.choice(["%a", "%b"])}, {R.choice([0, 1, 127, 255, 256])}')
            if ty != 'i32':
                w = self.tmp(); head.append(f'  {w} = trunc i32 {v} to {ty}'); v = w
            head.append(f'  store {ty} {v}, ptr %s{s}'); self.slots.append((f's{s}', ty))
        for c in self.counters: head.append(f'  store {self.types[c]} {signed(R.choice([0, 0, 0, 1, -1, 2] + [254, 255, 256, 127] * NARROW), self.types[c])}, ptr %{c}')
        self.free = {c: True for c in self.counters}
        for m in range(R.choice([1, 2]) if NARROW else 0):
            ty = R.choice(['i8', 'i16', 'i32', 'i64']); self.limits.append((f'm{m}', ty))
            head += [f'  %m{m} = alloca {ty}', f'  store {ty} {signed(R.choice([1, 1, 2, 2, 3, 255, 256, 257]), ty)}, ptr %m{m}']
        body = {}
        order = sorted(range(n), key=lambda b: len(dom[b]))
        steps = {c: 0 for c in self.counters}
        stale = {}
        for b in order:
            out = []
            for _ in range(R.choice([0, 1, 1, 2, 2, 3])):
                kind = R.random(); c = R.choice(self.counters)
                if NARROW and kind < .4:
                    if self.free[c] or R.random() < .08:
                        self.free[c] = False; self.raised(out, c, R.choice([1, 1, 1, 2, 3, 255, 256]))
                elif kind < .4 and (steps[c] == 0 or R.random() < .08):
                    if R.random() < .12 and [x for x in stale if x[1] == c and x[0] in dom[b]]:
                        v = stale[R.choice([x for x in stale if x[1] == c and x[0] in dom[b]])]
                    else:
                        v = self.tmp(); out.append(f'  {v} = load i32, ptr %{c}')
                    w = self.tmp(); out.append(f'  {w} = add nsw i32 {v}, {R.choice([1, 1, 1, 2, 3])}')
                    out.append(f'  store i32 {w}, ptr %{c}'); steps[c] += 1
                elif kind < .5: out.append(f'  store {self.types[c]} {R.choice([0, 0, 1, 2])}, ptr %{c}')
                elif kind < .6:
                    v = self.tmp(); out.append(f'  {v} = load {self.types[c]}, ptr %{c}'); stale[b, c] = v
                elif kind < .7 and self.callees:
                    g = R.choice(self.callees)
                    x = str(R.choice([0, 1, 2, 3, 255, 256])) if R.random() < .7 else R.choice(['%a', '%b'])
                    y = str(R.choice([0, 1, 2, 3])) if R.random() < .7 else R.choice(['%a', '%b'])
                    out.append(f'  call void @{g}(i32 {x}, i32 {y})')
                else: out.append('  call void @use()')
            if not succ[b]: out.append('  ret void')
            elif len(succ[b]) == 1: out.append(f'  br label %b{succ[b][0]}')
            else:
                c = self.condition(out, b)
                out.append(f'  br i1 {c}, label %b{succ[b][0]}, label %b{succ[b][1]}')
            body[b] = out
        text = [f'define internal void @{self.name}(i32 %a, i32 %b) {{' if self.name[0] == 'g' else
                f'define void @{self.name}(i32 %a, i32 %b) {{', 'entry:'] + head + ['  br label %b0']
        for b in range(n): text += [f'b{b}:'] + body[b]
        return '\n'.join(text + ['}'])
print('target datalayout = "e-m:o-i64:64-i128:128-n32:64-S128"\ndeclare void @use()\ndeclare i32 @input()')
for x in range(count):
    g = f'g{x}' if R.random() < .4 else None
    if g: print(F(g, []).emit())
    print(F(f'f{x}', [g] if g else []).emit())
