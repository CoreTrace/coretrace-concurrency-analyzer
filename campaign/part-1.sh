# Part 1: the commit as the CI builds and tests it, the versions it is compared with, and what each
# reports on every input.
. "$(dirname "$0")/env.sh"
A=coretrace_concurrency_analyzer
git -C $R rev-parse HEAD > $W/head.txt
step ci-gcc bash $W/ci.sh $R $W/build-gcc gcc; cp $W/build-gcc/cta-ctest.log $W/ctest-gcc.log
step ci-clang bash $W/ci.sh $R $W/build-clang clang; cp $W/build-clang/cta-ctest.log $W/ctest-clang.log
(cd $R && git status --porcelain --untracked-files=no) > $W/tree.txt
step format sh -c "cd $R && CLANG_FORMAT=clang-format-20 bash ./scripts/format-check.sh"
step inputs python3 $C/check_inputs.py $W/build-gcc/$A $J expected.json
step build-main analyzer_of 0c2fb361c4e6a20afe86d551651f70b4fecd9c0d main
step build-c87 analyzer_of c87fd028888f2f014ac2a7ac97c8dc08e86cb624 c87
step corpus-c87 python3 $C/corpus.py $W/build-c87/$A $W/build-gcc/$A $R $J
step corpus-main python3 $C/corpus.py $W/build-main/$A $W/build-gcc/$A $R $J
step probes-c87 env ROOTS=probes python3 $C/corpus.py $W/build-c87/$A $W/build-gcc/$A $C $J
step probes-main env ROOTS=probes python3 $C/corpus.py $W/build-main/$A $W/build-gcc/$A $C $J
step twins sh $C/twins.sh $R $W/twins $W/build-main/$A $W/build-gcc/$A
echo done > $W/1.done
