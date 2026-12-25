# The oracle around the run counts of an earlier commit, whose tree is OLD. usage: old_oracle.py BUILD TREE OLD ORACLE_SOURCE OUT
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import builder
build, tree, old, source, out = sys.argv[1:]
b = builder.Builder(build, tree); headers = os.path.abspath(old) + '/src'
obj = b.library('src/internal/analysis/ir_utils.cpp', f'{old}/src/internal/analysis/ir_utils.cpp', out + '-ir_utils.o', headers)
print(b.link(out, [obj], b.driver(source, out + '.o', headers)))
