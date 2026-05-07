#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$REPO_ROOT"

destination=${1:-zig-out/plugins}

resolve_system_plugin_root() {
    if [[ -n "${QT_PLUGIN_SOURCE_DIR:-}" ]]; then
        printf '%s\n' "$QT_PLUGIN_SOURCE_DIR"
        return
    fi

    local repo_qt_plugin_root="${REPO_ROOT}/.zig-cache/qt-prefix/plugins"
    if [[ -f "${repo_qt_plugin_root}/platforms/libqxcb.so" &&
          -f "${repo_qt_plugin_root}/imageformats/libqsvg.so" &&
          -f "${repo_qt_plugin_root}/iconengines/libqsvgicon.so" &&
          -f "${repo_qt_plugin_root}/sqldrivers/libqsqlite.so" ]]; then
        printf '%s\n' "${REPO_ROOT}/.zig-cache/qt-prefix/plugins"
        return
    fi

    if command -v qtpaths6 >/dev/null 2>&1; then
        qtpaths6 --plugin-dir
        return
    fi

    if [[ -x /usr/lib/qt6/bin/qtpaths6 ]]; then
        /usr/lib/qt6/bin/qtpaths6 --plugin-dir
        return
    fi

    if command -v qtpaths >/dev/null 2>&1; then
        qtpaths --plugin-dir
        return
    fi

    for candidate in /usr/lib/qt6/plugins /usr/lib/qt/plugins; do
        if [[ -d "$candidate" ]]; then
            printf '%s\n' "$candidate"
            return
        fi
    done

    printf '/usr/lib/qt6/plugins\n'
}

source_root=$(resolve_system_plugin_root)
fail=0

required_plugins=(
    platforms/libqxcb.so
    platforms/libqwayland.so
    imageformats/libqgif.so
    imageformats/libqico.so
    imageformats/libqjpeg.so
    imageformats/libqsvg.so
    iconengines/libqsvgicon.so
    platformthemes/libqxdgdesktopportal.so
    sqldrivers/libqsqlite.so
    wayland-graphics-integration-client/libdmabuf-server.so
    wayland-graphics-integration-client/libdrm-egl-server.so
    wayland-graphics-integration-client/libqt-plugin-wayland-egl.so
    wayland-graphics-integration-client/libshm-emulation-server.so
    wayland-decoration-client/libadwaita.so
    wayland-shell-integration/libxdg-shell.so
)

omitted_optional_plugins=(
    platforminputcontexts/libcomposeplatforminputcontextplugin.so
    platforminputcontexts/libibusplatforminputcontextplugin.so
    xcbglintegrations/libqxcb-egl-integration.so
    xcbglintegrations/libqxcb-glx-integration.so
)

excluded_plugins=(
    platformthemes/libqgtk3.so
)

copy_plugin() {
    local relative_plugin=$1
    local required=$2
    local source_plugin="${source_root}/${relative_plugin}"
    local destination_plugin="${destination}/${relative_plugin}"

    if [[ ! -f "$source_plugin" ]]; then
        printf '%s_missing_source_plugin=%s\n' "$required" "$source_plugin" >&2
        if [[ "$required" == "required" ]]; then
            fail=1
        fi
        return
    fi

    mkdir -p "$(dirname "$destination_plugin")"
    cp -a "$source_plugin" "$destination_plugin"
    printf '%s_copied_plugin=%s\n' "$required" "$destination_plugin"
}

printf 'qt_plugin_bundle=starstudio\n'
printf 'source_root=%s\n' "$source_root"
printf 'destination=%s\n' "$destination"

for relative_plugin in "${required_plugins[@]}"; do
    copy_plugin "$relative_plugin" "required"
done

for relative_plugin in "${omitted_optional_plugins[@]}"; do
    destination_plugin="${destination}/${relative_plugin}"
    rm -f "$destination_plugin"
    printf 'omitted_optional_plugin=%s\n' "$destination_plugin"
done

for relative_plugin in "${excluded_plugins[@]}"; do
    destination_plugin="${destination}/${relative_plugin}"
    rm -f "$destination_plugin"
    printf 'excluded_plugin=%s\n' "$destination_plugin"
done

if [[ "$fail" -ne 0 ]]; then
    exit 1
fi
