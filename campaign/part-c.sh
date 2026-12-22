# Part C: the mutants of the keys and of the counter.
. "$(dirname "$0")/env.sh"
step mutants-1 python3 $C/run_mutants.py $W/build-gcc $R 8ffb463 $W/mutants $J keys counter
echo done > $W/c.done
