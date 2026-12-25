# Some of the mutants of the list n. Built with clang as the CI does, when it is not yet.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step mutants-n2 env MUTANTS=mutants_n FAMILIES="odd tables parts refs runs turn elsew beyond paths attack put listed tie daily held given handed walk" python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-n2 $J leads beyond
echo done > $W/n2.done
