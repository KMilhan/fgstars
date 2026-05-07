#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$REPO_ROOT"

fail_on_missing_bundle=0
fail_on_host_qt=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --fail-on-missing-bundle)
            fail_on_missing_bundle=1
            ;;
        --fail-on-host-qt)
            fail_on_host_qt=1
            ;;
        *)
            printf 'usage: %s [--fail-on-missing-bundle] [--fail-on-host-qt]\n' "$0" >&2
            exit 2
            ;;
    esac
    shift
done

binary="zig-out/bin/starstudio"
product_test=".zig-cache/cmake-debug/bin/test_starstudio_product"
legacy_ui_tests=(
    .zig-cache/cmake-debug/bin/test_starstudio_smoke
    .zig-cache/cmake-debug/bin/test_starstudio_targetfinder
)
plugin_root="zig-out/plugins"
fail=0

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

    for candidate in /usr/lib/qt6/plugins /usr/lib/qt/plugins; do
        if [[ -d "$candidate" ]]; then
            printf '%s\n' "$candidate"
            return
        fi
    done

    printf '/usr/lib/qt6/plugins\n'
}

system_plugin_root=$(resolve_system_plugin_root)

required_runtime_libs=(
    libQt6Core.so.6
    libQt6DBus.so.6
    libQt6Gui.so.6
    libQt6Widgets.so.6
)

