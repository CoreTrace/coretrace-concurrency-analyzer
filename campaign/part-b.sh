# Part B: what the proof states held against runs: the oracle on generated functions, then whole
# programs. The bench is first shown a version it has to catch, that of round 18, on the seeds of
# HOT=1 that expose its defect.
. "$(dirname "$0")/env.sh"
A=coretrace_concurrency_analyzer
HUNTED=354,723,2005,2546,2558,2823,2883,2920,3146,3463,4068,4454,4935,4965,6111,6585,6811,8715,8724,9019,11328,11518,11648,11673
step oracle-build python3 $C/driver.py $W/build-gcc $R $C/oracle/oracle.cpp $W/oracle
step fuzz python3 $C/fuzz_all.py $W/oracle $J $W/fuzz
step hunt-p106 env HOT=1 python3 $C/oracle/e2e.py $W/build-p106/$A $W/oracle $HUNTED 0 $W/e2e/hunt-p106
step hunt-now env HOT=1 python3 $C/oracle/e2e.py $W/build-gcc/$A $W/oracle $HUNTED 0 $W/e2e/hunt-now
for shape in run start direct helper returned returning; do
  step e2e-$shape python3 $C/oracle/e2e.py $W/build-gcc/$A $W/oracle 20001 21500 $W/e2e/$shape --shape $shape
done
for shape in run start; do
  step e2e-$shape-narrow env NARROW=1 python3 $C/oracle/e2e.py $W/build-gcc/$A $W/oracle 20001 21500 $W/e2e/$shape-narrow --shape $shape
  step e2e-$shape-hot env HOT=1 python3 $C/oracle/e2e.py $W/build-gcc/$A $W/oracle 20001 21000 $W/e2e/$shape-hot --shape $shape
done
echo done > $W/b.done
