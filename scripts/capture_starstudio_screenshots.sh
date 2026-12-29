#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
REPO_ROOT=$(cd -- "${SCRIPT_DIR}/.." && pwd)
OUTPUT_DIR=${STARSTUDIO_SCREENSHOT_OUTPUT_DIR:-"${REPO_ROOT}/.artifacts/starstudio-screenshots/$(date +%Y%m%d-%H%M%S)"}
STARSTUDIO_BIN=${STARSTUDIO_BIN:-"${REPO_ROOT}/zig-out/bin/starstudio"}
STARSTUDIO_DAEMON=${STARSTUDIO_DAEMON:-"${REPO_ROOT}/zig-out/bin/starstudio-daemon"}
DATA_DIR=${STARSTUDIO_DATA_DIR:-"${REPO_ROOT}/kstars/data"}

if [[ -z "${STARSTUDIO_INDI_BIN_DIR:-}" ]]; then
    if [[ -x "${REPO_ROOT}/.zig-cache/cmake-debug/submodules/indi-runtime/install/bin/indiserver" ]]; then
        STARSTUDIO_INDI_BIN_DIR="${REPO_ROOT}/.zig-cache/cmake-debug/submodules/indi-runtime/install/bin"
    elif command -v indiserver >/dev/null 2>&1; then
        STARSTUDIO_INDI_BIN_DIR=$(dirname -- "$(command -v indiserver)")
    else
        echo "ERROR: indiserver not found. Run 'zig build indi-runtime' or set STARSTUDIO_INDI_BIN_DIR." >&2
        exit 1
    fi
fi

if [[ ! -x "${STARSTUDIO_BIN}" || ! -x "${STARSTUDIO_DAEMON}" ]]; then
    (cd "${REPO_ROOT}" && zig build)
fi

mkdir -p "${OUTPUT_DIR}"
LOG_FILE="${OUTPUT_DIR}/self-check.log"
JSON_FILE="${OUTPUT_DIR}/self-check.json"

APP_CMD=(
    "${STARSTUDIO_BIN}"
    --self-check
    --screenshot-dir "${OUTPUT_DIR}"
    --daemon "${STARSTUDIO_DAEMON}"
    --data-dir "${DATA_DIR}"
    --indi-bin-dir "${STARSTUDIO_INDI_BIN_DIR}"
)

run_with_compositor() {
    if [[ "${STARSTUDIO_SCREENSHOT_FOREGROUND:-0}" == "1" ]] \
       && [[ -n "${WAYLAND_DISPLAY:-}${DISPLAY:-}" ]]; then
        "${APP_CMD[@]}"
        return $?
    fi

    if command -v kwin_wayland >/dev/null 2>&1; then
        local rtdir
        rtdir=$(mktemp -d /tmp/starstudio-kw-XXXXXX)
        local sock="kw-ss-$$"
        local quoted_cmd=""
        printf -v quoted_cmd '%q ' "${APP_CMD[@]}"
        local rc=0
        XDG_RUNTIME_DIR="${rtdir}" kwin_wayland \
            --virtual \
            --no-lockscreen \
            --width 1280 \
            --height 800 \
            --socket "${sock}" \
            --exit-with-session "${quoted_cmd}" || rc=$?
        rm -rf "${rtdir}"
        return "${rc}"
    fi

    if command -v xvfb-run >/dev/null 2>&1; then
        local screen="${STARSTUDIO_SCREENSHOT_SCREEN:-1280x800x24}"
        if command -v dbus-run-session >/dev/null 2>&1; then
            dbus-run-session -- xvfb-run -a -s "-screen 0 ${screen}" "${APP_CMD[@]}"
        else
            xvfb-run -a -s "-screen 0 ${screen}" "${APP_CMD[@]}"
        fi
        return $?
    fi

    echo "ERROR: neither kwin_wayland nor xvfb-run is available for non-headless screenshot capture." >&2
    return 1
}

run_rc=0
run_with_compositor >"${LOG_FILE}" 2>&1 || run_rc=$?

# Extract the structured self-check JSON line emitted by starstudio stdout.
if grep -E '^\{"status":' "${LOG_FILE}" | tail -n 1 > "${JSON_FILE}"; then
    true
else
    rm -f "${JSON_FILE}"
fi

if [[ "${run_rc}" -ne 0 ]]; then
    cat "${LOG_FILE}" >&2
    exit "${run_rc}"
fi

required_pngs=(
    "01-initial-empty-shell.png"
    "02-target-finder-dialog.png"
    "03-centered-live-preview.png"
    "04-sequence-review-history-bad.png"
    "05-equipment-diagnostics-expanded.png"
)

for png in "${required_pngs[@]}"; do
    if [[ ! -s "${OUTPUT_DIR}/${png}" ]]; then
        echo "ERROR: missing or empty screenshot ${OUTPUT_DIR}/${png}" >&2
        cat "${LOG_FILE}" >&2
        exit 1
    fi
done

mkdir -p "${REPO_ROOT}/.artifacts/starstudio-screenshots"
ln -sfn "${OUTPUT_DIR}" "${REPO_ROOT}/.artifacts/starstudio-screenshots/latest"

echo "screenshots_dir=${OUTPUT_DIR}"
echo "self_check_json=${JSON_FILE}"
cat "${JSON_FILE}"
find "${OUTPUT_DIR}" -maxdepth 1 -type f -name '*.png' -printf '%f\n' | sort
