# Part 7: the add-on's own mutants, and those of the base whose text it changes.
. "$(dirname "$0")/env.sh"
export MUTANTS=mutants_addon
step addon-mutants python3 $C/run_mutants.py $W/build-addon-clang $W/addon 8ffb463 $W/mutants-addon $J addon k17 k18 c04 c13 c17 c20 c22 c24 c25 b12 b13 b14 b24 b25
echo done > $W/7.done