required_product_plugins=(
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

optional_bundle_candidates=(
    platforminputcontexts/libcomposeplatforminputcontextplugin.so
    platforminputcontexts/libibusplatforminputcontextplugin.so
    xcbglintegrations/libqxcb-egl-integration.so
    xcbglintegrations/libqxcb-glx-integration.so
)

excluded_bundle_candidates=(
    platformthemes/libqgtk3.so
)

print_qt_libraries_for_binary() {
    local path=$1
    local label=$2

    if [[ ! -x "$path" ]]; then
        printf '%s=missing\n' "$label"
        return
    fi

    printf '%s_qt_libraries_begin\n' "$label"
    ldd "$path" | awk '{print $1}' | rg '^libQt6' | sort -u || true
    printf '%s_qt_libraries_end\n' "$label"

    printf '%s_kde_frameworks_begin\n' "$label"
    ldd "$path" | awk '{print $1}' | rg '^libKF6' | sort -u || true
    printf '%s_kde_frameworks_end\n' "$label"
}

report_host_qt_libraries_for_binary() {
    local path=$1
    local label=$2

    if [[ ! -x "$path" ]]; then
        printf '%s_host_qt_library_remains=unknown\n' "$label"
        return
    fi

    mapfile -t host_qt_libraries < <(
        ldd "$path" | awk '/libQt6/ && $3 ~ /^\/usr\/(lib|lib64)\// {print $1 " " $3}' | sort -u
    )

    if [[ "${#host_qt_libraries[@]}" -eq 0 ]]; then
        printf '%s_host_qt_library_remains=0\n' "$label"
        return
    fi

    printf '%s_host_qt_library_remains=1\n' "$label"
    printf '%s_host_qt_libraries_begin\n' "$label"
    for host_qt_library in "${host_qt_libraries[@]}"; do
        printf '%s_host_qt_library=%s\n' "$label" "$host_qt_library"
    done
    printf '%s_host_qt_libraries_end\n' "$label"

    if [[ "$fail_on_host_qt" -eq 1 && "$label" != legacy_* ]]; then
        fail=1
    fi
}

report_legacy_host_kde_frameworks_for_binary() {
    local path=$1
    local label=$2

    if [[ ! -x "$path" ]]; then
        printf '%s_host_kde_framework_remains=unknown\n' "$label"
        return
    fi

    mapfile -t host_kde_frameworks < <(
        ldd "$path" | awk '/libKF6/ && $3 ~ /^\/usr\/(lib|lib64)\// {print $1 " " $3}' | sort -u
    )

    if [[ "${#host_kde_frameworks[@]}" -eq 0 ]]; then
        printf '%s_host_kde_framework_remains=0\n' "$label"
        return
    fi

    printf '%s_host_kde_framework_remains=1\n' "$label"
    printf '%s_host_kde_frameworks_begin\n' "$label"
    for host_kde_framework in "${host_kde_frameworks[@]}"; do
        printf '%s_host_kde_framework=%s\n' "$label" "$host_kde_framework"
    done
    printf '%s_host_kde_frameworks_end\n' "$label"
}

check_plugin_candidate() {
    local relative_plugin=$1
    local requirement=$2
    local system_plugin="${system_plugin_root}/${relative_plugin}"
    local bundled_plugin="${plugin_root}/${relative_plugin}"

    if [[ -f "$system_plugin" ]]; then
        printf '%s_system_plugin=%s\n' "$requirement" "$system_plugin"
    else
        printf '%s_missing_system_plugin=%s\n' "$requirement" "$system_plugin" >&2
        if [[ "$requirement" == "required" ]]; then
            fail=1
        fi
    fi

    if [[ -f "$bundled_plugin" ]]; then
        printf '%s_bundled_plugin=%s\n' "$requirement" "$bundled_plugin"
    else
        printf '%s_missing_bundled_plugin=%s\n' "$requirement" "$bundled_plugin"
        if [[ "$requirement" == "required" && "$fail_on_missing_bundle" -eq 1 ]]; then
            fail=1
        fi
    fi
}

printf 'qt_runtime_surface=starstudio\n'
printf 'binary=%s\n' "$binary"
printf 'plugin_root=%s\n' "$plugin_root"
printf 'system_plugin_root=%s\n' "$system_plugin_root"
printf 'mode=%s\n' "$([[ "$fail_on_missing_bundle" -eq 1 || "$fail_on_host_qt" -eq 1 ]] && printf strict || printf report)"
printf 'missing_bundle_policy=%s\n' "$([[ "$fail_on_missing_bundle" -eq 1 ]] && printf fail || printf report)"
printf 'host_qt_policy=%s\n' "$([[ "$fail_on_host_qt" -eq 1 ]] && printf fail || printf report)"

if [[ ! -x "$binary" ]]; then
    printf 'missing_executable=%s\n' "$binary" >&2
    exit 1
fi

print_qt_libraries_for_binary "$binary" "product"
report_host_qt_libraries_for_binary "$binary" "product"

for lib in "${required_runtime_libs[@]}"; do
    if ldd "$binary" | awk '{print $1}' | rg -qx "$lib"; then
        printf 'required_runtime_lib=%s:present\n' "$lib"
    else
        printf 'required_runtime_lib=%s:missing\n' "$lib" >&2
        fail=1
    fi
done

printf 'qt_runtime_system_paths_begin\n'
ldd "$binary" | awk '/libQt6/ {print $3}' | sort -u || true
printf 'qt_runtime_system_paths_end\n'

printf 'required_product_plugins_begin\n'
for relative_plugin in "${required_product_plugins[@]}"; do
    check_plugin_candidate "$relative_plugin" "required"
done
printf 'required_product_plugins_end\n'

printf 'optional_bundle_candidates_begin\n'
for relative_plugin in "${optional_bundle_candidates[@]}"; do
    check_plugin_candidate "$relative_plugin" "optional"
done
printf 'optional_bundle_candidates_end\n'

printf 'excluded_bundle_candidates_begin\n'
for relative_plugin in "${excluded_bundle_candidates[@]}"; do
    bundled_plugin="${plugin_root}/${relative_plugin}"
    if [[ -f "$bundled_plugin" ]]; then
        printf 'excluded_bundled_plugin=%s\n' "$bundled_plugin" >&2
        fail=1
    else
        printf 'excluded_plugin_not_bundled=%s\n' "$bundled_plugin"
    fi
done
printf 'excluded_bundle_candidates_end\n'

print_qt_libraries_for_binary "$product_test" "product_test"
report_host_qt_libraries_for_binary "$product_test" "product_test"

for legacy_ui_test in "${legacy_ui_tests[@]}"; do
    legacy_label=$(basename "$legacy_ui_test" | tr '-' '_')
    print_qt_libraries_for_binary "$legacy_ui_test" "legacy_${legacy_label}"
    report_host_qt_libraries_for_binary "$legacy_ui_test" "legacy_${legacy_label}"
    report_legacy_host_kde_frameworks_for_binary "$legacy_ui_test" "legacy_${legacy_label}"
done

if [[ -d "$plugin_root" ]]; then
    printf 'bundled_plugins_begin\n'
    find "$plugin_root" -maxdepth 2 -type f | sort
    printf 'bundled_plugins_end\n'
else
    printf 'bundled_plugins=none\n'
fi

if [[ "$fail" -ne 0 ]]; then
    exit 1
fi
