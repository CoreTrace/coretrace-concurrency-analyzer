# Gathers what the parts have written so far in W/results: the logs, the mutants, and every program
# found wanting. Run after each part.
. "$(dirname "$0")/env.sh"
D=$W/results; mkdir -p $D; find $D -mindepth 1 -maxdepth 1 ! -name .git -exec rm -rf {} +
cp $W/*.log $W/*.txt $D/; cp $W/mutants/*.jsonl $D/ 2>/dev/null
for judged in $W/mutants-addon/*.jsonl; do [ -e "$judged" ] && cp "$judged" "$D/addon-$(basename "$judged")"; done
for log in $W/e2e/*/log; do
  bench=$(basename $(dirname $log))
  grep -E '^(FEWER|clang|analyzer) ' $log | head -20 | while read kind seed rest; do cp $W/e2e/$bench/$seed.c $D/$kind-$bench-$seed.c; done
done
for bench in $W/model-*; do
  [ -d "$bench" ] || continue
  for kind in LOST NEW; do ls $bench | grep "^$kind-" | head -60 | while read f; do cp $bench/$f $D/$(basename $bench)-$f; done; done
done
for found in $(ls $W/fuzz*/*/*.out 2>/dev/null | head -20); do
  name=$(basename $(dirname $found))-$(basename $found .out)
  head -c 200000 $found > $D/fuzz-$name.out; cp ${found%.out}.ll $D/fuzz-$name.ll
done
{ uname -a; gcc --version | head -n 1; clang-20 --version | head -n 1; clang-format-20 --version; bash --version | head -n 1; python3 --version; nproc; } > $D/versions.txt
