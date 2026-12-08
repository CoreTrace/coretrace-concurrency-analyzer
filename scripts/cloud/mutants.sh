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
# its mutant applied, and the next run refuses to start until the tree is restored. A run
# interrupted by SIGINT, SIGTERM or SIGHUP stops the build or the tests under way, reverts its
# mutant and exits with 128 plus the signal's number. Each mutant is reverted before the next
# one, and the tree is rebuilt unmutated at the end. A killed mutant's log keeps the output of
# the tests that failed. CTA_JOBS bounds the parallelism (default: every core).
set -uo pipefail
# Each step runs as a job of its own, in its own process group: an interruption stops it whole.
set -m

if [ "$#" -ne 4 ]; then
    echo "usage: $0 <source tree> <build dir> <patch dir> <ctest -R regex>" >&2
    exit 2
fi
tree="$(cd "$1" && pwd)" || exit 2
build_dir="$(cd "$2" && pwd)" || exit 2
patches="$(cd "$3" && pwd)" || exit 2
filter="$4"
jobs="${CTA_JOBS:-$(getconf _NPROCESSORS_ONLN)}"
# The script's own messages go to its standard error even from a signal handler, which runs
# while a step's output goes to the mutant's log.
exec 3>&2

unchanged() { git -C "${tree}" diff --quiet HEAD --; }

refuse_changes() { # <when>
    echo "ERROR: tracked files of ${tree} differ from its commit $1:" >&3
    git -C "${tree}" status --short --untracked-files=no >&3
    exit 1
}

applied=""
step=""

run_step() { # <command...>: waited for in the background, so that a signal is handled at once
    "$@" 3>&- &
    step=$!
    wait "${step}"
    local status=$?
    step=""
    return "${status}"
}

interrupted() { # <exit status>
    trap - INT TERM HUP
    if [ -n "${step}" ]; then
        kill -TERM -- "-${step}" 2> /dev/null
        wait "${step}" 2> /dev/null
    fi
    if [ -n "${applied}" ] && git -C "${tree}" apply -R "${applied}" 2> /dev/null; then
        echo "interrupted: $(basename "${applied}" .patch) reverted" >&3
    fi
    unchanged || refuse_changes "after the interruption"
    exit "$1"
}
trap 'interrupted 129' HUP
trap 'interrupted 130' INT
trap 'interrupted 143' TERM

unchanged || refuse_changes "at the start, as a run killed outright leaves them"

for patch in "${patches}"/*.patch; do
    [ -e "${patch}" ] || { echo "ERROR: no patch in ${patches}" >&2; exit 2; }
    name="$(basename "${patch}" .patch)"
    unchanged || refuse_changes "before ${name}"
    log="${build_dir}/cta-mutant-${name}.log"
    applied="${patch}"
    if ! git -C "${tree}" apply "${patch}" 2> "${log}"; then
        applied=""
        echo "NOT-APPLIED   ${name}: $(head -n 1 "${log}")"
        continue
    fi
    if ! run_step cmake --build "${build_dir}" --parallel "${jobs}" >> "${log}" 2>&1; then
        verdict="BUILD-FAILED"
    elif run_step ctest --test-dir "${build_dir}" -R "${filter}" --output-on-failure \
        --parallel "${jobs}" >> "${log}" 2>&1; then
        verdict="SURVIVED    "
    else
        verdict="KILLED      "
    fi
    git -C "${tree}" apply -R "${patch}"
    applied=""
    unchanged || refuse_changes "after reverting ${name}"
    echo "${verdict}  ${name}: $(grep -E 'tests (passed|failed)' "${log}" | tail -n 1)"
done

if run_step cmake --build "${build_dir}" --parallel "${jobs}" \
    > "${build_dir}/cta-mutant-restore.log" 2>&1; then
    echo "tree rebuilt unmutated"
else
    echo "ERROR: the unmutated rebuild failed: ${build_dir}/cta-mutant-restore.log" >&2
    exit 1
fi
