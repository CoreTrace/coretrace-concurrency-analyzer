# Part 4: the add-on as the CI builds and tests it, in a checkout of its own, against part 1's build.
. "$(dirname "$0")/env.sh"
A=coretrace_concurrency_analyzer; T=$W/addon
rm -rf $T; cp -a $R $T && git -C $T checkout -q --detach $ADDON; git -C $T rev-parse HEAD > $W/head-addon.txt
step addon-ci-gcc bash $W/ci.sh $T $W/build-addon gcc; cp $W/build-addon/cta-ctest.log $W/addon-ctest-gcc.log
step addon-ci-clang bash $W/ci.sh $T $W/build-addon-clang clang; cp $W/build-addon-clang/cta-ctest.log $W/addon-ctest-clang.log
step addon-format sh -c "cd $T && CLANG_FORMAT=clang-format-20 bash ./scripts/format-check.sh"
step addon-inputs python3 $C/check_inputs.py $W/build-addon/$A $J expected-addon.json
step addon-corpus python3 $C/corpus.py $W/build-gcc/$A $W/build-addon/$A $T $J
step addon-model env JOBS=$J python3 $C/model.py 400001 406000 $W/model-addon now=$W/build-clang/$A addon=$W/build-addon-clang/$A
echo done > $W/4.done
