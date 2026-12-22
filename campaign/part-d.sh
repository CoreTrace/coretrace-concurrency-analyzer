# Part D: the mutants of the runs and of the sites asking for them.
. "$(dirname "$0")/env.sh"
step mutants-2 python3 $C/run_mutants.py $W/build-gcc $R 8ffb463 $W/mutants $J runs sites
echo done > $W/d.done
