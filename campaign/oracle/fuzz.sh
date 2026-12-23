#!/bin/sh
# usage: fuzz.sh ORACLE FIRST LAST COUNT DIR [ir|loops]: seeds FIRST..LAST, COUNT functions each
o=$1; a=$2; b=$3; n=$4; d=$5; kind=${6:-c}
CLANG=${CLANG:-/opt/homebrew/opt/llvm@20/bin/clang}
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$d"
s=$a
while [ "$s" -le "$b" ]; do
  if [ "$kind" != c ]; then python3 "$here/gen_$kind.py" "$s" "$n" > "$d/$s.ll"
  else python3 "$here/gen_c.py" "$s" "$n" > "$d/$s.c" && "$CLANG" -w -O0 -fno-discard-value-names -S -emit-llvm -o "$d/$s.ll" "$d/$s.c" || { echo "seed $s: clang failed"; s=$((s+1)); continue; }; fi
  "$o" "$d/$s.ll" > "$d/$s.out" 2>&1; r=$?
  if [ $r -eq 0 ]; then tail -1 "$d/$s.out" >> "$d/summary"; rm -f "$d/$s.ll" "$d/$s.c" "$d/$s.out"
  else echo "seed $s: exit $r"; grep -m3 FAIL "$d/$s.out" || tail -2 "$d/$s.out"; tail -1 "$d/$s.out" >> "$d/summary"; fi
  s=$((s+1))
done
awk '{for(i=1;i<=NF;i++){split($i,p,"=");t[p[1]]+=p[2]}} END{for(k in t)printf "%s=%d ",k,t[k];print ""}' "$d/summary"
