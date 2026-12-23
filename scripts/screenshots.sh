#!/usr/bin/env bash
# Regenerate the screenshots used in the README.
#
# The application can render its own screens (--capture) without a display
# server, so the images are reproducible from a clean checkout.
set -euo pipefail

project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${DUPLEO_BUILD_DIR:-${project_dir}/build}"
output_dir="${DUPLEO_SCREENSHOT_DIR:-${project_dir}/docs/screenshots}"
platform="${DUPLEO_CAPTURE_PLATFORM:-offscreen}"

if [[ ! -x "${build_dir}/dupleo" ]]; then
    "${project_dir}/scripts/build.sh"
fi
mkdir -p "${output_dir}"

work="$(mktemp -d)"
trap 'rm -rf "${work}"' EXIT

capture() {
    local stage="$1" name="$2" language="${3:-system}"
    local config="${work}/config-${name}"
    mkdir -p "${config}/dupleo"
    printf '[ui]\nlanguage=%s\n' "${language}" > "${config}/dupleo/Dupleo.conf"
    XDG_STATE_HOME="${work}/state-${name}" XDG_CONFIG_HOME="${config}" \
        QT_QPA_PLATFORM="${platform}" QT_QUICK_BACKEND=software \
        "${build_dir}/dupleo" --capture "${output_dir}/${name}.png" --capture-stage "${stage}" >/dev/null 2>&1
    if command -v magick >/dev/null; then
        magick "${output_dir}/${name}.png" -strip -define png:compression-level=9 "${output_dir}/${name}.png"
    fi
    printf 'captured %s\n' "${name}.png"
}

capture landing landing en
capture flip flip en
capture review review en
capture preview preview en
capture compare compare en
capture assign assign en
capture order order en
capture scanner scanner en
capture settings settings en
capture sessions sessions en
capture review review-de de
capture review review-sl sl
