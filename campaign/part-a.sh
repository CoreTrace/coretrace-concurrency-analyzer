# Part A: the commit as the CI builds and tests it, the earlier versions, and the inputs of all.
. "$(dirname "$0")/env.sh"
A=coretrace_concurrency_analyzer
git -C $R rev-parse HEAD > $W/head.txt
step ci-gcc bash $W/ci.sh $R $W/build-gcc gcc; cp $W/build-gcc/cta-ctest.log $W/ctest-gcc.log
step ci-clang bash $W/ci.sh $R $W/build-clang clang; cp $W/build-clang/cta-ctest.log $W/ctest-clang.log
(cd $R && git status --porcelain --untracked-files=no) > $W/tree.txt
step format sh -c "cd $R && CLANG_FORMAT=clang-format-20 bash ./scripts/format-check.sh"
step inputs python3 $C/check_inputs.py $W/build-gcc/$A $J
step build-main analyzer_of 0c2fb361c4e6a20afe86d551651f70b4fecd9c0d main
step build-c87 analyzer_of c87fd028888f2f014ac2a7ac97c8dc08e86cb624 c87
step build-p106 analyzer_of 73af6e20074d6de8990985f4c90e496ff9985511 p106
step corpus-c87 python3 $C/corpus.py $W/build-c87/$A $W/build-gcc/$A $R $J
step corpus-main python3 $C/corpus.py $W/build-main/$A $W/build-gcc/$A $R $J
echo done > $W/a.done
