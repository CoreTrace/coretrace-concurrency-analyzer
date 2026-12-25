# Some of the mutants of the first list, which earlier versions of the round were judged on. Built with clang as the CI does.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step mutants-m2 env MUTANTS=mutants FAMILIES="walk choice moved kept element handed units lib pool const stl class visible hook name run held virtual apart clib" python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-m2 $J v08_ v14_ v17_ x01_ x06_ x07_ x08_ x09_ x10_ x11_ x12_ x21_ x22_ x23_ x24_ x26_ x28_ x29_ x30_ x31_ r49_ r53_ r54_
echo done > $W/m2.done
