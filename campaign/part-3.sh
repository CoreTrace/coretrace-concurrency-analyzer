# Part 3: programs of C++ of known truth, with both standards the library changes with.
. "$(dirname "$0")/env.sh"
A=coretrace_concurrency_analyzer
[ -x $W/build-main/$A ] || step build-main analyzer_of 0c2fb361c4e6a20afe86d551651f70b4fecd9c0d main
[ -x $W/build-c87/$A ] || step build-c87 analyzer_of c87fd028888f2f014ac2a7ac97c8dc08e86cb624 c87
[ -x $W/build-now/$A ] || step build-now analyzer_of $BASE now
B="main=$W/build-main/$A c87=$W/build-c87/$A now=$W/build-now/$A"
for V in 17 20; do for S in lib pool const stl class visible hook name run held virtual apart attack listed daily view tie put turn elsew beyond paths given; do case $S in name|run|held|attack|listed|daily|view|tie|put|turn|elsew|beyond|paths|given) Y=shared;; *) Y=;; esac; step truth-$S-$V env STD=c++$V SYMBOL=$Y python3 $C/truth.py $C/truth/$S $B; done; done
for S in runs odd leak shown tablesxx pointedxx future digits; do step truth-$S-17 env STD=c++17 SYMBOL=shared python3 $C/truth.py $C/truth/$S $B; done
for S in runs odd refs body leak shown tablesxx pointedxx future; do step truth-$S-20 env STD=c++20 SYMBOL=shared python3 $C/truth.py $C/truth/$S $B; done
step chains env JOBS=$J python3 $C/chains.py 1001 2501 $W/chains $B
echo done > $W/3.done
