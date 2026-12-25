# Some of the mutants of the first list of the round. Built with clang as the CI does, when it is not yet.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step mutants-m1b env MUTANTS=mutants FAMILIES="walk choice moved kept element handed units lib pool const stl class visible hook name run held virtual apart clib" python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-m1b $J s10_ g15_ g14_ d16_ d30_ r12_ r30_ r35_ r36_ r39_ r40_ w05_
echo done > $W/m1b.done
