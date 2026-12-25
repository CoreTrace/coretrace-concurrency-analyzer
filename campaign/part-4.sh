# Part 4: the same with the C++ library of LLVM, which macOS uses.
. "$(dirname "$0")/env.sh"
A=coretrace_concurrency_analyzer
[ -x $W/build-main/$A ] || step build-main analyzer_of 0c2fb361c4e6a20afe86d551651f70b4fecd9c0d main
[ -x $W/build-c87/$A ] || step build-c87 analyzer_of c87fd028888f2f014ac2a7ac97c8dc08e86cb624 c87
[ -x $W/build-now/$A ] || step build-now analyzer_of $BASE now
B="main=$W/build-main/$A c87=$W/build-c87/$A now=$W/build-now/$A"
once libcxx sh -c "apt-get install -y libc++-20-dev libc++abi-20-dev || sudo apt-get install -y libc++-20-dev libc++abi-20-dev"
for S in runs odd refs body leak shown tablesxx pointedxx future digits turn elsew beyond paths attack put view tie listed daily hook name run held given lib; do once truth-$S-libcxx env ARGS=-stdlib=libc++ STD=c++20 SYMBOL=shared python3 $C/truth.py $C/truth/$S $B; done
once chains-libcxx env ARGS=--compile-arg=-stdlib=libc++ JOBS=$J python3 $C/chains.py 1001 2001 $W/chains-libcxx $B
echo done > $W/4.done
