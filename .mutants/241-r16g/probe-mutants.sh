#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# usage: probe-mutants.sh <source tree> <build dir> <patch dir> <probe dir> <out dir>
# Builds the analyzer unmutated, then under each patch in turn, runs it on every probe and writes
# <out dir>/probes-<label>.txt, one line per probe: its name and the count of each rule reported.
# Prints one verdict per mutant: PROBES-CHANGED with the lines that differ from the unmutated run,
# PROBES-SAME, NOT-APPLIED or BUILD-FAILED. Reverts each patch, checks the tracked files, and
# rebuilds the analyzer unmutated at the end. CTA_JOBS bounds the parallelism.
set -uo pipefail
tree="$(cd "$1" && pwd)" || exit 2
build_dir="$(cd "$2" && pwd)" || exit 2
patches="$(cd "$3" && pwd)" || exit 2
probes="$(cd "$4" && pwd)" || exit 2
mkdir -p "$5" || exit 2
out="$(cd "$5" && pwd)" || exit 2
jobs="${CTA_JOBS:-$(getconf _NPROCESSORS_ONLN)}"
analyzer="${build_dir}/coretrace_concurrency_analyzer"

unchanged() { git -C "${tree}" diff --quiet HEAD --; }
build() { cmake --build "${build_dir}" --target coretrace_concurrency_analyzer --parallel "${jobs}"; }
table() { # <label>
    for probe in "${probes}"/*.c; do
        counts=$("${analyzer}" "${probe}" --analyze --format=json --fail-on=none 2> /dev/null |
            python3 -c 'import collections, json, sys
d = json.load(sys.stdin)["diagnostics"]
c = collections.Counter(x["ruleId"] for x in d)
print(" ".join(f"{k}{v}" for k, v in sorted(c.items())) or "-")' 2> /dev/null) || counts="ERROR"
        echo "$(basename "${probe}" .c) ${counts:-ERROR}"
    done > "${out}/probes-$1.txt"
}

unchanged || { echo "ERROR: tracked files of ${tree} differ from its commit at the start" >&2; exit 1; }
build > "${out}/probe-build-base.log" 2>&1 || { echo "ERROR: the unmutated build failed" >&2; exit 1; }
table base
for patch in "${patches}"/*.patch; do
    name="$(basename "${patch}" .patch)"
    unchanged || { echo "ERROR: tracked files differ before ${name}" >&2; exit 1; }
    if ! git -C "${tree}" apply "${patch}" 2> "${out}/probe-apply-${name}.log"; then
        echo "NOT-APPLIED     ${name}"
        continue
    fi
    if build > "${out}/probe-build-${name}.log" 2>&1; then
        table "${name}"
        if diff -q "${out}/probes-base.txt" "${out}/probes-${name}.txt" > /dev/null; then
            echo "PROBES-SAME     ${name}"
        else
            echo "PROBES-CHANGED  ${name}: $(diff "${out}/probes-base.txt" "${out}/probes-${name}.txt" |
                grep '^>' | sed 's/^> //' | tr '\n' ';')"
        fi
    else
        echo "BUILD-FAILED    ${name}"
    fi
    git -C "${tree}" apply -R "${patch}"
    unchanged || { echo "ERROR: tracked files differ after reverting ${name}" >&2; exit 1; }
done
if build > "${out}/probe-build-restore.log" 2>&1; then
    echo "analyzer rebuilt unmutated"
else
    echo "ERROR: the unmutated rebuild failed" >&2
    exit 1
fi
