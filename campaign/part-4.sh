# Part 4: the mutants of the counter and of the runs.
. "$(dirname "$0")/env.sh"
step mutants-2 python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants $J counter runs
echo done > $W/4.done
