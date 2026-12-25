# Some of the mutants of the list p. Built with clang as the CI does, when it is not yet.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step mutants-p1 env MUTANTS=mutants_p FAMILIES="odd tables parts runs refs body clib turn elsew beyond paths attack put listed tie daily hook given" python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-p1 $J names views runs
echo done > $W/p1.done
