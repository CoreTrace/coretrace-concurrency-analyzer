# Part 3: the mutants of the code changed since the previous check. On the clang build,
# Release.
. "$(dirname "$0")/env.sh"
step mutants-1 python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants $J v w r25 r26 r14 r19
echo done > $W/3.done
