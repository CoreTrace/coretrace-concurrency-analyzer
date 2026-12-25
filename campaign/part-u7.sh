# The programs for the guards on classes laid out alike, against their mutants; then their family on three versions.
. "$(dirname "$0")/env.sh"
A=coretrace_concurrency_analyzer
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
once guards-7 python3 $C/guards.py $W/build-clang $R $W/guards-7 $J q67_ q68_ q53_ q55_
[ -x $W/build-main/$A ] || step build-main analyzer_of 0c2fb361c4e6a20afe86d551651f70b4fecd9c0d main
[ -x $W/build-c87/$A ] || step build-c87 analyzer_of c87fd028888f2f014ac2a7ac97c8dc08e86cb624 c87
[ -x $W/build-now/$A ] || step build-now analyzer_of $BASE now
once truth-twin python3 $C/truth.py $C/late/twin main=$W/build-main/$A c87=$W/build-c87/$A now=$W/build-now/$A
echo done > $W/u7.done
