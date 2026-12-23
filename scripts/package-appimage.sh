#!/usr/bin/env bash
# Build a self-contained AppImage of Dupleo.
#
# The AppDir is staged with "cmake --install", then linuxdeploy copies the Qt,
# Kirigami and system libraries, the Qt plugins and the QML modules the
# interface imports. The tools are cached in the build tree and downloaded only
# when they are missing from the cache.
set -euo pipefail
umask 022

project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${DUPLEO_BUILD_DIR:-${project_dir}/build}"
tool_dir="${DUPLEO_TOOL_CACHE:-${build_dir}/appimage-tools}"
output_dir="${DUPLEO_OUTPUT_DIR:-${build_dir}/packages}"
app_dir="${build_dir}/AppDir"
arch="${DUPLEO_APPIMAGE_ARCH:-x86_64}"

version="$(sed -n 's/^project(dupleo VERSION \([0-9.]*\).*/\1/p' "${project_dir}/CMakeLists.txt")"
version="${version:-0.0.0}"

fetch_tool() {
    local name="$1" url="$2"
    local target="${tool_dir}/${name}"
    if [[ -x "${target}/AppRun" || -e "${target}/usr/bin/${name}" ]]; then
        return
    fi
    printf 'Fetching %s\n' "${name}" >&2
    mkdir -p "${target}"
    curl --fail --location --silent --show-error --output "${target}/${name}.AppImage" "${url}"
    chmod +x "${target}/${name}.AppImage"
    (cd "${target}" && "${target}/${name}.AppImage" --appimage-extract >/dev/null)
    cp -a "${target}/squashfs-root/." "${target}/"
    rm -rf "${target}/squashfs-root" "${target}/${name}.AppImage"
}

"${project_dir}/scripts/build.sh"

fetch_tool linuxdeploy \
    "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-${arch}.AppImage"
fetch_tool linuxdeploy-plugin-qt \
    "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-${arch}.AppImage"

rm -rf "${app_dir}"
DESTDIR="${app_dir}" cmake --install "${build_dir}" --prefix /usr >/dev/null

# Launcher metadata and icon belong in the AppDir root.
install -Dm644 "${project_dir}/packaging/dupleo.desktop" "${app_dir}/dupleo.desktop"
install -Dm644 "${project_dir}/resources/icons/dupleo.svg" "${app_dir}/dupleo.svg"
cp "${app_dir}/dupleo.svg" "${app_dir}/.DirIcon"

# Qt plugin types that are neither referenced by the binary nor deployed by the
# Qt plugin, but are needed at runtime: the Wayland buffer integrations (without
# them a Wayland session aborts in the graphics backend) and the SVG icon engine.
plugins_root="$(qmake6 -query QT_INSTALL_PLUGINS 2>/dev/null || echo /usr/lib/x86_64-linux-gnu/qt6/plugins)"
for specification in \
    "iconengines/libqsvgicon.so" \
    "wayland-graphics-integration-client/libqt-plugin-wayland-egl.so" \
    "wayland-graphics-integration-client/libshm-emulation-server.so"; do
    source_file="${plugins_root}/${specification}"
    [[ -f "${source_file}" ]] || continue
    install -Dm755 "${source_file}" "${app_dir}/usr/plugins/${specification}"
done

# The Breeze style modules are selected at runtime instead of being imported
# from QML, so the import scanner does not see them.
qml_root="$(qmake6 -query QT_INSTALL_QML 2>/dev/null || echo /usr/lib/x86_64-linux-gnu/qt6/qml)"
extra_libraries=()
for module in org/kde/breeze org/kde/desktop; do
    [[ -d "${qml_root}/${module}" ]] || continue
    install -d "${app_dir}/usr/qml/$(dirname "${module}")"
    cp -a "${qml_root}/${module}" "${app_dir}/usr/qml/${module}"
    for library in "${qml_root}/${module}"/*.so; do
        [[ -f "${library}" ]] && extra_libraries+=(--library "${library}")
    done
done

export ARCH="${arch}"
export QMAKE="$(command -v qmake6 || command -v qmake)"
export QML_SOURCES_PATHS="${project_dir}/src/qml"
export EXTRA_PLATFORM_PLUGINS="libqwayland.so;libqoffscreen.so"
export EXTRA_QT_PLUGINS="iconengines;imageformats;xcbglintegrations;wayland-graphics-integration-client;wayland-shell-integration;wayland-decoration-client;platformthemes;platforminputcontexts"
export OUTPUT="${output_dir}/Dupleo-${version}-${arch}.AppImage"
export NO_STRIP=1
mkdir -p "${output_dir}"

cd "${build_dir}"
PATH="${tool_dir}/linuxdeploy-plugin-qt/usr/bin:${tool_dir}/linuxdeploy/usr/bin:${PATH}" \
    "${tool_dir}/linuxdeploy/usr/bin/linuxdeploy" \
    --appdir "${app_dir}" \
    --executable "${app_dir}/usr/bin/dupleo" \
    --desktop-file "${app_dir}/dupleo.desktop" \
    --icon-file "${app_dir}/dupleo.svg" \
    "${extra_libraries[@]}" \
    --plugin qt \
    --output appimage

ls -la "${OUTPUT}"
