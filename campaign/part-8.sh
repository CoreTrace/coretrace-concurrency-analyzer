# Part 8: the counter allowed to go down, a one-line change waiting for an approval.
. "$(dirname "$0")/env.sh"
A=coretrace_concurrency_analyzer
step countdown-build python3 $C/mutant.py $W/build-clang $R $W/countdown c11 analyzer $C/oracle/oracle.cpp
step countdown-fuzz python3 $C/fuzz_all.py $W/countdown/c11/oracle $J $W/fuzz-countdown 20 9000
step countdown-corpus python3 $C/corpus.py $W/build-clang/$A $W/countdown/c11/analyzer $R $J
step countdown-inputs python3 $C/check_inputs.py $W/countdown/c11/analyzer $J expected.json
echo done > $W/8.done
