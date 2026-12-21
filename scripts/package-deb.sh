#!/usr/bin/env bash
set -euo pipefail
umask 022

project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${DUPLEO_BUILD_DIR:-${project_dir}/build}"
"$project_dir/scripts/build.sh"
cpack --config "$build_dir/CPackConfig.cmake" -G DEB -B "$build_dir/packages"
