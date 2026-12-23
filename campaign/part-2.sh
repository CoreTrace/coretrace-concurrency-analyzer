# Part 2: ordinary correct programs, where every alert is false, of one unit and of two; then programs around
# the handles of two tasks, whose truth is worked out by exploring every order in which the threads may
# replace a handle: what main reports and the commit does not (LOST), the false races only the commit
# reports (NEW), and what both miss (MISSED).
. "$(dirname "$0")/env.sh"
A=coretrace_concurrency_analyzer
M=main=$W/build-main/$A; N=now=$W/build-clang/$A; B="$M c87=$W/build-c87/$A $N"
step ordinary python3 $C/ordinary.py 5001 11001 $W/ordinary $B
step ordinary-flows env FLOWS=1 python3 $C/ordinary.py 5001 11001 $W/ordinary-flows $B
step ordinary-c87 python3 $C/ordinary.py 5001 8001 $W/ordinary-c87 $M c87=$W/build-c87/$A
step ordinary-flows-c87 env FLOWS=1 python3 $C/ordinary.py 5001 8001 $W/ordinary-flows-c87 $M c87=$W/build-c87/$A
step projects python3 $C/projects.py 5001 8001 $W/projects $B
step model-all env JOBS=$J python3 $C/model.py 600001 615000 $W/model-all $B
step model-plain env JOBS=$J FEATURES=recursion,flag,loop,mine python3 $C/model.py 620001 632000 $W/model-plain $B
echo done > $W/2.done
