# Every program proposed for a guard no test checked, as proposed, against the mutant that takes that guard away.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
once guards-5 python3 $C/guards.py $W/build-clang $R $W/guards-5 $J z20_ z35_ z48_ z54_ y37_ y45_ y46_ y68_ y69_ y70_ q04_ q06_ q16_ q47_ q50_ k49_ k50_ k58_ p48_ p54_ n11_ n18_ n54_ r54_
echo done > $W/u5.done
