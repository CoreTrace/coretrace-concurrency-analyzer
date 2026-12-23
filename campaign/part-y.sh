# The mutants of the part of an object a call reaches. Built with clang as the CI does, when it is not yet.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step mutants-y env MUTANTS=mutants_y FAMILIES="walk choice moved kept element handed units lib pool const stl class visible hook name run held virtual apart" python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-y $J y
echo done > $W/y.done
