# Some of the mutants of the first list of the round. Built with clang as the CI does, when it is not yet.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step mutants-m2b env MUTANTS=mutants FAMILIES="walk choice moved kept element handed units lib pool const stl class visible hook name run held virtual apart clib" python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-m2b $J x22_ x23_ x24_ x26_ x28_ x29_ x30_ x31_ r49_ r53_ r54_
echo done > $W/m2b.done
