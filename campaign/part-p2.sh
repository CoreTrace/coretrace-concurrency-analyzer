# Some of the mutants of the list p. Built with clang as the CI does, when it is not yet.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step mutants-p2 env MUTANTS=mutants_p FAMILIES="odd tables parts runs refs body clib turn elsew beyond paths attack put listed tie daily hook given" python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-p2 $J hold
echo done > $W/p2.done
