#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${DUPLEO_BUILD_DIR:-${project_dir}/build}"
cmake -S "$project_dir" -B "$build_dir" -DCMAKE_BUILD_TYPE="${DUPLEO_BUILD_TYPE:-Release}" "$@"
cmake --build "$build_dir" --parallel "${DUPLEO_BUILD_JOBS:-4}"
ctest --test-dir "$build_dir" --output-on-failure
