# A library source replaced by FILE, as programs: variant.py BUILD TREE OUT REL FILE [analyzer|unit|SOURCE.cpp]...
import os, pathlib, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import builder
build, tree, out, rel, source, *wanted = sys.argv[1:]
b = builder.Builder(build, tree); here = pathlib.Path(out); here.mkdir(parents=True, exist_ok=True)
obj = b.library(rel, source, here / 'copy.o')
for each in wanted:
    if each == 'analyzer': print(b.link(here / 'analyzer', [obj]))
    elif each == 'unit': print(b.link(here / 'unit', [obj], ''))
    else:
        stem = pathlib.Path(each).stem
        print(b.link(here / stem, [obj], b.driver(each, here / (stem + '.o'))))
