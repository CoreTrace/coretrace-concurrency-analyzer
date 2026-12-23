# Sourced by every part. R: the checkout, at the commit to check. W: where all is built and written.
R=${R:-/home/user/coretrace-concurrency-analyzer}; W=${W:-/tmp/cta}; C=$W/campaign; J=${J:-$(nproc)}
BASE=75741a9165227f48905a46f704d27321b3f42526 ADDON=aefd40e498a01b6ddddf45135620d9f45a922c2e  # the two commits checked, the second on top of the first
export CLANG=${CLANG:-clang-20} SCRATCH=$W/scratch JOBS=$J; mkdir -p $SCRATCH
step() { # NAME COMMAND...: its output and exit status in W/NAME.log
  name=$1; shift; echo "$(date -u +%H:%M:%S) $name"; "$@" > "$W/$name.log" 2>&1; echo "exit=$?" >> "$W/$name.log"; }
analyzer_of() { # COMMIT NAME: its analyzer, W/build-NAME, as ci.sh gcc configures it
  mkdir -p "$W/tree-$2" && git -C "$R" archive "$1" | tar -x -C "$W/tree-$2" &&
  cmake -S "$W/tree-$2" -B "$W/build-$2" -G Ninja -DLLVM_DIR=/usr/lib/llvm-20/lib/cmake/llvm -DClang_DIR=/usr/lib/llvm-20/lib/cmake/clang \
    -DCLANG_EXECUTABLE=/usr/bin/clang-20 -DCLANG_RESOURCE_DIR="$(/usr/bin/clang-20 -print-resource-dir)" &&
  cmake --build "$W/build-$2" --target coretrace_concurrency_analyzer --parallel "$J"; }
