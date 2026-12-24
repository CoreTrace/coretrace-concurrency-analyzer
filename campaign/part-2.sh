# Part 2: ordinary correct programs, where every alert is false, first as C++ writes them, then in C.
. "$(dirname "$0")/env.sh"
A=coretrace_concurrency_analyzer
M=main=$W/build-main/$A; N=now=$W/build-clang/$A; B="$M c87=$W/build-c87/$A $N"
step cxx python3 $C/ordinary_cxx.py 3001 4001 $W/cxx $B
step cxx-flows env FLOWS=1 python3 $C/ordinary_cxx.py 3001 3501 $W/cxx-flows $B
step cxx-c87 python3 $C/ordinary_cxx.py 3001 4001 $W/cxx-c87 $M c87=$W/build-c87/$A
step ordinary python3 $C/ordinary.py 18001 20001 $W/ordinary $B
step ordinary-flows env FLOWS=1 python3 $C/ordinary.py 18001 20001 $W/ordinary-flows $B
step projects python3 $C/projects.py 18001 20001 $W/projects $B
step model-all env JOBS=$J python3 $C/model.py 726001 731001 $W/model-all $B
# Programs of known truth, in families: C and projects.
for S in walk choice moved kept element handed units; do step truth-$S python3 $C/truth.py $C/truth/$S $B; done
for S in clib tables parts pointed callback2 inner; do step truth-$S env SYMBOL=shared python3 $C/truth.py $C/truth/$S $B; done
echo done > $W/2.done
