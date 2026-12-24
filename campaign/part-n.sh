# The mutants of where the C++ library goes from an address, and of the objects that hold one and are led to in turn.
# Built with clang as the CI does, when it is not yet.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step mutants-n env MUTANTS=mutants_n FAMILIES="odd tables parts refs runs turn elsew beyond paths attack put listed tie daily held given handed walk" python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-n $J led leads beyond names
echo done > $W/n.done
