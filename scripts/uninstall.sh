#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${DUPLEO_BUILD_DIR:-${project_dir}/build}"
manifest="$build_dir/install_manifest.txt"
if [[ ! -f "$manifest" ]]; then
    printf '%s\n' "No CMake installation manifest exists at $manifest" >&2
    exit 1
fi
while IFS= read -r path || [[ -n "$path" ]]; do
    case "$path" in
        */bin/dupleo|*/applications/dupleo.desktop|*/icons/hicolor/scalable/apps/dupleo.svg|*/dupleo/translations/dupleo_*.qm|*/share/doc/dupleo/*)
            if [[ -f "$path" || -L "$path" ]]; then
                unlink -- "$path"
            fi
            ;;
        *)
            printf 'Skipping unexpected manifest entry %s\n' "$path" >&2
            ;;
    esac
done < "$manifest"
