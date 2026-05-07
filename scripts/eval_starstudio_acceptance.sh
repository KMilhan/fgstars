#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
REPO_ROOT=$(cd -- "${SCRIPT_DIR}/.." && pwd)
BUILD_DIR=${BUILD_DIR:-"${REPO_ROOT}/build-tests"}
ACCEPTANCE_BUILD_DIR=${STARSTUDIO_ACCEPTANCE_BUILD_DIR:-"${REPO_ROOT}/.zig-cache/starstudio-acceptance-makefiles"}

STARSTUDIO_REGEX='^(TestStarStudioProductBoundary|StarStudioAssets|StarStudioCoreSplit|TestStarStudioSmoke|TestStarStudioTargetFinderJourney|TestStarStudioCenterTargetJourney|TestStarStudioShellJourney|TestStarStudioEssentialSimulator|TestStarStudioEssentialSimulatorCombinations|TestStarStudioFailureStates|TestStarStudioTargetVisibilityFailure)$'
STARSTUDIO_UI_FOREGROUND=${STARSTUDIO_UI_FOREGROUND:-0}
STARSTUDIO_UI_PRIVATE_DBUS=${STARSTUDIO_UI_PRIVATE_DBUS:-0}
STARSTUDIO_UI_SCREEN=${STARSTUDIO_UI_SCREEN:-1920x1200x24}

if [[ -d "${REPO_ROOT}/zig-out/plugins" ]]; then
    export QT_PLUGIN_PATH="${REPO_ROOT}/zig-out/plugins${QT_PLUGIN_PATH:+:${QT_PLUGIN_PATH}}"
fi

if [[ -d "${REPO_ROOT}/zig-out/lib/fonts" ]]; then
    export QT_QPA_FONTDIR="${REPO_ROOT}/zig-out/lib/fonts"
fi

if [[ -f "${ACCEPTANCE_BUILD_DIR}/CMakeCache.txt" ]] \
   && ! rg -q '^CMAKE_GENERATOR:INTERNAL=Unix Makefiles$' "${ACCEPTANCE_BUILD_DIR}/CMakeCache.txt"; then
    rm -rf "${ACCEPTANCE_BUILD_DIR}"
fi

cmake -S "${REPO_ROOT}" -B "${ACCEPTANCE_BUILD_DIR}" -G "Unix Makefiles" \
    -DCMAKE_BUILD_TYPE=Debug \
    -DFIX_WARNINGS=ON \
    -DBUILD_TESTING=ON

cmake --build "${ACCEPTANCE_BUILD_DIR}" --target \
    test_starstudio_product \
    test_starstudio_smoke \
    test_starstudio_targetfinder \
    starstudio \
    -- -j"$(nproc)"

BUILD_DIR="${ACCEPTANCE_BUILD_DIR}"

run_acceptance() {
    ctest --test-dir "${BUILD_DIR}" -R "${STARSTUDIO_REGEX}" --output-on-failure
    python3 "${SCRIPT_DIR}/eval_star_studio_hig.py"
}

if [[ "${STARSTUDIO_UI_FOREGROUND}" == "1" ]]; then
    run_acceptance
elif command -v xvfb-run >/dev/null 2>&1 && command -v dbus-run-session >/dev/null 2>&1; then
    export BUILD_DIR STARSTUDIO_REGEX SCRIPT_DIR
    if [[ "${STARSTUDIO_UI_PRIVATE_DBUS}" == "1" ]]; then
        dbus-run-session -- xvfb-run -a -s "-screen 0 ${STARSTUDIO_UI_SCREEN}" \
            bash -c 'ctest --test-dir "${BUILD_DIR}" -R "${STARSTUDIO_REGEX}" --output-on-failure && python3 "${SCRIPT_DIR}/eval_star_studio_hig.py"'
    else
        xvfb-run -a -s "-screen 0 ${STARSTUDIO_UI_SCREEN}" \
            bash -c 'ctest --test-dir "${BUILD_DIR}" -R "${STARSTUDIO_REGEX}" --output-on-failure && python3 "${SCRIPT_DIR}/eval_star_studio_hig.py"'
    fi
elif command -v xvfb-run >/dev/null 2>&1; then
    export BUILD_DIR STARSTUDIO_REGEX SCRIPT_DIR
    xvfb-run -a -s "-screen 0 ${STARSTUDIO_UI_SCREEN}" \
        bash -c 'ctest --test-dir "${BUILD_DIR}" -R "${STARSTUDIO_REGEX}" --output-on-failure && python3 "${SCRIPT_DIR}/eval_star_studio_hig.py"'
else
    echo "WARN: xvfb-run is not available; running Star Studio UI tests on the current display." >&2
    run_acceptance
fi
