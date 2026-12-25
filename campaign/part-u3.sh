# The programs rewritten for the guards another rule covered, against the mutant that takes each guard away.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
once guards-3 python3 $C/guards.py $W/build-clang $R $W/guards-3 $J q50_ k49_ k50_ n34_ n54_ r54_ p26_ p22_ q41_ y39_ y45_ y47_ y69_
echo done > $W/u3.done
