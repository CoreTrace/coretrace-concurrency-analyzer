#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
#
# Applies each mutant (a patch against the source tree) in turn, rebuilds, and runs the
# tests a CTest regular expression selects. A mutant no test fails on is a survivor: a
# missing test or an equivalent mutant, to be argued one by one.
#
# usage: scripts/cloud/mutants.sh <source tree> <build dir> <patch dir> <ctest -R regex>
#
# Nothing else may edit the tree or build in <build dir> meanwhile. Every mutant is reverted
# before the next one, the tree is checked to be back to its starting state, and it is
# rebuilt unmutated at the end. CTA_JOBS bounds the parallelism (default: every core).
set -uo pipefail

if [ "$#" -ne 4 ]; then
    echo "usage: $0 <source tree> <build dir> <patch dir> <ctest -R regex>" >&2
    exit 2
fi
tree="$(cd "$1" && pwd)" || exit 2
build_dir="$(cd "$2" && pwd)" || exit 2
patches="$(cd "$3" && pwd)" || exit 2
filter="$4"
jobs="${CTA_JOBS:-$(getconf _NPROCESSORS_ONLN)}"

state() { git -C "${tree}" diff | sha256sum | cut -c1-16; }
base="$(state)"

for patch in "${patches}"/*.patch; do
    [ -e "${patch}" ] || { echo "ERROR: no patch in ${patches}" >&2; exit 2; }
    name="$(basename "${patch}" .patch)"
    log="${build_dir}/cta-mutant-${name}.log"
    if ! git -C "${tree}" apply "${patch}" 2> "${log}"; then
        echo "NOT-APPLIED   ${name}: $(head -n 1 "${log}")"
        continue
    fi
    if ! cmake --build "${build_dir}" --parallel "${jobs}" >> "${log}" 2>&1; then
        verdict="BUILD-FAILED"
    elif ctest --test-dir "${build_dir}" -R "${filter}" --parallel "${jobs}" >> "${log}" 2>&1; then
        verdict="SURVIVED    "
    else
        verdict="KILLED      "
    fi
    git -C "${tree}" apply -R "${patch}"
    if [ "$(state)" != "${base}" ]; then
        echo "ERROR: ${tree} is not back to its starting state after ${name}" >&2
        exit 1
    fi
    echo "${verdict}  ${name}: $(grep -E 'tests (passed|failed)' "${log}" | tail -n 1)"
done

if cmake --build "${build_dir}" --parallel "${jobs}" > "${build_dir}/cta-mutant-restore.log" 2>&1; then
    echo "tree rebuilt unmutated"
else
    echo "ERROR: the unmutated rebuild failed: ${build_dir}/cta-mutant-restore.log" >&2
    exit 1
fi
