# The last program, as proposed, against the mutant that takes its guard away.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
once guards-6 python3 $C/guards.py $W/build-clang $R $W/guards-6 $J n54_
echo done > $W/u6.done
