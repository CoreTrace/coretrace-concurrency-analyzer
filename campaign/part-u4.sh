# The last programs, against the mutant that takes their guard away.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
once guards-4 python3 $C/guards.py $W/build-clang $R $W/guards-4 $J k50_ n54_ r54_
echo done > $W/u4.done
