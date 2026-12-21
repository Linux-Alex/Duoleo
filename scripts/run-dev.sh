#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${DUPLEO_BUILD_DIR:-${project_dir}/build}"
if [[ ! -x "$build_dir/dupleo" ]]; then
    "$project_dir/scripts/build.sh"
fi
exec "$build_dir/dupleo" "$@"
