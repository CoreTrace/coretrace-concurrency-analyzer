# Some of the mutants of the first list, which earlier versions of the round were judged on. Built with clang as the CI does.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step mutants-m1 env MUTANTS=mutants FAMILIES="walk choice moved kept element handed units lib pool const stl class visible hook name run held virtual apart clib" python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-m1 $J k07_ k09_ k14_ c13_ c15_ c16_ c20_ c25_ b09_ b22_ b24_ s09_ s10_ g15_ g14_ d16_ d30_ r12_ r30_ r35_ r36_ r39_ r40_ w05_
echo done > $W/m1.done
