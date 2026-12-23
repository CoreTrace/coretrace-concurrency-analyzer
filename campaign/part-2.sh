# Part 2: programs around the handles of two tasks, whose truth is worked out by exploring every order in
# which the threads may replace a handle: what main reports and the commit does not (LOST), the false
# races only the commit reports (NEW), and what both miss (MISSED).
. "$(dirname "$0")/env.sh"
A=coretrace_concurrency_analyzer
B="main=$W/build-main/$A c87=$W/build-c87/$A now=$W/build-clang/$A"
step model-all env JOBS=$J python3 $C/model.py 100001 125000 $W/model-all $B
step model-plain env JOBS=$J FEATURES=recursion,flag,loop,mine python3 $C/model.py 200001 220000 $W/model-plain $B
step model-c87 env JOBS=$J python3 $C/model.py 300001 310000 $W/model-c87 c87=$W/build-c87/$A now=$W/build-clang/$A
echo done > $W/2.done
