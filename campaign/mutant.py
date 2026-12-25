# One mutant as programs: mutant.py BUILD TREE OUT NAME [analyzer|unit|SOURCE.cpp]...
# writes OUT/NAME/{analyzer,unit,<source's stem>}.
import os, pathlib, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import builder, importlib
mutants = importlib.import_module(os.environ.get('MUTANTS', 'mutants'))
build, tree, out, name, *wanted = sys.argv[1:]
b = builder.Builder(build, tree)
_, rel, old, new = next(m for entries in mutants.LISTS.values() for m in entries if m[0].startswith(name))
here = pathlib.Path(out) / name; here.mkdir(parents=True, exist_ok=True)
text = (pathlib.Path(tree) / rel).read_text(); assert text.count(old) == 1
(here / 'copy.cpp').write_text(text.replace(old, new))
obj = b.library(rel, here / 'copy.cpp', here / 'copy.o')
for each in wanted:
    if each == 'analyzer': print(b.link(here / 'analyzer', [obj]))
    elif each == 'unit': print(b.link(here / 'unit', [obj], ''))
    else:
        stem = pathlib.Path(each).stem
        print(b.link(here / stem, [obj], b.driver(each, here / (stem + '.o'))))
