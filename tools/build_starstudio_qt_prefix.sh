#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$REPO_ROOT"

build_root=${1:-.zig-cache/qt-build}
prefix=${2:-.zig-cache/qt-prefix}
source_root=${3:-.zig-cache/qt-src}

qtbase_source="${source_root}/qtbase"
qtsvg_source="${source_root}/qtsvg"
qtwayland_source="${source_root}/qtwayland"
qtbase_build="${build_root}/qtbase"
qtsvg_build="${build_root}/qtsvg"
qtwayland_build="${build_root}/qtwayland"
absolute_prefix=$(realpath -m "$prefix")
configure_stamp="${qtbase_build}/starstudio-configure-args.txt"

qtbase_configure_args=(
    -prefix "$absolute_prefix"
    -release
    -shared
    -opensource
    -confirm-license
    -nomake examples
    -nomake tests
    -warnings-are-errors
    -ccache
    -no-glib
    -no-icu
    -no-libb2
    -mimetype-database-compression none
    -qt-doubleconversion
    -qt-freetype
    -qt-harfbuzz
    -qt-libjpeg
    -qt-libmd4c
    -qt-libpng
    -qt-pcre
    -qt-sqlite
    -qt-zlib
    --
    -DQT_BUILD_EXAMPLES=OFF
    -DQT_BUILD_TESTS=OFF
    -DFEATURE_cups=OFF
    -DFEATURE_gtk3=OFF
    -DFEATURE_liburing=OFF
    -DFEATURE_zstd=OFF
)

required_outputs=(
    "${absolute_prefix}/lib/cmake/Qt6/Qt6Config.cmake"
    "${absolute_prefix}/lib/libQt6Core.so"
    "${absolute_prefix}/lib/libQt6Gui.so"
    "${absolute_prefix}/lib/libQt6Widgets.so"
    "${absolute_prefix}/lib/libQt6Svg.so"
    "${absolute_prefix}/lib/libQt6SvgWidgets.so"
    "${absolute_prefix}/plugins/platforms/libqxcb.so"
    "${absolute_prefix}/plugins/platforms/libqwayland.so"
    "${absolute_prefix}/plugins/platformthemes/libqxdgdesktopportal.so"
    "${absolute_prefix}/plugins/wayland-graphics-integration-client/libdmabuf-server.so"
    "${absolute_prefix}/plugins/wayland-graphics-integration-client/libdrm-egl-server.so"
    "${absolute_prefix}/plugins/wayland-graphics-integration-client/libqt-plugin-wayland-egl.so"
    "${absolute_prefix}/plugins/wayland-graphics-integration-client/libshm-emulation-server.so"
    "${absolute_prefix}/plugins/wayland-decoration-client/libadwaita.so"
    "${absolute_prefix}/plugins/wayland-shell-integration/libxdg-shell.so"
    "${absolute_prefix}/plugins/imageformats/libqgif.so"
    "${absolute_prefix}/plugins/imageformats/libqico.so"
    "${absolute_prefix}/plugins/imageformats/libqjpeg.so"
    "${absolute_prefix}/plugins/imageformats/libqsvg.so"
    "${absolute_prefix}/plugins/iconengines/libqsvgicon.so"
    "${absolute_prefix}/plugins/sqldrivers/libqsqlite.so"
    "${absolute_prefix}/plugins/xcbglintegrations/libqxcb-egl-integration.so"
    "${absolute_prefix}/plugins/xcbglintegrations/libqxcb-glx-integration.so"
)

all_required_outputs_present() {
    local required_output

    for required_output in "${required_outputs[@]}"; do
        if [[ ! -e "$required_output" ]]; then
            return 1
        fi
    done

    return 0
}

print_required_outputs() {
    local required_output

    for required_output in "${required_outputs[@]}"; do
        printf 'qt_prefix_output=%s\n' "$required_output"
    done
}

if [[ ! -x "${qtbase_source}/configure" ]]; then
    printf 'missing_qtbase_configure=%s\n' "${qtbase_source}/configure" >&2
    exit 1
fi

if [[ ! -f "${qtsvg_source}/CMakeLists.txt" ]]; then
    printf 'missing_qtsvg_source=%s\n' "${qtsvg_source}/CMakeLists.txt" >&2
    exit 1
fi

if [[ ! -f "${qtwayland_source}/CMakeLists.txt" ]]; then
    printf 'missing_qtwayland_source=%s\n' "${qtwayland_source}/CMakeLists.txt" >&2
    exit 1
fi

printf 'qt_prefix=starstudio\n'
printf 'qtbase_source=%s\n' "$qtbase_source"
printf 'qtsvg_source=%s\n' "$qtsvg_source"
printf 'qtwayland_source=%s\n' "$qtwayland_source"
printf 'qtbase_build=%s\n' "$qtbase_build"
printf 'qtsvg_build=%s\n' "$qtsvg_build"
printf 'qtwayland_build=%s\n' "$qtwayland_build"
printf 'qt_prefix_dir=%s\n' "$absolute_prefix"

mkdir -p "$qtbase_build"

desired_configure_args=$(printf '%s\n' "${qtbase_configure_args[@]}")
if [[ -f "${qtbase_build}/CMakeCache.txt" ]] \
   && [[ -f "$configure_stamp" && "$(cat "$configure_stamp")" == "$desired_configure_args" ]] \
   && all_required_outputs_present; then
    printf 'qt_prefix_status=reuse\n'
    print_required_outputs
    exit 0
fi

if [[ -f "${qtbase_build}/CMakeCache.txt" ]] \
   && [[ ! -f "$configure_stamp" || "$(cat "$configure_stamp")" != "$desired_configure_args" ]]; then
    printf 'qt_prefix_reconfigure=configure_args_changed\n'
    rm -rf "$qtbase_build" "$qtsvg_build" "$qtwayland_build" "$absolute_prefix"
    mkdir -p "$qtbase_build"
fi

if [[ ! -f "${qtbase_build}/CMakeCache.txt" ]]; then
    (
        cd "$qtbase_build"
        "${REPO_ROOT}/${qtbase_source}/configure" "${qtbase_configure_args[@]}"
    )
    printf '%s\n' "${qtbase_configure_args[@]}" > "$configure_stamp"
fi

cmake --build "$qtbase_build" --parallel "$(nproc)"
cmake --install "$qtbase_build"

build_qt_module() {
    local module_name=$1
    local module_source=$2
    local module_build=$3

    mkdir -p "$module_build"

    if [[ ! -f "${module_build}/CMakeCache.txt" ]]; then
        (
            cd "$module_build"
            "${absolute_prefix}/bin/qt-configure-module" "${REPO_ROOT}/${module_source}" \
                -- \
                -DCMAKE_BUILD_TYPE=Release \
                -DQT_BUILD_EXAMPLES=OFF \
                -DQT_BUILD_TESTS=OFF \
                -DWARNINGS_ARE_ERRORS=ON
        )
    fi

    cmake --build "$module_build" --parallel "$(nproc)"
    cmake --install "$module_build"
    printf 'qt_prefix_module=%s\n' "$module_name"
}

build_qt_module qtsvg "$qtsvg_source" "$qtsvg_build"
build_qt_module qtwayland "$qtwayland_source" "$qtwayland_build"

for required_output in "${required_outputs[@]}"; do
    if [[ ! -e "$required_output" ]]; then
        printf 'missing_qt_prefix_output=%s\n' "$required_output" >&2
        exit 1
    fi
    printf 'qt_prefix_output=%s\n' "$required_output"
done
