# Part 2: the mutants of the last corrections, of the sites asking for the runs of a block and of the
# keys of its conditions. On the clang build, Release: they run several times faster than on the CI's.
. "$(dirname "$0")/env.sh"
step mutants-1 python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants $J calls sites keys
echo done > $W/2.done
