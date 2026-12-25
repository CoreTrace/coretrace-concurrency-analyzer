# The mutants of the code of any unit the library runs. Built with clang as the CI does, when it is not yet.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step mutants-z env MUTANTS=mutants_z FAMILIES="lib hook name run held virtual visible apart class const" python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-z $J names run again
echo done > $W/z.done
