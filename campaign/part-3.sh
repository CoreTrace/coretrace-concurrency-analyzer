# Part 3: what the proof states held against runs: the oracle on generated functions, then whole
# programs, as they are and with the body of main two calls down.
. "$(dirname "$0")/env.sh"
A=coretrace_concurrency_analyzer
step oracle-build python3 $C/driver.py $W/build-clang $R $C/oracle/oracle.cpp $W/oracle
step fuzz python3 $C/fuzz_all.py $W/oracle $J $W/fuzz 30 5000
# The bench is first shown a version it has to catch, that of round 18, on the seeds of HOT=1 that expose its defect.
HUNTED=354,723,2005,2546,2558,2823,2883,2920,3146,3463,4068,4454,4935,4965,6111,6585,6811,8715,8724,9019,11328,11518,11648,11673
step build-p106 analyzer_of 73af6e20074d6de8990985f4c90e496ff9985511 p106
step hunt-p106 env HOT=1 python3 $C/oracle/e2e.py $W/build-p106/$A $W/oracle $HUNTED 0 $W/e2e/hunt-p106
step hunt-now env HOT=1 python3 $C/oracle/e2e.py $W/build-clang/$A $W/oracle $HUNTED 0 $W/e2e/hunt-now
for shape in run start direct helper returned returning; do
  step e2e-$shape python3 $C/oracle/e2e.py $W/build-clang/$A $W/oracle 40001 41000 $W/e2e/$shape --shape $shape
  step e2e-$shape-helped env HELPED=1 python3 $C/oracle/e2e.py $W/build-clang/$A $W/oracle 40001 41000 $W/e2e/$shape-helped --shape $shape
done
for shape in run start; do
  step e2e-$shape-narrow env NARROW=1 HELPED=1 python3 $C/oracle/e2e.py $W/build-clang/$A $W/oracle 40001 41000 $W/e2e/$shape-narrow --shape $shape
  step e2e-$shape-hot env HOT=1 HELPED=1 python3 $C/oracle/e2e.py $W/build-clang/$A $W/oracle 40001 41000 $W/e2e/$shape-hot --shape $shape
done
echo done > $W/3.done
