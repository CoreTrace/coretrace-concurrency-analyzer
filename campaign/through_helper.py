# usage: through_helper.py OUT FILE...: writes each C program with the body of main moved into a static
# function main calls once. The program does the same, so every alert must stay, line for line.
import os, re, sys
out, files = sys.argv[1], sys.argv[2:]
os.makedirs(out, exist_ok=True); done = 0
for f in files:
    s = open(f).read()
    m = re.search(r'^int main\(([^)]*)\)\s*$', s, re.M) or re.search(r'^int main\(([^)]*)\)\s*\{', s, re.M)
    if not m or f.endswith('.cpp'): continue
    params = m.group(1).strip()
    names = [] if params in ('', 'void') else [re.search(r'(\w+)(\[\])?$', p.strip()).group(1) for p in params.split(',')]
    body = s[:m.start()] + 'static int serve(' + s[m.start() + len('int main('):]
    # main falls off its end with 0; a function that is not main has to say so.
    if not re.search(r'return\b[^;]*;\s*}\s*$', body): body = re.sub(r'}\s*$', '    return 0; }\n', body)
    body = body.rstrip('\n') + f"\nint main({params})\n{{\n    return serve({', '.join(names)});\n}}\n"
    open(os.path.join(out, os.path.basename(f)), 'w').write(body); done += 1
print(done, 'programs written to', out)
