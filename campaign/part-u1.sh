# The programs written for the guards no test checks, against the mutant that takes each guard away.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step guards python3 $C/guards.py $W/build-clang $R $W/guards $J z20_ z35_ z48_ z54_ y37_ y46_ y68_ y70_ q04_ q06_ q41_ q45_ q47_ p22_ p23_ p26_ p48_ p54_ k40_ k44_ k49_ k50_ k58_ k68_ n11_ n34_
step guards-digits env EXTRA=digits python3 $C/guards.py $W/build-clang $R $W/guards-digits $J k49_ k50_
echo done > $W/u1.done
