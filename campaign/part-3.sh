# Part 3: the mutants of the code changed since the previous check. On the clang build,
# Release.
. "$(dirname "$0")/env.sh"
step mutants-1 python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants $J v r12 r15 r16 r18 r19 r20 r21 r25 r26 r30 r39 r40 r41 r42 r43 r44 r45 r46 r47 r48 r56 r57 r58 r59 r60 r61 d15
echo done > $W/3.done
