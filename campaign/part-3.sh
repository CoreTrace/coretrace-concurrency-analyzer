# Part 3: the mutants of the last corrections, those of the sites and of the calls, which the previous
# campaign could not build, and those of the keys it left alive. On the clang build, Release.
. "$(dirname "$0")/env.sh"
step mutants-1 python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants $J frames calls sites k07 k09 k14 k18 k19 k20 k21 k23 k24
echo done > $W/3.done
