#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
#
# Applies each mutant (a patch against the source tree) in turn, rebuilds, and runs the
# tests a CTest regular expression selects. A mutant no test fails on is a survivor: a
# missing test or an equivalent mutant, to be argued one by one.
#
# usage: scripts/cloud/mutants.sh <source tree> <build dir> <patch dir> <ctest -R regex>
#
# Nothing else may edit the tree or build in <build dir> meanwhile. The tracked files of the
# tree must match its commit at the start and before each mutant: a run killed outright leaves
# its mutant applied, and the next run refuses to start until the tree is restored. Each mutant
# is reverted before the next one, and the tree is rebuilt unmutated at the end. CTA_JOBS bounds
# the parallelism (default: every core).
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

unchanged() { git -C "${tree}" diff --quiet HEAD --; }

refuse_changes() { # <when>
    echo "ERROR: tracked files of ${tree} differ from its commit $1:" >&2
    git -C "${tree}" status --short --untracked-files=no >&2
    exit 1
}

unchanged || refuse_changes "at the start, as a run killed outright leaves them"

for patch in "${patches}"/*.patch; do
    [ -e "${patch}" ] || { echo "ERROR: no patch in ${patches}" >&2; exit 2; }
    name="$(basename "${patch}" .patch)"
    unchanged || refuse_changes "before ${name}"
    log="${build_dir}/cta-mutant-${name}.log"
    if ! git -C "${tree}" apply "${patch}" 2> "${log}"; then
        echo "NOT-APPLIED   ${name}: $(head -n 1 "${log}")"
        continue
    fi
    if ! cmake --build "${build_dir}" --parallel "${jobs}" >> "${log}" 2>&1; then
        verdict="BUILD-FAILED"
    elif ctest --test-dir "${build_dir}" -R "${filter}" --parallel "${jobs}" \
        >> "${log}" 2>&1; then
        verdict="SURVIVED    "
    else
        verdict="KILLED      "
    fi
    git -C "${tree}" apply -R "${patch}"
    unchanged || refuse_changes "after reverting ${name}"
    echo "${verdict}  ${name}: $(grep -E 'tests (passed|failed)' "${log}" | tail -n 1)"
done

if cmake --build "${build_dir}" --parallel "${jobs}" > "${build_dir}/cta-mutant-restore.log" 2>&1; then
    echo "tree rebuilt unmutated"
else
    echo "ERROR: the unmutated rebuild failed: ${build_dir}/cta-mutant-restore.log" >&2
    exit 1
fi
