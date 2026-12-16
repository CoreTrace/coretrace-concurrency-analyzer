#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compares the diagnostics two analyzer binaries give on every fixture of a tree.

usage: scripts/cloud/corpus.py <analyzer A> <analyzer B> <tree> <jobs> [compile argument...]

Each fixture is analyzed alone by both binaries; a fixture counts as the same when rule,
location, related locations and message of every diagnostic agree. The compile arguments
are passed to both, to vary the standard library or the optimisation level. The exit status
is 1 when a binary failed on a fixture, 0 otherwise: a difference is a result to explain,
not a failure.
"""
import glob
import json
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOTS = ("tests/fixtures/concurrency", "tests/fixtures/concurrency-cxx20")
FIELDS = ("ruleId", "location", "relatedLocations", "message")


def diagnostics(binary, path, extra):
    args = [binary, path, "--analyze", "--format=json", "--fail-on=none"]
    args += [f"--compile-arg={argument}" for argument in extra]
    if path.endswith(".cpp"):
        args.append("--compile-arg=-std=c++20")
    try:
        result = subprocess.run(args, capture_output=True, text=True, timeout=600)
        found = json.loads(result.stdout)["diagnostics"]
    except (OSError, subprocess.TimeoutExpired, ValueError, KeyError):
        return None
    return sorted(json.dumps({key: item.get(key) for key in FIELDS}, sort_keys=True) for item in found)


def short(serialized):
    item = json.loads(serialized)
    location = item["location"]
    return f"{item['ruleId']}@{location.get('function')}:{location.get('startLine')}"


def main():
    if len(sys.argv) < 5:
        sys.exit(__doc__)
    first, second, tree, jobs, extra = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]), sys.argv[5:]
    files = sorted(
        path
        for root in ROOTS
        for path in glob.glob(f"{tree}/{root}/**/*", recursive=True)
        if path.endswith((".c", ".cpp"))
    )
    same = differ = errors = 0
    with ThreadPoolExecutor(jobs) as pool:
        pairs = pool.map(lambda path: (diagnostics(first, path, extra), diagnostics(second, path, extra)), files)
        for path, (a, b) in zip(files, pairs):
            name = os.path.relpath(path, tree)
            if a is None or b is None:
                errors += 1
                print(f"ERROR {name}")
            elif a == b:
                same += 1
            else:
                differ += 1
                print(f"DIFF {name}: A={len(a)} {sorted(map(short, a))} B={len(b)} {sorted(map(short, b))}")
    print(f"files={len(files)} same={same} differ={differ} errors={errors}")
    sys.exit(1 if errors else 0)


if __name__ == "__main__":
    main()
