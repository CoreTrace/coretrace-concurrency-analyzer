#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
#
# Installs, on an Ubuntu 24.04 machine without Docker (a cloud session), the toolchain the
# Linux jobs of .github/workflows use, then compares every version with the one those jobs
# last ran with. It is self-contained so that it can be pasted as the setup script of a
# cloud environment, where the checkout may not exist yet.
#
# usage: setup.sh            install, then check
#        setup.sh --check    check only
#
# The tests run in a virtual environment of Python 3.12, as in CI, which the distribution
# provides: a sandbox may put another Python first on the PATH, or install one as python3.
#
# The LLVM packages come from apt.llvm.org, as in CI. Ubuntu's own archive carries another
# LLVM 20 release: falling back to it would give a toolchain that is not CI's, so an
# unreachable apt.llvm.org is an error. The environment's network access must allow
# apt.llvm.org, the Ubuntu archives, pypi.org, files.pythonhosted.org and github.com (the
# build fetches CoreTrace/coretrace-compiler).
#
# The expected versions below are those of the runs of 2026-11-17 on main. When a workflow
# or a runner image changes them, change them here too, or this check quietly stops meaning
# "as CI".
set -euo pipefail

VENV="${CTA_VENV:-/opt/cta-venv}"
SUDO=""
[ "$(id -u)" -eq 0 ] || SUDO="sudo"

if [ "${1:-}" != "--check" ]; then
    export DEBIAN_FRONTEND=noninteractive
    # The download policy of docker/wgetrc: llvm.sh makes wget calls of its own.
    if ! grep -q '^inet4_only = on' /etc/wgetrc 2> /dev/null; then
        printf '%s\n' 'inet4_only = on' 'tries = 5' 'waitretry = 10' 'retry_connrefused = on' \
            'timeout = 30' | ${SUDO} tee -a /etc/wgetrc > /dev/null
    fi
    ${SUDO} apt-get update
    ${SUDO} apt-get install -y --no-install-recommends ca-certificates cmake g++ git gnupg \
        lsb-release ninja-build python3.12 python3.12-venv software-properties-common wget
    # A sandbox restored from a saved setup already has the LLVM packages: llvm.sh, which checks
    # and fetches apt.llvm.org's key again, runs only when one is missing. The version checks
    # below still refuse packages that are not CI's.
    llvm_packages=(clang-20 llvm-20-dev libclang-20-dev clang-format-20)
    if ! dpkg -s "${llvm_packages[@]}" > /dev/null 2>&1; then
        if ! wget -nv -O /tmp/llvm.sh https://apt.llvm.org/llvm.sh; then
            echo "ERROR: apt.llvm.org is unreachable; allow it in the network access settings." >&2
            exit 1
        fi
        ${SUDO} bash /tmp/llvm.sh 20
        ${SUDO} apt-get update
    fi
    ${SUDO} apt-get install -y --no-install-recommends "${llvm_packages[@]}" libstdc++-14-dev
    ${SUDO} /usr/bin/python3.12 -m venv "${VENV}"
    ${SUDO} "${VENV}/bin/pip" install --quiet pytest==9.2.0
fi

mismatches=0
# A tool the analysis results depend on: a difference makes this machine something other than CI.
expect() { # <label> <expected prefix> <found>
    if [[ "$3" == "$2"* ]]; then
        echo "ok        $1: $3"
    else
        echo "MISMATCH  $1: expected $2, found ${3:-nothing}"
        mismatches=$((mismatches + 1))
    fi
}
# A tool that only drives the build or a side check: reported, never fatal.
note() { # <label> <expected prefix> <found>
    if [[ "$3" == "$2"* ]]; then echo "ok        $1: $3"; else echo "differs   $1: CI has $2, found ${3:-nothing}"; fi
}
version_of() { "$@" 2> /dev/null | grep -oE '[0-9]+\.[0-9]+(\.[0-9]+)?' | head -n 1 || true; }

expect "Ubuntu" "24.04" "$(. /etc/os-release && echo "${VERSION_ID}")"
expect "architecture" "x86_64" "$(uname -m)"
expect "clang-20 (compiles the analyzed sources)" "20.1.8" "$(version_of clang-20 --version)"
expect "LLVM libraries" "20.1.8" "$(version_of /usr/lib/llvm-20/bin/llvm-config --version)"
expect "libstdc++ clang-20 selects" "14" \
    "$(clang-20 -v -x c++ -E /dev/null 2>&1 | sed -n 's#^Selected GCC installation: .*/##p')"
expect "g++ (builds the project)" "13.3.0" "$(g++ -dumpfullversion 2> /dev/null || true)"
note "cmake" "3.28.3" "$(version_of cmake --version)"
note "ninja" "1.11.1" "$(version_of ninja --version)"
note "clang-format-20" "20.1.8" "$(version_of clang-format-20 --version)"
note "python (${VENV})" "3.12" "$(version_of "${VENV}/bin/python" --version)"
note "pytest (${VENV})" "9.2.0" "$(version_of "${VENV}/bin/python" -m pytest --version)"
echo "cores: $(getconf _NPROCESSORS_ONLN), memory: $(awk '/MemTotal/ {printf "%.0f GB", $2 / 1048576}' /proc/meminfo)"

if [ "${mismatches}" -ne 0 ]; then
    echo "ERROR: ${mismatches} version(s) differ from CI's: results from this machine are not CI's." >&2
    exit 1
fi
