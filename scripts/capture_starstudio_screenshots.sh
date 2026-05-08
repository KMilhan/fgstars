#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
REPO_ROOT=$(cd -- "${SCRIPT_DIR}/.." && pwd)
BUILD_DIR=${STARSTUDIO_SCREENSHOT_BUILD_DIR:-"${REPO_ROOT}/.zig-cache/starstudio-screenshots-makefiles"}
OUTPUT_DIR=${STARSTUDIO_SCREENSHOT_OUTPUT_DIR:-"${REPO_ROOT}/.artifacts/starstudio-screenshots/$(date +%Y%m%d-%H%M%S)"}
STARSTUDIO_SCREENSHOT_SCREEN=${STARSTUDIO_SCREENSHOT_SCREEN:-1920x1200x24}
SCREENSHOT_TEST_REGEX='^(TestStarStudioProductBoundary|TestStarStudioDevelopmentScreenshots)$'

if [[ -z "${STARSTUDIO_SCREENSHOT_FOREGROUND+x}" ]]; then
    if [[ -n "${DISPLAY:-}" ]]; then
        STARSTUDIO_SCREENSHOT_FOREGROUND=1
    else
        STARSTUDIO_SCREENSHOT_FOREGROUND=0
    fi
fi

if [[ -d "${REPO_ROOT}/zig-out/plugins" ]]; then
    export QT_PLUGIN_PATH="${REPO_ROOT}/zig-out/plugins${QT_PLUGIN_PATH:+:${QT_PLUGIN_PATH}}"
fi

if [[ -d "${REPO_ROOT}/zig-out/lib/fonts" ]]; then
    export QT_QPA_FONTDIR="${REPO_ROOT}/zig-out/lib/fonts"
fi

if [[ -f "${BUILD_DIR}/CMakeCache.txt" ]] \
   && ! rg -q '^CMAKE_GENERATOR:INTERNAL=Unix Makefiles$' "${BUILD_DIR}/CMakeCache.txt"; then
    rm -rf "${BUILD_DIR}"
fi

cmake -S "${REPO_ROOT}" -B "${BUILD_DIR}" -G "Unix Makefiles" \
    -DCMAKE_BUILD_TYPE=Debug \
    -DFIX_WARNINGS=ON \
    -DBUILD_TESTING=ON

cmake --build "${BUILD_DIR}" --target \
    test_starstudio_product \
    test_starstudio_targetfinder \
    starstudio \
    -- -j"$(nproc)"

run_screenshot_tests() {
    ctest --test-dir "${BUILD_DIR}" \
        -R "${SCREENSHOT_TEST_REGEX}" \
        --output-on-failure
}

if [[ "${STARSTUDIO_SCREENSHOT_FOREGROUND}" == "1" ]]; then
    run_screenshot_tests
elif command -v xvfb-run >/dev/null 2>&1 && command -v dbus-run-session >/dev/null 2>&1; then
    export BUILD_DIR SCREENSHOT_TEST_REGEX STARSTUDIO_SCREENSHOT_SCREEN
    dbus-run-session -- xvfb-run -a -s "-screen 0 ${STARSTUDIO_SCREENSHOT_SCREEN}" \
        bash -c 'ctest --test-dir "${BUILD_DIR}" -R "${SCREENSHOT_TEST_REGEX}" --output-on-failure'
elif command -v xvfb-run >/dev/null 2>&1; then
    export BUILD_DIR SCREENSHOT_TEST_REGEX STARSTUDIO_SCREENSHOT_SCREEN
    xvfb-run -a -s "-screen 0 ${STARSTUDIO_SCREENSHOT_SCREEN}" \
        bash -c 'ctest --test-dir "${BUILD_DIR}" -R "${SCREENSHOT_TEST_REGEX}" --output-on-failure'
else
    echo "ERROR: no foreground DISPLAY and xvfb-run is not available." >&2
    exit 1
fi

mkdir -p "${OUTPUT_DIR}"

copy_screenshots() {
    local source_dir=$1
    if [[ -d "${source_dir}" ]]; then
        find "${source_dir}" -maxdepth 1 -type f -name '*.png' -print0 \
            | xargs -0 -r cp -t "${OUTPUT_DIR}"
    fi
}

copy_screenshots "${BUILD_DIR}/Tests/starstudio/.artifacts/starstudio-product"
copy_screenshots "${BUILD_DIR}/Tests/kstars_ui/.artifacts/star-studio-shell"
copy_screenshots "${BUILD_DIR}/Tests/kstars_ui/.artifacts/star-studio-essential-simulator"

if ! find "${OUTPUT_DIR}" -maxdepth 1 -type f -name '*.png' | grep -q .; then
    echo "ERROR: screenshot tests passed but no PNG files were collected from ${BUILD_DIR}." >&2
    exit 1
fi

mkdir -p "${REPO_ROOT}/.artifacts/starstudio-screenshots"
ln -sfn "${OUTPUT_DIR}" "${REPO_ROOT}/.artifacts/starstudio-screenshots/latest"

echo "screenshots_dir=${OUTPUT_DIR}"
find "${OUTPUT_DIR}" -maxdepth 1 -type f -name '*.png' -printf '%f\n' | sort
