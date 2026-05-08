#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
REPO_ROOT=$(cd -- "${SCRIPT_DIR}/.." && pwd)
BINARY=${1:-"${REPO_ROOT}/zig-out/bin/starstudio-zig"}
ARTIFACT_ROOT=${STARSTUDIO_ZIG_SCREENSHOT_ROOT:-"${REPO_ROOT}/.artifacts/starstudio-zig-screenshots"}
OUTPUT_DIR=${STARSTUDIO_ZIG_SCREENSHOT_OUTPUT_DIR:-"${ARTIFACT_ROOT}/$(date +%Y%m%d-%H%M%S)"}
WINDOW_TITLE=${STARSTUDIO_ZIG_WINDOW_TITLE:-"Star Studio (Zig Preview)"}
XVFB_SCREEN=${STARSTUDIO_ZIG_SCREENSHOT_SCREEN:-1920x1200x24}

SCENARIOS=(
    "latest-follow-on"
    "previous-hold-new"
    "marked-bad"
    "capture-wait"
)

OUTPUT_FILES=(
    "01-latest-selected-follow-on.png"
    "02-previous-selected-follow-off-new-frame-feedback.png"
    "03-marked-bad.png"
    "04-capture-wait.png"
)

if [[ ! -x "${BINARY}" ]]; then
    printf 'error=missing_starstudio_zig_binary binary=%s\n' "${BINARY}" >&2
    exit 1
fi

if [[ -n "${WAYLAND_DISPLAY:-}" ]] \
    && [[ "${STARSTUDIO_ZIG_SCREENSHOT_XVFB_REEXEC:-0}" != "1" ]] \
    && command -v xvfb-run >/dev/null 2>&1 \
    && command -v xdotool >/dev/null 2>&1 \
    && command -v import >/dev/null 2>&1; then
    STARSTUDIO_ZIG_SCREENSHOT_XVFB_REEXEC=1 \
        STARSTUDIO_ZIG_SCREENSHOT_OUTPUT_DIR="${OUTPUT_DIR}" \
        WAYLAND_DISPLAY= \
        xvfb-run -a -s "-screen 0 ${XVFB_SCREEN}" \
        bash "$0" "${BINARY}"
    exit 0
fi

if [[ -z "${DISPLAY:-}" && -z "${WAYLAND_DISPLAY:-}" ]]; then
    printf 'error=missing_graphical_session\n' >&2
    exit 1
fi

if ! command -v gnome-screenshot >/dev/null 2>&1 && ! command -v import >/dev/null 2>&1; then
    printf 'error=missing_screenshot_tool expected=gnome-screenshot-or-import\n' >&2
    exit 1
fi

mkdir -p "${OUTPUT_DIR}"

cleanup_pid() {
    local pid=$1
    if kill -0 "${pid}" >/dev/null 2>&1; then
        kill "${pid}" >/dev/null 2>&1 || true
        wait "${pid}" >/dev/null 2>&1 || true
    fi
}

find_window_id() {
    if ! command -v xdotool >/dev/null 2>&1; then
        return 1
    fi

    local attempts=25
    while (( attempts > 0 )); do
        local matches
        if matches=$(xdotool search --onlyvisible --name "${WINDOW_TITLE}" 2>/dev/null); then
            local window_id
            window_id=$(printf '%s\n' "${matches}" | tail -n 1)
            if [[ -n "${window_id}" ]]; then
                printf '%s\n' "${window_id}"
                return 0
            fi
        fi
        sleep 0.2
        ((attempts--))
    done

    return 1
}

capture_with_import() {
    local output_file=$1
    if ! command -v xdotool >/dev/null 2>&1 || ! command -v import >/dev/null 2>&1; then
        return 1
    fi

    local window_id
    window_id=$(find_window_id) || return 1
    xdotool windowactivate --sync "${window_id}" >/dev/null 2>&1 || true
    sleep 0.3
    import -window "${window_id}" "${output_file}"
}

capture_with_gnome() {
    local output_file=$1
    if ! command -v gnome-screenshot >/dev/null 2>&1; then
        return 1
    fi

    if command -v xdotool >/dev/null 2>&1; then
        local window_id
        if window_id=$(find_window_id); then
            xdotool windowactivate --sync "${window_id}" >/dev/null 2>&1 || true
        fi
    fi
    sleep 0.3
    gnome-screenshot --window --file="${output_file}"
}

for index in "${!SCENARIOS[@]}"; do
    scenario=${SCENARIOS[index]}
    output_file="${OUTPUT_DIR}/${OUTPUT_FILES[index]}"

    "${BINARY}" --scenario "${scenario}" >/dev/null 2>&1 &
    app_pid=$!
    sleep 1

    if ! capture_with_import "${output_file}" && ! capture_with_gnome "${output_file}"; then
        cleanup_pid "${app_pid}"
        printf 'error=screenshot_capture_failed scenario=%s\n' "${scenario}" >&2
        exit 1
    fi

    cleanup_pid "${app_pid}"

    if [[ ! -s "${output_file}" ]]; then
        printf 'error=empty_screenshot scenario=%s file=%s\n' "${scenario}" "${output_file}" >&2
        exit 1
    fi
done

mkdir -p "${ARTIFACT_ROOT}"
ln -sfn "${OUTPUT_DIR}" "${ARTIFACT_ROOT}/latest"

printf 'starstudio_zig_screenshots=pass\n'
printf 'screenshots_dir=%s\n' "${OUTPUT_DIR}"
find "${OUTPUT_DIR}" -maxdepth 1 -type f -name '*.png' -printf '%f\n' | sort
