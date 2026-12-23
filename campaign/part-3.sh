# Part 3: the mutants of the code changed since the previous check. On the clang build,
# Release.
. "$(dirname "$0")/env.sh"
step mutants-y env MUTANTS=mutants_y python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-y $J y
step mutants-x python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants $J x07 x08 x20 x21 x22 x23 x24 x26 x29 x30 x31 d30 r33
echo done > $W/3.done
