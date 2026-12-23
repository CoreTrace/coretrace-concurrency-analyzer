# Part 2: ordinary correct programs, where every alert is false, first as C++ writes them, then in C, of one
# unit and of two; then programs around the handles of two tasks, whose truth is worked out by exploring every
# order in which the threads may replace a handle: what main reports and the commit does not (LOST), the false
# races only the commit reports (NEW), and what both miss (MISSED).
. "$(dirname "$0")/env.sh"
A=coretrace_concurrency_analyzer
M=main=$W/build-main/$A; N=now=$W/build-clang/$A; B="$M c87=$W/build-c87/$A $N"
step cxx python3 $C/ordinary_cxx.py 1 1001 $W/cxx $B
step cxx-flows env FLOWS=1 python3 $C/ordinary_cxx.py 1 501 $W/cxx-flows $B
step cxx-c87 python3 $C/ordinary_cxx.py 1 501 $W/cxx-c87 $M c87=$W/build-c87/$A
step ordinary python3 $C/ordinary.py 14001 15001 $W/ordinary $B
step ordinary-flows env FLOWS=1 python3 $C/ordinary.py 14001 15001 $W/ordinary-flows $B
step projects python3 $C/projects.py 14001 15001 $W/projects $B
step model-all env JOBS=$J python3 $C/model.py 715001 718001 $W/model-all $B
echo done > $W/2.done
