# The mutants of part y its runner did not get to: it stopped on the family units, whose files it did not find.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step mutants-y2 env MUTANTS=mutants_y FAMILIES="walk choice moved kept element handed units lib pool const stl class visible hook name run held virtual apart" python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-y2 $J y33 y34 y35 y36 y37 y38 y39 y4 calls
echo done > $W/y2.done
