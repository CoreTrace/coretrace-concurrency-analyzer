#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
#
# Builds a source tree, then runs its whole CTest suite and the human-output golden tests,
# natively, the way the Linux jobs of .github/workflows do. scripts/ci-linux.sh does the
# same inside a container; this one is for a machine that has the toolchain and no Docker
# (see setup.sh).
#
# usage: scripts/cloud/ci.sh <source tree> <build dir> [gcc|clang]
#   gcc    (default) the CI configuration: the system compiler, no build type
#   clang  clang-20, Release: a second compiler over the same tests
#
# CTA_JOBS bounds the parallelism (default: every core). CTA_CMAKE_ARGS adds configure
# arguments, for instance -DFETCHCONTENT_SOURCE_DIR_CC=<dir> to reuse a fetched dependency.
# Each step writes <build dir>/cta-<step>.log; the exit status is that of the tests.
#
# Several tests assert that an unreadable path is refused, and root reads it regardless. As
# CI's runner does, the suite runs unprivileged: started as root, the script copies the tree to
# <build dir>.src for the user CTA_USER (default: cta, created when missing) and runs again as
# that user, who owns the copy and the build directory. The certificates the environment names
# for TLS, which a sandbox's proxy may keep where only root reads, are handed to that user too:
# the build fetches its compiler dependency from GitHub.
set -euo pipefail

if [ "$#" -lt 2 ]; then
    echo "usage: $0 <source tree> <build dir> [gcc|clang]" >&2
    exit 2
fi

if [ "$(id -u)" -eq 0 ]; then
    user="${CTA_USER:-cta}"
    id -u "${user}" > /dev/null 2>&1 || useradd --create-home "${user}"
    mkdir -p "$2"
    build="$(cd "$2" && pwd)"
    rm -rf "${build}.src"
    mkdir -p "${build}.src"
    cp -a "$1/." "${build}.src/"
    chown -R "${user}:" "${build}.src" "${build}"
    for variable in GIT_SSL_CAINFO SSL_CERT_FILE CURL_CA_BUNDLE REQUESTS_CA_BUNDLE; do
        if [ -n "${!variable:-}" ] && [ -r "${!variable}" ]; then
            install -m 0644 "${!variable}" "${build}.${variable}.pem"
            export "${variable}=${build}.${variable}.pem"
        fi
    done
    exec runuser -u "${user}" -- env CTA_JOBS="${CTA_JOBS:-}" CTA_VENV="${CTA_VENV:-}" \
        CTA_CMAKE_ARGS="${CTA_CMAKE_ARGS:-}" bash "$(realpath "$0")" "${build}.src" "${build}" \
        "${3:-gcc}"
fi

source_tree="$(cd "$1" && pwd)"
mkdir -p "$2"
build_dir="$(cd "$2" && pwd)"
jobs="${CTA_JOBS:-$(getconf _NPROCESSORS_ONLN)}"
python="${CTA_VENV:-/opt/cta-venv}/bin/python"
clang=/usr/bin/clang-20

case "${3:-gcc}" in
    gcc) toolchain=() ;;
    clang) toolchain=(-DCMAKE_C_COMPILER=clang-20 -DCMAKE_CXX_COMPILER=clang++-20 -DCMAKE_BUILD_TYPE=Release) ;;
    *) echo "unknown compiler: $3" >&2; exit 2 ;;
esac

run() { # <step> <command...>: output to the step's log, its end shown on failure
    local step="$1"
    shift
    if ! "$@" > "${build_dir}/cta-${step}.log" 2>&1; then
        echo "FAILED ${step}: ${build_dir}/cta-${step}.log"
        tail -n 40 "${build_dir}/cta-${step}.log"
        return 1
    fi
}

# shellcheck disable=SC2086 # CTA_CMAKE_ARGS holds several arguments
run configure cmake -S "${source_tree}" -B "${build_dir}" -G Ninja "${toolchain[@]}" \
    -DLLVM_DIR=/usr/lib/llvm-20/lib/cmake/llvm -DClang_DIR=/usr/lib/llvm-20/lib/cmake/clang \
    -DCLANG_EXECUTABLE="${clang}" -DCLANG_RESOURCE_DIR="$("${clang}" -print-resource-dir)" \
    ${CTA_CMAKE_ARGS:-}
# A reused build directory configures again without identifying the compiler: its cache names it.
grep -m1 "CXX compiler identification" "${build_dir}/cta-configure.log" ||
    grep -m1 "^CMAKE_CXX_COMPILER:" "${build_dir}/CMakeCache.txt"
run build cmake --build "${build_dir}" --parallel "${jobs}"

status=0
run ctest ctest --test-dir "${build_dir}" --output-on-failure --parallel "${jobs}" || status=1
grep -E "tests passed|Total Test time" "${build_dir}/cta-ctest.log" || true

cd "${source_tree}"
CORETRACE_ANALYZER_BIN="${build_dir}/coretrace_concurrency_analyzer" PYTHONDONTWRITEBYTECODE=1 \
    run pytest "${python}" -m pytest -q -p no:cacheprovider \
    tests/integration/cli/test_human_output_golden.py || status=1
tail -n 1 "${build_dir}/cta-pytest.log"

sha256sum "${build_dir}/coretrace_concurrency_analyzer"
exit "${status}"
