# The oracle on the run counts of the final sources: generated functions run, their blocks counted, and the
# bounds held against the counts. Gathers and pushes the logs at the end.
. "$(dirname "$0")/env.sh"
A=coretrace_concurrency_analyzer
git -C $R rev-parse HEAD > $W/head.txt
step ci-clang bash $W/ci.sh $R $W/build-clang clang
step oracle-build python3 $C/driver.py $W/build-clang $R $C/oracle/oracle.cpp $W/oracle
step fuzz python3 $C/fuzz_all.py $W/oracle $J $W/fuzz 40 60000
HUNTED=354,723,2005,2546,2558,2823,2883,2920,3146,3463,4068,4454,4935,4965,6111,6585,6811,8715,8724,9019,11328,11518,11648,11673
step hunt-now env HOT=1 python3 $C/oracle/e2e.py $W/build-clang/$A $W/oracle $HUNTED 0 $W/e2e/hunt-now
for shape in run start helper; do
  step e2e-$shape python3 $C/oracle/e2e.py $W/build-clang/$A $W/oracle 60001 60501 $W/e2e/$shape --shape $shape
done
step e2e-run-narrow env NARROW=1 HELPED=1 python3 $C/oracle/e2e.py $W/build-clang/$A $W/oracle 60001 60501 $W/e2e/run-narrow --shape run
bash $C/results.sh > $W/results.log 2>&1
(cd $W/results && git init -q && git add -A && git -c user.name=campaign -c user.email=campaign@invalid commit -qm "Results of the oracle on wip/241-r19i" &&
 git push "$(git -C $R remote get-url origin)" HEAD:refs/heads/wip/241-r19i-oracle-results) > $W/push-1.log 2>&1
echo "push exit=$?" >> $W/push-1.log
echo done > $W/all.done
