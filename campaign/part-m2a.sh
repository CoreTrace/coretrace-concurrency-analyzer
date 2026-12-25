# Some of the mutants of the first list of the round. Built with clang as the CI does, when it is not yet.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step mutants-m2a env MUTANTS=mutants FAMILIES="walk choice moved kept element handed units lib pool const stl class visible hook name run held virtual apart clib" python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-m2a $J v08_ v14_ v17_ x01_ x06_ x07_ x08_ x09_ x10_ x11_ x12_ x21_
echo done > $W/m2a.done
