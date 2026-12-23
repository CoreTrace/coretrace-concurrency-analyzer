# A driver beside the library as built: driver.py BUILD TREE SOURCE OUT
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import builder
build, tree, source, out = sys.argv[1:]
b = builder.Builder(build, tree)
print(b.link(out, [], b.driver(source, out + '.o')))
