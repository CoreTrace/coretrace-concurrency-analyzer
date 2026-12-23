# Part 3: the mutants of the code changed since the previous check, then of what it keeps. On the clang build,
# Release.
. "$(dirname "$0")/env.sh"
step mutants-z env MUTANTS=mutants_z python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-z $J names run again
step mutants-y env MUTANTS=mutants_y python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-y $J y
echo done > $W/3.done
