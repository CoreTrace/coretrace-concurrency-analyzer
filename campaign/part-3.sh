# Part 3: the mutants of the code changed since the previous check. On the clang build,
# Release.
. "$(dirname "$0")/env.sh"
step mutants-1 python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants $J v
echo done > $W/3.done
