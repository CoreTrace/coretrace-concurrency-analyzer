# The mutants of what the C++ library keeps of an address. Built with clang as the CI does, when it is not yet.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step mutants-k env MUTANTS=mutants_k FAMILIES="odd tables refs runs attack listed daily view tie put held lib virtual turn elsew beyond paths" python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-k $J types keeps braces
echo done > $W/k.done
