# Part 6: the add-on's proof held against runs, conditions of several tests and flags first.
. "$(dirname "$0")/env.sh"
A=coretrace_concurrency_analyzer; T=$W/addon
step addon-oracle-build python3 $C/driver.py $W/build-addon-clang $T $C/oracle/oracle.cpp $W/oracle-addon
step addon-fuzz python3 $C/fuzz_all.py $W/oracle-addon $J $W/fuzz-addon 45 7000
for shape in run start direct returned; do
  step addon-e2e-$shape-ways env WAYS=1 python3 $C/oracle/e2e.py $W/build-addon-clang/$A $W/oracle-addon 50001 51000 $W/e2e/addon-$shape-ways --shape $shape
done
for shape in run start; do
  step addon-e2e-$shape-helped env WAYS=1 HELPED=1 python3 $C/oracle/e2e.py $W/build-addon-clang/$A $W/oracle-addon 51001 52000 $W/e2e/addon-$shape-helped --shape $shape
  step addon-e2e-$shape-hot env HOT=1 WAYS=1 python3 $C/oracle/e2e.py $W/build-addon-clang/$A $W/oracle-addon 50001 51000 $W/e2e/addon-$shape-hot --shape $shape
done
echo done > $W/6.done
