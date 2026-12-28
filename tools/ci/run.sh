#!/usr/bin/env bash
# run.sh JOB: one job of the continuous integration, inside an Arch Linux container.
#
#   run.sh host | host-san | mingw-x64 | mingw-i686 | mingw-x64-san | mingw-x64-release
#       installs what the preset needs, then configures, builds and tests it
#   run.sh checks
#       the Python suites of re/tests and oracle/tests, then tools/lint/tidy.sh
#
# .github/workflows/ci.yml starts each job as
#   docker run --rm -v "$PWD":/w -w /w archlinux:latest tools/ci/run.sh JOB
# and the same line with podman, in a fresh clone, rehearses a job on a workstation. Arch is the
# distribution the port is developed on, so the compilers, clang and Wine are the ones the code is
# held to. The game's files are never in the repository: every test that reads them skips here.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."

job=${1-}
case "$job" in
host | host-san) packages=(gcc) ;;
mingw-x64 | mingw-i686 | mingw-x64-san | mingw-x64-release)
    packages=(mingw-w64-gcc wine xorg-server-xvfb xorg-xauth)
    ;;
checks) packages=(gcc mingw-w64-gcc clang python-pytest python-capstone) ;;
*)
    sed -n '2,7s/^# \{0,1\}//p' "$0" >&2
    exit 2
    ;;
esac

step() { printf '\n== %s\n' "$*"; }

step "packages"
pacman -Syu --noconfirm --needed --noprogressbar git cmake ninja python "${packages[@]}"
# The checkout belongs to the runner's account and the container runs as root.
git config --global --add safe.directory "$PWD"

build() {
    step "configure $1"
    cmake --preset "$1"
    step "build $1"
    cmake --build --preset "$1"
}

if [ "$job" != checks ]; then
    build "$job"
    step "test $job"
    ctest --preset "$job" --output-on-failure
    exit
fi

# The hygiene tests read the Windows build's objects, and the analyser reads the compile commands
# of both builds.
build mingw-x64
step "configure host"
cmake --preset host
step "re/tests"
python -m pytest re/tests -q
step "oracle/tests"
python -m pytest oracle/tests -q
step "tools/lint/tidy.sh"
IS_TIDY_JOBS=$(nproc) tools/lint/tidy.sh
