# Part 3: the mutants of the last corrections, and those the previous campaigns left alive. On the clang build,
# Release.
. "$(dirname "$0")/env.sh"
step mutants-1 python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants $J reach frames g04 g05 g14 g15 s06 s07 s09 s10
echo done > $W/3.done
