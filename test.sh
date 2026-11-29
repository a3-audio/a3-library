#!/bin/bash
# SPDX-FileCopyrightText: 2026 Raphael Eismann
# SPDX-License-Identifier: GPL-3.0-or-later
# test.sh — configure, build with nice -n 19 (a build on a rig is load), run ctest; prints when the
# runner was built, so a green claim can be checked (ctest runs, it does not build).
#   ./test.sh [ctest args]
# JUCE is found via CMAKE_PREFIX_PATH (default ~/local/juce); JOBS sets build parallelism (default 2);
# A3_LIBRARY_BUILD moves the build directory (default build/).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
BUILD="${A3_LIBRARY_BUILD:-$HERE/build}"
RUNNER="$BUILD/tests/a3-library-tests"
SPATIAL_RUNNER="$BUILD/tests/a3-spatial-tests"

cmake -S "$HERE" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="${CMAKE_PREFIX_PATH:-$HOME/local/juce}" >/dev/null
nice -n 19 cmake --build "$BUILD" -j"${JOBS:-2}"
echo "=== a3-library-tests built $(date -r "$RUNNER" '+%F %T') ==="
echo "=== a3-spatial-tests built $(date -r "$SPATIAL_RUNNER" '+%F %T') ==="
ctest --test-dir "$BUILD" --output-on-failure "$@"
