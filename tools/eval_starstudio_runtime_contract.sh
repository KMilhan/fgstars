#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$REPO_ROOT"

binary="zig-out/bin/starstudio"
citydb="zig-out/share/starstudio/citydb.sqlite"
launch_smoke=0

if [[ "${1:-}" == "--launch-smoke" ]]; then
    launch_smoke=1
elif [[ $# -gt 0 ]]; then
    printf 'usage: %s [--launch-smoke]\n' "$0" >&2
    exit 2
fi

fail=0

check_file() {
    local path=$1
    local description=$2

    if [[ ! -s "$path" ]]; then
        printf 'missing_%s=%s\n' "$description" "$path" >&2
        fail=1
        return
    fi

    printf '%s=%s\n' "$description" "$path"
}

check_file "$binary" "starstudio_binary"
if [[ -e "$binary" && ! -x "$binary" ]]; then
    printf 'not_executable=%s\n' "$binary" >&2
    fail=1
fi
check_file "$citydb" "citydb"

if rg -q 'target_link_libraries\((starstudio|starstudio_[A-Za-z0-9_]+)[^\n]*KStarsLib' \
    kstars/CMakeLists.txt kstars/starstudio/CMakeLists.txt; then
    printf 'target_boundary=starstudio_links_kstarslib\n'
    printf 'legacy_starstudio_boundary=1\n' >&2
    fail=1
else
    printf 'target_boundary=starstudio_qt_only_shell\n'
fi

if [[ -x "$binary" ]]; then
    kde_runtime=$(ldd "$binary" | awk '{print $1}' | rg '^libKF6' | sort -u || true)
    printf 'runtime_kde_frameworks_begin\n'
    printf '%s\n' "$kde_runtime"
    printf 'runtime_kde_frameworks_end\n'
    if [[ -n "$kde_runtime" ]]; then
        printf 'runtime_kde_frameworks_present=1\n' >&2
        fail=1
    fi

    printf 'runtime_qt_libraries_begin\n'
    ldd "$binary" | awk '{print $1}' | rg '^libQt6' | sort -u || true
    printf 'runtime_qt_libraries_end\n'

    printf 'runtime_astronomy_device_image_libraries_begin\n'
    ldd "$binary" | awk '{print $1}' \
        | rg '^(libcfitsio|libwcs|libindi|libnova|libraw|libXISF|libopencv|libstellarsolver|libgsl|libcblas|libz|libcurl)' \
        | sort -u || true
    printf 'runtime_astronomy_device_image_libraries_end\n'
fi

printf 'configure_source_surface_begin\n'
if [[ -f .zig-cache/cmake-debug/CMakeCache.txt ]]; then
    rg -n '^(CFITSIO|INDI|NOVA|WCSLIB|LibRaw|LibXISF|OpenCV|StellarSolver|GSL|CURL|ZLIB|Qt6|KF6).*:(PATH|FILEPATH)=' \
        .zig-cache/cmake-debug/CMakeCache.txt \
        | sed 's/^/cache: /' || true
else
    printf 'cache_missing=.zig-cache/cmake-debug/CMakeCache.txt\n'
fi
printf 'configure_source_surface_end\n'

if [[ "$launch_smoke" -eq 1 ]]; then
    mkdir -p .artifacts
    log=.artifacts/starstudio-runtime-contract-launch.log

    set +e
    xvfb-run -a timeout 10s "$binary" >"$log" 2>&1
    rc=$?
    set -e

    printf 'launch_smoke_exit=%s\n' "$rc"
    printf 'launch_smoke_log=%s\n' "$log"

    if [[ "$rc" -ne 0 && "$rc" -ne 124 ]]; then
        printf 'launch_smoke_unexpected_exit=%s\n' "$rc" >&2
        fail=1
    fi

    if rg -q 'citydb\.sqlite|Critical File Not Found|KStars cannot run properly|It appears that your setup is broken' "$log"; then
        printf 'launch_smoke_citydb_error=1\n' >&2
        fail=1
    else
        printf 'launch_smoke_citydb_error=0\n'
    fi
fi

if [[ "$fail" -ne 0 ]]; then
    exit 1
fi
