# Some of the mutants of the first list, which earlier versions of the round were judged on. Built with clang as the CI does.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
step mutants-m3 env MUTANTS=mutants FAMILIES="walk choice moved kept element handed units lib pool const stl class visible hook name run held virtual apart clib" python3 $C/run_mutants.py $W/build-clang $R 8ffb463 $W/mutants-m3 $J k01_ k02_ k03_ k04_ k05_ k06_ k08_ k10_ k11_ k12_ k13_ k28_ k15_ k16_ k17_ k18_ k19_ k20_ k27_ k21_ k22_ k23_ k24_ k25_ k26_ c01_ c02_ c03_ c04_ c05_ c06_ c07_ c08_ c09_ c10_ c11_ c12_ c14_ c17_ c18_ c19_ c21_ c22_ c23_ c24_ b01_ b02_ b03_ b04_ b05_ b06_ b07_ b08_ b10_ b11_ b12_ b13_ b14_ b15_ b16_ b17_ b18_ b19_ b20_ b21_ b23_ b25_ b26_ b27_
echo done > $W/m3.done
