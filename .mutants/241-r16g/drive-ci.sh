#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# usage: drive-ci.sh <checkout> <work dir> <commit>...: runs <work dir>/ci.sh gcc on each commit in turn,
# in one build directory every run after the first reuses; writes <work dir>/head-<n>.txt, ci-<n>.log
# and ctest-<n>.log for the n-th commit, then <work dir>/drive.done.
set -u
repo="$1"
work="$2"
shift 2
n=0
for commit in "$@"; do
    n=$((n + 1))
    if git -C "${repo}" checkout -q --detach "${commit}"; then
        git -C "${repo}" rev-parse HEAD > "${work}/head-${n}.txt"
        start=$(date +%s)
        bash "${work}/ci.sh" "${repo}" "${work}/build-gcc" gcc > "${work}/ci-${n}.log" 2>&1
        echo "exit=$? seconds=$(($(date +%s) - start))" >> "${work}/ci-${n}.log"
        cp "${work}/build-gcc/cta-ctest.log" "${work}/ctest-${n}.log" 2> /dev/null
    else
        echo "checkout of ${commit} failed" > "${work}/ci-${n}.log"
    fi
done
touch "${work}/drive.done"
