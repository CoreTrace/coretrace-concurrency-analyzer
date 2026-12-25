# Some of the mutants of the list q. Built with clang as the CI does, when it is not yet.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step mutants-q2 env MUTANTS=mutants_q FAMILIES="pointed pointedxx callback2 future leak shown tablesxx digits odd runs hook refs body turn elsew" python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-q2 $J given
echo done > $W/q2.done
