# Part 5: the add-on's mutants of the analyzer, which the previous campaign could not build.
. "$(dirname "$0")/env.sh"
export MUTANTS=mutants_addon
step addon-mutants python3 $C/run_mutants.py $W/build-addon-clang $W/addon 8ffb463 $W/mutants-addon $J $(python3 - <<PY
import sys; sys.path.insert(0, '$C'); import mutants_addon as m
print(*[e[0] for e in m.LISTS['addon'] if 'task_concurrency' in e[1]])
PY
)
echo done > $W/5.done
