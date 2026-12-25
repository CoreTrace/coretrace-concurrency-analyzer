# The programs written for the guards no test checks, against the mutant that takes each guard away; then, on three
# versions, the families written after the campaign.
. "$(dirname "$0")/env.sh"
A=coretrace_concurrency_analyzer
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
once guards-2 python3 $C/guards.py $W/build-clang $R $W/guards-2 $J p22_ p26_ q41_ k49_ q50_ k50_ k68_ n11_ n34_ z54_ q13_ q16_ q19_ q21_ q59_ q60_ q61_ q62_ n18_ n46_ n48_ n49_ n54_ v08_ v14_ x08_ x28_ r49_ r53_ r54_ k07_partial k09_three k14_inner b22_ s09_ s10_ g15_ g14_ d16_
[ -x $W/build-main/$A ] || step build-main analyzer_of 0c2fb361c4e6a20afe86d551651f70b4fecd9c0d main
[ -x $W/build-c87/$A ] || step build-c87 analyzer_of c87fd028888f2f014ac2a7ac97c8dc08e86cb624 c87
[ -x $W/build-now/$A ] || step build-now analyzer_of $BASE now
for S in part text returned threadlocal beside picked; do once truth-$S python3 $C/truth.py $C/late/$S main=$W/build-main/$A c87=$W/build-c87/$A now=$W/build-now/$A; done
echo done > $W/u2.done
