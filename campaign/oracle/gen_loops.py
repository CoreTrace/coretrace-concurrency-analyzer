# Counted loops as -O0 IR: the counter's width, the conversions of its reads, raise and tests, the
# side its bound stands on, where it is raised and what resets it are drawn; the bound is a value the
# counter comes near, so that most loops end. usage: gen_loops.py SEED COUNT > file.ll
import random, sys
seed, count = int(sys.argv[1]), int(sys.argv[2]); R = random.Random(seed)
WIDTH = {'i8': 8, 'i16': 16, 'i32': 32, 'i64': 64}
PRED = ['slt', 'slt', 'sle', 'sgt', 'sge', 'ult', 'ult', 'ule', 'ugt', 'uge', 'eq', 'ne', 'ne']
def signed(v, ty):
    v &= (1 << WIDTH[ty]) - 1
    return v - (1 << WIDTH[ty]) if v >> (WIDTH[ty] - 1) else v
def step(op, v, ty, to):                       # the value a conversion gives, as signed(…, to)
    return signed(v & ((1 << WIDTH[ty]) - 1) if op == 'zext' else v, to)
class Loop:
    def __init__(self, name): self.name, self.n, self.blocks, self.order = name, 0, {}, []
    def tmp(self): self.n += 1; return f'%t{self.n}'
    def block(self, name): self.blocks[name] = []; self.order.append(name); return self.blocks[name]
    def way(self, ty, end=None):               # conversions from ty, to `end` when given
        ops, at = [], ty
        for _ in range(R.choice([0, 0, 1, 1, 2, 3])):
            to = R.choice([t for t in WIDTH if t != at])
            ops.append(('trunc' if WIDTH[to] < WIDTH[at] else R.choice(['zext', 'sext']), at, to)); at = to
        if end and at != end: ops.append(('trunc' if WIDTH[end] < WIDTH[at] else R.choice(['zext', 'sext']), at, end)); at = end
        return ops, at
    def through(self, out, v, ops):
        for op, a, b in ops:
            w = self.tmp(); out.append(f'  {w} = {op} {a} {v} to {b}'); v = w
        return v
    def emit(self):
        ty = R.choice(list(WIDTH)); before, wide = self.way(ty); after, _ = self.way(wide, ty)
        read, tested = self.way(ty); bysum, summed = self.way(wide)
        by = R.choice([1] * 8 + [2, 3, 5, 127, 128, 255, 256, 257, -1, -1, -2, 0])
        starts = [signed(R.choice([0, 0, 0, 1, -1, 2, 5, 126, 127, 128, 254, 255, 256, 257, 32767, 65535, 1 << 31, 1 << 63]), ty) for _ in range(2)]
        def raised(v):
            for op, a, b in before: v = step(op, v, a, b)
            s = signed(v + by, wide); w = s
            for op, a, b in after: w = step(op, w, a, b)
            return s, w
        shape = R.choice(['for', 'for', 'for', 'do', 'do', 'first', 'past', 'sum', 'sum', 'one', 'one_sum', 'middle'])
        ofsum = shape in ('sum', 'one_sum')
        v = s = starts[0]
        for _ in range(R.choice([0, 1, 1, 2, 2, 3, 4, 6]) + ofsum): s, v = raised(v)
        near, kind = (s, summed) if ofsum else (v, tested)
        for op, a, b in (bysum if ofsum else read): near = step(op, near, a, b)
        bound = signed(near + R.choice([0, 0, 0, 1, -1]), kind)
        pred, swap, slot = R.choice(PRED), R.random() < .3, R.random() < .3
        def raising(out):
            v = self.tmp(); out.append(f'  {v} = load {ty}, ptr %i'); v = self.through(out, v, before)
            s = self.tmp(); out.append(f'  {s} = add {wide} {v}, {signed(by, wide)}')
            out.append(f'  store {ty} {self.through(out, s, after)}, ptr %i'); return s
        def testing(out, stay, leave, s=None):
            if s is None:
                v = self.tmp(); out.append(f'  {v} = load {ty}, ptr %i')
                past = shape == 'past' or late
                if past: raising(out)
                v = self.through(out, v, read)
            else: v = self.through(out, s, bysum)
            m = str(bound)
            if slot: m = self.tmp(); out.append(f'  {m} = load {kind}, ptr %m')
            a, b = (m, v) if swap else (v, m); c = self.tmp()
            out.append(f'  {c} = icmp {pred} {kind} {a}, {b}')
            if R.random() < .5: out.append(f'  br i1 {c}, label %{stay}, label %{leave}')
            else: out.append(f'  br i1 {c}, label %{leave}, label %{stay}')
        late = shape == 'one' and R.random() < .5
        nested = R.random() < .4; where = R.choice(['round', 'round', 'before', 'maybe']) if nested else 'before'
        head = self.block('entry'); head += [f'  %i = alloca {ty}', '  %j = alloca i32', f'  %m = alloca {kind}', f'  store {kind} {bound}, ptr %m', '  store i32 0, ptr %j']
        if where != 'round' or R.random() < .2: head.append(f'  store {ty} {starts[1] if where == "maybe" else starts[0]}, ptr %i')
        end = 'after' if nested else 'end'
        start = {'for': 'cond', 'first': 'cond', 'past': 'cond', 'sum': 'cond', 'do': 'body', 'one': 'body', 'one_sum': 'body', 'middle': 'inc'}[shape]
        if nested:
            head.append('  br label %around'); r = self.block('around')
            v, c = self.tmp(), self.tmp(); r += [f'  {v} = load i32, ptr %j', f'  {c} = icmp slt i32 {v}, {R.choice([1, 2, 2, 3])}', f'  br i1 {c}, label %round, label %end']
            r = self.block('round')
            if where == 'round': r += [f'  store {ty} {starts[0]}, ptr %i', f'  br label %{start}']
            elif where == 'before': r.append(f'  br label %{start}')
            else:
                v, c = self.tmp(), self.tmp(); r += [f'  {v} = call i32 @input()', f'  {c} = icmp eq i32 {v}, 0', f'  br i1 {c}, label %again, label %{start}']
                r = self.block('again'); r += [f'  store {ty} {starts[0]}, ptr %i', f'  br label %{start}']
        else: head.append(f'  br label %{start}')
        use = '  call void @use()'
        def leaving(out, to):                   # a break at times
            if R.random() < .3:
                v, c = self.tmp(), self.tmp(); out += [f'  {v} = call i32 @input()', f'  {c} = icmp eq i32 {v}, 1', f'  br i1 {c}, label %{end}, label %{to}']
            else: out.append(f'  br label %{to}')
        if shape in ('one', 'one_sum'):
            b = self.block('body'); b.append(use)
            if shape == 'one_sum': testing(b, 'body', end, raising(b))
            else:
                if not late: raising(b)
                testing(b, 'body', end)
        else:
            c = self.block('cond'); R.random() < .2 and c.append(use)
            if shape == 'first': raising(c)
            testing(c, 'body', end, raising(c) if shape == 'sum' else None)
            b = self.block('body'); b.append(use); leaving(b, 'inc' if shape in ('for', 'do', 'middle') else 'cond')
            if shape in ('for', 'do', 'middle'):
                i = self.block('inc'); raising(i); i.append('  br label %cond')
        if nested:
            a = self.block('after'); v, s = self.tmp(), self.tmp()
            a += [f'  {v} = load i32, ptr %j', f'  {s} = add i32 {v}, 1', f'  store i32 {s}, ptr %j', '  br label %around']
        self.block('end').append('  ret void')
        return f'define void @{self.name}(i32 %a, i32 %b) {{\n' + '\n'.join(f'{n}:\n' + '\n'.join(self.blocks[n]) for n in self.order) + '\n}\n'
print('declare void @use()\ndeclare i32 @input()')
for k in range(count): print(Loop(f'f{k}').emit())
