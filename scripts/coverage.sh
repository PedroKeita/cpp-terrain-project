#!/usr/bin/env bash
# Builds the core with gcov, runs every test and writes a coverage report.
# Fails when line coverage drops below the threshold (default 80%).
# Needs GCC, CMake >= 3.25, Ninja and gcovr: run it on Linux, in CI or in the Docker image.
set -euo pipefail

THRESHOLD="${COVERAGE_THRESHOLD:-80}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

cmake --workflow --preset coverage
mkdir -p out/coverage-report
gcovr --root . --object-directory out/coverage --filter 'src/' \
      --txt --html-details out/coverage-report/index.html \
      --fail-under-line "$THRESHOLD"
echo "HTML report: out/coverage-report/index.html"
