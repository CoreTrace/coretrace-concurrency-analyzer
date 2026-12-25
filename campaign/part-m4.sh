# Some of the mutants of the first list, which earlier versions of the round were judged on. Built with clang as the CI does.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step mutants-m4 env MUTANTS=mutants FAMILIES="walk choice moved kept element handed units lib pool const stl class visible hook name run held virtual apart clib" python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-m4 $J s01_ s02_ s03_ s04_ s05_ s06_ s07_ s08_ s11_ s12_ s13_ s14_ g02_ g03_ g04_ g05_ g06_ g08_ g09_ g10_ g12_ g13_ g16_ g17_ d01_ d02_ d03_ d04_ d05_ d06_ d07_ d08_ d23_ d24_ d25_ d09_ d10_ d26_ d27_ d28_ d29_ d17_ d18_ d19_ d20_ d21_ d22_ r01_ r02_ r03_ r04_ r05_ r06_ r07_ r08_ r09_ r10_ r11_ r13_ r17_ r18_ r31_ r32_ r33_ r37_ r38_ r41_ r42_ r43_ r57_ r58_ r59_ r60_ r61_ r48_ v01_ v19_ v02_ v05_ v10_ v11_ v12_ v13_
echo done > $W/m4.done
