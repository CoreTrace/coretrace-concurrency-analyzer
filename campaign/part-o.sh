# What the run counts state held against runs: the oracle on generated functions no earlier check had, then the
# counts themselves against those of the last version it judged in full, before they were made faster.
. "$(dirname "$0")/env.sh"
[ -e $W/build-clang/cta-ctest.log ] || step ci-clang bash $W/ci.sh $R $W/build-clang clang
once oracle-build python3 $C/driver.py $W/build-clang $R $C/oracle/oracle.cpp $W/oracle
once fuzz python3 $C/fuzz_all.py $W/oracle $J $W/fuzz 40 20000
git -C $R fetch -q origin wip/241-r19b; mkdir -p $W/tree-before && git -C $R archive 75741a9165227f48905a46f704d27321b3f42526 | tar -x -C $W/tree-before
once oracle-before-build python3 $C/old_oracle.py $W/build-clang $R $W/tree-before $C/oracle/oracle.cpp $W/oracle-before
once oracle-compare python3 $C/compare_oracles.py $W/oracle-before $W/oracle $J $W/compare 5000 5059
echo done > $W/o.done
