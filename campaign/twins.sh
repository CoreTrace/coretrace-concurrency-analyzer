# Moves the body of main of every C fixture into a function main calls once, and tells, for each
# analyzer, the fixtures it then judges otherwise: none should be. usage: twins.sh TREE OUT ANALYZER...
here=$(cd "$(dirname "$0")" && pwd); tree=$1; out=$2; shift 2; pairs=
for d in $(find $tree/tests/fixtures/concurrency -type d | sort); do
  ls $d/*.c > /dev/null 2>&1 || continue
  t=$out/${d#$tree/tests/fixtures/}; python3 $here/through_helper.py $t $d/*.c && pairs="$pairs $d=$t"
done
for a in "$@"; do python3 $here/compare_twins.py $a $pairs; done
